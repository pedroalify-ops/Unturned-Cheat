#include "config.hpp"
#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <cwctype>
#include <string>
#include <vector>

static std::wstring trim(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n' || s[a] == 0xFEFF)) ++a;
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) --b;
    return s.substr(a, b - a);
}
static bool parse_bool(const std::wstring& v) { return v == L"1" || v == L"true" || v == L"yes" || v == L"on"; }
static Rgba parse_rgba(const std::wstring& v, Rgba def) {
    float r=def.r,g=def.g,b=def.b,a=def.a;
    if (swscanf_s(v.c_str(), L"%f,%f,%f,%f", &r,&g,&b,&a) >= 3) {
        auto c=[](float x){ return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); };
        return {c(r),c(g),c(b),c(a)};
    }
    return def;
}
static std::string rgba_str(const Rgba& c) { char b[96]; snprintf(b,sizeof(b),"%.3f,%.3f,%.3f,%.3f",c.r,c.g,c.b,c.a); return b; }
static DWORD parse_vk(std::wstring v) {
    for (auto& c : v) c = static_cast<wchar_t>(towupper(c));
    if (v.empty() || v == L"0" || v == L"NONE" || v == L"NULL" || v == L"-") return 0;
    if (v.size() >= 2 && v[0] == L'F') { int n = _wtoi(v.c_str() + 1); if (n >= 1 && n <= 12) return VK_F1 + (n - 1); }
    if (v == L"INSERT") return VK_INSERT; if (v == L"DELETE") return VK_DELETE; if (v == L"HOME") return VK_HOME;
    if (v == L"END") return VK_END; if (v == L"PAUSE") return VK_PAUSE;
    if (v == L"MB4" || v == L"XBUTTON1" || v == L"MOUSE4") return VK_XBUTTON1;
    if (v == L"MB5" || v == L"XBUTTON2" || v == L"MOUSE5") return VK_XBUTTON2;
    if (v == L"MMB" || v == L"MBUTTON" || v == L"MOUSE3") return VK_MBUTTON;
    wchar_t* end = nullptr; unsigned long n = wcstoul(v.c_str(), &end, 0);
    if (end && *end == 0 && n < 0x100) return static_cast<DWORD>(n);
    return 0;
}
static std::string w2u8(const std::wstring& w) {
    if (w.empty()) return {}; int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {}; std::string s((size_t)n, '\0'); WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),s.data(),n,nullptr,nullptr); return s;
}
static std::wstring vk_name(DWORD vk) {
    if (!vk) return L"NONE";
    if (vk >= VK_F1 && vk <= VK_F12) { wchar_t b[8]{}; swprintf_s(b, L"F%u", (unsigned)(vk - VK_F1 + 1)); return b; }
    switch (vk) {
        case VK_INSERT: return L"INSERT"; case VK_DELETE: return L"DELETE"; case VK_HOME: return L"HOME"; case VK_END: return L"END";
        case VK_PAUSE: return L"PAUSE"; case VK_XBUTTON1: return L"MB4"; case VK_XBUTTON2: return L"MB5"; case VK_MBUTTON: return L"MMB";
        default: break;
    }
    wchar_t b[16]{}; swprintf_s(b, L"%u", (unsigned)vk); return b;
}

