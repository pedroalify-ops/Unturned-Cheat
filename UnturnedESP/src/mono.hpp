#pragma once
#include <cstdint>
#include <string>



namespace mono {

constexpr uint32_t ROOT_DOMAIN_FALLBACK_RVA = 0x751020; 

constexpr uint32_t DOMAIN_ASSEMBLIES = 0xA0;  
constexpr uint32_t DOMAIN_ID         = 0x94;  
constexpr uint32_t ASSEMBLY_NAME     = 0x10;  
constexpr uint32_t ASSEMBLY_IMAGE    = 0x60;  
constexpr uint32_t IMAGE_FLAGS       = 0x1C;  
constexpr uint32_t IMAGE_CLASS_CACHE = 0x4D0; 
constexpr uint32_t IMAGE_TABLE_BASE  = 0xF;   

constexpr uint32_t CLASS_IMAGE        = 0x40;
constexpr uint32_t CLASS_NAME         = 0x48; 
constexpr uint32_t CLASS_NAMESPACE    = 0x50; 
constexpr uint32_t CLASS_VTABLE_SIZE  = 0x5C; 
constexpr uint32_t CLASS_FIELDS       = 0x98; 
constexpr uint32_t CLASS_RUNTIME_INFO = 0xD0; 
constexpr uint32_t CLASS_NUM_FIELDS   = 0x100; 

constexpr uint32_t FIELD_NAME   = 0x8;  
constexpr uint32_t FIELD_OFFSET = 0x18; 
constexpr uint32_t FIELD_STRIDE = 0x20;

constexpr uint32_t VTABLE_FLAGS       = 0x30; 
constexpr uint32_t VTABLE_STATIC_DATA = 0x48; 


constexpr uint32_t HT_SIZE = 0x18;
constexpr uint32_t HT_DATA = 0x20;
constexpr uint32_t HT_NODE_KEY  = 0x58;
constexpr uint32_t HT_NODE_NEXT = 0x108;

} 

struct MonoClass {
    uint64_t addr = 0;
    explicit operator bool() const { return addr != 0; }
};

struct MonoField {
    int32_t offset = 0;
    bool ok = false;
};

bool mono_init(std::string& log);
MonoClass mono_find_class(const char* assemblyName, const char* fullName);
MonoField mono_find_field(const MonoClass& cls, const char* fieldName);
uint64_t mono_static_data(const MonoClass& cls);
std::string mono_class_full_name(const MonoClass& cls);
uint64_t mono_domain();
std::string mono_assembly_names();
