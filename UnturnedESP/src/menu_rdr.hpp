#pragma once
#include "config.hpp"
#include "item_catalog.hpp"
#include "rdr/FontAwesome.h"
#include "Spotify.h"
#include <cstdio>
#include <algorithm>
#include <cmath>
#include "rdr/Renderer.h"
#include "rdr/Ui.h"

class OverlayMenu {
public:
    rdr::Renderer renderer;
    rdr::Input input;
    rdr::ui::Context ui;
    RECT bounds{};
    int tab=0;
    const char* aimState="Desligado";
    const char* aimLastState="Sem teste";
    bool positionsDirty=false;
    const rdr::Font* bodyFont=nullptr;
    SpotifyController spotify;
    bool spotifyStarted=false;
    float frameDt=1.f/60.f;
    float fps=60.f;
    bool initialize(ID3D11Device* device,ID3D11DeviceContext* context) {
        if(!renderer.Initialize(device,context)) return false;
        rdr::FontConfig body; body.face=L"Verdana"; body.pixelHeight=14; body.antialiased=true;
        auto* font=renderer.Fonts().AddFont(body); bodyFont=font;
        rdr::FontConfig title=body; title.weight=600;
        auto* bold=renderer.Fonts().AddFont(title);
        ui.SetFonts(font,bold);
        rdr::FontConfig icons;icons.face=rdr::fa::kFamilyName;icons.pixelHeight=14;icons.weight=900;
        icons.ranges={{0xF000,0xF8FF}};
        auto* iconFont=renderer.Fonts().AddFontFromMemory(rdr::fa::kSolidTtf,rdr::fa::kSolidTtfSize,icons);
        ui.SetIconFont(iconFont);
        return renderer.BuildFonts();
    }
    bool color(const char* label,Rgba& value) {
        auto c=rdr::Color::FromFloat(value.r,value.g,value.b,value.a);
        if(!ui.ColorEdit(label,&c,true)) return false;
        value={c.R()/255.f,c.G()/255.f,c.B()/255.f,c.A()/255.f}; return true;
    }
    void spotify_widget(bool allowMove,Config& cfg) {

    bool spOpen = true;
    const uint32_t spFlags = rdr::ui::Window_NoResize | rdr::ui::Window_NoCloseButton |
                             (allowMove ? rdr::ui::Window_None : rdr::ui::Window_NoMove);
    const float maxX=std::max(0.f,renderer.DisplaySize().x-268.f);
    const float maxY=std::max(0.f,renderer.DisplaySize().y-174.f);
    if (!ui.Begin("Spotify", &spOpen, {std::clamp(cfg.spotify_x,0.f,maxX),std::clamp(cfg.spotify_y,0.f,maxY)}, {268.0f,174.0f},spFlags)) return;
    const auto contentOrigin=ui.GetCursorPos(); const auto& style=ui.GetStyle();
    const float x=contentOrigin.x-style.windowPadding.x;
    const float y=contentOrigin.y-style.titleHeight-style.windowPadding.y;
    if(std::fabs(x-cfg.spotify_x)>.5f || std::fabs(y-cfg.spotify_y)>.5f) {
        cfg.spotify_x=x;cfg.spotify_y=y; positionsDirty=true;
    }

    rdr::DrawList* dl = ui.GetWindowDrawList();
    const rdr::Vec2 topPos = ui.GetCursorPos();
    const float coverSize = 44.0f;
    const rdr::Vec2 covMin = topPos;
    const rdr::Vec2 covMax{covMin.x + coverSize, covMin.y + coverSize};

    if (ID3D11ShaderResourceView* cover = spotify.CoverSRV(renderer.Device())) {
        const float aspect = spotify.CoverAspect();
        rdr::Vec2 uv0{0.0f, 0.0f}, uv1{1.0f, 1.0f};
        if (aspect > 1.01f) {
            const float margin = 0.5f * (1.0f - 1.0f / aspect);
            uv0.x = margin;
            uv1.x = 1.0f - margin;
        } else if (aspect < 0.99f && aspect > 0.1f) {
            const float margin = 0.5f * (1.0f - aspect);
            uv0.y = margin;
            uv1.y = 1.0f - margin;
        }
        dl->AddImage(cover, covMin, covMax, uv0, uv1);
    } else {
        dl->AddRectFilled(covMin, covMax, rdr::Color(26, 26, 34, 255), 4.0f);
        dl->AddCircle(covMin + rdr::Vec2{coverSize * 0.5f, coverSize * 0.5f}, 10.0f,
                      ui.GetStyle().accent.MulAlpha(0.6f), 20, 1.4f);
    }
    dl->AddRect(covMin, covMax, ui.GetStyle().border, 4.0f);

    const float textX = covMax.x + 10.0f;
    const float textMaxX = topPos.x + ui.AvailableWidth();
    dl->PushClipRect(rdr::Rect(textX, covMin.y, textMaxX, covMax.y));
    if (!spotify.IsRunning()) {
        dl->AddText(bodyFont, {textX, covMin.y + 6.0f}, ui.GetStyle().textDisabled, "Spotify not running");

    } else {
        const std::string& title = spotify.Title();
        const std::string& artist = spotify.Artist();
        dl->AddText(bodyFont, {textX, covMin.y + 5.0f}, ui.GetStyle().text,
                    title.empty() ? (spotify.IsPlaying() ? "Playing" : "Paused") : title);
        dl->AddText(bodyFont, {textX, covMin.y + 23.0f}, ui.GetStyle().textDisabled,
                    artist.empty() ? (spotify.IsPlaying() ? "Spotify" : "Paused") : artist);
    }
    dl->PopClipRect();

    ui.SetCursorPos({topPos.x, covMax.y + 8.0f});

    const double posS = spotify.PositionSec();
    const double durS = spotify.DurationSec();
    const float frac = durS > 0.5 ? static_cast<float>(posS / durS) : 0.0f;
    float newFrac = frac;
    if (ui.SeekBar("##sp_seek", frac, &newFrac, 4.0f) && durS > 0.5) {
        spotify.SeekSeconds(static_cast<double>(newFrac) * durS);
    }

    char posBuf[16], durBuf[16];
    std::snprintf(posBuf, sizeof(posBuf), "%02d:%02d", static_cast<int>(posS) / 60, static_cast<int>(posS) % 60);
    std::snprintf(durBuf, sizeof(durBuf), "%02d:%02d", static_cast<int>(durS) / 60, static_cast<int>(durS) % 60);
    ui.StatusRow(posBuf, durBuf, ui.GetStyle().textDisabled);

    const float btnW = (ui.AvailableWidth() - 18.0f) * 0.25f;
    if (ui.IconButton("##sp_prev", rdr::ui::MediaIcon::Prev, {btnW, 22.0f})) spotify.Previous();
    ui.SameLine(6.0f);
    if (ui.IconButton("##sp_play", spotify.IsPlaying() ? rdr::ui::MediaIcon::Pause : rdr::ui::MediaIcon::Play, {btnW, 22.0f})) {
        spotify.PlayPause();
    }
    ui.SameLine(6.0f);
    if (ui.IconButton("##sp_next", rdr::ui::MediaIcon::Next, {btnW, 22.0f})) spotify.Next();
    ui.SameLine(6.0f);
    float vol01 = spotify.Volume();
    bool toggledMute = false;
    if (ui.VolumeFlyout("##sp_vol", spotify.Muted(), &vol01, &toggledMute, {btnW, 22.0f})) {
        spotify.SetVolume(vol01);
    }
    if (toggledMute) spotify.ToggleMute();
    ui.End();

    }
    bool widgets(bool menuOpen,Config& cfg) {
        if(cfg.show_spotify) {
            if(!spotifyStarted) {spotify.Start(); spotifyStarted=true;}
            spotify.Update(frameDt); spotify_widget(menuOpen,cfg);
        } else if(spotifyStarted) {spotify.Stop();spotifyStarted=false;}
        fps+=(1.f/std::max(.001f,frameDt)-fps)*.08f;
        if(cfg.show_watermark) {
            char hud[96]{}; snprintf(hud,sizeof(hud),"Unturned  |  %.0f FPS  |  Del",fps);
            rdr::Vec2 pos{cfg.watermark_x,cfg.watermark_y};
            ui.Watermark("Lucid",hud,pos,&pos,menuOpen);
            if(std::fabs(pos.x-cfg.watermark_x)>.5f || std::fabs(pos.y-cfg.watermark_y)>.5f) {
                cfg.watermark_x=pos.x; cfg.watermark_y=pos.y; positionsDirty=true;
            }
        }
        if(positionsDirty && (!menuOpen || input.MouseReleased(0))) {positionsDirty=false;return true;}
        return false;
    }
    bool loot_toggle(const char* label,item_catalog::Category category,Config& cfg) {
        const unsigned bit=item_catalog::category_bit(category);
        bool enabled=cfg.show_loot && (cfg.loot_categories&bit)!=0;
        if(!ui.Checkbox(label,&enabled)) return false;
        if(!cfg.show_loot) cfg.loot_categories=0;
        if(enabled) cfg.loot_categories|=bit; else cfg.loot_categories&=~bit;
        cfg.show_loot=cfg.loot_categories!=0;return true;
    }
    bool contents(Config& cfg,bool& open,bool) {
        bool changed=false;
        constexpr float windowHeight=470.f;
        if(!ui.Begin("Unturned",&open,{48,56},{740,windowHeight},rdr::ui::Window_NoResize)) return false;
        auto origin=ui.GetCursorPos(); const auto& style=ui.GetStyle();
        origin.x-=style.windowPadding.x; origin.y-=style.titleHeight+style.windowPadding.y;
        bounds={LONG(origin.x),LONG(origin.y),LONG(origin.x+740),LONG(origin.y+windowHeight)};
        const char* tabs[]{"Aimbot","Jogadores","Mundo","Misc","Cores","Ajustes"};
        const rdr::ui::TabIcon icons[]{rdr::ui::TabIcon::Aim,rdr::ui::TabIcon::Players,rdr::ui::TabIcon::World,rdr::ui::TabIcon::Settings,rdr::ui::TabIcon::Palette,rdr::ui::TabIcon::Settings};
        ui.TabBarVertical("##navigation",tabs,6,&tab,122,0,icons); ui.SameLine();
        const float column=(ui.AvailableWidth()-style.itemSpacing.x)*.5f;
        if(tab==1) {
            ui.BeginChild("Jogadores",{column,0});
            changed|=ui.Checkbox("Ativar jogadores",&cfg.show_players);
            changed|=ui.Checkbox("Nomes",&cfg.show_names);
            changed|=ui.Checkbox("Vida",&cfg.show_health);
            changed|=ui.Checkbox("Distancia",&cfg.show_distance);
            changed|=ui.Checkbox("Caixas",&cfg.show_box);
            changed|=ui.Checkbox("Skeleton",&cfg.show_skeleton);
            changed|=ui.Checkbox("Linhas",&cfg.show_snapline);
            ui.Spacing(); changed|=ui.SliderFloat("Alcance",&cfg.max_player_distance,50,3000,"%.0f m");
            ui.EndChild(); ui.SameLine();
            ui.BeginChild("Zumbis",{column,0});
            changed|=ui.Checkbox("Ativar zumbis",&cfg.show_zombies);
            changed|=ui.Checkbox("Vida",&cfg.show_zombie_health);
            changed|=ui.Checkbox("Distancia",&cfg.show_zombie_distance);
            changed|=ui.Checkbox("Caixas",&cfg.show_zombie_box);
            changed|=ui.Checkbox("Linhas",&cfg.show_zombie_snapline);
            ui.Spacing();
            changed|=ui.SliderFloat("Alcance zumbis",&cfg.max_zombie_distance,50,2000,"%.0f m");
            ui.EndChild();
        } else if(tab==2) {
            ui.BeginChild("Itens",{column,0});
            changed|=loot_toggle("Armas",item_catalog::Category::Weapons,cfg);
            changed|=loot_toggle("Municao",item_catalog::Category::Ammo,cfg);
            changed|=loot_toggle("Acessorios",item_catalog::Category::Accessories,cfg);
            changed|=loot_toggle("Comida",item_catalog::Category::Food,cfg);
            changed|=loot_toggle("Bebidas",item_catalog::Category::Drinks,cfg);
            changed|=loot_toggle("Medicamentos",item_catalog::Category::Medical,cfg);
            changed|=ui.SliderFloat("Alcance itens",&cfg.max_loot_distance,10,500,"%.0f m");
            ui.EndChild(); ui.SameLine();
            ui.BeginChild("Equipamentos",{column,0});
            changed|=loot_toggle("Roupas",item_catalog::Category::Clothing,cfg);
            changed|=loot_toggle("Mochilas",item_catalog::Category::Backpacks,cfg);
            changed|=loot_toggle("Ferramentas",item_catalog::Category::Tools,cfg);
            changed|=loot_toggle("Construcoes",item_catalog::Category::Building,cfg);
            changed|=loot_toggle("Sementes",item_catalog::Category::Seeds,cfg);
            changed|=loot_toggle("Outros",item_catalog::Category::Other,cfg);
            ui.Spacing(); ui.Section("Veiculos");
            changed|=ui.Checkbox("Ativar veiculos",&cfg.show_vehicles);
            changed|=ui.SliderFloat("Alcance veiculos",&cfg.max_vehicle_distance,50,5000,"%.0f m"); ui.EndChild();
        } else if(tab==4) {
            ui.BeginChild("Personagens",{column,0});
            changed|=color("Jogador",cfg.col_player); changed|=color("Administrador",cfg.col_admin);
            changed|=color("Zumbi",cfg.col_zombie); ui.EndChild(); ui.SameLine();
            ui.BeginChild("Mundo",{column,0});
            changed|=color("Veiculo",cfg.col_vehicle);
            changed|=color("Texto",cfg.col_text);
            ui.Spacing();ui.Section("Itens");
            const char* categories[]{"Armas","Municao","Comida","Roupas","Ferramentas","Medicamentos","Construcoes","Outros","Acessorios","Bebidas","Mochilas","Sementes"};
            for(int i=0;i<12;i++) changed|=color(categories[i],cfg.loot_colors[i]);
            ui.EndChild();
        } else if(tab==3) {
            ui.BeginChild("Visual local",{column,0});
            ui.Section("Visual");
            changed|=ui.Checkbox("Fullbright",&cfg.misc_fullbright);
            changed|=ui.Checkbox("Sem nevoa",&cfg.misc_no_fog);
            changed|=ui.Checkbox("Sem chuva",&cfg.misc_no_rain);
            changed|=ui.Checkbox("Sem tremida",&cfg.misc_no_shake);
            changed|=ui.Checkbox("FOV custom",&cfg.misc_fov_enabled);
            changed|=ui.SliderFloat("FOV",&cfg.misc_fov,40,170,"%.0f");
            changed|=ui.Checkbox("Terceira pessoa",&cfg.misc_third_person);
            ui.Spacing(); ui.Separator(); ui.Spacing();
            ui.Section("Player local");
            changed|=ui.Checkbox("Stamina infinita",&cfg.misc_inf_stamina);
            changed|=ui.Checkbox("Oxigenio infinito",&cfg.misc_inf_oxygen);
            ui.EndChild(); ui.SameLine();
            ui.BeginChild("Movimento",{column,0});
            ui.Section("Movimento");
            changed|=ui.Checkbox("Noclip",&cfg.move_noclip);
            { int _k=(int)cfg.key_noclip; if(ui.Keybind("Tecla noclip",&_k)){ cfg.key_noclip=(DWORD)_k; changed=true; } }
            changed|=ui.Checkbox("Fly",&cfg.move_fly);
            { int _k=(int)cfg.key_fly; if(ui.Keybind("Tecla fly",&_k)){ cfg.key_fly=(DWORD)_k; changed=true; } }
            changed|=ui.Checkbox("Speed",&cfg.move_speed);
            { int _k=(int)cfg.key_speed; if(ui.Keybind("Tecla speed",&_k)){ cfg.key_speed=(DWORD)_k; changed=true; } }
            changed|=ui.SliderFloat("Multiplicador",&cfg.move_speed_mult,0.1f,20.f,"%.1fx");
            ui.EndChild();
        } else if(tab==0) {
            ui.BeginChild("Aimbot",{column,0});
            changed|=ui.Checkbox("Ativar",&cfg.aim_enabled);
            changed|=ui.Keybind("Tecla",&cfg.aim_key);
            changed|=ui.SliderFloat("Distancia",&cfg.aim_distance,1,2000,"%.0f m");
            ui.Spacing(); ui.Section("Ajuste");
            changed|=ui.SliderFloat("Smooth",&cfg.aim_smooth_ms,50,1500,"%.0f ms");
            changed|=ui.SliderFloat("Velocidade",&cfg.aim_speed,1,180,"%.0f graus/s");
            changed|=ui.SliderFloat("Forca",&cfg.aim_acceleration,0,3,"%.2f");
            ui.EndChild(); ui.SameLine();
            ui.BeginChild("FOV",{column,0});
            changed|=ui.Checkbox("Mostrar FOV",&cfg.aim_draw_fov);
            changed|=ui.SliderFloat("Tamanho",&cfg.aim_fov,.1f,15.f,"%.1f graus");
            const char* shapes[]{"Circulo","Hexagono","Pentagono"};
            changed|=ui.Combo("Formato",&cfg.aim_fov_shape,shapes,3);
            changed|=color("Cor",cfg.aim_fov_color);
            changed|=ui.Checkbox("RGB",&cfg.aim_fov_rgb);
            if(cfg.aim_fov_rgb) {
                changed|=ui.SliderFloat("Velocidade RGB",&cfg.aim_rgb_speed,.05f,3.f,"%.2f");
                const char* directions[]{"Horario","Anti-horario"};
                changed|=ui.Combo("Direcao RGB",&cfg.aim_rgb_direction,directions,2);
            }
            ui.EndChild();
        } else if(tab==5) {
            ui.BeginChild("Desenho",{column,0});
            changed|=ui.SliderFloat("Espessura caixas",&cfg.box_thickness,.5f,5,"%.1f px");
            changed|=ui.SliderFloat("Espessura linhas",&cfg.snapline_thickness,.5f,5,"%.1f px");
            changed|=ui.SliderFloat("FOV (0 = auto)",&cfg.fov_override,0,140,"%.0f"); ui.EndChild(); ui.SameLine();
            ui.BeginChild("Comportamento",{column,0});
            changed|=ui.Checkbox("Ocultar sem foco",&cfg.hide_unfocused);
            changed|=ui.Checkbox("Diagnostico",&cfg.show_debug);

            ui.Spacing(); ui.Section("Widgets");
            changed|=ui.Checkbox("Spotify",&cfg.show_spotify);
            changed|=ui.Checkbox("Marca de agua",&cfg.show_watermark);

            if(ui.Button("Fechar menu",{0,28})) open=false;
            ui.EndChild();
        }
        ui.End(); return changed;
    }
};
