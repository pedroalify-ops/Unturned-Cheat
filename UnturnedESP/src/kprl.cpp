#include "kprl.hpp"
#include <cstdio>
#include <cstring>
#include <vector>

static constexpr DWORD IOCTL_READ = 0x234408;

#pragma pack(push, 8)
struct KprlRequest {
    uint64_t unk00;   
    uint64_t dst;     
    uint64_t src;     
    uint32_t size;    
    uint32_t pad1c;   
    uint32_t pid;     
    uint32_t pad24;   
    uint8_t  pad[0x70 - 0x28];
};
#pragma pack(pop)
static_assert(sizeof(KprlRequest) == 0x70, "KprlRequest must be 0x70 bytes");

static std::wstring format_winerr(DWORD code) {
    wchar_t* buf = nullptr;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                             nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&buf, 0, nullptr);
    std::wstring s;
    if (n && buf) {
        s.assign(buf, n);
        while (!s.empty() && (s.back() == L'\r' || s.back() == L'\n' || s.back() == L' ')) s.pop_back();
    }
    LocalFree(buf);
    wchar_t num[48];
    swprintf_s(num, L"%lu", code);
    if (!s.empty()) s += L" ";
    s += L"(";
    s += num;
    s += L")";
    return s;
}

KprlDriver::~KprlDriver() { shutdown(); }

bool KprlDriver::read(uint32_t pid, uint64_t src, void* dst, uint32_t size) const {
    if (dev_ == INVALID_HANDLE_VALUE || !pid || !src || !dst || !size) return false;
    KprlRequest req{};
    req.dst = reinterpret_cast<uint64_t>(dst);
    req.src = src;
    req.size = size;
    req.pid = pid;
    DWORD ret = 0;
    
    
    BOOL ok = DeviceIoControl(dev_, IOCTL_READ, &req, sizeof(req), nullptr, 0, &ret, nullptr);
    return ok != FALSE;
}

bool KprlDriver::ioctl(DWORD code, const void* in, DWORD inSize, void* out, DWORD outSize) const {
    if (dev_ == INVALID_HANDLE_VALUE) return false;
    DWORD ret = 0;
    return DeviceIoControl(dev_, code, const_cast<void*>(in), inSize, out, outSize, &ret, nullptr) != FALSE;
}

bool KprlDriver::get_peb(uint32_t pid, uint64_t& peb) const {
    peb = 0;
    if (!pid) return false;
    uint8_t in[0x70]{};
    uint8_t out[0x70]{};
    std::memcpy(in, &pid, sizeof(pid));
    if (!ioctl(0x23D584, in, sizeof(in), out, sizeof(out))) return false;
    std::memcpy(&peb, out + 0x30, sizeof(peb));
    return peb != 0;
}

bool kprl_uninstall(const std::wstring& serviceName) {
    bool any = false;
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (scm) {
        SC_HANDLE svc = OpenServiceW(scm, serviceName.c_str(), SERVICE_STOP | SERVICE_QUERY_STATUS | DELETE);
        if (svc) {
            SERVICE_STATUS st{};
            ControlService(svc, SERVICE_CONTROL_STOP, &st);
            for (int i = 0; i < 40; ++i) {
                SERVICE_STATUS s{};
                if (!QueryServiceStatus(svc, &s) || s.dwCurrentState == SERVICE_STOPPED) break;
                Sleep(50);
            }
            if (DeleteService(svc)) any = true;
            CloseServiceHandle(svc);
        }
        CloseServiceHandle(scm);
    }
    wchar_t sysdir[MAX_PATH]{};
    GetSystemDirectoryW(sysdir, MAX_PATH);
    std::wstring path = std::wstring(sysdir) + L"\\drivers\\" + serviceName + L".sys";
    if (DeleteFileW(path.c_str())) any = true;
    return any;
}

void KprlDriver::closeDevice() {
    if (dev_ != INVALID_HANDLE_VALUE) {
        CloseHandle(dev_);
        dev_ = INVALID_HANDLE_VALUE;
    }
}

