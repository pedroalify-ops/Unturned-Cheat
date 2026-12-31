#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>

struct Rgba { float r=1,g=1,b=1,a=1; };

struct Config {
    
    bool show_players = true;
    bool show_zombies = true;
    bool show_vehicles = true;
    bool show_loot = false;
    bool show_names = true;
    bool show_health = true;
    bool show_distance = true;
    bool show_snapline = false;
    bool show_box = true;
    bool show_skeleton = false;
    bool show_zombie_box = true;
    bool show_zombie_health = true;
    bool show_zombie_distance = true;
    bool show_zombie_snapline = false;
    bool hide_unfocused = false;
    bool show_debug = false;

    
    float max_player_distance = 800.0f;
    float max_zombie_distance = 500.0f;
    float max_vehicle_distance = 1200.0f;
    float max_loot_distance = 120.0f;
    float fov_override = 0.0f; 

    
    int font_size = 15;
    float box_thickness = 1.5f;
    float snapline_thickness = 1.0f;

    
    Rgba col_player{0.67f,0.43f,1.00f,1.0f};
    Rgba col_admin{0.67f,0.43f,1.00f,1.0f};
    Rgba col_zombie{0.67f,0.43f,1.00f,1.0f};
    Rgba col_vehicle{0.67f,0.43f,1.00f,1.0f};
    Rgba col_loot{0.67f,0.43f,1.00f,1.0f};
    Rgba col_text{0.67f,0.43f,1.00f,1.0f};

    DWORD toggle_key = 0; 

    
    std::wstring service_name = L"KprlMem";
    bool keep_installed = false;
    std::wstring driver_path;      
    bool show_spotify=false;
    bool show_watermark=false;
    float spotify_x=810.f,spotify_y=56.f;
    float watermark_x=16.f,watermark_y=14.f;
    int palette_version=0;
    unsigned loot_categories=4095;
    int loot_filter_version=0;
    bool aim_enabled=false,aim_humanize=true,aim_draw_fov=false,aim_invert_x=false,aim_invert_y=false;
    int aim_key=VK_RBUTTON,aim_bone=0,aim_priority=0;
    float aim_fov=3.f,aim_distance=150.f,aim_smooth_ms=300.f,aim_acceleration=.7f;
    float aim_humanize_strength=.25f,aim_speed=25.f,aim_deadzone=.08f,aim_reaction_ms=100.f;
    float aim_counts_x=20.f,aim_counts_y=20.f,aim_max_step=6.f;
    int aim_fov_shape=0,aim_rgb_direction=0;
    bool aim_fov_rgb=false;
    float aim_rgb_speed=.25f;
    Rgba aim_fov_color{.67f,.43f,1.f,1.f};
    Rgba loot_colors[12]{
        { .95f,.68f,.39f,1 },{ .91f,.82f,.44f,1 },{ .49f,.86f,.55f,1 },
        { .49f,.72f,.95f,1 },{ .39f,.82f,.75f,1 },{ .94f,.50f,.53f,1 },
        { .70f,.75f,.81f,1 },{ .82f,.82f,.86f,1 },{ .84f,.78f,.50f,1 },
        { .42f,.81f,.93f,1 },{ .83f,.62f,.46f,1 },{ .72f,.84f,.49f,1 }
    };

    
    bool misc_fullbright = false;
    bool misc_no_fog = false;
    bool misc_no_rain = false;
    bool misc_no_shake = false;
    bool misc_fov_enabled = false;
    float misc_fov = 90.0f;
    bool misc_third_person = false;
    bool misc_inf_stamina = false;
    bool misc_inf_oxygen = false;

    
    bool move_noclip = false;
    bool move_fly = false;
    bool move_speed = false;
    float move_speed_mult = 2.5f;
    DWORD key_noclip = 0;
    DWORD key_fly = 0;
    DWORD key_speed = 0;
};

bool load_config(const std::wstring& path, Config& cfg);
bool save_config(const std::wstring& path, const Config& cfg);
