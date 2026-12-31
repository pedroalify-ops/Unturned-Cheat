#include "game.hpp"
#include "item_catalog.hpp"
#include "mem.hpp"
#include "config.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <windows.h>

struct Trs {
    Vec3 t;
    uint32_t pad0;
    Quat q;
    Vec3 s;
    uint32_t pad1;
};
static_assert(sizeof(Trs) == 0x30, "trsX must be 0x30 bytes");

bool transform_world(uint64_t nativeTransform, Vec3& outPos, Quat& outRot) {
    if (!nativeTransform) return false;
    const uint64_t hierarchy = rd_ptr(nativeTransform + 0x38);
    const int32_t index = rd_i32(nativeTransform + 0x40);
    if (!hierarchy || index < 0 || index > 100000) return false;
    const uint64_t localTransforms = rd_ptr(hierarchy + 0x18);
    const uint64_t parentIndices = rd_ptr(hierarchy + 0x20);
    if (!localTransforms || !parentIndices) return false;

    Trs cur{};
    if (!mem_read(localTransforms + static_cast<uint64_t>(index) * 0x30, &cur, sizeof(cur))) return false;
    Vec3 p = cur.t;
    Quat r = cur.q;
    int32_t parent = rd_i32(parentIndices + static_cast<uint64_t>(index) * 4);
    int guard = 0;
    while (parent >= 0 && parent < 100000 && guard++ < 64) {
        Trs pt{};
        if (!mem_read(localTransforms + static_cast<uint64_t>(parent) * 0x30, &pt, sizeof(pt))) return false;
        p = compose_parent_position(p,pt.s,pt.q,pt.t);
        r = pt.q * r;
        parent = rd_i32(parentIndices + static_cast<uint64_t>(parent) * 4);
    }
    if (!p.finite() || p.length() > 1.0e7f) return false;
    if (!r.finite() || std::fabs(r.norm() - 1.0f) > 0.5f) return false;
    outPos = p;
    outRot = r.normalized();
    return true;
}

static uint64_t native_transform_of_managed(uint64_t managedTransform) {
    if (!managedTransform) return 0;
    return rd_ptr(managedTransform + 0x10); 
}

