#pragma once
#include "overlay.h"
#include "game_structs.h"
#include "driver_interface.h"
#include <vector>

struct ESPConfig {
    
    bool playerESPEnabled = true;
    bool box2D = true;
    bool box3D = false;
    bool lineESP = true;
    bool skeletonESP = true;
    bool healthBar = true;
    bool nameDistance = true;
    bool teamColors = true;
    bool hideAllies = false;
    bool hideNPCs = false;
    bool hideDead = true;
    float maxDistance = 200.0f;
    
    
    bool lootESPEnabled = true;
    int minRarity = 0; 
    bool showStackSize = true;
    float lootMaxDistance = 100.0f;
    
    
    bool vehicleESPEnabled = true;
    bool chestESPEnabled = true;
    bool animalESPEnabled = false;
    
    
    Color team1Color = Color::Blue();
    Color team2Color = Color::Red();
    Color npcColor = Color::Gray();
    Color localColor = Color::White();
    
    
    bool drawFOVCircle = true;
    float fovRadius = 100.0f;
};

class ESP {
private:
    Overlay* overlay;
    DriverInterface* driver;
    ESPConfig config;
    
    std::vector<Player> players;
    std::vector<Entity> entities;
    ViewMatrix viewMatrix;
    Player localPlayer;
    
    void ReadPlayers();
    void ReadEntities();
    void ReadViewMatrix();
    
    void DrawPlayerESP(const Player& player);
    void DrawEntityESP(const Entity& entity);
    
    Color GetRarityColor(ItemRarity rarity);
    Color GetPlayerColor(const Player& player);
    
public:
    ESP(Overlay* _overlay, DriverInterface* _driver);
    
    void Update();
    void Render();
    
    ESPConfig& GetConfig() { return config; }
    const std::vector<Player>& GetPlayers() const { return players; }
    const Player& GetLocalPlayer() const { return localPlayer; }
    const ViewMatrix& GetViewMatrix() const { return viewMatrix; }
};
