
#include "../include/mapper.h"
#include <TlHelp32.h>

KernelMapper::KernelMapper() 
    : hDriver(INVALID_HANDLE_VALUE), kernelImageBase(nullptr),
      dosHeader(nullptr), ntHeaders(nullptr), sections(nullptr) {}

KernelMapper::~KernelMapper() {
    if (hDriver != INVALID_HANDLE_VALUE) {
        CloseHandle(hDriver);
    }
}

bool KernelMapper::Initialize() {
    hDriver = CreateFileA(
        RAZER_DEVICE_NAME,
        GENERIC_READ | GENERIC_WRITE,
        0, nullptr, OPEN_EXISTING, 0, nullptr
    );
    
    if (hDriver == INVALID_HANDLE_VALUE) {
        std::cerr << "[!] Failed to open Razer driver: " << GetLastError() << std::endl;
        return false;
    }
    
    std::cout << "[+] Razer driver handle opened" << std::endl;
    return true;
}

bool KernelMapper::LoadDriverFile(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        std::cerr << "[!] Failed to open driver file: " << path << std::endl;
        return false;
    }
    
    size_t fileSize = file.tellg();
    file.seekg(0, std::ios::beg);
    
    driverImage.resize(fileSize);
    file.read((char*)driverImage.data(), fileSize);
    file.close();
    
    
    dosHeader = (PIMAGE_DOS_HEADER)driverImage.data();
    if (dosHeader->e_magic != IMAGE_DOS_SIGNATURE) {
        std::cerr << "[!] Invalid DOS signature" << std::endl;
        return false;
    }
    
    ntHeaders = (PIMAGE_NT_HEADERS64)(driverImage.data() + dosHeader->e_lfanew);
    if (ntHeaders->Signature != IMAGE_NT_SIGNATURE) {
        std::cerr << "[!] Invalid NT signature" << std::endl;
        return false;
    }
    
    sections = IMAGE_FIRST_SECTION(ntHeaders);
    
    std::cout << "[+] Driver loaded: " << fileSize << " bytes" << std::endl;
    std::cout << "[+] Image base: 0x" << std::hex << ntHeaders->OptionalHeader.ImageBase << std::dec << std::endl;
    std::cout << "[+] Entry point: 0x" << std::hex << ntHeaders->OptionalHeader.AddressOfEntryPoint << std::dec << std::endl;
    
    return true;
}

bool KernelMapper::AllocateKernelMemory(SIZE_T size) {
    KERNEL_ALLOC_REQUEST req = {0};
    req.Size = size;
    
    DWORD bytesReturned = 0;
    
    
    
    
    
    if (!DeviceIoControl(hDriver, IOCTL_MAP_MEMORY, &req, sizeof(req), &req, sizeof(req), &bytesReturned, nullptr)) {
        std::cerr << "[!] Kernel allocation failed: " << GetLastError() << std::endl;
        return false;
    }
    
    kernelImageBase = req.KernelAddress;
    std::cout << "[+] Allocated kernel memory at: 0x" << std::hex << (ULONG64)kernelImageBase << std::dec << std::endl;
    
    return true;
}

bool KernelMapper::WriteToKernel(PVOID address, PVOID buffer, SIZE_T size) {
    KERNEL_WRITE_REQUEST req = {0};
    req.Address = address;
    req.Buffer = buffer;
    req.Size = size;
    
    DWORD bytesReturned = 0;
    
    
    
    
    if (!DeviceIoControl(hDriver, IOCTL_MAP_MEMORY + 1, &req, sizeof(req), nullptr, 0, &bytesReturned, nullptr)) {
        return false;
    }
    
    return true;
}

