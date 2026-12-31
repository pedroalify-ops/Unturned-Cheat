#pragma once
#include <Windows.h>
#include <iostream>
#include <vector>
#include <fstream>


#pragma pack(push, 1)

typedef struct _IMAGE_RELOC {
    WORD Offset : 12;
    WORD Type : 4;
} IMAGE_RELOC, *PIMAGE_RELOC;

#pragma pack(pop)


#define RAZER_DEVICE_NAME "\\\\.\\RzrIO"
#define IOCTL_MAP_MEMORY CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS)


typedef struct _KERNEL_ALLOC_REQUEST {
    SIZE_T Size;
    PVOID KernelAddress;
} KERNEL_ALLOC_REQUEST, *PKERNEL_ALLOC_REQUEST;


typedef struct _KERNEL_WRITE_REQUEST {
    PVOID Address;
    PVOID Buffer;
    SIZE_T Size;
} KERNEL_WRITE_REQUEST, *PKERNEL_WRITE_REQUEST;

class KernelMapper {
private:
    HANDLE hDriver;
    std::vector<BYTE> driverImage;
    PVOID kernelImageBase;
    
    
    PIMAGE_DOS_HEADER dosHeader;
    PIMAGE_NT_HEADERS64 ntHeaders;
    PIMAGE_SECTION_HEADER sections;
    
    bool LoadDriverFile(const char* path);
    bool AllocateKernelMemory(SIZE_T size);
    bool WriteToKernel(PVOID address, PVOID buffer, SIZE_T size);
    bool ProcessRelocations(ULONG64 delta);
    bool ResolveImports();
    bool CallEntryPoint();
    
    ULONG64 GetKernelModuleBase(const char* moduleName);
    ULONG64 GetKernelExport(ULONG64 moduleBase, const char* exportName);
    
public:
    KernelMapper();
    ~KernelMapper();
    
    bool Initialize();
    bool MapDriver(const char* driverPath);
    PVOID GetMappedBase() const { return kernelImageBase; }
};