bool Game::init(std::string& log) {
    resolved = false;
    const char* asmName = "Assembly-CSharp";

    cProvider = mono_find_class(asmName, "SDG.Unturned.Provider");
    if (!cProvider) { log = "class SDG.Unturned.Provider not found"; return false; }
    cPlayer = mono_find_class(asmName, "SDG.Unturned.Player");
    if (!cPlayer) { log = "class SDG.Unturned.Player not found"; return false; }
    cSteamPlayer = mono_find_class(asmName, "SDG.Unturned.SteamPlayer");
    cSteamPlayerID = mono_find_class(asmName, "SDG.Unturned.SteamPlayerID");
    cPlayerLife = mono_find_class(asmName, "SDG.Unturned.PlayerLife");
    cPlayerLook = mono_find_class(asmName, "SDG.Unturned.PlayerLook");
    cCamera = mono_find_class("UnityEngine.CoreModule", "UnityEngine.Camera");
    cPlayerAnimator=mono_find_class(asmName,"SDG.Unturned.PlayerAnimator");
    cCharacterAnimator=mono_find_class(asmName,"SDG.Unturned.CharacterAnimator");
    fAnimator=mono_find_field(cPlayer,"_animator");
    if(cPlayerAnimator) {
        fThirdAnimator=mono_find_field(cPlayerAnimator,"thirdAnimator");
        fThirdSkeleton=mono_find_field(cPlayerAnimator,"_thirdSkeleton");
        fRenderer0=mono_find_field(cPlayerAnimator,"thirdRenderer_0");
        fRenderer1=mono_find_field(cPlayerAnimator,"thirdRenderer_1");
    }
    if(cCharacterAnimator) {
        const char* names[]{"spine","skull","leftShoulder","rightShoulder","spineHook"};
        for(int i=0;i<5;i++) fBoneFields[i]=mono_find_field(cCharacterAnimator,names[i]);
    }
    cGameCamera=mono_find_class(asmName,"SDG.Unturned.MainCamera");
    cOptions=mono_find_class(asmName,"SDG.Unturned.OptionsSettings");
    if(cGameCamera) {fGameCameraTransform=mono_find_field(cGameCamera,"instanceTransform");staticGameCamera=mono_static_data(cGameCamera);}
    if(cOptions) {fOptionsFov=mono_find_field(cOptions,"_cachedVerticalFOV");staticOptions=mono_static_data(cOptions);}
    if (!cSteamPlayer || !cPlayerLife || !cPlayerLook) {
        log = "class SteamPlayer/PlayerLife/PlayerLook not found";
        return false;
    }

    fProvClients = mono_find_field(cProvider, "_clients");
    if (!fProvClients.ok) { log = "Provider._clients not found"; return false; }

    fSpPlayer = mono_find_field(cSteamPlayer, "_player");
    fSpPlayerID = mono_find_field(cSteamPlayer, "_playerID");
    fSpAdmin = mono_find_field(cSteamPlayer, "_isAdmin");
    if (!fSpPlayer.ok) { log = "SteamPlayer._player not found"; return false; }

    fPlayerLife = mono_find_field(cPlayer, "_life");
    fPlayerLook = mono_find_field(cPlayer, "_look");
    fPlayerCharacter = mono_find_field(cPlayer, "_character");
    fPlayerFirst = mono_find_field(cPlayer, "_first");
    fPlayerLocal = mono_find_field(cPlayer, "_localPlayer");
    if (!fPlayerLife.ok || !fPlayerLook.ok || !fPlayerLocal.ok) {
        log = "Player fields _life/_look/_localPlayer missing";
        return false;
    }
    if (!fPlayerCharacter.ok && !fPlayerFirst.ok) {
        log = "Player has neither _character nor _first transform";
        return false;
    }

    fLifeDead = mono_find_field(cPlayerLife, "_isDead");
    fLifeHealth = mono_find_field(cPlayerLife, "_health");
    if (!fLifeHealth.ok) fLifeHealth = mono_find_field(cPlayerLife, "health");
    if (!fLifeHealth.ok) fLifeHealth = mono_find_field(cPlayerLife, "_lastHealth");
    if (!fLifeHealth.ok) fLifeHealth = mono_find_field(cPlayerLife, "m_health");

    fLookCamera = mono_find_field(cPlayerLook, "_characterCamera");
    fLookAim=mono_find_field(cPlayerLook,"_aim");
    fLookEyes=mono_find_field(cPlayerLook,"eyes");
    fLookPitch = mono_find_field(cPlayerLook, "_pitch");
    fLookYaw = mono_find_field(cPlayerLook, "_yaw");
    fLookFov = mono_find_field(cPlayerLook, "mainCameraTargetFieldOfView");

    fCamMain = {};
    staticDataCamera = 0;
    if (cCamera) {
        fCamMain = mono_find_field(cCamera, "s_MainCamera");
        if (!fCamMain.ok) fCamMain = mono_find_field(cCamera, "_mainCamera");
        if (!fCamMain.ok) fCamMain = mono_find_field(cCamera, "main");
        if (fCamMain.ok) staticDataCamera = mono_static_data(cCamera);
    }

    if (cSteamPlayerID) {
        fPidCharName = mono_find_field(cSteamPlayerID, "_characterName");
        fPidPlayerName = mono_find_field(cSteamPlayerID, "_playerName");
    }

    staticDataProvider = mono_static_data(cProvider);
    staticDataPlayer = mono_static_data(cPlayer);
    if (!staticDataProvider || !staticDataPlayer) {
        log = "static field data of Provider/Player unavailable";
        return false;
    }

    
    cVehicleManager = mono_find_class(asmName, "SDG.Unturned.VehicleManager");
    cInteractableVehicle = mono_find_class(asmName, "SDG.Unturned.InteractableVehicle");
    cItemManager = mono_find_class(asmName, "SDG.Unturned.ItemManager");
    cInteractableItem = mono_find_class(asmName, "SDG.Unturned.InteractableItem");
    cAsset = mono_find_class(asmName, "SDG.Unturned.Asset");
    cVehicleAsset = mono_find_class(asmName, "SDG.Unturned.VehicleAsset");
    cItemAsset = mono_find_class(asmName, "SDG.Unturned.ItemAsset");
    fVMVehicles={}; fVehAsset={}; staticDataVehicleMgr=0;
    fIMClampedItems={}; fIMRegions={}; fItemAsset={}; fItemPoint={}; staticDataItemMgr=0;
    fAssetFriendlyName={}; fAssetName={}; fAssetId={}; fItemName={}; fItemAssetId={}; fVehName={}; fVehAssetId={};
    if (cVehicleManager) {
        fVMVehicles = mono_find_field(cVehicleManager, "vehicles");
        if (!fVMVehicles.ok) fVMVehicles = mono_find_field(cVehicleManager, "_vehicles");
        if (fVMVehicles.ok) staticDataVehicleMgr = mono_static_data(cVehicleManager);
    }
    if (cInteractableVehicle) {
        fVehAsset = mono_find_field(cInteractableVehicle, "asset");
        if (!fVehAsset.ok) fVehAsset = mono_find_field(cInteractableVehicle, "_asset");
    }
    if (cItemManager) {
        fIMClampedItems = mono_find_field(cItemManager, "clampedItems");
        if (!fIMClampedItems.ok) fIMClampedItems = mono_find_field(cItemManager, "_clampedItems");
        if (fIMClampedItems.ok) staticDataItemMgr = mono_static_data(cItemManager);
    }
    if (cInteractableItem) {
        fItemAsset = mono_find_field(cInteractableItem, "asset");
        if (!fItemAsset.ok) fItemAsset = mono_find_field(cInteractableItem, "_asset");
        if (!fItemAsset.ok) fItemAsset = mono_find_field(cInteractableItem, "jar");
        if (!fItemAsset.ok) fItemAsset = mono_find_field(cInteractableItem, "_jar");
        if (!fItemAsset.ok) fItemAsset = mono_find_field(cInteractableItem, "item");
        fItemPoint = mono_find_field(cInteractableItem, "lastPosition");
        if (!fItemPoint.ok) fItemPoint = mono_find_field(cInteractableItem, "point");
    }
    if (cAsset) {
        fAssetFriendlyName = mono_find_field(cAsset, "FriendlyName");
        if (!fAssetFriendlyName.ok) fAssetFriendlyName = mono_find_field(cAsset, "<FriendlyName>k__BackingField");
        fAssetName = mono_find_field(cAsset, "name");
        if (!fAssetName.ok) fAssetName = mono_find_field(cAsset, "_name");
        fAssetId = mono_find_field(cAsset, "id");
        if (!fAssetId.ok) fAssetId = mono_find_field(cAsset, "_id");
    }
    if (cItemAsset) {
        fItemName = mono_find_field(cItemAsset, "itemName");
        if (!fItemName.ok) fItemName = mono_find_field(cItemAsset, "_itemName");
        fItemAssetId = mono_find_field(cItemAsset, "id");
        if (!fItemAssetId.ok) fItemAssetId = mono_find_field(cItemAsset, "_id");
    }
    if (cVehicleAsset) {
        fVehName = mono_find_field(cVehicleAsset, "vehicleName");
        if (!fVehName.ok) fVehName = mono_find_field(cVehicleAsset, "_vehicleName");
        fVehAssetId = mono_find_field(cVehicleAsset, "id");
        if (!fVehAssetId.ok) fVehAssetId = mono_find_field(cVehicleAsset, "_id");
    }

    
    fZmRegions = {};
    fZrZombies = {};
    fZSkeleton = {};
    fZEyes = {};
    fZDead = {};
    fZHealth = {};
    fZMaxHealth = {};
    fZPos = {};
    staticDataZombies = 0;
    cZombieManager = mono_find_class(asmName, "SDG.Unturned.ZombieManager");
    cZombieRegion = mono_find_class(asmName, "SDG.Unturned.ZombieRegion");
    cZombie = mono_find_class(asmName, "SDG.Unturned.Zombie");
    if (cZombieManager && cZombieRegion && cZombie) {
        fZmRegions = mono_find_field(cZombieManager, "_regions");
        fZrZombies = mono_find_field(cZombieRegion, "_zombies");
        fZSkeleton = mono_find_field(cZombie, "skeleton");
        fZEyes = mono_find_field(cZombie, "eyes");
        fZDead = mono_find_field(cZombie, "isDead");
        fZHealth = mono_find_field(cZombie, "health");
        fZMaxHealth = mono_find_field(cZombie, "maxHealth");
        fZPos = mono_find_field(cZombie, "interpPositionTarget");
        if (fZmRegions.ok) staticDataZombies = mono_static_data(cZombieManager);
        if (fZPos.ok && fZPos.offset <= 0) fZPos.ok = false;
    }

    resolve_misc();
    resolved = true;
    char b[256];
    std::snprintf(b, sizeof(b),
                  "classes ok: Provider=0x%llX Player=0x%llX SteamPlayer=0x%llX | fields: _clients=%d SteamPlayer._player=%d Player._life=%d _look=%d _character=%d _first=%d _localPlayer=%d _health=%d cam=%d fov=%d | static: prov=0x%llX player=0x%llX zombies=0x%llX",
                  (unsigned long long)cProvider.addr, (unsigned long long)cPlayer.addr, (unsigned long long)cSteamPlayer.addr,
                  fProvClients.offset, fSpPlayer.offset, fPlayerLife.offset, fPlayerLook.offset, fPlayerCharacter.offset,
                  fPlayerFirst.offset, fPlayerLocal.offset, fLifeHealth.offset, fLookCamera.offset, fLookFov.offset,
                  (unsigned long long)staticDataProvider, (unsigned long long)staticDataPlayer, (unsigned long long)staticDataZombies);
    log = b;
    return true;
}

