#include "config.hpp"
#include "game.hpp"
#include "kprl.hpp"
#include "mem.hpp"
#include "mono.hpp"
#include "overlay.hpp"
#include "hotkey.hpp"
#include <windows.h>
#include <shellapi.h>
#include <share.h>
#include <cstdio>
#include <cstdarg>
#include <string>

static FILE* g_log = nullptr;
static bool  g_console = false;

static void logw(const wchar_t* fmt, ...) {
    wchar_t msg[2048]{};
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf_s(msg, _countof(msg), _TRUNCATE, fmt, ap);
    va_end(ap);

    SYSTEMTIME st{};
    GetLocalTime(&st);
    if (g_log) {
        fwprintf(g_log, L"[%02u:%02u:%02u] %s\n", st.wHour, st.wMinute, st.wSecond, msg);
        fflush(g_log);
    }
    if (g_console) {
        wprintf(L"[%02u:%02u:%02u] %s\n", st.wHour, st.wMinute, st.wSecond, msg);
        fflush(stdout);
    }
}

static void loga(const char* fmt, ...) {
    char msg[2048]{};
    va_list ap;
    va_start(ap, fmt);
    vsnprintf_s(msg, _countof(msg), _TRUNCATE, fmt, ap);
    va_end(ap);
    wchar_t wmsg[2048]{};
    MultiByteToWideChar(CP_UTF8, 0, msg, -1, wmsg, _countof(wmsg) - 1);
    logw(L"%s", wmsg);
}

static std::wstring exe_dir() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring s(path);
    size_t slash = s.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : s.substr(0, slash);
}

static void enable_dpi_awareness() {
    using SetDpiCtxFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    auto fn = user32 ? reinterpret_cast<SetDpiCtxFn>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")) : nullptr;
    if (fn) {
        fn(reinterpret_cast<DPI_AWARENESS_CONTEXT>(-4)); 
    } else {
        SetProcessDPIAware();
    }
}

static void pump_messages(bool& quit) {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) { quit = true; return; }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

