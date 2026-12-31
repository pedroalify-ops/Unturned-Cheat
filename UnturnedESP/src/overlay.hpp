#pragma once
#include "config.hpp"
#include "game.hpp"
#include <windows.h>
#include <string>

class Overlay {
public:
    struct Impl;

    Overlay();
    ~Overlay();

    bool create(HINSTANCE hInst, const Config& cfg, const std::wstring& iniPath);
    void destroy();
    void hide();

    
    void toggle_menu(uint32_t gamePid);
    bool menu_open() const;
    bool captures_keyboard() const;

    
    void set_status(const std::wstring& s);

    
    void frame(Game& game, Config& cfg, uint32_t gamePid, bool espOn);

    const std::wstring& error() const;

private:
    Impl* impl_ = nullptr;
};