void Game::resolve_misc() {
    miscResolved = false;
    const char* asmName = "Assembly-CSharp";
    cPlayerMovement = mono_find_class(asmName, "SDG.Unturned.PlayerMovement");
    cPlayerStance = mono_find_class(asmName, "SDG.Unturned.PlayerStance");
    cPlayerLook2 = cPlayerLook;
    cLightingManager = mono_find_class(asmName, "SDG.Unturned.LightingManager");
    cLevelLighting = mono_find_class(asmName, "SDG.Unturned.LevelLighting");
    cPlayerPause = mono_find_class(asmName, "SDG.Unturned.PlayerPauseUI");

    
    if (cPlayerLife) {
        fLifeStamina = mono_find_field(cPlayerLife, "_stamina");
        if (!fLifeStamina.ok) fLifeStamina = mono_find_field(cPlayerLife, "stamina");
        if (!fLifeStamina.ok) fLifeStamina = mono_find_field(cPlayerLife, "_lastStamina");
        fLifeOxygen = mono_find_field(cPlayerLife, "_oxygen");
        if (!fLifeOxygen.ok) fLifeOxygen = mono_find_field(cPlayerLife, "oxygen");
        if (!fLifeOxygen.ok) fLifeOxygen = mono_find_field(cPlayerLife, "_lastOxygen");
    }
    
    if (cPlayerLook) {
        fLookPerspective = mono_find_field(cPlayerLook, "_perspective");
        if (!fLookPerspective.ok) fLookPerspective = mono_find_field(cPlayerLook, "perspective");
        fLookOrbitYaw = mono_find_field(cPlayerLook, "orbitYaw");
        fLookOrbitPitch = mono_find_field(cPlayerLook, "orbitPitch");
    }
    
    if (cPlayerMovement) {
        fMovementSpeed = mono_find_field(cPlayerMovement, "speed");
        if (!fMovementSpeed.ok) fMovementSpeed = mono_find_field(cPlayerMovement, "_speed");
        fMovementMultiplier = mono_find_field(cPlayerMovement, "multiplier");
        if (!fMovementMultiplier.ok) fMovementMultiplier = mono_find_field(cPlayerMovement, "_multiplier");
        fMovementJump = mono_find_field(cPlayerMovement, "jump");
        if (!fMovementJump.ok) fMovementJump = mono_find_field(cPlayerMovement, "_jump");
        fMovementIsGrounded = mono_find_field(cPlayerMovement, "isGrounded");
        if (!fMovementIsGrounded.ok) fMovementIsGrounded = mono_find_field(cPlayerMovement, "_isGrounded");
        fMovementGravity = mono_find_field(cPlayerMovement, "gravity");
        if (!fMovementGravity.ok) fMovementGravity = mono_find_field(cPlayerMovement, "_gravity");
    }
    
    if (cPlayerStance) {
        fStanceStance = mono_find_field(cPlayerStance, "_stance");
        if (!fStanceStance.ok) fStanceStance = mono_find_field(cPlayerStance, "stance");
    }
    
    if (cLevelLighting) {
        staticDataLevelLighting = mono_static_data(cLevelLighting);
        fLightingTime = mono_find_field(cLevelLighting, "_time");
        if (!fLightingTime.ok) fLightingTime = mono_find_field(cLevelLighting, "time");
        
        fLightingBrightness = mono_find_field(cLevelLighting, "brightness");
        if (!fLightingBrightness.ok) fLightingBrightness = mono_find_field(cLevelLighting, "_brightness");
        fLightingVision = mono_find_field(cLevelLighting, "vision");
        if (!fLightingVision.ok) fLightingVision = mono_find_field(cLevelLighting, "_vision");
        fLightingFog = mono_find_field(cLevelLighting, "fogEnabled");
        if (!fLightingFog.ok) fLightingFog = mono_find_field(cLevelLighting, "isSeaLevelFogEnabled");
        if (!fLightingFog.ok) fLightingFog = mono_find_field(cLevelLighting, "_isSeaLevelFogEnabled");
        fLightingRain = mono_find_field(cLevelLighting, "rainynessMultiplier");
        if (!fLightingRain.ok) fLightingRain = mono_find_field(cLevelLighting, "_rainynessMultiplier");
    }
    miscResolved = true;
}

static bool read_camera_from_managed(uint64_t camObj, Vec3& outPos, Quat& outRot, float& outFov) {
    outFov = 0.0f;
    if (!camObj) return false;
    const uint64_t nativeCam = rd_ptr(camObj + 0x10); 
    if (!nativeCam) return false;
    const uint64_t go = rd_ptr(nativeCam + 0x30);
    const uint64_t comps = go ? rd_ptr(go + 0x30) : 0;
    const uint64_t trn = comps ? rd_ptr(comps + 0x8) : 0;
    if (!trn || !transform_world(trn, outPos, outRot)) return false;
    return true;
}

static Quat quat_axis_angle(const Vec3& axis, float rad) {
    const float h = rad * 0.5f;
    const float s = std::sin(h);
    return Quat{ axis.x * s, axis.y * s, axis.z * s, std::cos(h) }.normalized();
}

static Quat quat_from_yaw_pitch(float yawDeg, float pitchDeg) {
    const float k = 3.14159265358979323846f / 180.0f;
    
    const Quat qYaw = quat_axis_angle({0.0f, 1.0f, 0.0f}, yawDeg * k);
    const Quat qPitch = quat_axis_angle({1.0f, 0.0f, 0.0f}, pitchDeg * k);
    return (qYaw * qPitch).normalized();
}