bool load_config(const std::wstring& path, Config& cfg) {
    FILE* f = nullptr; if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return false;
    char raw[1 << 16]; size_t got = fread(raw, 1, sizeof(raw) - 1, f); fclose(f); raw[got] = 0;
    std::wstring text; const char* p = raw;
    if (got >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, p, -1, nullptr, 0);
    if (wlen > 1) { text.resize((size_t)wlen); MultiByteToWideChar(CP_UTF8, 0, p, -1, text.data(), wlen); text.resize((size_t)wlen-1); }

    bool hasZombieBox=false,hasZombieHealth=false,hasZombieDistance=false,hasZombieSnapline=false;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t nl = text.find(L'\n', pos);
        std::wstring line = text.substr(pos, nl == std::wstring::npos ? std::wstring::npos : nl - pos);
        pos = (nl == std::wstring::npos) ? text.size() + 1 : nl + 1;
        line = trim(line);
        if (line.empty() || line[0] == L';' || line[0] == L'#' || line[0] == L'[') continue;
        size_t eq = line.find(L'='); if (eq == std::wstring::npos) continue;
        std::wstring k = trim(line.substr(0, eq)); std::wstring v = trim(line.substr(eq + 1));
        for (auto& c : k) c = (wchar_t)towlower(c);

        if(k==L"loot_categories") cfg.loot_categories=wcstoul(v.c_str(),nullptr,10)&4095u;
        else if(k==L"loot_filter_version") cfg.loot_filter_version=_wtoi(v.c_str());
        else if(k==L"show_skeleton") cfg.show_skeleton=parse_bool(v);
        else if(k==L"palette_version") cfg.palette_version=_wtoi(v.c_str());
        else if(k==L"show_spotify") cfg.show_spotify=parse_bool(v);
        else if(k==L"show_watermark") cfg.show_watermark=parse_bool(v);
        else if(k==L"spotify_x") cfg.spotify_x=(float)_wtof(v.c_str());
        else if(k==L"spotify_y") cfg.spotify_y=(float)_wtof(v.c_str());
        else if(k==L"watermark_x") cfg.watermark_x=(float)_wtof(v.c_str());
        else if(k==L"watermark_y") cfg.watermark_y=(float)_wtof(v.c_str());
        else if(k==L"aim_enabled") cfg.aim_enabled=parse_bool(v);
        else if(k==L"aim_humanize") cfg.aim_humanize=parse_bool(v);
        else if(k==L"aim_draw_fov") cfg.aim_draw_fov=parse_bool(v);
        else if(k==L"aim_invert_x") cfg.aim_invert_x=parse_bool(v);
        else if(k==L"aim_invert_y") cfg.aim_invert_y=parse_bool(v);
        else if(k==L"aim_key") cfg.aim_key=_wtoi(v.c_str());
        else if(k==L"aim_bone") cfg.aim_bone=_wtoi(v.c_str());
        else if(k==L"aim_priority") cfg.aim_priority=_wtoi(v.c_str());
        else if(k==L"aim_fov") cfg.aim_fov=(float)_wtof(v.c_str());
        else if(k==L"aim_distance") cfg.aim_distance=(float)_wtof(v.c_str());
        else if(k==L"aim_smooth_ms") cfg.aim_smooth_ms=(float)_wtof(v.c_str());
        else if(k==L"aim_acceleration") cfg.aim_acceleration=(float)_wtof(v.c_str());
        else if(k==L"aim_humanize_strength") cfg.aim_humanize_strength=(float)_wtof(v.c_str());
        else if(k==L"aim_speed") cfg.aim_speed=(float)_wtof(v.c_str());
        else if(k==L"aim_deadzone") cfg.aim_deadzone=(float)_wtof(v.c_str());
        else if(k==L"aim_reaction_ms") cfg.aim_reaction_ms=(float)_wtof(v.c_str());
        else if(k==L"aim_counts_x") cfg.aim_counts_x=(float)_wtof(v.c_str());
        else if(k==L"aim_counts_y") cfg.aim_counts_y=(float)_wtof(v.c_str());
        else if(k==L"aim_max_step") cfg.aim_max_step=(float)_wtof(v.c_str());
        else if(k==L"loot_color_weapons") cfg.loot_colors[0]=parse_rgba(v,cfg.loot_colors[0]);
        else if(k==L"loot_color_ammo") cfg.loot_colors[1]=parse_rgba(v,cfg.loot_colors[1]);
        else if(k==L"loot_color_food") cfg.loot_colors[2]=parse_rgba(v,cfg.loot_colors[2]);
        else if(k==L"loot_color_clothing") cfg.loot_colors[3]=parse_rgba(v,cfg.loot_colors[3]);
        else if(k==L"loot_color_tools") cfg.loot_colors[4]=parse_rgba(v,cfg.loot_colors[4]);
        else if(k==L"loot_color_medical") cfg.loot_colors[5]=parse_rgba(v,cfg.loot_colors[5]);
        else if(k==L"loot_color_building") cfg.loot_colors[6]=parse_rgba(v,cfg.loot_colors[6]);
        else if(k==L"loot_color_other") cfg.loot_colors[7]=parse_rgba(v,cfg.loot_colors[7]);
        else if(k==L"loot_color_accessories") cfg.loot_colors[8]=parse_rgba(v,cfg.loot_colors[8]);
        else if(k==L"loot_color_drinks") cfg.loot_colors[9]=parse_rgba(v,cfg.loot_colors[9]);
        else if(k==L"loot_color_backpacks") cfg.loot_colors[10]=parse_rgba(v,cfg.loot_colors[10]);
        else if(k==L"loot_color_seeds") cfg.loot_colors[11]=parse_rgba(v,cfg.loot_colors[11]);
        else if(k==L"aim_fov_shape") cfg.aim_fov_shape=_wtoi(v.c_str());
        else if(k==L"aim_rgb_direction") cfg.aim_rgb_direction=_wtoi(v.c_str());
        else if(k==L"aim_fov_rgb") cfg.aim_fov_rgb=parse_bool(v);
        else if(k==L"aim_rgb_speed") cfg.aim_rgb_speed=(float)_wtof(v.c_str());
        else if(k==L"aim_fov_color") cfg.aim_fov_color=parse_rgba(v,cfg.aim_fov_color);
        else if (k == L"show_players") cfg.show_players = parse_bool(v);
        else if (k == L"show_zombies") cfg.show_zombies = parse_bool(v);
        else if (k == L"show_vehicles") cfg.show_vehicles = parse_bool(v);
        else if (k == L"show_loot") cfg.show_loot = parse_bool(v);
        else if (k == L"show_names") cfg.show_names = parse_bool(v);
        else if (k == L"show_health") cfg.show_health = parse_bool(v);
        else if (k == L"show_distance") cfg.show_distance = parse_bool(v);
        else if (k == L"show_snapline") cfg.show_snapline = parse_bool(v);
        else if (k == L"show_box") cfg.show_box = parse_bool(v);
        else if (k == L"show_zombie_box") { cfg.show_zombie_box=parse_bool(v); hasZombieBox=true; }
        else if (k == L"show_zombie_health") { cfg.show_zombie_health=parse_bool(v); hasZombieHealth=true; }
        else if (k == L"show_zombie_distance") { cfg.show_zombie_distance=parse_bool(v); hasZombieDistance=true; }
        else if (k == L"show_zombie_snapline") { cfg.show_zombie_snapline=parse_bool(v); hasZombieSnapline=true; }
        else if (k == L"hide_unfocused") cfg.hide_unfocused = parse_bool(v);
        else if (k == L"show_debug") cfg.show_debug = parse_bool(v);
        else if (k == L"max_distance") { cfg.max_player_distance = (float)_wtof(v.c_str()); cfg.max_zombie_distance = cfg.max_player_distance; }
        else if (k == L"max_player_distance") cfg.max_player_distance = (float)_wtof(v.c_str());
        else if (k == L"max_zombie_distance") cfg.max_zombie_distance = (float)_wtof(v.c_str());
        else if (k == L"max_vehicle_distance") cfg.max_vehicle_distance = (float)_wtof(v.c_str());
        else if (k == L"max_loot_distance") cfg.max_loot_distance = (float)_wtof(v.c_str());
        else if (k == L"fov_override") cfg.fov_override = (float)_wtof(v.c_str());
        else if (k == L"font_size") cfg.font_size = _wtoi(v.c_str());
        else if (k == L"box_thickness") cfg.box_thickness = (float)_wtof(v.c_str());
        else if (k == L"snapline_thickness") cfg.snapline_thickness = (float)_wtof(v.c_str());
        else if (k == L"col_player") cfg.col_player = parse_rgba(v, cfg.col_player);
        else if (k == L"col_admin") cfg.col_admin = parse_rgba(v, cfg.col_admin);
        else if (k == L"col_zombie") cfg.col_zombie = parse_rgba(v, cfg.col_zombie);
        else if (k == L"col_vehicle") cfg.col_vehicle = parse_rgba(v, cfg.col_vehicle);
        else if (k == L"col_loot") cfg.col_loot = parse_rgba(v, cfg.col_loot);
        else if (k == L"col_text") cfg.col_text = parse_rgba(v, cfg.col_text);
        else if (k == L"toggle_key") cfg.toggle_key = parse_vk(v);
        else if (k == L"service_name") cfg.service_name = v;
        else if (k == L"keep_installed") cfg.keep_installed = parse_bool(v);
        else if (k == L"driver_path") cfg.driver_path = v;
        else if (k == L"misc_fullbright") cfg.misc_fullbright = parse_bool(v);
        else if (k == L"misc_no_fog") cfg.misc_no_fog = parse_bool(v);
        else if (k == L"misc_no_rain") cfg.misc_no_rain = parse_bool(v);
        else if (k == L"misc_no_shake") cfg.misc_no_shake = parse_bool(v);
        else if (k == L"misc_fov_enabled") cfg.misc_fov_enabled = parse_bool(v);
        else if (k == L"misc_fov") cfg.misc_fov = (float)_wtof(v.c_str());
        else if (k == L"misc_third_person") cfg.misc_third_person = parse_bool(v);
        else if (k == L"misc_inf_stamina") cfg.misc_inf_stamina = parse_bool(v);
        else if (k == L"misc_inf_oxygen") cfg.misc_inf_oxygen = parse_bool(v);
        else if (k == L"move_noclip") cfg.move_noclip = parse_bool(v);
        else if (k == L"move_fly") cfg.move_fly = parse_bool(v);
        else if (k == L"move_speed") cfg.move_speed = parse_bool(v);
        else if (k == L"move_speed_mult") cfg.move_speed_mult = (float)_wtof(v.c_str());
        else if (k == L"key_noclip") cfg.key_noclip = parse_vk(v);
        else if (k == L"key_fly") cfg.key_fly = parse_vk(v);
        else if (k == L"key_speed") cfg.key_speed = parse_vk(v);

    }
    if(!hasZombieBox) cfg.show_zombie_box=cfg.show_box;
    if(!hasZombieHealth) cfg.show_zombie_health=cfg.show_health;
    if(!hasZombieDistance) cfg.show_zombie_distance=cfg.show_distance;
    if(!hasZombieSnapline) cfg.show_zombie_snapline=cfg.show_snapline;
    auto clampf=[](float& x,float a,float b){ if(x<a)x=a; if(x>b)x=b; };
    clampf(cfg.max_player_distance,10,5000); clampf(cfg.max_zombie_distance,10,5000);
    clampf(cfg.max_vehicle_distance,10,5000); clampf(cfg.max_loot_distance,5,2000);
    clampf(cfg.box_thickness,0.5f,6.0f); clampf(cfg.snapline_thickness,0.5f,6.0f);
    if (cfg.font_size < 10) cfg.font_size = 10; if (cfg.font_size > 32) cfg.font_size = 32;
    if(cfg.loot_filter_version<2) {
        if(cfg.loot_categories&(1u<<1)) cfg.loot_categories|=1u<<8;
        if(cfg.loot_categories&(1u<<2)) cfg.loot_categories|=(1u<<9)|(1u<<11);
        if(cfg.loot_categories&(1u<<3)) cfg.loot_categories|=1u<<10;
        cfg.loot_filter_version=2;
    }
    if(cfg.palette_version<1) {
        const Rgba purple{.67f,.43f,1.f,1.f};
        cfg.col_player=cfg.col_admin=cfg.col_zombie=cfg.col_vehicle=cfg.col_loot=cfg.col_text=purple;
        cfg.palette_version=1;
    }
    clampf(cfg.misc_fov,40,170); clampf(cfg.move_speed_mult,0.1f,20.f);
    if (cfg.service_name.empty()) cfg.service_name = L"KprlMem";
    return true;
}

