#include "../include/aimbot.h"
#include <cmath>
#include <random>

Aimbot::Aimbot(DriverInterface* _driver, ESP* _esp) 
    : driver(_driver), esp(_esp), lastAimTime(0) {}

void Aimbot::Update() {
    if (!config.enabled) return;
    
    
    if (!(GetAsyncKeyState(config.activationKey) & 0x8000)) {
        return;
    }
    
    
    DWORD currentTime = GetTickCount();
    if (config.reactionDelay && (currentTime - lastAimTime < config.reactionDelayMs)) {
        return;
    }
    
    
    Player* target = FindBestTarget();
    if (!target) return;
    
    
    Vector3 targetPos = GetTargetBone(*target);
    
    
    SmoothAim(targetPos);
    
    lastAimTime = currentTime;
}

Player* Aimbot::FindBestTarget() {
    const auto& players = esp->GetPlayers();
    const auto& localPlayer = esp->GetLocalPlayer();
    const auto& viewMatrix = esp->GetViewMatrix();
    
    Player* bestTarget = nullptr;
    float bestFOV = FLT_MAX;
    
    int screenWidth = 1920; 
    int screenHeight = 1080;
    Vector2 screenCenter(screenWidth / 2.0f, screenHeight / 2.0f);
    
    for (const auto& player : players) {
        if (!IsValidTarget(player)) continue;
        
        Vector3 targetPos = GetTargetBone(player);
        Vector2 screenPos;
        
        if (!WorldToScreen(targetPos, screenPos, viewMatrix, screenWidth, screenHeight)) {
            continue;
        }
        
        float distanceFromCenter = screenPos.Distance(screenCenter);
        
        if (config.fovCheck && distanceFromCenter > config.fovRadius) {
            continue;
        }
        
        if (distanceFromCenter < bestFOV) {
            bestFOV = distanceFromCenter;
            bestTarget = const_cast<Player*>(&player);
        }
    }
    
    return bestTarget;
}

bool Aimbot::IsValidTarget(const Player& player) {
    if (!player.isValid()) return false;
    if (player.isLocal) return false;
    
    const auto& localPlayer = esp->GetLocalPlayer();
    
    if (config.ignoreAllies && player.team == localPlayer.team) {
        return false;
    }
    
    float distance = player.position.Distance(localPlayer.position);
    if (distance > config.maxAimDistance) {
        return false;
    }
    
    return true;
}

Vector3 Aimbot::GetTargetBone(const Player& player) {
    if (player.bones.empty()) {
        return player.position;
    }
    
    int boneIdx = min(config.targetBone, (int)player.bones.size() - 1);
    return player.bones[boneIdx].position;
}

void Aimbot::SmoothAim(const Vector3& targetPos) {
    const auto& localPlayer = esp->GetLocalPlayer();
    
    Vector3 angle = CalcAngle(localPlayer.position, targetPos);
    
    
    if (config.jitterEnabled || config.intentionalError) {
        ApplyHumanization(angle);
    }
    
    
    Vector3 currentAngle; 
    
    
    if (config.smoothEnabled) {
        angle.x = currentAngle.x + (angle.x - currentAngle.x) * config.smoothFactor;
        angle.y = currentAngle.y + (angle.y - currentAngle.y) * config.smoothFactor;
    }
    
    
    if (!config.silentAim) {
        
    }
}

void Aimbot::ApplyHumanization(Vector3& angle) {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    
    if (config.jitterEnabled) {
        std::uniform_real_distribution<float> jitter(-config.jitterAmount, config.jitterAmount);
        angle.x += jitter(gen);
        angle.y += jitter(gen);
    }
    
    if (config.intentionalError) {
        std::uniform_real_distribution<float> error(-config.errorAmount, config.errorAmount);
        angle.x += error(gen) * 0.1f;
        angle.y += error(gen) * 0.1f;
    }
}