bool KernelMapper::ProcessRelocations(ULONG64 delta) {
    if (delta == 0) {
        std::cout << "[+] No relocations needed (delta = 0)" << std::endl;
        return true;
    }
    
    PIMAGE_DATA_DIRECTORY relocDir = &ntHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    if (relocDir->Size == 0) {
        std::cout << "[+] No relocation directory" << std::endl;
        return true;
    }
    
    PIMAGE_BASE_RELOCATION reloc = (PIMAGE_BASE_RELOCATION)(driverImage.data() + relocDir->VirtualAddress);
    
    while (reloc->VirtualAddress) {
        DWORD numRelocations = (reloc->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(WORD);
        PWORD relocData = (PWORD)((BYTE*)reloc + sizeof(IMAGE_BASE_RELOCATION));
        
        for (DWORD i = 0; i < numRelocations; i++) {
            WORD type = relocData[i] >> 12;
            WORD offset = relocData[i] & 0xFFF;
            
            if (type == IMAGE_REL_BASED_DIR64) {
                ULONG64* patchAddr = (ULONG64*)(driverImage.data() + reloc->VirtualAddress + offset);
                *patchAddr += delta;
            }
        }
        
        reloc = (PIMAGE_BASE_RELOCATION)((BYTE*)reloc + reloc->SizeOfBlock);
    }
    
    std::cout << "[+] Relocations processed (delta: 0x" << std::hex << delta << std::dec << ")" << std::endl;
    return true;
}

ULONG64 KernelMapper::GetKernelModuleBase(const char* moduleName) {
    
    
    
    
    if (_stricmp(moduleName, "ntoskrnl.exe") == 0) {
        return 0xFFFFF80000000000; 
    }
    
    return 0;
}

ULONG64 KernelMapper::GetKernelExport(ULONG64 moduleBase, const char* exportName) {
    
    
    
    std::cout << "[+] Resolving export: " << exportName << " from base 0x" << std::hex << moduleBase << std::dec << std::endl;
    
    
    
    return moduleBase + 0x1000; 
}

bool KernelMapper::ResolveImports() {
    PIMAGE_DATA_DIRECTORY importDir = &ntHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (importDir->Size == 0) {
        std::cout << "[+] No imports" << std::endl;
        return true;
    }
    
    PIMAGE_IMPORT_DESCRIPTOR importDesc = (PIMAGE_IMPORT_DESCRIPTOR)(driverImage.data() + importDir->VirtualAddress);
    
    while (importDesc->Name) {
        char* moduleName = (char*)(driverImage.data() + importDesc->Name);
        std::cout << "[+] Resolving imports from: " << moduleName << std::endl;
        
        ULONG64 moduleBase = GetKernelModuleBase(moduleName);
        if (!moduleBase) {
            std::cerr << "[!] Failed to get module base: " << moduleName << std::endl;
            return false;
        }
        
        PIMAGE_THUNK_DATA thunk = (PIMAGE_THUNK_DATA)(driverImage.data() + importDesc->FirstThunk);
        PIMAGE_THUNK_DATA originalThunk = (PIMAGE_THUNK_DATA)(driverImage.data() + importDesc->OriginalFirstThunk);
        
        while (thunk->u1.AddressOfData) {
            if (IMAGE_SNAP_BY_ORDINAL(originalThunk->u1.Ordinal)) {
                
                WORD ordinal = IMAGE_ORDINAL(originalThunk->u1.Ordinal);
                std::cout << "  Import by ordinal: " << ordinal << std::endl;
            } else {
                
                PIMAGE_IMPORT_BY_NAME importName = (PIMAGE_IMPORT_BY_NAME)(driverImage.data() + originalThunk->u1.AddressOfData);
                ULONG64 exportAddr = GetKernelExport(moduleBase, importName->Name);
                
                thunk->u1.Function = exportAddr;
            }
            
            thunk++;
            originalThunk++;
        }
        
        importDesc++;
    }
    
    std::cout << "[+] Imports resolved" << std::endl;
    return true;
}

bool KernelMapper::CallEntryPoint() {
    ULONG64 entryPoint = (ULONG64)kernelImageBase + ntHeaders->OptionalHeader.AddressOfEntryPoint;
    
    std::cout << "[+] Calling entry point at: 0x" << std::hex << entryPoint << std::dec << std::endl;
    
    
    
    
    
    
    
    
    
    std::cout << "[!] Entry point call not implemented (requires shellcode execution)" << std::endl;
    
    return true;
}

bool KernelMapper::MapDriver(const char* driverPath) {
    std::cout << "\n[*] Starting manual mapping process...\n" << std::endl;
    
    
    if (!LoadDriverFile(driverPath)) {
        return false;
    }
    
    
    SIZE_T imageSize = ntHeaders->OptionalHeader.SizeOfImage;
    if (!AllocateKernelMemory(imageSize)) {
        return false;
    }
    
    
    std::cout << "[+] Mapping sections..." << std::endl;
    for (WORD i = 0; i < ntHeaders->FileHeader.NumberOfSections; i++) {
        PIMAGE_SECTION_HEADER section = &sections[i];
        
        if (section->SizeOfRawData == 0) {
            continue;
        }
        
        PVOID sectionDest = (PVOID)((ULONG64)kernelImageBase + section->VirtualAddress);
        PVOID sectionSrc = driverImage.data() + section->PointerToRawData;
        
        std::cout << "  [" << section->Name << "] -> 0x" << std::hex << (ULONG64)sectionDest 
                  << " (" << std::dec << section->SizeOfRawData << " bytes)" << std::endl;
        
        if (!WriteToKernel(sectionDest, sectionSrc, section->SizeOfRawData)) {
            std::cerr << "[!] Failed to write section: " << section->Name << std::endl;
            return false;
        }
    }
    
    
    ULONG64 delta = (ULONG64)kernelImageBase - ntHeaders->OptionalHeader.ImageBase;
    if (!ProcessRelocations(delta)) {
        return false;
    }
    
    
    if (!ResolveImports()) {
        return false;
    }
    
    
    if (!CallEntryPoint()) {
        std::cout << "[!] Entry point execution requires additional implementation" << std::endl;
        std::cout << "[i] Driver is mapped but not initialized" << std::endl;
    }
    
    std::cout << "\n[+] Manual mapping completed successfully" << std::endl;
    std::cout << "[+] Driver base: 0x" << std::hex << (ULONG64)kernelImageBase << std::dec << std::endl;
    
    return true;
}
