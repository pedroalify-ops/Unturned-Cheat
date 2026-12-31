#pragma once
#include <cstdint>


namespace Offsets {
    
    inline uintptr_t LOCAL_PLAYER = 0x1A2B3C0;
    inline uintptr_t PLAYER_POSITION = 0x10;
    inline uintptr_t PLAYER_HEALTH = 0x20;
    inline uintptr_t PLAYER_MAX_HEALTH = 0x24;
    inline uintptr_t PLAYER_IS_ALIVE = 0x28;
    inline uintptr_t PLAYER_NAME = 0x30;
    inline uintptr_t PLAYER_TEAM = 0x90;
    inline uintptr_t PLAYER_IS_LOCAL = 0x94;
    inline uintptr_t PLAYER_BONES = 0xA0;
    inline uintptr_t PLAYER_WEAPON = 0x100;
    
    
    inline uintptr_t BONE_POSITION = 0x0;
    inline uintptr_t BONE_PARENT = 0x10;
    
    
    inline uintptr_t WEAPON_DAMAGE = 0x10;
    inline uintptr_t WEAPON_RECOIL = 0x20;
    inline uintptr_t WEAPON_SPREAD = 0x24;
    
    
    inline uintptr_t ENTITY_LIST = 0x1C3D4E0;
    inline uintptr_t ENTITY_TYPE = 0x0;
    inline uintptr_t ENTITY_POSITION = 0x10;
    inline uintptr_t ENTITY_ITEM = 0x20;
    
    
    inline uintptr_t ITEM_RARITY = 0x0;
    inline uintptr_t ITEM_STACK_SIZE = 0x4;
    
    
    inline uintptr_t VIEW_MATRIX = 0x1D4E5F0;
    
    
    void LoadFromConfig(const char* filename);
}
