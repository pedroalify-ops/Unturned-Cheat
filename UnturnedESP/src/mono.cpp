#include "mono.hpp"
#include "mem.hpp"
#include <cstdio>
#include <cstring>
#include <unordered_map>

static uint64_t g_rootDomain = 0;
static int32_t  g_domainId = 0;

struct AsmState {
    uint64_t image = 0;
    bool scanned = false;
    std::unordered_map<std::string, uint64_t> classes;
};

static std::unordered_map<std::string, AsmState> g_asms;

static uint32_t resolve_root_domain_slot() {
    const uint32_t fallback = mono::ROOT_DOMAIN_FALLBACK_RVA;
    uint32_t lfanew = rd_u32(g_monoBase + 0x3C);
    if (lfanew < 0x40 || lfanew > 0x1000) return fallback;
    uint64_t opt = g_monoBase + lfanew + 0x18;
    uint16_t magic = rd_u16(opt);
    uint32_t ddOff = (magic == 0x20B) ? 0x70 : 0x60;
    uint32_t expRva = rd_u32(opt + ddOff);
    if (!expRva || expRva > 0x10000000) return fallback;
    uint64_t exp = g_monoBase + expRva;
    uint32_t numNames = rd_u32(exp + 0x18);
    uint32_t funcs = rd_u32(exp + 0x1C);
    uint32_t names = rd_u32(exp + 0x20);
    uint32_t ords = rd_u32(exp + 0x24);
    if (!numNames || numNames > 100000 || !funcs || !names || !ords) return fallback;
    for (uint32_t i = 0; i < numNames; ++i) {
        uint32_t nameRva = rd_u32(g_monoBase + names + static_cast<uint64_t>(i) * 4);
        if (!nameRva) continue;
        char nm[48]{};
        if (!mem_read(g_monoBase + nameRva, nm, sizeof(nm) - 1)) continue;
        nm[sizeof(nm) - 1] = 0;
        if (std::strcmp(nm, "mono_get_root_domain") != 0) continue;
        uint16_t ord = rd_u16(g_monoBase + ords + static_cast<uint64_t>(i) * 2);
        uint32_t fnRva = rd_u32(g_monoBase + funcs + static_cast<uint64_t>(ord) * 4);
        if (!fnRva) break;
        uint8_t code[16]{};
        if (mem_read(g_monoBase + fnRva, code, sizeof(code))
            && code[0] == 0x48 && code[1] == 0x8B && code[2] == 0x05) {
            int32_t disp = 0;
            std::memcpy(&disp, code + 3, 4);
            int64_t slot = static_cast<int64_t>(fnRva) + 7 + disp;
            if (slot > 0x1000 && slot < 0x2000000) return static_cast<uint32_t>(slot);
        }
        break;
    }
    return fallback;
}

uint64_t mono_domain() { return g_rootDomain; }

bool mono_init(std::string& log) {
    g_rootDomain = 0;
    g_domainId = 0;
    g_asms.clear();
    if (!g_monoBase) { log = "mono base is null"; return false; }
    uint32_t slot = resolve_root_domain_slot();
    g_rootDomain = rd_ptr(g_monoBase + slot);
    if (!g_rootDomain) {
        char b[128];
        std::snprintf(b, sizeof(b), "root domain pointer at mono+0x%X is null", slot);
        log = b;
        return false;
    }
    g_domainId = rd_i32(g_rootDomain + mono::DOMAIN_ID);
    char b[160];
    std::snprintf(b, sizeof(b), "root_domain=0x%llX slot=0x%X domain_id=%d mono_base=0x%llX",
                  static_cast<unsigned long long>(g_rootDomain), slot, g_domainId,
                  static_cast<unsigned long long>(g_monoBase));
    log = b;
    return true;
}

std::string mono_assembly_names() {
    std::string out;
    if (!g_rootDomain) return out;
    uint64_t list = rd_ptr(g_rootDomain + mono::DOMAIN_ASSEMBLIES);
    int guard = 0;
    while (list && guard++ < 1024) {
        uint64_t asmPtr = rd_ptr(list);
        if (asmPtr) {
            uint64_t namePtr = rd_ptr(asmPtr + mono::ASSEMBLY_NAME);
            if (namePtr) {
                std::string nm = rd_cstr(namePtr, 96);
                if (!nm.empty()) {
                    if (!out.empty()) out += ", ";
                    out += nm;
                }
            }
        }
        list = rd_ptr(list + 8);
    }
    return out;
}

static uint64_t find_image(const std::string& assemblyName) {
    uint64_t list = rd_ptr(g_rootDomain + mono::DOMAIN_ASSEMBLIES);
    int guard = 0;
    while (list && guard++ < 1024) {
        uint64_t asmPtr = rd_ptr(list);
        if (asmPtr) {
            uint64_t namePtr = rd_ptr(asmPtr + mono::ASSEMBLY_NAME);
            if (namePtr) {
                char nm[96]{};
                if (mem_read(namePtr, nm, sizeof(nm) - 1) && assemblyName == nm) {
                    return rd_ptr(asmPtr + mono::ASSEMBLY_IMAGE);
                }
            }
            
            const uint64_t img = rd_ptr(asmPtr + mono::ASSEMBLY_IMAGE);
            if (img) {
                std::string inm = rd_cstr(rd_ptr(img + 0x30), 96);
                if (inm == assemblyName) return img;
            }
        }
        list = rd_ptr(list + 8);
    }
    return 0;
}