static BOOL WINAPI console_ctrl_handler(DWORD type) {
    (void)type;
    g_driver.shutdown();
    ExitProcess(0);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const std::wstring dir = exe_dir();

    bool diag = false, doUninstall = false, attach = false;
    Config cfg;
    cfg.driver_path = dir + L"\\driver\\l1malwarebits.sys";
    load_config(dir + L"\\unturned_esp.ini", cfg);

    for (int i = 1; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (a == L"--diag") diag = true;
        else if (a == L"--uninstall") doUninstall = true;
        else if (a == L"--attach") attach = true;
        else if (a == L"--keep") cfg.keep_installed = true;
        else if (a.rfind(L"--service=", 0) == 0) cfg.service_name = a.substr(10);
        else if (a.rfind(L"--fov=", 0) == 0) cfg.fov_override = static_cast<float>(_wtof(a.c_str() + 6));
        else if (a.rfind(L"--driver=", 0) == 0) cfg.driver_path = a.substr(9);
    }
    if (argv) LocalFree(argv);

    
    if (cfg.driver_path.size() > 1 && cfg.driver_path[1] != L':' && cfg.driver_path.rfind(L"\\\\", 0) != 0) {
        cfg.driver_path = dir + L"\\" + cfg.driver_path;
    }

    if (diag) {
        if (!AttachConsole(ATTACH_PARENT_PROCESS)) AllocConsole();
        SetConsoleTitleW(L"UnturnedESP diag");
        FILE* c = nullptr;
        freopen_s(&c, "CONOUT$", "w", stdout);
        g_console = true;
        SetConsoleCtrlHandler(console_ctrl_handler, TRUE);
    }
    if (!diag) {
        g_log = _wfsopen((dir + L"\\unturned_esp.log").c_str(), L"w, ccs=UTF-8", _SH_DENYNO);
        if (!g_log) {
            
            wchar_t nm[64]{};
            swprintf_s(nm, L"\\unturned_esp.%lu.log", GetCurrentProcessId());
            g_log = _wfsopen((dir + nm).c_str(), L"w, ccs=UTF-8", _SH_DENYNO);
        }
    } else {
        g_log = _wfsopen((dir + L"\\unturned_esp.diag.log").c_str(), L"w, ccs=UTF-8", _SH_DENYNO);
    }

    logw(L"UnturnedESP start | exe_dir=%s", dir.c_str());
    logw(L"driver=%s service=%s keep=%d diag=%d", cfg.driver_path.c_str(), cfg.service_name.c_str(),
         static_cast<int>(cfg.keep_installed), static_cast<int>(diag));

    HANDLE single = CreateMutexW(nullptr, FALSE, L"Local\\UnturnedESP_SingleInstance");
    if (single && GetLastError() == ERROR_ALREADY_EXISTS) {
        logw(L"outra instancia do UnturnedESP ja esta rodando");
        if (!diag) MessageBoxW(nullptr, L"UnturnedESP ja esta rodando.", L"UnturnedESP", MB_ICONINFORMATION);
        if (g_log) fclose(g_log);
        return 2;
    }

    if (doUninstall) {
        const bool ok = kprl_uninstall(cfg.service_name);
        logw(L"uninstall service=%s -> %s", cfg.service_name.c_str(), ok ? L"ok" : L"nada para remover");
        if (g_log) fclose(g_log);
        return ok ? 0 : 1;
    }

    enable_dpi_awareness();

    if (GetFileAttributesW(cfg.driver_path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        logw(L"driver file not found: %s", cfg.driver_path.c_str());
        if (!diag) MessageBoxW(nullptr, cfg.driver_path.c_str(), L"UnturnedESP: driver .sys nao encontrado", MB_ICONERROR);
        if (g_log) fclose(g_log);
        return 3;
    }

    
    logw(L"aguardando Unturned.exe ...");
    uint32_t pid = 0;
    const uint64_t waitStart = GetTickCount64();
    while (!(pid = find_process(L"Unturned.exe"))) {
        if (diag && GetTickCount64() - waitStart > 120000) {
            logw(L"timeout esperando Unturned.exe");
            if (g_log) fclose(g_log);
            return 4;
        }
        Sleep(50);
    }
    logw(L"Unturned.exe encontrado, pid=%u", pid);

    
    std::wstring err;
    if (attach) {
        if (!g_driver.openDevice(err)) {
            logw(L"--attach: falha ao abrir \\\\.\\KPRL: %s", err.c_str());
            if (g_log) fclose(g_log);
            return 5;
        }
        logw(L"device \\\\.\\KPRL aberto (--attach, sem instalar servico)");
    } else if (!g_driver.init(cfg.driver_path, cfg.service_name, cfg.keep_installed, err)) {
        logw(L"falha ao carregar driver: %s", err.c_str());
        if (!diag) MessageBoxW(nullptr, err.c_str(), L"UnturnedESP: falha no driver (rode como admin)", MB_ICONERROR);
        if (g_log) fclose(g_log);
        return 5;
    } else {
        logw(L"driver carregado, device \\\\.\\KPRL aberto");
    }

    g_pid = pid;
    uint32_t curPid = 0;
    bool gameReady = false;
    bool espOn = true;

    bool menuKeyWasDown = false;
    uint64_t lastPidCheck = 0;
    uint64_t lastInitTry = 0;
    uint64_t lastDiag = 0;
    Game game;
    Overlay overlay;
    bool overlayCreated = false;
    if (!diag) {
        overlayCreated = overlay.create(hInst, cfg, dir + L"\\unturned_esp.ini");
        logw(L"overlay: %s", overlayCreated ? L"criado (ImGui + D3D11/DirectComposition)" : L"falhou");
        if (!overlayCreated) logw(L"overlay erro: %s", overlay.error().c_str());
        else {
            overlay.set_status(L"resolvendo o jogo... (mono / Assembly-CSharp)");
            logw(L"dica: use Janela ou Windowed Fullscreen no Unturned; fullscreen exclusivo cobre o overlay");
        }
    }
    auto setStatus = [&](const std::wstring& s) { if (overlayCreated) overlay.set_status(s); };
    bool quit = false;
    int diagFails = 0;

    while (!quit) {
        pump_messages(quit);
        if (quit) break;
        const uint64_t now = GetTickCount64();

        if(!overlay.captures_keyboard() && (GetAsyncKeyState(VK_END)&0x8000)) {
            logw(L"encerrando pelo End"); quit=true; break;
        }

        
        {
            const bool insDown = (GetAsyncKeyState(VK_DELETE) & 0x8000) != 0;
            if (insDown && !menuKeyWasDown && !diag && overlayCreated && !overlay.captures_keyboard()) {
                overlay.toggle_menu(curPid);
                logw(L"menu %s", overlay.menu_open() ? L"aberto" : L"fechado");
            }
            menuKeyWasDown = insDown;

        }

        
        if (now - lastPidCheck >= 1000) {
            lastPidCheck = now;
            const uint32_t p = find_process(L"Unturned.exe");
            if (p != curPid) {
                if (curPid != 0) logw(L"Unturned saiu ou reiniciou (pid %u -> %u)", curPid, p);
                curPid = p;
                gameReady = false;
                overlay.hide();
                if (p) {
                    g_pid = p;
                    g_monoBase = 0;
                    g_gameBase = 0;
                    uint64_t exe = 0, mono = 0;
                    const bool pebOk = mem_walk_modules(exe, mono);
                    if (!exe) exe = find_module_base(p, L"Unturned.exe");
                    if (!mono) mono = find_module_base(p, L"mono-2.0-bdwgc.dll");
                    g_gameBase = exe;
                    g_monoBase = mono;
                    logw(L"bases (peb=%d): unturned.exe=0x%llX mono-2.0-bdwgc.dll=0x%llX",
                         static_cast<int>(pebOk), static_cast<unsigned long long>(g_gameBase),
                         static_cast<unsigned long long>(g_monoBase));
                    setStatus(L"resolvendo o jogo... (mono / Assembly-CSharp)");
                }
            }
        }

        
        if (curPid && !gameReady && now - lastInitTry >= 2000) {
            lastInitTry = now;
            if (!g_monoBase || !g_gameBase) {
                uint64_t exe = 0, mono = 0;
                const bool pebOk = mem_walk_modules(exe, mono);
                if (!exe) exe = find_module_base(curPid, L"Unturned.exe");
                if (!mono) mono = find_module_base(curPid, L"mono-2.0-bdwgc.dll");
                g_gameBase = exe;
                g_monoBase = mono;
                logw(L"bases retry (peb=%d): unturned.exe=0x%llX mono-2.0-bdwgc.dll=0x%llX",
                     static_cast<int>(pebOk), static_cast<unsigned long long>(g_gameBase),
                     static_cast<unsigned long long>(g_monoBase));
            }
            if (!g_monoBase) {
                setStatus(L"nao achei a base do mono-2.0-bdwgc.dll no processo do jogo");
                if (diag && ++diagFails >= 2) quit = true;
            } else {
                std::string l;
                if (!mono_init(l)) {
                    loga("mono_init falhou: %s", l.c_str());
                    setStatus(L"mono_init falhou: " + std::wstring(l.begin(), l.end()));
                    if (diag && ++diagFails >= 2) quit = true;
                } else {
                    loga("mono: %s", l.c_str());
                    if (game.init(l)) {
                        gameReady = true;
                        setStatus(L"");
                        loga("classes resolvidas: %s", l.c_str());
                        loga("assemblies: %s", mono_assembly_names().c_str());
                    } else {
                        loga("game.init pendente: %s", l.c_str());
                        setStatus(L"game.init pendente: " + std::wstring(l.begin(), l.end()));
                        static bool dumped = false;
                        if (!dumped) { dumped = true; loga("assemblies visiveis: %s", mono_assembly_names().c_str()); }
                        if (diag && ++diagFails >= 2) quit = true;
                    }
                }
            }
        }

        
        if (diag) {
            if (gameReady && now - lastDiag >= 2000) {
                lastDiag = now;
                std::vector<PlayerInfo> players;
                game.update_camera(cfg.fov_override);
                game.collect_players(players);
                std::vector<ZombieInfo> zombies;
                game.collect_zombies(zombies);
                loga("%s | players=%zu zombies=%zu", game.diag().c_str(), players.size(), zombies.size());
            }
        } else if (overlayCreated) {
            if (curPid) {
                if (gameReady) {
                    static uint64_t lastMisc = 0;
                    static ToggleHotkey noclipHotkey,flyHotkey,speedHotkey;
                    DWORD focusedPid=0;
                    GetWindowThreadProcessId(GetForegroundWindow(),&focusedPid);
                    const bool allowHotkeys=!overlay.menu_open() && focusedPid==curPid;
                    const auto keyDown=[](DWORD key) { return key>0 && key<256 && (GetAsyncKeyState(int(key))&0x8000)!=0; };
                    bool toggled = false;
                    if (noclipHotkey.pressed(int(cfg.key_noclip),keyDown(cfg.key_noclip),allowHotkeys)) { cfg.move_noclip = !cfg.move_noclip; toggled = true; }
                    if (flyHotkey.pressed(int(cfg.key_fly),keyDown(cfg.key_fly),allowHotkeys)) { cfg.move_fly = !cfg.move_fly; toggled = true; }
                    if (speedHotkey.pressed(int(cfg.key_speed),keyDown(cfg.key_speed),allowHotkeys)) { cfg.move_speed = !cfg.move_speed; toggled = true; }
                    if (toggled) save_config(dir + L"\\unturned_esp.ini", cfg);
                    if (now - lastMisc >= 10) {
                        float dt = lastMisc ? (now - lastMisc) / 1000.0f : 0.016f;
                        lastMisc = now;
                        game.update_camera(cfg.fov_override);
                        game.apply_misc(cfg);
                        game.apply_movement(cfg, dt, cfg.move_noclip, cfg.move_fly, cfg.move_speed);
                    }
                }
                if (gameReady && now - lastDiag >= 2000) {
                    lastDiag = now;
                    std::vector<PlayerInfo> players;
                    game.update_camera(cfg.fov_override);
                    game.collect_players(players);
                    loga("tick: %s | players=%zu esp=%d menu=%d", game.diag().c_str(), players.size(), (int)espOn, (int)overlay.menu_open());
                }
                overlay.frame(game, cfg, curPid, espOn);
            } else overlay.hide();
        }

        if (diag && curPid && ((gameReady && now - lastInitTry > 20000) || now - waitStart > 300000)) quit = true;
        Sleep(1);
    }

    overlay.destroy();
    g_driver.shutdown();
    logw(L"fim");
    if (g_log) fclose(g_log);
    return 0;
}
