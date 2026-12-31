#include "mem.hpp"
#include <tlhelp32.h>
#include <algorithm>
#include <cwchar>

KprlDriver g_driver;
uint32_t g_pid = 0;
uint64_t g_monoBase = 0;
uint64_t g_gameBase = 0;

static HANDLE g_wHandle = nullptr;
static uint32_t g_wPid = 0;
static inline bool addr_ok(uint64_t addr, size_t size = 1) {
    if (addr < 0x10000) return false;
    if (addr >= 0x0000800000000000ULL) return false;
    uint64_t end = addr + (uint64_t)size;
    if (end < addr) return false;
    if (end >= 0x0000800000000000ULL) return false;
    return true;
}
static void ensure_write_handle() {
    if (g_wHandle && g_wPid == g_pid) return;
    if (g_wHandle) { CloseHandle(g_wHandle); g_wHandle = nullptr; }
    g_wPid = g_pid;
    if (!g_pid) return;
    g_wHandle = OpenProcess(PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, g_pid);
}
bool mem_write(uint64_t addr, const void* src, size_t size) {
    if (!addr || !src || !size || !g_pid) return false;
    if (!addr_ok(addr, size)) return false;
    ensure_write_handle();
    if (!g_wHandle) return false;
    SIZE_T done = 0;
    return WriteProcessMemory(g_wHandle, reinterpret_cast<LPVOID>(static_cast<uintptr_t>(addr)), src, size, &done) && done == size;
}
void mem_close_write() { if (g_wHandle) { CloseHandle(g_wHandle); g_wHandle = nullptr; } g_wPid = 0; }

bool mem_read(uint64_t addr, void* dst, size_t size) {
    if (!addr || !dst || !size || !g_pid || !g_driver.deviceOpen()) return false;
    if (!addr_ok(addr, size)) return false;
    if (size > 0x4000) return false; 
    uint8_t* out = static_cast<uint8_t*>(dst);
    size_t done = 0;
    while (done < size) {
        uint32_t chunk = static_cast<uint32_t>(std::min<size_t>(size - done, 0x1000));
        if (!addr_ok(addr + done, chunk)) return false;
        if (!g_driver.read(g_pid, addr + done, out + done, chunk)) return false;
        done += chunk;
    }
    return true;
}

uint64_t rd_ptr(uint64_t addr) { return rd<uint64_t>(addr, 0); }
uint64_t rd_u64(uint64_t addr, uint64_t def) { return rd<uint64_t>(addr, def); }
uint32_t rd_u32(uint64_t addr, uint32_t def) { return rd<uint32_t>(addr, def); }
int32_t rd_i32(uint64_t addr, int32_t def) { return rd<int32_t>(addr, def); }
uint16_t rd_u16(uint64_t addr, uint16_t def) { return rd<uint16_t>(addr, def); }
uint8_t rd_u8(uint64_t addr, uint8_t def) { return rd<uint8_t>(addr, def); }
float rd_f32(uint64_t addr, float def) { return rd<float>(addr, def); }

std::string rd_cstr(uint64_t addr, size_t maxLen) {
    if (!addr) return {};
    char buf[512];
    const size_t want = std::min(maxLen, sizeof(buf) - 1);
    if (!mem_read(addr, buf, want)) return {};
    buf[want] = 0;
    size_t len = strnlen(buf, want);
    return std::string(buf, len);
}

std::wstring rd_mono_string(uint64_t strObj, size_t maxLen) {
    if (!strObj) return {};
    const int32_t len = rd_i32(strObj + 0x10, 0);
    if (len <= 0 || static_cast<size_t>(len) > maxLen) return {};
    std::vector<wchar_t> buf(static_cast<size_t>(len) + 1, 0);
    if (!mem_read(strObj + 0x14, buf.data(), static_cast<size_t>(len) * sizeof(wchar_t))) return {};
    for (int32_t i = 0; i < len; ++i) {
        if (buf[i] == 0) { buf.resize(i); break; }
    }
    return std::wstring(buf.data(), buf.size());
}

uint32_t find_process(const wchar_t* exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    uint32_t pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exeName) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

bool mem_walk_modules(uint64_t& exeBase, uint64_t& monoBase) {
    exeBase = 0;
    monoBase = 0;
    uint64_t peb = 0;
    if (!g_driver.get_peb(g_pid, peb) || !peb) return false;
    const uint64_t ldr = rd_ptr(peb + 0x18);
    if (!ldr) return false;
    const uint64_t head = ldr + 0x10; 
    uint64_t entry = rd_ptr(head);
    int guard = 0;
    while (entry && entry != head && guard++ < 512) {
        const uint64_t base = rd_ptr(entry + 0x30);
        const uint16_t len = rd_u16(entry + 0x58);
        const uint64_t buf = rd_ptr(entry + 0x60);
        if (base && buf && len >= 4 && len < 520) {
            wchar_t nm[260]{};
            size_t chars = static_cast<size_t>(len / 2);
            if (chars > 259) chars = 259;
            if (mem_read(buf, nm, chars * sizeof(wchar_t))) {
                nm[chars] = 0;
                if (!exeBase && _wcsicmp(nm, L"Unturned.exe") == 0) exeBase = base;
                if (!monoBase && _wcsnicmp(nm, L"mono-2.0", 8) == 0) monoBase = base;
            }
        }
        entry = rd_ptr(entry);
    }
    return exeBase != 0 || monoBase != 0;
}

uint64_t find_module_base(uint32_t pid, const wchar_t* moduleName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    uint64_t base = 0;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, moduleName) == 0) {
                base = reinterpret_cast<uint64_t>(me.modBaseAddr);
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return base;
}
