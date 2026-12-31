#include <Windows.h>
#include <iostream>
#include <thread>
#include "../include/driver_interface.h"
#include "../include/overlay.h"

#define MAX_PLAYERS 64
#define MAX_ENTITIES 512

typedef struct _VECTOR3 {
    float x, y, z;
} VECTOR3;

typedef struct _PLAYER_DATA {
    BOOLEAN Valid;
    BOOLEAN IsAlive;
    BOOLEAN IsLocal;
    VECTOR3 Position;
    VECTOR3 HeadPosition;
    float Health;
    float MaxHealth;
    int Team;
    char Name[64];
    float Distance;
} PLAYER_DATA;

typedef struct _ENTITY_DATA {
    BOOLEAN Valid;
    int Type;
    VECTOR3 Position;
    int Rarity;
    float Distance;
} ENTITY_DATA;

typedef struct _CHEAT_STATE {
    BOOLEAN Initialized;
    ULONG TargetPid;
    ULONG64 GameBase;
    
    PLAYER_DATA LocalPlayer;
    
    ULONG PlayerCount;
    PLAYER_DATA Players[MAX_PLAYERS];
    
    ULONG EntityCount;
    ENTITY_DATA Entities[MAX_ENTITIES];
    
    float ViewMatrix[16];
    
    BOOLEAN AimbotEnabled;
    float AimbotFOV;
    float AimbotSmooth;
    int AimbotTargetIndex;
    VECTOR3 AimbotAngle;
    
    BOOLEAN ESPEnabled;
    float ESPMaxDistance;
    BOOLEAN ShowHealthBar;
    BOOLEAN ShowSkeleton;
    BOOLEAN ShowLoot;
} CHEAT_STATE;

bool g_Running = true;
bool g_MenuOpen = false;
CHEAT_STATE* g_SharedState = nullptr;

void InputThread() {
    while (g_Running) {
        if (GetAsyncKeyState(VK_INSERT) & 1) {
            g_MenuOpen = !g_MenuOpen;
            if (g_SharedState) {
                g_SharedState->ESPEnabled = !g_SharedState->ESPEnabled;
                std::cout << "[+] ESP " << (g_SharedState->ESPEnabled ? "ON" : "OFF") << std::endl;
            }
        }
        
        if (GetAsyncKeyState(VK_HOME) & 1) {
            if (g_SharedState) {
                g_SharedState->AimbotEnabled = !g_SharedState->AimbotEnabled;
                std::cout << "[+] Aimbot " << (g_SharedState->AimbotEnabled ? "ON" : "OFF") << std::endl;
            }
        }
        
        if (GetAsyncKeyState(VK_END) & 1) {
            g_Running = false;
        }
        
        Sleep(50);
    }
}

