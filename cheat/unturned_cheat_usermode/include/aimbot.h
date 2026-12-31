#pragma once
#include "game_structs.h"
#include "driver_interface.h"
#include "esp.h"
#include <Windows.h>

struct AimbotConfig {
    bool enabled = false;
    bool smoothEnabled = true;
    float smoothFactor = 0.1f; 
    bool fovCheck = true;
    float fovRadius = 100.0f;
    
    
    int targetBone = (int)BoneIndex::HEAD;
    
    
    bool jitterEnabled = true;
    float jitterAmount = 1.0f; 
    bool reactionDelay = true;
    int reactionDelayMs = 150;
    bool intentionalError = true;
    float errorAmount = 2.0f; 
    
    
    bool ignoreAllies = true;
    bool ignoreNPCs = true;
    bool visibilityCheck = false; 
    float maxAimDistance = 150.0f;
    
    
    bool onlyOnCrosshair = false;
    bool silentAim = false;
    int activationKey = VK_RBUTTON; 
};

class Aimbot {
private:
    DriverInterface* driver;
    ESP* esp;
    AimbotConfig config;
    
    DWORD lastAimTime;
    
    Player* FindBestTarget();
    bool IsValidTarget(const Player& player);
    Vector3 GetTargetBone(const Player& player);
    void SmoothAim(const Vector3& targetPos);
    void ApplyHumanization(Vector3& angle);
    
public:
    Aimbot(DriverInterface* _driver, ESP* _esp);
    
    void Update();
    
    AimbotConfig& GetConfig() { return config; }
};
