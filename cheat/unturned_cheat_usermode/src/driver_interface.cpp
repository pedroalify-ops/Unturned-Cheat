#include "../include/driver_interface.h"

DriverInterface::DriverInterface() : hDriver(INVALID_HANDLE_VALUE), targetPid(0) {}

DriverInterface::~DriverInterface() {
    if (hDriver != INVALID_HANDLE_VALUE) {
        CloseHandle(hDriver);
    }
}

bool DriverInterface::Initialize() {
    hDriver = CreateFileA(
        "\\\\.\\UnturnedKernel",
        GENERIC_READ | GENERIC_WRITE,
        0,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    
    if (hDriver == INVALID_HANDLE_VALUE) {
        std::cerr << "[!] Failed to open driver handle. Error: " << GetLastError() << std::endl;
        return false;
    }
    
    std::cout << "[+] Driver handle opened successfully" << std::endl;
    return true;
}

bool DriverInterface::AttachToProcess(const char* processName) {
    PROCESS_REQUEST req = {0};
    strncpy_s(req.ImageName, processName, sizeof(req.ImageName) - 1);
    
    DWORD bytesReturned = 0;
    BOOL success = DeviceIoControl(
        hDriver,
        IOCTL_GET_PROCESS_PID,
        &req,
        sizeof(req),
        &req,
        sizeof(req),
        &bytesReturned,
        nullptr
    );
    
    if (!success || req.ProcessId == 0) {
        std::cerr << "[!] Failed to find process: " << processName << std::endl;
        return false;
    }
    
    targetPid = req.ProcessId;
    std::cout << "[+] Attached to " << processName << " (PID: " << targetPid << ")" << std::endl;
    return true;
}

bool DriverInterface::ReadMemory(uintptr_t address, void* buffer, size_t size) {
    if (!buffer || size == 0 || targetPid == 0) {
        return false;
    }
    
    MEMORY_REQUEST req = {0};
    req.ProcessId = targetPid;
    req.Address = (PVOID)address;
    req.Buffer = buffer;
    req.Size = size;
    
    DWORD bytesReturned = 0;
    BOOL success = DeviceIoControl(
        hDriver,
        IOCTL_READ_MEMORY,
        &req,
        sizeof(req),
        &req,
        sizeof(req),
        &bytesReturned,
        nullptr
    );
    
    return success != FALSE;
}

bool DriverInterface::WriteMemory(uintptr_t address, void* buffer, size_t size) {
    if (!buffer || size == 0 || targetPid == 0) {
        return false;
    }
    
    MEMORY_REQUEST req = {0};
    req.ProcessId = targetPid;
    req.Address = (PVOID)address;
    req.Buffer = buffer;
    req.Size = size;
    
    DWORD bytesReturned = 0;
    BOOL success = DeviceIoControl(
        hDriver,
        IOCTL_WRITE_MEMORY,
        &req,
        sizeof(req),
        nullptr,
        0,
        &bytesReturned,
        nullptr
    );
    
    return success != FALSE;
}

uintptr_t DriverInterface::ScanSignature(uintptr_t startAddress, size_t scanSize,
                                        const char* pattern, const char* mask) {
    SIGNATURE_REQUEST req = {0};
    req.ProcessId = targetPid;
    req.StartAddress = (PVOID)startAddress;
    req.ScanSize = scanSize;
    
    
    size_t patternLen = strlen(mask);
    memcpy(req.Pattern, pattern, min(patternLen, sizeof(req.Pattern)));
    strncpy_s(req.Mask, mask, sizeof(req.Mask) - 1);
    
    DWORD bytesReturned = 0;
    BOOL success = DeviceIoControl(
        hDriver,
        IOCTL_SCAN_SIGNATURE,
        &req,
        sizeof(req),
        &req,
        sizeof(req),
        &bytesReturned,
        nullptr
    );
    
    if (!success || req.ResultAddress == nullptr) {
        return 0;
    }
    
    return (uintptr_t)req.ResultAddress;
}