int main() {
    std::cout << R"(
╦ ╦╔╗╔╔╦╗╦ ╦╦═╗╔╗╔╔═╗╔╦╗  ╦╔═╔═╗╦═╗╔╗╔╔═╗╦    
║ ║║║║ ║ ║ ║╠╦╝║║║║╣  ║║  ╠╩╗║╣ ╠╦╝║║║║╣ ║    
╚═╝╝╚╝ ╩ ╚═╝╩╚═╝╚╝╚═╝═╩╝  ╩ ╩╚═╝╩╚═╝╚╝╚═╝╩═╝  
    Kernel-Mode Cheat | v2.0 - Full Ring 0
    )" << std::endl;
    
    DriverInterface driver;
    if (!driver.Initialize()) {
        std::cerr << "[!] Failed to initialize driver" << std::endl;
        system("pause");
        return 1;
    }
    
    PVOID sharedMemory = nullptr;
    DWORD bytesReturned = 0;
    
    #define IOCTL_GET_SHARED_MEMORY CTL_CODE(FILE_DEVICE_UNKNOWN, 0x810, METHOD_BUFFERED, FILE_ANY_ACCESS)
    
    if (!DeviceIoControl(
        driver.GetHandle(),
        IOCTL_GET_SHARED_MEMORY,
        nullptr, 0,
        &sharedMemory, sizeof(PVOID),
        &bytesReturned,
        nullptr
    )) {
        std::cerr << "[!] Failed to get shared memory" << std::endl;
        system("pause");
        return 1;
    }
    
    g_SharedState = (CHEAT_STATE*)sharedMemory;
    std::cout << "[+] Shared memory mapped" << std::endl;
    
    if (!driver.AttachToProcess("Unturned.exe")) {
        std::cerr << "[!] Unturned.exe not found" << std::endl;
        system("pause");
        return 1;
    }
    
    #define IOCTL_SET_TARGET_GAME CTL_CODE(FILE_DEVICE_UNKNOWN, 0x811, METHOD_BUFFERED, FILE_ANY_ACCESS)
    #define IOCTL_UPDATE_CHEAT CTL_CODE(FILE_DEVICE_UNKNOWN, 0x812, METHOD_BUFFERED, FILE_ANY_ACCESS)
    
    struct { ULONG Pid; ULONG64 Base; } targetData;
    targetData.Pid = driver.GetTargetPid();
    targetData.Base = 0x140000000;
    
    DeviceIoControl(driver.GetHandle(), IOCTL_SET_TARGET_GAME, &targetData, sizeof(targetData), nullptr, 0, &bytesReturned, nullptr);
    
    Overlay overlay;
    if (!overlay.Initialize()) {
        std::cerr << "[!] Overlay failed" << std::endl;
        system("pause");
        return 1;
    }
    
    std::cout << "[+] Ready | INSERT=ESP | HOME=Aimbot | END=Exit" << std::endl;
    
    std::thread inputThread(InputThread);
    inputThread.detach();
    
    if (g_SharedState) {
        g_SharedState->ESPEnabled = TRUE;
        g_SharedState->ESPMaxDistance = 200.0f;
        g_SharedState->ShowHealthBar = TRUE;
        g_SharedState->AimbotEnabled = FALSE;
        g_SharedState->AimbotFOV = 100.0f;
    }
    
    while (g_Running && overlay.IsRunning()) {
        overlay.BeginFrame();
        
        DeviceIoControl(driver.GetHandle(), IOCTL_UPDATE_CHEAT, nullptr, 0, nullptr, 0, &bytesReturned, nullptr);
        
        if (g_SharedState && g_SharedState->Initialized && g_SharedState->ESPEnabled) {
            Vector2 center(overlay.GetScreenWidth() / 2.0f, overlay.GetScreenHeight() / 2.0f);
            overlay.DrawCircle(center, g_SharedState->AimbotFOV, Color::White(), 64, 1.0f);
            
            for (ULONG i = 0; i < g_SharedState->PlayerCount && i < MAX_PLAYERS; i++) {
                PLAYER_DATA* player = &g_SharedState->Players[i];
                if (!player->Valid || player->IsLocal) continue;
                
                Vector2 screenPos(center.x + player->Position.x * 10, center.y - player->Position.z * 10);
                Color col = player->Team == 1 ? Color::Blue() : Color::Red();
                
                overlay.DrawBox(Vector2(screenPos.x - 25, screenPos.y - 50), Vector2(screenPos.x + 25, screenPos.y + 50), col, 2.0f);
                
                if (g_SharedState->ShowHealthBar) {
                    overlay.DrawHealthBar(Vector2(screenPos.x + 30, screenPos.y - 50), player->Health, player->MaxHealth, 5, 100);
                }
            }
            
            if (g_SharedState->AimbotEnabled && g_SharedState->AimbotTargetIndex >= 0) {
                overlay.DrawText(Vector2(center.x - 50, 50), "LOCKED", Color::Red(), 20.0f);
            }
        }
        
        if (g_MenuOpen) {
            overlay.DrawText(Vector2(10, 10), "=== KERNEL CHEAT ===", Color::Green(), 16.0f);
        }
        
        overlay.EndFrame();
        Sleep(1);
    }
    
    overlay.Shutdown();
    return 0;
}
