#pragma once
#include <Windows.h>
#include <iostream>
#include <vector>


#define IOCTL_READ_MEMORY       CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_WRITE_MEMORY      CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_GET_PROCESS_PID   CTL_CODE(FILE_DEVICE_UNKNOWN, 0x804, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_SCAN_SIGNATURE    CTL_CODE(FILE_DEVICE_UNKNOWN, 0x80B, METHOD_BUFFERED, FILE_ANY_ACCESS)


typedef struct _MEMORY_REQUEST {
    ULONG ProcessId;
    PVOID Address;
    PVOID Buffer;
    SIZE_T Size;
} MEMORY_REQUEST, *PMEMORY_REQUEST;

typedef struct _PROCESS_REQUEST {
    CHAR ImageName[256];
    ULONG ProcessId;
    HANDLE ProcessHandle;
} PROCESS_REQUEST, *PPROCESS_REQUEST;

typedef struct _SIGNATURE_REQUEST {
    ULONG ProcessId;
    PVOID StartAddress;
    SIZE_T ScanSize;
    UCHAR Pattern[256];
    CHAR Mask[256];
    PVOID ResultAddress;
} SIGNATURE_REQUEST, *PSIGNATURE_REQUEST;

class DriverInterface {
private:
    HANDLE hDriver;
    DWORD targetPid;

public:
    DriverInterface();
    ~DriverInterface();
    
    bool Initialize();
    bool AttachToProcess(const char* processName);
    
    HANDLE GetHandle() const { return hDriver; }
    
    template<typename T>
    bool ReadMemory(uintptr_t address, T& buffer) {
        return ReadMemory(address, &buffer, sizeof(T));
    }
    
    bool ReadMemory(uintptr_t address, void* buffer, size_t size);
    
    template<typename T>
    bool WriteMemory(uintptr_t address, const T& buffer) {
        return WriteMemory(address, (void*)&buffer, sizeof(T));
    }
    
    bool WriteMemory(uintptr_t address, void* buffer, size_t size);
    
    uintptr_t ScanSignature(uintptr_t startAddress, size_t scanSize, 
                           const char* pattern, const char* mask);
    
    DWORD GetTargetPid() const { return targetPid; }
};