static bool scan_assembly(const std::string& assemblyName, bool force) {
    AsmState& st = g_asms[assemblyName];
    if (st.scanned && !force) return true;
    const uint64_t img = find_image(assemblyName);
    if (!img) {
        st.scanned = false;
        return false;
    }
    st.image = img;
    st.classes.clear();
    st.scanned = true;

    const uint64_t ht = img + mono::IMAGE_CLASS_CACHE;
    const uint32_t size = rd_u32(ht + mono::HT_SIZE);
    const uint64_t data = rd_ptr(ht + mono::HT_DATA);
    if (!size || size > (1u << 20) || !data) return false;

    for (uint32_t b = 0; b < size; ++b) {
        uint64_t node = rd_ptr(data + static_cast<uint64_t>(b) * 8);
        int guard = 0;
        while (node && guard++ < 4096) {
            const uint32_t key = rd_u32(node + mono::HT_NODE_KEY);
            if ((key & 0xFF000000u) == 0x02000000u) {
                const uint64_t np = rd_ptr(node + mono::CLASS_NAME);
                if (np) {
                    std::string name = rd_cstr(np, 160);
                    if (!name.empty()) {
                        std::string full;
                        const uint64_t nsp = rd_ptr(node + mono::CLASS_NAMESPACE);
                        if (nsp) {
                            std::string ns = rd_cstr(nsp, 160);
                            if (!ns.empty()) {
                                full = ns;
                                full.push_back('.');
                            }
                        }
                        full += name;
                        st.classes.emplace(std::move(full), node);
                    }
                }
            }
            node = rd_ptr(node + mono::HT_NODE_NEXT);
        }
    }
    return !st.classes.empty();
}

MonoClass mono_find_class(const char* assemblyName, const char* fullName) {
    if (!g_rootDomain || !assemblyName || !fullName) return {};
    AsmState& st = g_asms[assemblyName];
    if (!st.scanned) scan_assembly(assemblyName, false);
    auto it = st.classes.find(fullName);
    if (it == st.classes.end()) {
        
        if (scan_assembly(assemblyName, true)) it = st.classes.find(fullName);
    }
    if (it == st.classes.end()) return {};
    return MonoClass{ it->second };
}

MonoField mono_find_field(const MonoClass& cls, const char* fieldName) {
    MonoField out;
    if (!cls || !fieldName) return out;
    const uint32_t num = rd_u32(cls.addr + mono::CLASS_NUM_FIELDS);
    if (!num || num > 8192) return out;
    const uint64_t fields = rd_ptr(cls.addr + mono::CLASS_FIELDS);
    if (!fields) return out;
    for (uint32_t i = 0; i < num; ++i) {
        const uint64_t f = fields + static_cast<uint64_t>(i) * mono::FIELD_STRIDE;
        const uint64_t np = rd_ptr(f + mono::FIELD_NAME);
        if (!np) continue;
        char nm[160]{};
        if (!mem_read(np, nm, sizeof(nm) - 1)) continue;
        nm[sizeof(nm) - 1] = 0;
        if (std::strcmp(nm, fieldName) == 0) {
            out.offset = rd_i32(f + mono::FIELD_OFFSET);
            out.ok = true;
            return out;
        }
    }
    return out;
}

uint64_t mono_static_data(const MonoClass& cls) {
    if (!cls || !g_rootDomain) return 0;
    const uint64_t ri = rd_ptr(cls.addr + mono::CLASS_RUNTIME_INFO);
    if (!ri) return 0;
    const uint16_t maxDomain = rd_u16(ri);
    if (maxDomain < g_domainId) return 0;
    const uint64_t vtable = rd_ptr(ri + 8 + static_cast<uint64_t>(g_domainId) * 8);
    if (!vtable) return 0;
    const uint32_t flags = rd_u32(vtable + mono::VTABLE_FLAGS);
    if (!(flags & 4)) return 0;
    const int32_t vtableSize = rd_i32(cls.addr + mono::CLASS_VTABLE_SIZE);
    if (vtableSize < 0 || vtableSize > (1 << 20)) return 0;
    return rd_ptr(vtable + mono::VTABLE_STATIC_DATA + static_cast<uint64_t>(vtableSize) * 8);
}

std::string mono_class_full_name(const MonoClass& cls) {
    if (!cls) return {};
    std::string ns = rd_cstr(rd_ptr(cls.addr + mono::CLASS_NAMESPACE), 128);
    std::string name = rd_cstr(rd_ptr(cls.addr + mono::CLASS_NAME), 128);
    if (!ns.empty()) return ns + "." + name;
    return name;
}