bool Game::update_camera(float fovOverride) {
    cam.valid=false; cam.fov=0;
    if(!resolved || !staticDataPlayer || !fPlayerLocal.ok) return false;
    localPlayer=rd_ptr(staticDataPlayer+fPlayerLocal.offset);
    if(!localPlayer) return false;
    const auto look=fPlayerLook.ok ? rd_ptr(localPlayer+fPlayerLook.offset):0;
    float fov=0;
    if(look && fLookFov.ok) fov=rd_f32(look+fLookFov.offset,0);
    if(!(fov>1 && fov<179) && staticOptions && fOptionsFov.ok) fov=rd_f32(staticOptions+fOptionsFov.offset,0);
    if(fovOverride>1 && fovOverride<179) fov=fovOverride;
    if(!(fov>1 && fov<179)) return false;
    cam.fov=fov;
    Vec3 pos{}; Quat rot{}; bool haveCamera=false;
    if(staticGameCamera && fGameCameraTransform.ok) {
        const auto native=native_transform_of_managed(rd_ptr(staticGameCamera+fGameCameraTransform.offset));
        haveCamera=native && transform_world(native,pos,rot);
    }
    if(look && fLookPitch.ok && fLookYaw.ok) {
        dbgPitch=rd_f32(look+fLookPitch.offset,90);dbgYaw=rd_f32(look+fLookYaw.offset,0);
    }
    if(!haveCamera && look) {
        bool havePosition=false;
        if(fLookAim.ok) {
            const auto native=native_transform_of_managed(rd_ptr(look+fLookAim.offset));
            havePosition=native && transform_world(native,pos,rot);
        }
        if(!havePosition && fPlayerFirst.ok && fLookEyes.ok) {
            const auto native=native_transform_of_managed(rd_ptr(localPlayer+fPlayerFirst.offset));
            const float eyeHeight=rd_f32(look+fLookEyes.offset,0);
            if(native && eyeHeight>.1f && eyeHeight<3.f && transform_world(native,pos,rot)) {pos.y+=eyeHeight;havePosition=true;}
        }
        if(!havePosition || !std::isfinite(dbgPitch) || dbgPitch<0 || dbgPitch>180 || !std::isfinite(dbgYaw)) return false;
        rot=quat_from_yaw_pitch(dbgYaw,dbgPitch-90.f);haveCamera=true;
    }
    if(!haveCamera || !pos.finite() || !rot.finite()) return false;
    cam.pos=pos;cam.rot=rot.normalized();cam.valid=true;return true;
}

void Game::collect_players(std::vector<PlayerInfo>& out,bool withSkeleton,float skeletonRange,bool aimBones) const {
    out.clear();
    if (!resolved || !staticDataProvider || !fProvClients.ok) return;
    const uint64_t list = rd_ptr(staticDataProvider + fProvClients.offset);
    if (!list) return;
    const uint64_t items = rd_ptr(list + 0x10);
    const uint32_t count = rd_u32(list + 0x18);
    if (!items || count == 0 || count > 256) return;

    for (uint32_t i = 0; i < count; ++i) {
        const uint64_t sp = rd_ptr(items + 0x20 + static_cast<uint64_t>(i) * 8);
        if (!sp || sp < 0x10000) continue;
        const uint64_t player = rd_ptr(sp + fSpPlayer.offset);
        if (!player) continue;

        PlayerInfo pi{};
        pi.obj = player;
        pi.local = (player == localPlayer);
        if (fSpAdmin.ok) pi.admin = rd_u8(sp + fSpAdmin.offset) != 0;

        if (fSpPlayerID.ok) {
            const uint64_t pidObj = rd_ptr(sp + fSpPlayerID.offset);
            if (pidObj) {
                if (fPidCharName.ok) pi.name = rd_mono_string(rd_ptr(pidObj + fPidCharName.offset), 48);
                if (pi.name.empty() && fPidPlayerName.ok) pi.name = rd_mono_string(rd_ptr(pidObj + fPidPlayerName.offset), 48);
            }
        }
        if (pi.name.empty()) pi.name = L"player";

        if (fPlayerLife.ok) {
            const uint64_t life = rd_ptr(player + fPlayerLife.offset);
            if (life) {
                if(fLifeDead.ok) {
                    std::uint8_t dead=1;
                    if(mem_read(life+fLifeDead.offset,&dead,sizeof(dead))) {pi.dead=dead!=0;pi.lifeKnown=true;}
                }
                if (fLifeHealth.ok) {
                    uint8_t hb = rd_u8(life + fLifeHealth.offset);
                    int hv = (int)hb;
                    
                    
                    if (hv == 0) {
                        uint32_t raw = rd_u32(life + fLifeHealth.offset);
                        float hf = 0.0f; memcpy(&hf, &raw, sizeof(hf));
                        if (std::isfinite(hf) && hf >= 0.0f && hf <= 100.0f) hv = (int)(hf + 0.5f);
                        else if (raw <= 100) hv = (int)raw;
                    }
                    if (hv < 0) hv = 0;
                    if (hv > 100) hv = 100;
                    pi.health = hv;
                    pi.hasHealth = hv>0;
                }
            }
        }
        if (pi.dead) continue;
        if (pi.local) continue; 

        Vec3 feet{};Quat orientation{};bool haveRoot=false;
        
        if(fPlayerFirst.ok) {
            const auto native=native_transform_of_managed(rd_ptr(player+fPlayerFirst.offset));
            haveRoot=native && transform_world(native,feet,orientation);
        }
        if(!haveRoot) {
            const auto native=rd_ptr(player+0x10);
            const auto go=native?rd_ptr(native+0x30):0;
            const auto components=go?rd_ptr(go+0x30):0;
            const auto tr=components?rd_ptr(components+0x8):0;
            haveRoot=tr && transform_world(tr,feet,orientation);
        }
        if(!haveRoot) continue;
        pi.feet=feet;pi.head=feet+Vec3{0,1.85f,0};
        const auto look=fPlayerLook.ok?rd_ptr(player+fPlayerLook.offset):0;
        if(look && fLookAim.ok) {
            const auto native=native_transform_of_managed(rd_ptr(look+fLookAim.offset));
            Vec3 eye{};Quat ignored{};
            if(native && transform_world(native,eye,ignored)) {
                const float height=eye.y-feet.y;
                if(height>.15f && height<2.3f && std::hypot(eye.x-feet.x,eye.z-feet.z)<1.f) {
                    pi.head=eye+Vec3{0,.12f,0};pi.aimHead=eye;pi.hasAimHead=true;
                }
            }
        }
        if (cam.valid) pi.distance = (feet - cam.pos).length();
        if((withSkeleton || aimBones) && pi.distance<=skeletonRange) read_player_skeleton(player,pi,withSkeleton);
        out.push_back(std::move(pi));
    }
}