bool save_config(const std::wstring& path, const Config& cfg) {
    FILE* f = nullptr; if (_wfopen_s(&f, path.c_str(), L"wb") != 0 || !f) return false;
    std::string out; char buf[1024]{};
    auto add = [&](const char* fmt, ...) { va_list ap; va_start(ap, fmt); vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, ap); va_end(ap); out += buf; };
    auto bv = [](bool v){ return v?1:0; };
    add("; UnturnedESP config\n[esp]\n");
    add("loot_categories=%u\nloot_filter_version=2\n",cfg.loot_categories);
    add("show_skeleton=%d\npalette_version=1\n",bv(cfg.show_skeleton));
    add("show_players=%d\n",bv(cfg.show_players)); add("show_zombies=%d\n",bv(cfg.show_zombies));
    add("show_vehicles=%d\n",bv(cfg.show_vehicles)); add("show_loot=%d\n",bv(cfg.show_loot));
    add("show_names=%d\n",bv(cfg.show_names)); add("show_health=%d\n",bv(cfg.show_health));
    add("show_distance=%d\n",bv(cfg.show_distance)); add("show_snapline=%d\n",bv(cfg.show_snapline));
    add("show_zombie_box=%d\nshow_zombie_health=%d\nshow_zombie_distance=%d\nshow_zombie_snapline=%d\n",
        bv(cfg.show_zombie_box),bv(cfg.show_zombie_health),bv(cfg.show_zombie_distance),bv(cfg.show_zombie_snapline));
    add("show_box=%d\n",bv(cfg.show_box)); add("hide_unfocused=%d\n",bv(cfg.hide_unfocused)); add("show_debug=%d\n",bv(cfg.show_debug));
    add("max_player_distance=%.2f\n",cfg.max_player_distance); add("max_zombie_distance=%.2f\n",cfg.max_zombie_distance);
    add("max_vehicle_distance=%.2f\n",cfg.max_vehicle_distance); add("max_loot_distance=%.2f\n",cfg.max_loot_distance);
    add("fov_override=%.2f\n",cfg.fov_override); add("font_size=%d\n",cfg.font_size);
    add("box_thickness=%.2f\n",cfg.box_thickness); add("snapline_thickness=%.2f\n",cfg.snapline_thickness);
    add("col_player=%s\n",rgba_str(cfg.col_player).c_str()); add("col_admin=%s\n",rgba_str(cfg.col_admin).c_str());
    add("col_zombie=%s\n",rgba_str(cfg.col_zombie).c_str()); add("col_vehicle=%s\n",rgba_str(cfg.col_vehicle).c_str());
    add("col_loot=%s\n",rgba_str(cfg.col_loot).c_str()); add("col_text=%s\n",rgba_str(cfg.col_text).c_str());
    add("toggle_key=%s\n", w2u8(vk_name(cfg.toggle_key)).c_str());
    add("\n[widgets]\nshow_spotify=%d\nshow_watermark=%d\n",bv(cfg.show_spotify),bv(cfg.show_watermark));
    add("spotify_x=%.1f\nspotify_y=%.1f\nwatermark_x=%.1f\nwatermark_y=%.1f\n",cfg.spotify_x,cfg.spotify_y,cfg.watermark_x,cfg.watermark_y);
    add("loot_color_weapons=%s\n",rgba_str(cfg.loot_colors[0]).c_str());
    add("loot_color_ammo=%s\n",rgba_str(cfg.loot_colors[1]).c_str());
    add("loot_color_food=%s\n",rgba_str(cfg.loot_colors[2]).c_str());
    add("loot_color_clothing=%s\n",rgba_str(cfg.loot_colors[3]).c_str());
    add("loot_color_tools=%s\n",rgba_str(cfg.loot_colors[4]).c_str());
    add("loot_color_medical=%s\n",rgba_str(cfg.loot_colors[5]).c_str());
    add("loot_color_building=%s\n",rgba_str(cfg.loot_colors[6]).c_str());
    add("loot_color_other=%s\n",rgba_str(cfg.loot_colors[7]).c_str());
    add("loot_color_accessories=%s\n",rgba_str(cfg.loot_colors[8]).c_str());
    add("loot_color_drinks=%s\n",rgba_str(cfg.loot_colors[9]).c_str());
    add("loot_color_backpacks=%s\n",rgba_str(cfg.loot_colors[10]).c_str());
    add("loot_color_seeds=%s\n",rgba_str(cfg.loot_colors[11]).c_str());
    add("\n[aim_assist]\n");
    add("aim_rgb_direction=%d\n",cfg.aim_rgb_direction);
    add("aim_fov_shape=%d\naim_fov_rgb=%d\naim_rgb_speed=%.4f\naim_fov_color=%s\n",cfg.aim_fov_shape,bv(cfg.aim_fov_rgb),cfg.aim_rgb_speed,rgba_str(cfg.aim_fov_color).c_str());
    add("aim_enabled=%d\n",bv(cfg.aim_enabled));
    add("aim_humanize=%d\n",bv(cfg.aim_humanize));
    add("aim_draw_fov=%d\n",bv(cfg.aim_draw_fov));
    add("aim_invert_x=%d\n",bv(cfg.aim_invert_x));
    add("aim_invert_y=%d\n",bv(cfg.aim_invert_y));
    add("aim_key=%d\n",cfg.aim_key);
    add("aim_bone=%d\n",cfg.aim_bone);
    add("aim_priority=%d\n",cfg.aim_priority);
    add("aim_fov=%.4f\n",cfg.aim_fov);
    add("aim_distance=%.4f\n",cfg.aim_distance);
    add("aim_smooth_ms=%.4f\n",cfg.aim_smooth_ms);
    add("aim_acceleration=%.4f\n",cfg.aim_acceleration);
    add("aim_humanize_strength=%.4f\n",cfg.aim_humanize_strength);
    add("aim_speed=%.4f\n",cfg.aim_speed);
    add("aim_deadzone=%.4f\n",cfg.aim_deadzone);
    add("aim_reaction_ms=%.4f\n",cfg.aim_reaction_ms);
    add("aim_counts_x=%.4f\n",cfg.aim_counts_x);
    add("aim_counts_y=%.4f\n",cfg.aim_counts_y);
    add("aim_max_step=%.4f\n",cfg.aim_max_step);
    add("\n[misc]\n");
    add("misc_fullbright=%d\n",bv(cfg.misc_fullbright));
    add("misc_no_fog=%d\n",bv(cfg.misc_no_fog));
    add("misc_no_rain=%d\n",bv(cfg.misc_no_rain));
    add("misc_no_shake=%d\n",bv(cfg.misc_no_shake));
    add("misc_fov_enabled=%d\n",bv(cfg.misc_fov_enabled));
    add("misc_fov=%.2f\n",cfg.misc_fov);
    add("misc_third_person=%d\n",bv(cfg.misc_third_person));
    add("misc_inf_stamina=%d\n",bv(cfg.misc_inf_stamina));
    add("misc_inf_oxygen=%d\n",bv(cfg.misc_inf_oxygen));
    add("move_noclip=%d\n",bv(cfg.move_noclip));
    add("move_fly=%d\n",bv(cfg.move_fly));
    add("move_speed=%d\n",bv(cfg.move_speed));
    add("move_speed_mult=%.2f\n",cfg.move_speed_mult);
    add("key_noclip=%s\n", w2u8(vk_name(cfg.key_noclip)).c_str());
    add("key_fly=%s\n", w2u8(vk_name(cfg.key_fly)).c_str());
    add("key_speed=%s\n", w2u8(vk_name(cfg.key_speed)).c_str());
    add("\n[driver]\n"); add("service_name=%s\n", w2u8(cfg.service_name).c_str()); add("keep_installed=%d\n", bv(cfg.keep_installed)); add("driver_path=%s\n", w2u8(cfg.driver_path).c_str());
    const size_t wrote = fwrite(out.data(), 1, out.size(), f); fclose(f); return wrote == out.size();
}
