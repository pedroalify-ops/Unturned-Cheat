#include "../include/esp.h"
#include "../include/offsets.h"
#include <algorithm>

ESP::ESP(Overlay* _overlay, DriverInterface* _driver) 
    : overlay(_overlay), driver(_driver) {}

void ESP::Update() {
    ReadPlayers();
    ReadEntities();
    ReadViewMatrix();
}

void ESP::ReadPlayers() {
    players.clear();
    
    
    uintptr_t localPlayerAddr = 0;
    
    
    
    
    
    
    
    Player dummy;
    dummy.address = 0x12345678;
    dummy.position = Vector3(100, 50, 100);
    dummy.health = 75.0f;
    dummy.maxHealth = 100.0f;
    dummy.isAlive = true;
    strcpy_s(dummy.name, "TestPlayer");
    dummy.team = 1;
    dummy.isLocal = false;
    
    players.push_back(dummy);
}

void ESP::ReadEntities() {
    entities.clear();
    
}

void ESP::ReadViewMatrix() {
    
}

void ESP::Render() {
    if (!config.playerESPEnabled) {
        return;
    }
    
    
    if (config.drawFOVCircle) {
        Vector2 center(overlay->GetScreenWidth() / 2.0f, overlay->GetScreenHeight() / 2.0f);
        overlay->DrawCircle(center, config.fovRadius, Color::White(), 64, 1.0f);
    }
    
    
    for (const auto& player : players) {
        if (!player.isValid()) continue;
        if (config.hideDead && !player.isAlive) continue;
        if (config.hideAllies && player.team == localPlayer.team) continue;
        
        DrawPlayerESP(player);
    }
    
    
    if (config.lootESPEnabled) {
        for (const auto& entity : entities) {
            DrawEntityESP(entity);
        }
    }
}

void ESP::DrawPlayerESP(const Player& player) {
    Vector2 screenPos;
    if (!WorldToScreen(player.position, screenPos, viewMatrix, 
                      overlay->GetScreenWidth(), overlay->GetScreenHeight())) {
        return;
    }
    
    Color color = GetPlayerColor(player);
    
    
    if (config.box2D) {
        Vector2 topLeft(screenPos.x - 25, screenPos.y - 50);
        Vector2 bottomRight(screenPos.x + 25, screenPos.y + 50);
        overlay->DrawBox(topLeft, bottomRight, color, 2.0f);
    }
    
    
    if (config.healthBar) {
        Vector2 barPos(screenPos.x + 30, screenPos.y - 50);
        overlay->DrawHealthBar(barPos, player.health, player.maxHealth, 5, 100);
    }
    
    
    if (config.nameDistance) {
        float dist = player.position.Distance(localPlayer.position);
        char text[128];
        sprintf_s(text, "%s [%.0fm]", player.name, dist);
        overlay->DrawText(Vector2(screenPos.x, screenPos.y - 60), text, color, 12.0f);
    }
    
    
    if (config.lineESP) {
        Vector2 center(overlay->GetScreenWidth() / 2.0f, overlay->GetScreenHeight());
        overlay->DrawLine(center, screenPos, color, 1.0f);
    }
}

void ESP::DrawEntityESP(const Entity& entity) {
    
}

Color ESP::GetPlayerColor(const Player& player) {
    if (player.isLocal) return config.localColor;
    if (player.team == 1) return config.team1Color;
    if (player.team == 2) return config.team2Color;
    return config.npcColor;
}

Color ESP::GetRarityColor(ItemRarity rarity) {
    switch (rarity) {
        case ItemRarity::COMMON: return Color::White();
        case ItemRarity::UNCOMMON: return Color::Green();
        case ItemRarity::RARE: return Color::Blue();
        case ItemRarity::EPIC: return Color::Purple();
        case ItemRarity::LEGENDARY: return Color::Orange();
        case ItemRarity::MYTHIC: return Color::Gold();
        default: return Color::White();
    }
}