bool Game::local_player_alive() const {
    if(!localPlayer || !fPlayerLife.ok || !fLifeDead.ok) return false;
    const auto life=rd_ptr(localPlayer+fPlayerLife.offset);
    std::uint8_t dead=1;
    return life && mem_read(life+fLifeDead.offset,&dead,sizeof(dead)) && !dead;
}

void Game::read_player_skeleton(std::uint64_t player,PlayerInfo& info,bool withSegments) const {
    if(!fAnimator.ok) return;
    const auto animator=rd_ptr(player+fAnimator.offset);if(!animator) return;
    const auto aimAnimator=fThirdAnimator.ok?rd_ptr(animator+fThirdAnimator.offset):0;
    if(aimAnimator) for(int i=0;i<2;i++) if(fBoneFields[i].ok) {
        const auto native=native_transform_of_managed(rd_ptr(aimAnimator+fBoneFields[i].offset));
        Vec3 point{};Quat rotation{};
        if(native && transform_world(native,point,rotation) && (point-info.feet).length()<4.f) {
            if(i==0) {info.aimSpine=point;info.hasAimSpine=true;}
            else {info.aimHead=point;info.hasAimHead=true;}
        }
    }
    if(!withSegments || !fThirdSkeleton.ok) return;
    const auto root=native_transform_of_managed(rd_ptr(animator+fThirdSkeleton.offset));
    if(!root) return;
    const auto hierarchy=rd_ptr(root+0x38);const int index=rd_i32(root+0x40);
    if(!hierarchy || index<0 || index>1023) return;
    int highest=index;
    skeleton::HumanoidRig rig;rig.root=index;
    
    auto bound=[&](std::uint64_t native) {
        if(!native || rd_ptr(native+0x38)!=hierarchy) return;
        const int candidate=rd_i32(native+0x40);
        if(candidate<0 || candidate>1023) return;
        Vec3 point{};Quat rotation{};
        if(transform_world(native,point,rotation) && (point-info.feet).length()<4.f) highest=std::max(highest,candidate);
    };
    const auto third=fThirdAnimator.ok?rd_ptr(animator+fThirdAnimator.offset):0;
    if(third) for(int i=0;i<5;i++) if(fBoneFields[i].ok) {
        const auto native=native_transform_of_managed(rd_ptr(third+fBoneFields[i].offset));
        Vec3 point{};Quat rotation{};
        if(native && transform_world(native,point,rotation) && (point-info.feet).length()<4.f) {
            if(i==0) {info.aimSpine=point;info.hasAimSpine=true;}
            if(i==1) {info.aimHead=point;info.hasAimHead=true;}
            if(rd_ptr(native+0x38)==hierarchy) {
                const int boneIndex=rd_i32(native+0x40);
                if(i==0) rig.spine=boneIndex;else if(i==1) rig.skull=boneIndex;
                else if(i==2) rig.leftShoulder=boneIndex;else if(i==3) rig.rightShoulder=boneIndex;else rig.hook=boneIndex;
            }
        }
        if(withSegments) bound(native);
    }
    if(!withSegments) return;
    for(const auto& field:{fRenderer0,fRenderer1}) if(field.ok) {
        const auto component=rd_ptr(animator+field.offset);
        const auto native=component?rd_ptr(component+0x10):0;
        const auto go=native?rd_ptr(native+0x30):0;
        const auto components=go?rd_ptr(go+0x30):0;
        bound(components?rd_ptr(components+0x8):0);
    }
    if(highest<=index) return;
    const auto matrices=rd_ptr(hierarchy+0x18),parentData=rd_ptr(hierarchy+0x20);
    if(!matrices || !parentData) return;
    std::vector<skeleton::Pose> poses(highest+1);std::vector<std::int32_t> parents(highest+1);
    if(!mem_read(matrices,poses.data(),poses.size()*sizeof(poses[0])) ||
       !mem_read(parentData,parents.data(),parents.size()*sizeof(parents[0]))) return;
    info.skeleton=skeleton::humanoid_segments(poses,parents,rig,info.feet);
}

void Game::collect_zombies(std::vector<ZombieInfo>& out) const {
    out.clear();
    dbgZombieRegions = 0;
    dbgZombieLists = 0;
    dbgZombieCandidates = 0;
    if (!resolved || !staticDataZombies || !fZmRegions.ok) return;
    const uint64_t regions = rd_ptr(staticDataZombies + fZmRegions.offset);
    if (!regions) return;
    const uint64_t regionLen = rd_u64(regions + 0x18);
    if (!regionLen || regionLen > 256) return;
    
    const uint64_t regionItems = regions + 0x20;
    dbgZombieRegions = static_cast<int>(regionLen);

    for (uint64_t r = 0; r < regionLen; ++r) {
        const uint64_t region = rd_ptr(regionItems + r * 8);
        if (!region) continue;
        if (!fZrZombies.ok) continue;
        const uint64_t list = rd_ptr(region + fZrZombies.offset);
        if (!list) continue;
        const uint64_t items = rd_ptr(list + 0x10); 
        const uint32_t count = rd_u32(list + 0x18); 
        if (!items || count == 0 || count > 512) continue;
        ++dbgZombieLists;

        for (uint32_t i = 0; i < count; ++i) {
            const uint64_t z = rd_ptr(items + 0x20 + static_cast<uint64_t>(i) * 8);
            if (!z) continue;
            ++dbgZombieCandidates;
            if (fZDead.ok && rd_u8(z + fZDead.offset) != 0) continue;

            Vec3 feet{}, head{};
            bool haveFeet = false, haveHead = false;
            Vec3 p{};
            Quat q{};
            if (fZSkeleton.ok) {
                const uint64_t trn = native_transform_of_managed(rd_ptr(z + fZSkeleton.offset));
                if (trn && transform_world(trn, p, q)) { feet = p; haveFeet = true; }
            }
            if (fZEyes.ok) {
                const uint64_t trn = native_transform_of_managed(rd_ptr(z + fZEyes.offset));
                if (trn && transform_world(trn, p, q)) { head = p; haveHead = true; }
            }
            if (!haveFeet && fZPos.ok) {
                Vec3 pos = rd<Vec3>(z + fZPos.offset, Vec3{});
                if (pos.finite() && pos.length() < 1.0e7f) { feet = pos; haveFeet = true; }
            }
            if (!haveFeet && !haveHead) continue;
            if (haveFeet && haveHead) {
                
                if (head.y - feet.y < 0.8f) head = feet + Vec3{ 0.0f, 1.85f, 0.0f };
            } else if (haveHead) {
                feet = head - Vec3{ 0.0f, 1.72f, 0.0f };
            } else {
                head = feet + Vec3{ 0.0f, 1.85f, 0.0f };
            }

            ZombieInfo zi{};
            zi.feet = feet;
            zi.head = head;
            if (fZHealth.ok) zi.health = static_cast<int>(rd_u16(z + fZHealth.offset));
            if (fZMaxHealth.ok) zi.maxHealth = static_cast<int>(rd_u16(z + fZMaxHealth.offset));
            if (cam.valid) zi.distance = (feet - cam.pos).length();
            out.push_back(zi);
        }
    }
}

