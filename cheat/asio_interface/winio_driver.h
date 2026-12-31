#pragma once
#include <Windows.h>
#include <iostream>

#define WINIO_DEVICE "\\\\.\\WinIo"

#define IOCTL_MAP_1 0x9C402084
#define IOCTL_UNMAP_1 0x9C402088
#define IOCTL_MAP_2 0x9C406000  
#define IOCTL_UNMAP_2 0x9C406004

typedef struct {
    ULONGLONG PhysAddr;
    ULONG Size;
    PVOID pLinAddr;
} tagPhysStruct;

class WinIoDriver {
    HANDLE hDev;
public:
    WinIoDriver() : hDev(INVALID_HANDLE_VALUE) {}
    ~WinIoDriver() { if(hDev != INVALID_HANDLE_VALUE) CloseHandle(hDev); }
    
    bool Init() {
        hDev = CreateFileA(WINIO_DEVICE, GENERIC_READ|GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0);
        if(hDev == INVALID_HANDLE_VALUE) {
            std::cerr << "[!] WinIo open failed: " << GetLastError() << "\n";
            return false;
        }
        std::cout << "[+] WinIo opened\n";
        return true;
    }
    
    bool ReadPhys(ULONGLONG addr, PVOID buf, SIZE_T sz) {
        tagPhysStruct ps = {addr, (ULONG)sz, nullptr};
        DWORD ret;
        
        
        if(DeviceIoControl(hDev, IOCTL_MAP_1, &ps, sizeof(ps), &ps, sizeof(ps), &ret, 0) && ps.pLinAddr) {
            __try { memcpy(buf, ps.pLinAddr, sz); }
            __except(1) { DeviceIoControl(hDev, IOCTL_UNMAP_1, &ps, sizeof(ps), 0, 0, &ret, 0); return false; }
            DeviceIoControl(hDev, IOCTL_UNMAP_1, &ps, sizeof(ps), 0, 0, &ret, 0);
            return true;
        }
        
        
        ps = {addr, (ULONG)sz, nullptr};
        if(DeviceIoControl(hDev, IOCTL_MAP_2, &ps, sizeof(ps), &ps, sizeof(ps), &ret, 0) && ps.pLinAddr) {
            __try { memcpy(buf, ps.pLinAddr, sz); }
            __except(1) { DeviceIoControl(hDev, IOCTL_UNMAP_2, &ps, sizeof(ps), 0, 0, &ret, 0); return false; }
            DeviceIoControl(hDev, IOCTL_UNMAP_2, &ps, sizeof(ps), 0, 0, &ret, 0);
            return true;
        }
        
        return false;
    }
};
