#pragma once
#include "kprl.hpp"
#include <cstdint>
#include <string>
#include <vector>

extern KprlDriver g_driver;
extern uint32_t g_pid;
extern uint64_t g_monoBase;
extern uint64_t g_gameBase;


bool mem_read(uint64_t addr, void* dst, size_t size);

bool mem_write(uint64_t addr, const void* src, size_t size);
void mem_close_write();

template <class T>
T rd(uint64_t addr, T def = T{}) {
    T v{};
    if (!addr || !mem_read(addr, &v, sizeof(T))) return def;
    return v;
}
template <class T>
bool wr(uint64_t addr, const T& v) { return mem_write(addr, &v, sizeof(T)); }

uint64_t rd_ptr(uint64_t addr);
uint64_t rd_u64(uint64_t addr, uint64_t def = 0);
uint32_t rd_u32(uint64_t addr, uint32_t def = 0);
int32_t rd_i32(uint64_t addr, int32_t def = 0);
uint16_t rd_u16(uint64_t addr, uint16_t def = 0);
uint8_t rd_u8(uint64_t addr, uint8_t def = 0);
float rd_f32(uint64_t addr, float def = 0.0f);
std::string rd_cstr(uint64_t addr, size_t maxLen = 128);
std::wstring rd_mono_string(uint64_t strObj, size_t maxLen = 64);

uint32_t find_process(const wchar_t* exeName);
uint64_t find_module_base(uint32_t pid, const wchar_t* moduleName);


bool mem_walk_modules(uint64_t& exeBase, uint64_t& monoBase);
