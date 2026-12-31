#pragma once
#include "math.hpp"
#include "skeleton_snapshot.hpp"
#include "mono.hpp"
#include "config.hpp"
#include <string>
#include <vector>

using GameField = MonoField;

struct PlayerInfo {
    uint64_t obj = 0;
    std::wstring name;
    Vec3 feet;
    Vec3 head;
    int health = -1;
    bool hasHealth = false;
    bool dead = false;
    bool admin = false;
    bool local = false;
    float distance = 0.0f;
    std::vector<BoneSegment> skeleton;
    Vec3 aimHead{},aimSpine{};
    bool hasAimHead=false,hasAimSpine=false;
    bool lifeKnown=false;
};

struct ZombieInfo {
    Vec3 feet;
    Vec3 head;
    int health = -1;
    int maxHealth = -1;
    float distance = 0.0f;
};

struct VehicleInfo {
    Vec3 pos;
    std::wstring name;
    float distance = 0.0f;
    bool locked = false;
    int fuel = -1;
};

struct LootInfo {
    std::uint16_t itemId=0;
    Vec3 pos;
    std::wstring name;
    float distance = 0.0f;
};

class Game {
public:
    bool init(std::string& log);
    bool update_camera(float cfg_fov);
    bool local_player_alive() const;
    void collect_players(std::vector<PlayerInfo>& out,bool withSkeleton=false,float skeletonRange=5000.f,bool aimBones=false) const;
    void collect_zombies(std::vector<ZombieInfo>& out) const;
    void collect_vehicles(std::vector<VehicleInfo>& out) const;
    void collect_loot(std::vector<LootInfo>& out) const;

    bool zombies_available() const { return staticDataZombies != 0 && fZmRegions.ok && fZrZombies.ok; }
    bool vehicles_available() const { return staticDataVehicleMgr != 0 && fVMVehicles.ok; }
    bool loot_available() const { return staticDataItemMgr != 0 && (fIMClampedItems.ok || fIMRegions.ok); }
    std::string diag() const;

    Camera cam;
    uint64_t localPlayer = 0;
    mutable int dbgZombieRegions = 0;
    mutable int dbgZombieLists = 0;
    mutable int dbgZombieCandidates = 0;
    mutable int dbgVehicleCount = 0;
    mutable int dbgLootCount = 0;
    mutable float dbgYaw = 0.0f;
    mutable float dbgPitch = 0.0f;
    std::string aim_diagnostics;
    std::string misc_status;

    void apply_misc(const Config& cfg);
    void apply_movement(const Config& cfg, float dt, bool noclipKey, bool flyKey, bool speedKey);

private:
    
    MonoClass cPlayerMovement,cPlayerStance,cPlayerLook2,cLightingManager,cLevelLighting,cPlayerPause;
    GameField fLifeStamina,fLifeOxygen,fLookPerspective,fMovementSpeed,fMovementMultiplier;
    GameField fMovementJump,fMovementIsGrounded,fMovementGravity;
    GameField fStanceStance; 
    GameField fLookOrbitYaw,fLookOrbitPitch;
    GameField fCamFovSlew; 
    uint64_t staticDataLevelLighting=0;
    GameField fLightingTime,fLightingBrightness,fLightingVision,fLightingFog,fLightingRain;
    bool miscResolved=false;
    void resolve_misc();
    MonoClass cProvider, cPlayer, cSteamPlayer, cSteamPlayerID, cPlayerLife, cPlayerLook;
    MonoClass cZombieManager, cZombieRegion, cZombie;
    MonoClass cCamera;
    MonoClass cVehicleManager, cInteractableVehicle, cVehicleAsset;
    MonoClass cItemManager, cItemRegion, cInteractableItem, cItem, cItemAsset;
    MonoClass cAsset;

    uint64_t staticDataProvider = 0;
    uint64_t staticDataPlayer = 0;
    uint64_t staticDataZombies = 0;
    uint64_t staticDataCamera = 0;
    uint64_t staticDataVehicleMgr = 0;
    uint64_t staticDataItemMgr = 0;

    GameField fProvClients;
    GameField fSpPlayer, fSpPlayerID, fSpAdmin;
    GameField fPlayerLife, fPlayerLook, fPlayerCharacter, fPlayerFirst, fPlayerLocal;
    GameField fLifeDead, fLifeHealth;
    GameField fLookCamera, fLookPitch, fLookYaw, fLookFov;
    GameField fCamMain;
    GameField fPidCharName, fPidPlayerName;

    GameField fRegionAllZombies, fZmRegions, fZrZombies, fZSkeleton, fZEyes, fZDead, fZHealth, fZMaxHealth, fZPos;

    
    GameField fVMVehicles;      
    GameField fVehAsset;        
    GameField fVehFuel;         
    GameField fVehLocked;       
    GameField fVehName;         
    GameField fVehAssetId;

    
    GameField fIMClampedItems;  
    GameField fIMRegions;       
    GameField fIRItems;         
    GameField fItemAsset;       
    GameField fItemName;        
    GameField fItemAssetId;
    GameField fItemPoint;       

    
    GameField fAssetFriendlyName;
    GameField fAssetName;
    GameField fAssetId;

    MonoClass cGameCamera,cOptions;
    GameField fGameCameraTransform,fLookAim,fLookEyes,fOptionsFov;
    uint64_t staticGameCamera=0,staticOptions=0;
    MonoClass cPlayerAnimator,cCharacterAnimator;
    GameField fAnimator,fThirdAnimator,fThirdSkeleton,fRenderer0,fRenderer1;
    GameField fBoneFields[5];
    void read_player_skeleton(std::uint64_t player,PlayerInfo& info,bool withSegments) const;
    bool resolved = false;
};

bool transform_world(uint64_t nativeTransform, Vec3& pos, Quat& rot);
