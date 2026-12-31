#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdint>
#include <string>











bool kprl_uninstall(const std::wstring& serviceName);

class KprlDriver {
public:
    ~KprlDriver();

    bool init(const std::wstring& sysPath, const std::wstring& serviceName, bool keepInstalled, std::wstring& err);
    void shutdown(bool forceRemove = false);

    bool openDevice(std::wstring& err);
    void closeDevice();

    
    bool read(uint32_t pid, uint64_t src, void* dst, uint32_t size) const;

    
    bool ioctl(DWORD code, const void* in, DWORD inSize, void* out, DWORD outSize) const;

    
    bool get_peb(uint32_t pid, uint64_t& peb) const;


    bool deviceOpen() const { return dev_ != INVALID_HANDLE_VALUE; }
    const std::wstring& serviceName() const { return serviceName_; }

private:
    HANDLE dev_ = INVALID_HANDLE_VALUE;
    SC_HANDLE scm_ = nullptr;
    SC_HANDLE svc_ = nullptr;
    std::wstring serviceName_;
    std::wstring installedPath_;
    bool copiedFile_ = false;
    bool createdService_ = false;
    bool serviceStarted_ = false;
    bool keepInstalled_ = false;
};
