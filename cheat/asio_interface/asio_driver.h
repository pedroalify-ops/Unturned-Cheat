#pragma once
#include <Windows.h>
#include <iostream>
#include <vector>



#define ASIO_DEVICE_NAME "\\\\.\\AsIO"


#define IOCTL_ASIO_MAP_USER_PHYSICAL_MEMORY   0x9C406000
#define IOCTL_ASIO_UNMAP_USER_PHYSICAL_MEMORY 0x9C406004


typedef struct _ASIO_PHYSICAL_MEMORY_INFO {
    PVOID       InterfaceType;
    ULONG       Bus;
    ULONGLONG   Address;        
    ULONG       Length;         
    PVOID       VirtualAddress; 
} ASIO_PHYSICAL_MEMORY_INFO, *PASIO_PHYSICAL_MEMORY_INFO;

class AsIODriver {
private:
    HANDLE hDriver;
    
    struct MappedRegion {
        ULONGLONG physicalAddress;
        PVOID virtualAddress;
        ULONG size;
    };
    
    std::vector<MappedRegion> mappedRegions;
    
public:
    AsIODriver();
    ~AsIODriver();
    
    bool Initialize();
    bool MapPhysicalMemory(ULONGLONG physicalAddress, ULONG size, PVOID& virtualAddress);
    bool UnmapPhysicalMemory(PVOID virtualAddress);
    
    
    bool ReadPhysicalMemory(ULONGLONG physicalAddress, PVOID buffer, SIZE_T size);
    bool WritePhysicalMemory(ULONGLONG physicalAddress, PVOID buffer, SIZE_T size);
    
    HANDLE GetHandle() const { return hDriver; }
};


class VirtualMemory {
private:
    AsIODriver* asio;
    ULONG64 dirBase; 
    
    ULONG64 TranslateAddress(ULONG64 virtualAddress);
    
public:
    VirtualMemory(AsIODriver* driver, ULONG64 cr3);
    
    bool ReadVirtual(ULONG64 virtualAddress, PVOID buffer, SIZE_T size);
    bool WriteVirtual(ULONG64 virtualAddress, PVOID buffer, SIZE_T size);
    
    template<typename T>
    bool Read(ULONG64 address, T& value) {
        return ReadVirtual(address, &value, sizeof(T));
    }
    
    template<typename T>
    bool Write(ULONG64 address, const T& value) {
        return WriteVirtual(address, (PVOID)&value, sizeof(T));
    }
};