std::string Game::diag() const {
    char b[640];
    std::snprintf(b, sizeof(b),
                  "resolved=%d localPlayer=0x%llX cam.valid=%d cam.pos=(%.2f,%.2f,%.2f) cam.fov=%.1f yaw=%.1f pitch=%.1f | zombies=%d veh=%d loot=%d",
                  static_cast<int>(resolved), static_cast<unsigned long long>(localPlayer), static_cast<int>(cam.valid),
                  cam.pos.x, cam.pos.y, cam.pos.z, cam.fov, dbgYaw, dbgPitch,
                  static_cast<int>(zombies_available()), static_cast<int>(vehicles_available()), static_cast<int>(loot_available()));
    return std::string(b)+(aim_diagnostics.empty()?std::string{}:" | aim="+aim_diagnostics);
}

static bool looks_like_name(const std::wstring& s) {
    if (s.size() < 3 || s.size() > 48) return false;
    int letters=0, digits=0, spaces=0;
    for (wchar_t c : s) {
        if (c >= L'a' && c <= L'z') letters++;
        else if (c >= L'A' && c <= L'Z') letters++;
        else if (c >= L'0' && c <= L'9') digits++;
        else if (c == L' ' || c == L'-' || c == L'_' || c == L'.' || c == L'\'' ) spaces++;
        else if (c > 127) letters++; 
        else return false;
    }
    if (letters < 2) return false;
    if ((letters + digits + spaces) < (int)s.size()) return false;
    return true;
}

static std::wstring read_asset_name(uint64_t  ) {
    
    return {};
}

static std::wstring read_vehicle_name(uint64_t vehicleObj, const GameField& fVehAsset, const GameField& fVehName, const GameField& fAssetFriendly, const GameField& fAssetName, const GameField& fVehId, const GameField& fAssetId) {
    if (!vehicleObj) return {};
    uint64_t asset = fVehAsset.ok ? rd_ptr(vehicleObj + fVehAsset.offset) : 0;
    if (!asset) return {};
    auto tryStr = [&](const GameField& f)->std::wstring{
        if (!f.ok) return {};
        uint64_t sp = rd_ptr(asset + f.offset);
        std::wstring s = rd_mono_string(sp, 48);
        return looks_like_name(s) ? s : std::wstring{};
    };
    std::wstring s = tryStr(fVehName); if(!s.empty()) return s;
    s = tryStr(fAssetFriendly); if(!s.empty()) return s;
    s = tryStr(fAssetName); if(!s.empty()) return s;
    s = read_asset_name(asset); if(!s.empty()) return s;
    uint16_t id = 0;
    if (fVehId.ok) id = rd_u16(asset + fVehId.offset);
    if (!id && fAssetId.ok) id = rd_u16(asset + fAssetId.offset);
    if (id) {const auto known=item_catalog::vehicle_name(id);if(!known.empty())return std::wstring(known); wchar_t b[64]{}; swprintf_s(b, L"Vehicle %u", (unsigned)id); return b; }
    return {};
}

static std::wstring read_loot_name(uint64_t itemObj, const GameField& fItemAsset, const GameField& fItemName, const GameField& fAssetFriendly, const GameField& fAssetName, const GameField& fItemId, const GameField& fAssetId, std::uint16_t* itemId) {
    if(itemId) *itemId=0;
    if (!itemObj) return {};
    uint64_t asset = fItemAsset.ok ? rd_ptr(itemObj + fItemAsset.offset) : 0;
    if (!asset || asset < 0x10000) return {};
    uint16_t id = 0;
    if (fItemId.ok) id = rd_u16(asset + fItemId.offset);
    if (!id && fAssetId.ok) id = rd_u16(asset + fAssetId.offset);
    if(itemId) *itemId=id;
    auto tryStr = [&](uint64_t obj, const GameField& f)->std::wstring{
        if (!obj || obj < 0x10000 || !f.ok) return {};
        uint64_t sp = rd_ptr(obj + f.offset);
        if (!sp || sp < 0x10000) return {};
        std::wstring s = rd_mono_string(sp, 48);
        if(looks_like_name(s)) {
            auto normalized=s;for(auto& ch:normalized) ch=static_cast<wchar_t>(std::towlower(ch));
            std::size_t start=normalized.rfind(L"item ",0)==0 ? 5 : 0;
            bool numeric=start<normalized.size();
            for(std::size_t i=start;i<normalized.size();i++) if(!std::iswdigit(normalized[i])) {numeric=false;break;}
            const auto known=item_catalog::lookup(id);
            if(numeric && !known.empty()) return std::wstring(known);
            return s;
        }
        return {};
    };

    std::wstring s = tryStr(asset, fItemName); if(!s.empty()) return s;
    s = tryStr(asset, fAssetFriendly); if(!s.empty()) return s;
    s = tryStr(asset, fAssetName); if(!s.empty()) return s;


    if (id) { const auto known=item_catalog::lookup(id); if(!known.empty()) return std::wstring(known); wchar_t b[64]{}; swprintf_s(b, L"Item %u", (unsigned)id); return b; }
    return {};
}

