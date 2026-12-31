#pragma once
#include <Windows.h>
#include <iostream>


#define PHYMEM_DEVICE_NAME "\\\\.\\PhyMem"


#define IOCTL_PHYMEM_MAP_1    0x9C402080
#define IOCTL_PHYMEM_UNMAP_1  0x9C402084
#define IOCTL_PHYMEM_MAP_2    0x9C402000
#define IOCTL_PHYMEM_UNMAP_2  0x9C402004

typedef struct _PHYMEM_MEM {
    ULONGLONG pvAddr;
    ULONGLONG dwSize;
    PVOID pvResult;
} PHYMEM_MEM, *PPHYMEM_MEM;

class PhyMemDriver {
private:
    HANDLE hDriver;
    DWORD ioctlMap;
    DWORD ioctlUnmap;
    
public:
    PhyMemDriver();
    ~PhyMemDriver();
    bool Initialize();
    bool ReadPhysical(ULONGLONG addr, PVOID buf, SIZE_T size);
    bool WritePhysical(ULONGLONG addr, PVOID buf, SIZE_T size);
};
