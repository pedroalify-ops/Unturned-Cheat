#include "phymem_driver.h"

PhyMemDriver::PhyMemDriver() : hDriver(INVALID_HANDLE_VALUE), ioctlMap(0), ioctlUnmap(0) {}

PhyMemDriver::~PhyMemDriver() {
    if (hDriver != INVALID_HANDLE_VALUE) CloseHandle(hDriver);
}

bool PhyMemDriver::Initialize() {
    hDriver = CreateFileA(PHYMEM_DEVICE_NAME, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    
    if (hDriver == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        std::cerr << "[!] Failed to open phymem: " << err << std::endl;
        return false;
    }
    
    
    PHYMEM_MEM test = {0x1000, 0x1000, nullptr};
    DWORD ret = 0;
    
    if (DeviceIoControl(hDriver, IOCTL_PHYMEM_MAP_1, &test, sizeof(test), &test, sizeof(test), &ret, nullptr)) {
        ioctlMap = IOCTL_PHYMEM_MAP_1;
        ioctlUnmap = IOCTL_PHYMEM_UNMAP_1;
        std::cout << "[+] phymem opened (IOCTL set 1)" << std::endl;
    } else if (DeviceIoControl(hDriver, IOCTL_PHYMEM_MAP_2, &test, sizeof(test), &test, sizeof(test), &ret, nullptr)) {
        ioctlMap = IOCTL_PHYMEM_MAP_2;
        ioctlUnmap = IOCTL_PHYMEM_UNMAP_2;
        std::cout << "[+] phymem opened (IOCTL set 2)" << std::endl;
    } else {
        std::cout << "[+] phymem opened (IOCTL unknown - will bruteforce)" << std::endl;
    }
    
    return true;
}

bool PhyMemDriver::ReadPhysical(ULONGLONG addr, PVOID buf, SIZE_T size) {
    PHYMEM_MEM req = {addr, size, nullptr};
    DWORD ret = 0;
    
    if (!DeviceIoControl(hDriver, ioctlMap, &req, sizeof(req), &req, sizeof(req), &ret, nullptr) || !req.pvResult) {
        return false;
    }
    
    __try {
        memcpy(buf, req.pvResult, size);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        DeviceIoControl(hDriver, ioctlUnmap, &req, sizeof(req), nullptr, 0, &ret, nullptr);
        return false;
    }
    
    DeviceIoControl(hDriver, ioctlUnmap, &req, sizeof(req), nullptr, 0, &ret, nullptr);
    return true;
}

bool PhyMemDriver::WritePhysical(ULONGLONG addr, PVOID buf, SIZE_T size) {
    PHYMEM_MEM req = {addr, size, nullptr};
    DWORD ret = 0;
    
    if (!DeviceIoControl(hDriver, ioctlMap, &req, sizeof(req), &req, sizeof(req), &ret, nullptr) || !req.pvResult) {
        return false;
    }
    
    __try {
        memcpy(req.pvResult, buf, size);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        DeviceIoControl(hDriver, ioctlUnmap, &req, sizeof(req), nullptr, 0, &ret, nullptr);
        return false;
    }
    
    DeviceIoControl(hDriver, ioctlUnmap, &req, sizeof(req), nullptr, 0, &ret, nullptr);
    return true;
}
