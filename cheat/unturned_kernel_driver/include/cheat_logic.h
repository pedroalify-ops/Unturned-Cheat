#ifndef CHEAT_LOGIC_H
#define CHEAT_LOGIC_H

#include <ntddk.h>

#define MAX_PLAYERS 64
#define MAX_ENTITIES 512


typedef struct _VECTOR3 {
    float x, y, z;
} VECTOR3, *PVECTOR3;

typedef struct _VECTOR2 {
    float x, y;
} VECTOR2, *PVECTOR2;

typedef struct _PLAYER_DATA {
    BOOLEAN Valid;
    BOOLEAN IsAlive;
    BOOLEAN IsLocal;
    VECTOR3 Position;
    VECTOR3 HeadPosition;
    FLOAT Health;
    FLOAT MaxHealth;
    INT32 Team;
    CHAR Name[64];
    FLOAT Distance;
} PLAYER_DATA, *PPLAYER_DATA;

typedef struct _ENTITY_DATA {
    BOOLEAN Valid;
    INT32 Type; 
    VECTOR3 Position;
    INT32 Rarity; 
    FLOAT Distance;
} ENTITY_DATA, *PENTITY_DATA;

typedef struct _VIEW_MATRIX {
    FLOAT Matrix[16];
} VIEW_MATRIX, *PVIEW_MATRIX;

typedef struct _CHEAT_STATE {
    BOOLEAN Initialized;
    ULONG TargetPid;
    ULONG64 GameBase;
    
    
    PLAYER_DATA LocalPlayer;
    
    
    ULONG PlayerCount;
    PLAYER_DATA Players[MAX_PLAYERS];
    
    
    ULONG EntityCount;
    ENTITY_DATA Entities[MAX_ENTITIES];
    
    
    VIEW_MATRIX ViewMatrix;
    
    
    BOOLEAN AimbotEnabled;
    FLOAT AimbotFOV;
    FLOAT AimbotSmooth;
    INT32 AimbotTargetIndex; 
    VECTOR3 AimbotAngle;
    
    
    BOOLEAN ESPEnabled;
    FLOAT ESPMaxDistance;
    BOOLEAN ShowHealthBar;
    BOOLEAN ShowSkeleton;
    BOOLEAN ShowLoot;
} CHEAT_STATE, *PCHEAT_STATE;


extern PCHEAT_STATE g_CheatState;
extern PMDL g_SharedMemoryMdl;
extern PVOID g_SharedMemoryUserVa;


#define IOCTL_GET_SHARED_MEMORY CTL_CODE(FILE_DEVICE_UNKNOWN, 0x810, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_SET_TARGET_GAME   CTL_CODE(FILE_DEVICE_UNKNOWN, 0x811, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_UPDATE_CHEAT      CTL_CODE(FILE_DEVICE_UNKNOWN, 0x812, METHOD_BUFFERED, FILE_ANY_ACCESS)


NTSTATUS InitializeCheatLogic(VOID);
VOID CleanupCheatLogic(VOID);
NTSTATUS UpdateCheatState(VOID);
NTSTATUS SetTargetGame(ULONG ProcessId, ULONG64 GameBase);


VOID ReadGameData(VOID);
VOID CalculateESP(VOID);
VOID ProcessAimbot(VOID);

#endif 