bool KprlDriver::openDevice(std::wstring& err) {
    closeDevice();
    for (int i = 0; i < 40; ++i) {
        dev_ = CreateFileW(L"\\\\.\\KPRL", GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (dev_ != INVALID_HANDLE_VALUE) return true;
        Sleep(50);
    }
    err = L"CreateFile(\\\\.\\KPRL) failed: " + format_winerr(GetLastError());
    return false;
}

bool KprlDriver::init(const std::wstring& sysPath, const std::wstring& serviceName, bool keepInstalled, std::wstring& err) {
    keepInstalled_ = keepInstalled;
    serviceName_ = serviceName;

    
    wchar_t sysdir[MAX_PATH]{};
    GetSystemDirectoryW(sysdir, MAX_PATH);
    installedPath_ = std::wstring(sysdir) + L"\\drivers\\" + serviceName + L".sys";
    if (!CopyFileW(sysPath.c_str(), installedPath_.c_str(), FALSE)) {
        DWORD e = GetLastError();
        if (e != ERROR_SHARING_VIOLATION) {
            err = L"CopyFile(" + sysPath + L" -> " + installedPath_ + L") failed: " + format_winerr(e);
            return false;
        }
        
    } else {
        copiedFile_ = true;
    }

    
    scm_ = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT | SC_MANAGER_CREATE_SERVICE);
    if (!scm_) {
        err = L"OpenSCManager failed (run as administrator): " + format_winerr(GetLastError());
        return false;
    }

    const DWORD access = SERVICE_START | SERVICE_STOP | DELETE | SERVICE_QUERY_STATUS | SERVICE_CHANGE_CONFIG;
    svc_ = CreateServiceW(scm_, serviceName.c_str(), L"KPRL memory helper", access,
                          SERVICE_KERNEL_DRIVER, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL,
                          installedPath_.c_str(), nullptr, nullptr, nullptr, nullptr, nullptr);
    if (svc_) {
        createdService_ = true;
    } else {
        DWORD e = GetLastError();
        if (e == ERROR_SERVICE_EXISTS || e == ERROR_SERVICE_MARKED_FOR_DELETE) {
            for (int i = 0; i < 20 && !svc_; ++i) {
                svc_ = OpenServiceW(scm_, serviceName.c_str(), access);
                if (!svc_) Sleep(100);
            }
        }
        if (!svc_) {
            err = L"CreateService/OpenService failed: " + format_winerr(e);
            return false;
        }
    }

    
    SERVICE_STATUS st{};
    if (QueryServiceStatus(svc_, &st)) {
        if (st.dwCurrentState == SERVICE_RUNNING) {
            serviceStarted_ = true;
        }
    }
    if (!serviceStarted_) {
        if (!StartServiceW(svc_, 0, nullptr)) {
            DWORD e = GetLastError();
            if (e == ERROR_SERVICE_ALREADY_RUNNING) {
                serviceStarted_ = true;
            } else {
                
                ChangeServiceConfigW(svc_, SERVICE_NO_CHANGE, SERVICE_DEMAND_START, SERVICE_NO_CHANGE, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
                if (!StartServiceW(svc_, 0, nullptr) && GetLastError() != ERROR_SERVICE_ALREADY_RUNNING) {
                    err = L"StartService failed: " + format_winerr(GetLastError());
                    return false;
                }
                serviceStarted_ = true;
            }
        } else {
            serviceStarted_ = true;
        }
    }

    
    for (int i = 0; i < 60; ++i) {
        SERVICE_STATUS s{};
        if (QueryServiceStatus(svc_, &s) && s.dwCurrentState == SERVICE_RUNNING) break;
        Sleep(25);
    }

    if (!openDevice(err)) return false;
    return true;
}

void KprlDriver::shutdown(bool forceRemove) {
    closeDevice();
    if (!scm_) return;
    if (svc_ && !keepInstalled_) {
        if (serviceStarted_ || forceRemove) {
            SERVICE_STATUS st{};
            ControlService(svc_, SERVICE_CONTROL_STOP, &st);
            for (int i = 0; i < 40; ++i) {
                SERVICE_STATUS s{};
                if (!QueryServiceStatus(svc_, &s) || s.dwCurrentState == SERVICE_STOPPED) break;
                Sleep(50);
            }
        }
        if (createdService_ || forceRemove) {
            DeleteService(svc_);
        }
        CloseServiceHandle(svc_);
        svc_ = nullptr;
    } else if (svc_) {
        CloseServiceHandle(svc_);
        svc_ = nullptr;
    }
    CloseServiceHandle(scm_);
    scm_ = nullptr;
    if (copiedFile_ && !keepInstalled_ && !installedPath_.empty()) {
        DeleteFileW(installedPath_.c_str());
    }
}
