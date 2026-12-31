#include "../src/config.hpp"
#include "../src/hotkey.hpp"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>

static void require(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
}

static void test_hotkeys() {
    ToggleHotkey key;
    require(!key.pressed('F',true,true),"Held startup key activated");
    require(!key.pressed('F',false,true),"Key release activated");
    require(key.pressed('F',true,true),"Fresh press was ignored");
    require(!key.pressed('F',true,true),"Held key repeated");
    require(!key.pressed('F',false,false),"Blocked release activated");
    require(!key.pressed('F',true,false),"Menu key activated");
    require(!key.pressed('F',true,true),"Held key activated after menu close");
    require(!key.pressed('F',false,true),"Release after menu close activated");
    require(key.pressed('F',true,true),"Fresh press after menu close was ignored");
    require(!key.pressed('G',true,true),"New assignment activated immediately");
    require(!key.pressed('G',false,true),"New assignment release activated");
    require(key.pressed('G',true,true),"New assignment did not activate later");
    require(!key.pressed('G',false,false),"Unfocused key release activated");
    require(!key.pressed('G',true,true),"Held key activated after focus return");
    require(!key.pressed(0,false,true),"Unbound key activated");
    require(!key.pressed(256,false,true),"Invalid key activated");
    require(!key.pressed(-1,true,true),"Negative key activated");
}

static void test_config() {
    const std::filesystem::path directory=L".work/bugfix-review/test-config";
    std::filesystem::create_directories(directory);
    const auto legacy=directory/L"legacy.ini";
    {
        std::ofstream output(legacy);
        output<<"[esp]\nshow_box=0\nshow_health=0\nshow_distance=0\nshow_snapline=1\n";
    }
    Config migrated;
    require(load_config(legacy.wstring(),migrated),"Legacy configuration failed to load");
    require(!migrated.show_zombie_box && !migrated.show_zombie_health &&
        !migrated.show_zombie_distance && migrated.show_zombie_snapline,"Legacy zombie appearance changed");

    const auto independent=directory/L"independent.ini";
    {
        std::ofstream output(independent);
        output<<"show_zombie_box=1\nshow_zombie_health=1\nshow_zombie_distance=1\nshow_zombie_snapline=0\n"
            <<"show_box=0\nshow_health=0\nshow_distance=0\nshow_snapline=1\n";
    }
    Config explicitSettings;
    require(load_config(independent.wstring(),explicitSettings),"Independent configuration failed to load");
    require(explicitSettings.show_zombie_box && explicitSettings.show_zombie_health &&
        explicitSettings.show_zombie_distance && !explicitSettings.show_zombie_snapline,"Player settings overrode zombie settings");
    require(!explicitSettings.show_box && !explicitSettings.show_health &&
        !explicitSettings.show_distance && explicitSettings.show_snapline,"Zombie settings changed player settings");
    explicitSettings.max_zombie_distance=725.f;
    explicitSettings.aim_smooth_ms=450.f;
    explicitSettings.aim_speed=35.f;
    explicitSettings.aim_acceleration=1.2f;
    explicitSettings.key_fly=VK_XBUTTON1;
    const auto saved=directory/L"roundtrip.ini";
    require(save_config(saved.wstring(),explicitSettings),"Configuration save failed");
    Config reloaded;
    require(load_config(saved.wstring(),reloaded),"Saved configuration failed to load");
    require(reloaded.show_zombie_box && reloaded.show_zombie_health && reloaded.show_zombie_distance &&
        !reloaded.show_zombie_snapline && !reloaded.show_box,"Independent settings were lost on reload");
    require(reloaded.max_zombie_distance==725.f && reloaded.aim_smooth_ms==450.f &&
        reloaded.aim_speed==35.f && reloaded.aim_acceleration==1.2f && reloaded.key_fly==VK_XBUTTON1,
        "Existing settings were lost on reload");
}

int main() {
    try {
        test_hotkeys();
        test_config();
        std::puts("PASS: hotkey isolation, legacy migration, independent settings and persistence");
        return 0;
    } catch(const std::exception& error) {
        std::fprintf(stderr,"FAIL: %s\n",error.what());
        return 1;
    }
}