void Game::collect_vehicles(std::vector<VehicleInfo>& out) const {
    out.clear();
    dbgVehicleCount = 0;
    if (!resolved || !staticDataVehicleMgr || !fVMVehicles.ok) return;
    const uint64_t list = rd_ptr(staticDataVehicleMgr + fVMVehicles.offset);
    if (!list) return;
    const uint64_t items = rd_ptr(list + 0x10);
    const uint32_t count = rd_u32(list + 0x18);
    if (!items || count == 0 || count > 1024) return;
    dbgVehicleCount = (int)count;

    const uint32_t maxN = (count > 256) ? 256 : count;
    for (uint32_t i=0; i<maxN; ++i) {
        const uint64_t veh = rd_ptr(items + 0x20 + (uint64_t)i * 8);
        if (!veh || veh < 0x10000) continue;
        uint64_t native = rd_ptr(veh + 0x10);
        if (!native || native < 0x10000) continue;
        uint64_t go = rd_ptr(native + 0x30);
        uint64_t comps = go ? rd_ptr(go + 0x30) : 0;
        uint64_t trn = comps ? rd_ptr(comps + 0x8) : 0;
        Vec3 pos{}; Quat rot{};
        if (!trn || !transform_world(trn, pos, rot)) continue;
        VehicleInfo vi{}; vi.pos = pos;
        if (cam.valid) vi.distance = (pos - cam.pos).length();
        vi.name = read_vehicle_name(veh, fVehAsset, fVehName, fAssetFriendlyName, fAssetName, fVehAssetId, fAssetId);
        if (vi.name.empty()) {
            wchar_t b[64]{}; swprintf_s(b, L"Vehicle #%u", i+1); vi.name = b;
        }
        out.push_back(std::move(vi));
    }
}

void Game::collect_loot(std::vector<LootInfo>& out) const {
    out.clear();
    dbgLootCount = 0;
    if (!resolved || !staticDataItemMgr) return;

    if (fIMClampedItems.ok) {
        const uint64_t list = rd_ptr(staticDataItemMgr + fIMClampedItems.offset);
        if (list) {
            const uint64_t items = rd_ptr(list + 0x10);
            const uint32_t count = rd_u32(list + 0x18);
            if (items && count && count < 2048) {
                dbgLootCount = (int)count;
                const uint32_t maxN = (count > 400) ? 400 : count;
                for (uint32_t i=0;i<maxN;i++) {
                    uint64_t it = rd_ptr(items + 0x20 + (uint64_t)i*8);
                    if (!it || it < 0x10000) continue;
                    Vec3 pos{}; Quat rot{}; bool got=false;
                    uint64_t native = rd_ptr(it + 0x10);
                    if (native) {
                        uint64_t go = rd_ptr(native + 0x30);
                        uint64_t comps = go ? rd_ptr(go + 0x30) : 0;
                        uint64_t trn = comps ? rd_ptr(comps + 0x8) : 0;
                        if (trn && transform_world(trn, pos, rot)) got=true;
                    }
                    if (!got && fItemPoint.ok) {
                        pos = rd<Vec3>(it + fItemPoint.offset, Vec3{});
                        if (pos.finite() && pos.length() < 1.0e7f) got=true;
                    }
                    if (!got) continue;
                    LootInfo li{}; li.pos = pos; if(cam.valid) li.distance=(pos-cam.pos).length();
                    li.name = read_loot_name(it, fItemAsset, fItemName, fAssetFriendlyName, fAssetName, fItemAssetId, fAssetId,&li.itemId);
                    if (li.name.empty()) li.name = L"Item";
                    out.push_back(std::move(li));
                }
                return;
            }
        }
    }
}

static float rd_f32_safe(uint64_t addr, float def=0.f){ return rd_f32(addr,def); }

void Game::apply_misc(const Config& cfg) {
    misc_status.clear();
    if (!resolved || !localPlayer) return;
    uint64_t look = fPlayerLook.ok ? rd_ptr(localPlayer + fPlayerLook.offset) : 0;
    uint64_t life = fPlayerLife.ok ? rd_ptr(localPlayer + fPlayerLife.offset) : 0;
    uint64_t movement = (cPlayerMovement && fPlayerLife.ok) ? 0 : 0; 
    
    static GameField fPlayerMovement{};
    static GameField fPlayerStanceField{};
    static bool once=false;
    if(!once){
        once=true;
        fPlayerMovement = mono_find_field(cPlayer, "_movement");
        if(!fPlayerMovement.ok) fPlayerMovement = mono_find_field(cPlayer, "movement");
        fPlayerStanceField = mono_find_field(cPlayer, "_stance");
        if(!fPlayerStanceField.ok) fPlayerStanceField = mono_find_field(cPlayer, "stance");
    }
    if (fPlayerMovement.ok) movement = rd_ptr(localPlayer + fPlayerMovement.offset);
    uint64_t stance = fPlayerStanceField.ok ? rd_ptr(localPlayer + fPlayerStanceField.offset) : 0;

    
    if (cfg.misc_fov_enabled && look && fLookFov.ok) {
        float want = std::clamp(cfg.misc_fov, 40.f, 170.f);
        wr<float>(look + fLookFov.offset, want);
    }

    
    if (look && fLookPerspective.ok) {
        
        uint8_t cur = rd_u8(look + fLookPerspective.offset, 0);
        uint8_t want = cfg.misc_third_person ? 1 : 0;
        
        static bool forced3p=false;
        if (cfg.misc_third_person) { wr<uint8_t>(look + fLookPerspective.offset, want); forced3p=true; }
        else if (forced3p && cur==1) { wr<uint8_t>(look + fLookPerspective.offset, 0); forced3p=false; }
    }

    
    if (cfg.misc_no_shake && look) {
        static GameField fLookShake{}; static bool inited=false;
        if(!inited){ inited=true; fLookShake = mono_find_field(cPlayerLook, "_shake"); if(!fLookShake.ok) fLookShake = mono_find_field(cPlayerLook, "shake"); }
        
        if (fLookShake.ok) {
            
        }
    }

    
    if (cfg.misc_inf_stamina && life && fLifeStamina.ok) {
        
        uint8_t s = rd_u8(life + fLifeStamina.offset, 0);
        if (s < 100) wr<uint8_t>(life + fLifeStamina.offset, 100);
    }
    if (cfg.misc_inf_oxygen && life && fLifeOxygen.ok) {
        uint8_t o = rd_u8(life + fLifeOxygen.offset, 0);
        if (o < 100) wr<uint8_t>(life + fLifeOxygen.offset, 100);
    }

    
    if (staticDataLevelLighting) {
        static float origTime = -1.f;
        static bool origTimeSaved=false;
        if (cfg.misc_fullbright) {
            
            if (fLightingTime.ok) {
                if(!origTimeSaved){ origTime = rd_f32(staticDataLevelLighting + fLightingTime.offset, -1.f); origTimeSaved=true; }
                wr<float>(staticDataLevelLighting + fLightingTime.offset, 0.5f); 
            }
        } else if (origTimeSaved && fLightingTime.ok && origTime >= 0.f) {
            
            wr<float>(staticDataLevelLighting + fLightingTime.offset, origTime);
            origTimeSaved=false;
        }
        if (cfg.misc_no_fog && fLightingFog.ok) {
            
            wr<uint8_t>(staticDataLevelLighting + fLightingFog.offset, 0);
        }
        if (cfg.misc_no_rain && fLightingRain.ok) {
            wr<float>(staticDataLevelLighting + fLightingRain.offset, 0.0f);
        }
    }

    char b[256];
    std::snprintf(b,sizeof(b),"misc look=0x%llX life=0x%llX mov=0x%llX stance=0x%llX light=0x%llX stamOff=%d oxyOff=%d perspOff=%d",
        (unsigned long long)look,(unsigned long long)life,(unsigned long long)movement,(unsigned long long)stance,(unsigned long long)staticDataLevelLighting,
        fLifeStamina.offset,fLifeOxygen.offset,fLookPerspective.offset);
    misc_status=b;
}

