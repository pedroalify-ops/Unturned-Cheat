#include "../include/offsets.h"
#include <fstream>
#include <sstream>
#include <string>

namespace Offsets {
    void LoadFromConfig(const char* filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            return;
        }
        
        std::string line;
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#' || line[0] == ';') {
                continue;
            }
            
            size_t equalPos = line.find('=');
            if (equalPos == std::string::npos) {
                continue;
            }
            
            std::string key = line.substr(0, equalPos);
            std::string value = line.substr(equalPos + 1);
            
            uintptr_t offset = std::stoull(value, nullptr, 16);
            
            if (key == "LOCAL_PLAYER") LOCAL_PLAYER = offset;
            else if (key == "PLAYER_POSITION") PLAYER_POSITION = offset;
            else if (key == "PLAYER_HEALTH") PLAYER_HEALTH = offset;
            else if (key == "PLAYER_MAX_HEALTH") PLAYER_MAX_HEALTH = offset;
            else if (key == "PLAYER_IS_ALIVE") PLAYER_IS_ALIVE = offset;
            else if (key == "PLAYER_NAME") PLAYER_NAME = offset;
            else if (key == "PLAYER_TEAM") PLAYER_TEAM = offset;
            else if (key == "PLAYER_IS_LOCAL") PLAYER_IS_LOCAL = offset;
            else if (key == "PLAYER_BONES") PLAYER_BONES = offset;
            else if (key == "PLAYER_WEAPON") PLAYER_WEAPON = offset;
            else if (key == "BONE_POSITION") BONE_POSITION = offset;
            else if (key == "BONE_PARENT") BONE_PARENT = offset;
            else if (key == "WEAPON_DAMAGE") WEAPON_DAMAGE = offset;
            else if (key == "WEAPON_RECOIL") WEAPON_RECOIL = offset;
            else if (key == "WEAPON_SPREAD") WEAPON_SPREAD = offset;
            else if (key == "ENTITY_LIST") ENTITY_LIST = offset;
            else if (key == "ENTITY_TYPE") ENTITY_TYPE = offset;
            else if (key == "ENTITY_POSITION") ENTITY_POSITION = offset;
            else if (key == "ENTITY_ITEM") ENTITY_ITEM = offset;
            else if (key == "ITEM_RARITY") ITEM_RARITY = offset;
            else if (key == "ITEM_STACK_SIZE") ITEM_STACK_SIZE = offset;
            else if (key == "VIEW_MATRIX") VIEW_MATRIX = offset;
        }
        
        file.close();
    }
}
