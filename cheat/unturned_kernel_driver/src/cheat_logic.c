#include "../include/driver.h"
#include "../include/cheat_logic.h"


PCHEAT_STATE g_CheatState = NULL;
PMDL g_SharedMemoryMdl = NULL;
PVOID g_SharedMemoryUserVa = NULL;


#define OFFSET_LOCAL_PLAYER 0x1A2B3C0
#define OFFSET_PLAYER_POSITION 0x10
#define OFFSET_PLAYER_HEALTH 0x20
#define OFFSET_PLAYER_MAX_HEALTH 0x24
#define OFFSET_PLAYER_IS_ALIVE 0x28
#define OFFSET_PLAYER_NAME 0x30
#define OFFSET_PLAYER_TEAM 0x90
#define OFFSET_VIEW_MATRIX 0x1D4E5F0




 
NTSTATUS InitializeCheatLogic(VOID) {
    
    g_CheatState = (PCHEAT_STATE)ExAllocatePool2(
        POOL_FLAG_NON_PAGED,
        sizeof(CHEAT_STATE),
        'tshC'
    );
    
    if (!g_CheatState) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    
    RtlZeroMemory(g_CheatState, sizeof(CHEAT_STATE));
    
    
    g_SharedMemoryMdl = IoAllocateMdl(
        g_CheatState,
        sizeof(CHEAT_STATE),
        FALSE,
        FALSE,
        NULL
    );
    
    if (!g_SharedMemoryMdl) {
        ExFreePool(g_CheatState);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    
    
    __try {
        MmProbeAndLockPages(g_SharedMemoryMdl, KernelMode, IoReadAccess);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        IoFreeMdl(g_SharedMemoryMdl);
        ExFreePool(g_CheatState);
        return STATUS_UNSUCCESSFUL;
    }
    
    
    g_SharedMemoryUserVa = MmMapLockedPagesSpecifyCache(
        g_SharedMemoryMdl,
        UserMode,
        MmCached,
        NULL,
        FALSE,
        NormalPagePriority
    );
    
    if (!g_SharedMemoryUserVa) {
        MmUnlockPages(g_SharedMemoryMdl);
        IoFreeMdl(g_SharedMemoryMdl);
        ExFreePool(g_CheatState);
        return STATUS_UNSUCCESSFUL;
    }
    
    g_CheatState->Initialized = TRUE;
    g_CheatState->AimbotTargetIndex = -1;
    
    DbgPrint("[UnturnedKernel] Cheat state initialized at kernel: %p, user: %p\n",
             g_CheatState, g_SharedMemoryUserVa);
    
    return STATUS_SUCCESS;
}



 
VOID CleanupCheatLogic(VOID) {
    if (g_SharedMemoryUserVa && g_SharedMemoryMdl) {
        MmUnmapLockedPages(g_SharedMemoryUserVa, g_SharedMemoryMdl);
    }
    
    if (g_SharedMemoryMdl) {
        MmUnlockPages(g_SharedMemoryMdl);
        IoFreeMdl(g_SharedMemoryMdl);
    }
    
    if (g_CheatState) {
        ExFreePool(g_CheatState);
    }
    
    DbgPrint("[UnturnedKernel] Cheat logic cleaned up\n");
}



 
NTSTATUS SetTargetGame(ULONG ProcessId, ULONG64 GameBase) {
    if (!g_CheatState) {
        return STATUS_INVALID_DEVICE_STATE;
    }
    
    g_CheatState->TargetPid = ProcessId;
    g_CheatState->GameBase = GameBase;
    
    DbgPrint("[UnturnedKernel] Target set: PID %d, Base 0x%llX\n", ProcessId, GameBase);
    
    return STATUS_SUCCESS;
}




 
VOID ReadGameData(VOID) {
    if (!g_CheatState || !g_CheatState->TargetPid || !g_CheatState->GameBase) {
        return;
    }
    
    ULONG pid = g_CheatState->TargetPid;
    ULONG64 base = g_CheatState->GameBase;
    
    
    ULONG64 localPlayerPtr = 0;
    if (NT_SUCCESS(KernelReadMemory(pid, (PVOID)(base + OFFSET_LOCAL_PLAYER), 
                                     &localPlayerPtr, sizeof(localPlayerPtr)))) {
        
        if (localPlayerPtr) {
            PLAYER_DATA* local = &g_CheatState->LocalPlayer;
            
            KernelReadMemory(pid, (PVOID)(localPlayerPtr + OFFSET_PLAYER_POSITION), 
                           &local->Position, sizeof(VECTOR3));
            KernelReadMemory(pid, (PVOID)(localPlayerPtr + OFFSET_PLAYER_HEALTH), 
                           &local->Health, sizeof(FLOAT));
            KernelReadMemory(pid, (PVOID)(localPlayerPtr + OFFSET_PLAYER_MAX_HEALTH), 
                           &local->MaxHealth, sizeof(FLOAT));
            KernelReadMemory(pid, (PVOID)(localPlayerPtr + OFFSET_PLAYER_IS_ALIVE), 
                           &local->IsAlive, sizeof(BOOLEAN));
            
            local->Valid = TRUE;
            local->IsLocal = TRUE;
        }
    }
    
    
    KernelReadMemory(pid, (PVOID)(base + OFFSET_VIEW_MATRIX), 
                    &g_CheatState->ViewMatrix, sizeof(VIEW_MATRIX));
    
    
    g_CheatState->PlayerCount = 0;
    
    
    g_CheatState->EntityCount = 0;
}




 
VOID CalculateESP(VOID) {
    if (!g_CheatState || !g_CheatState->ESPEnabled) {
        return;
    }
    
    VECTOR3* localPos = &g_CheatState->LocalPlayer.Position;
    
    
    for (ULONG i = 0; i < g_CheatState->PlayerCount; i++) {
        PLAYER_DATA* player = &g_CheatState->Players[i];
        
        if (!player->Valid || player->IsLocal) {
            continue;
        }
        
        
        FLOAT dx = player->Position.x - localPos->x;
        FLOAT dy = player->Position.y - localPos->y;
        FLOAT dz = player->Position.z - localPos->z;
        player->Distance = sqrtf(dx*dx + dy*dy + dz*dz);
        
        
        if (player->Distance > g_CheatState->ESPMaxDistance) {
            player->Valid = FALSE;
        }
    }
}




 
VOID ProcessAimbot(VOID) {
    if (!g_CheatState || !g_CheatState->AimbotEnabled) {
        return;
    }
    
    
    INT32 bestTarget = -1;
    FLOAT bestFOV = g_CheatState->AimbotFOV;
    
    VECTOR3* localPos = &g_CheatState->LocalPlayer.Position;
    
    for (ULONG i = 0; i < g_CheatState->PlayerCount; i++) {
        PLAYER_DATA* player = &g_CheatState->Players[i];
        
        if (!player->Valid || player->IsLocal || !player->IsAlive) {
            continue;
        }
        
        
        VECTOR3 delta;
        delta.x = player->HeadPosition.x - localPos->x;
        delta.y = player->HeadPosition.y - localPos->y;
        delta.z = player->HeadPosition.z - localPos->z;
        
        FLOAT hyp = sqrtf(delta.x * delta.x + delta.y * delta.y);
        
        
        FLOAT distance2D = sqrtf(delta.x * delta.x + delta.y * delta.y);
        
        if (distance2D < bestFOV) {
            bestFOV = distance2D;
            bestTarget = i;
        }
    }
    
    g_CheatState->AimbotTargetIndex = bestTarget;
    
    if (bestTarget >= 0) {
        PLAYER_DATA* target = &g_CheatState->Players[bestTarget];
        
        
        VECTOR3 delta;
        delta.x = target->HeadPosition.x - localPos->x;
        delta.y = target->HeadPosition.y - localPos->y;
        delta.z = target->HeadPosition.z - localPos->z;
        
        FLOAT hyp = sqrtf(delta.x * delta.x + delta.y * delta.y);
        
        g_CheatState->AimbotAngle.x = atan2f(-delta.z, hyp) * (180.0f / 3.14159f); 
        g_CheatState->AimbotAngle.y = atan2f(delta.y, delta.x) * (180.0f / 3.14159f); 
        
        
        
    }
}



 
NTSTATUS UpdateCheatState(VOID) {
    if (!g_CheatState || !g_CheatState->Initialized) {
        return STATUS_INVALID_DEVICE_STATE;
    }
    
    ReadGameData();
    CalculateESP();
    ProcessAimbot();
    
    return STATUS_SUCCESS;
}
