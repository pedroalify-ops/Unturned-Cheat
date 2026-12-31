#include <Windows.h>
#include <iostream>
#include <thread>
#include "../include/driver_interface.h"
#include "../include/overlay.h"
#include "../include/esp.h"
#include "../include/aimbot.h"






bool g_Running = true;
bool g_MenuOpen = false;

void InputThread() {
    while (g_Running) {
        if (GetAsyncKeyState(VK_INSERT) & 1) {
            g_MenuOpen = !g_MenuOpen;
        }
        
        if (GetAsyncKeyState(VK_END) & 1) {
            g_Running = false;
        }
        
        Sleep(50);
    }
}

int main() {
    std::cout << R"(
╦ ╦╔╗╔╔╦╗╦ ╦╦═╗╔╗╔╔═╗╔╦╗  ╔═╗╦ ╦╔═╗╔═╗╔╦╗
║ ║║║║ ║ ║ ║╠╦╝║║║║╣  ║║  ║  ╠═╣║╣ ╠═╣ ║ 
╚═╝╝╚╝ ╩ ╚═╝╩╚═╝╚╝╚═╝═╩╝  ╚═╝╩ ╩╚═╝╩ ╩ ╩ 
    Kernel-Mode Cheat | v1.0
    )" << std::endl;
    
    
    DriverInterface driver;
    if (!driver.Initialize()) {
        std::cerr << "[!] Failed to initialize driver" << std::endl;
        system("pause");
        return 1;
    }
    
    
    if (!driver.AttachToProcess("Unturned.exe")) {
        std::cerr << "[!] Failed to attach to Unturned.exe" << std::endl;
        std::cerr << "[i] Make sure the game is running" << std::endl;
        system("pause");
        return 1;
    }
    
    
    Overlay overlay;
    if (!overlay.Initialize()) {
        std::cerr << "[!] Failed to initialize overlay" << std::endl;
        system("pause");
        return 1;
    }
    
    std::cout << "[+] Overlay initialized" << std::endl;
    
    
    ESP esp(&overlay, &driver);
    Aimbot aimbot(&driver, &esp);
    
    std::cout << "[+] ESP and Aimbot loaded" << std::endl;
    std::cout << "[i] Press INSERT to toggle menu" << std::endl;
    std::cout << "[i] Press END to exit" << std::endl;
    
    
    std::thread inputThread(InputThread);
    inputThread.detach();
    
    
    while (g_Running && overlay.IsRunning()) {
        overlay.BeginFrame();
        
        
        esp.Update();
        aimbot.Update();
        
        
        esp.Render();
        
        
        if (g_MenuOpen) {
            
            
            
            
            
            
            
            overlay.DrawText(Vector2(10, 10), "MENU OPEN (INSERT to close)", Color::Green(), 16.0f);
        }
        
        overlay.EndFrame();
        
        Sleep(1); 
    }
    
    std::cout << "[+] Shutting down..." << std::endl;
    overlay.Shutdown();
    
    return 0;
}