void Game::apply_movement(const Config& cfg, float dt, bool noclipKey, bool flyKey, bool speedKey) {
    if (!resolved || !localPlayer) return;
    static GameField fPlayerMovement{};
    static bool once=false;
    if(!once){ once=true; fPlayerMovement = mono_find_field(cPlayer, "_movement"); if(!fPlayerMovement.ok) fPlayerMovement = mono_find_field(cPlayer, "movement"); }
    if (!fPlayerMovement.ok) return;
    const uint64_t movement = rd_ptr(localPlayer + fPlayerMovement.offset);
    if (!movement) return;

    
    static bool speedForced=false;
    if (cfg.move_speed && speedKey) {
        if (fMovementMultiplier.ok) { wr<float>(movement + fMovementMultiplier.offset, std::clamp(cfg.move_speed_mult,0.1f,20.f)); speedForced=true; }
        else if (fMovementSpeed.ok) { wr<float>(movement + fMovementSpeed.offset, std::clamp(cfg.move_speed_mult,0.1f,20.f)); speedForced=true; }
        if (fMovementJump.ok) wr<float>(movement + fMovementJump.offset, 2.0f);
    } else if (speedForced) {
        if (fMovementMultiplier.ok) wr<float>(movement + fMovementMultiplier.offset, 1.0f);
        speedForced=false;
    }

    const bool wantNoclip = cfg.move_noclip && noclipKey;
    const bool wantFly = cfg.move_fly && flyKey;
    if (!wantNoclip && !wantFly) return;

    
    if (!cam.valid) update_camera(cfg.misc_fov_enabled ? cfg.misc_fov : 0.f);
    if (!cam.valid) return;

    
    Vec3 pos{}; Quat rot{};
    bool havePos=false;
    if (fPlayerFirst.ok) {
        const auto native=native_transform_of_managed(rd_ptr(localPlayer+fPlayerFirst.offset));
        havePos=native && transform_world(native,pos,rot);
    }
    if(!havePos) return;

    
    auto rotate = [&](const Quat& q, const Vec3& v)->Vec3{
        Quat qv{v.x,v.y,v.z,0};
        Quat qi{-q.x,-q.y,-q.z,q.w};
        Quat r = (q * qv) * qi;
        return Vec3{r.x,r.y,r.z};
    };
    Vec3 forward = rotate(cam.rot, Vec3{0,0,1});
    Vec3 right = rotate(cam.rot, Vec3{1,0,0});
    Vec3 up{0,1,0};

    float speed = 8.0f * std::clamp(cfg.move_speed_mult,0.1f,20.f);
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000) speed *= 2.0f;
    Vec3 delta{};
    if (GetAsyncKeyState('W') & 0x8000) delta = delta + forward;
    if (GetAsyncKeyState('S') & 0x8000) delta = delta - forward;
    if (GetAsyncKeyState('D') & 0x8000) delta = delta + right;
    if (GetAsyncKeyState('A') & 0x8000) delta = delta - right;
    if (wantFly || wantNoclip) {
        if (GetAsyncKeyState(VK_SPACE) & 0x8000) delta = delta + up;
        if (GetAsyncKeyState(VK_CONTROL) & 0x8000) delta = delta - up;
    }
    float dlen = delta.length();
    if (dlen < 0.001f) return;
    delta = delta * (1.0f / dlen) * (speed * std::max(dt, 0.001f));
    Vec3 newPos = pos + delta;

    
    
    const uint64_t native = native_transform_of_managed(rd_ptr(localPlayer+fPlayerFirst.offset));
    if(!native) return;
    const uint64_t hierarchy = rd_ptr(native + 0x38);
    const int32_t index = rd_i32(native + 0x40);
    if (!hierarchy || index < 0) return;
    const uint64_t localTransforms = rd_ptr(hierarchy + 0x18);
    const uint64_t parentIndices = rd_ptr(hierarchy + 0x20);
    if (!localTransforms || !parentIndices) return;
    int32_t parent = rd_i32(parentIndices + static_cast<uint64_t>(index) * 4);
    Vec3 writePos = newPos;
    if (parent >= 0) {
        
        Trs pt{}; Trs cur{};
        if (mem_read(localTransforms + static_cast<uint64_t>(parent)*0x30, &pt, sizeof(pt)) &&
            mem_read(localTransforms + static_cast<uint64_t>(index)*0x30, &cur, sizeof(cur))) {
            
            Vec3 pp = pt.t; Quat pr = pt.q; int32_t p2 = rd_i32(parentIndices + static_cast<uint64_t>(parent)*4); int guard=0;
            while(p2>=0 && p2<100000 && guard++<64){ Trs ptt{}; if(!mem_read(localTransforms + (uint64_t)p2*0x30,&ptt,sizeof(ptt))) break; pp = compose_parent_position(pp,ptt.s,ptt.q,ptt.t); pr = ptt.q*pr; p2=rd_i32(parentIndices + (uint64_t)p2*4);} 
            
            Quat inv{ -pr.x,-pr.y,-pr.z,pr.w };
            auto rotv = [&](const Quat& q, const Vec3& v)->Vec3{ Quat qv{v.x,v.y,v.z,0}; Quat qi{-q.x,-q.y,-q.z,q.w}; Quat r=(q*qv)*qi; return Vec3{r.x,r.y,r.z}; };
            writePos = rotv(inv, newPos - pp);
        }
    }
    
    wr<Vec3>(localTransforms + static_cast<uint64_t>(index) * 0x30, writePos);
}
