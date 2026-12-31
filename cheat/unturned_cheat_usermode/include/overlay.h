#pragma once
#include <d3d11.h>
#include <dxgi.h>
#include <Windows.h>
#include <string>
#include "../include/game_structs.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

struct Color {
    float r, g, b, a;
    
    Color() : r(1.0f), g(1.0f), b(1.0f), a(1.0f) {}
    Color(float _r, float _g, float _b, float _a = 1.0f) : r(_r), g(_g), b(_b), a(_a) {}
    
    static Color White() { return Color(1.0f, 1.0f, 1.0f, 1.0f); }
    static Color Black() { return Color(0.0f, 0.0f, 0.0f, 1.0f); }
    static Color Red() { return Color(1.0f, 0.0f, 0.0f, 1.0f); }
    static Color Green() { return Color(0.0f, 1.0f, 0.0f, 1.0f); }
    static Color Blue() { return Color(0.0f, 0.4f, 1.0f, 1.0f); }
    static Color Yellow() { return Color(1.0f, 1.0f, 0.0f, 1.0f); }
    static Color Orange() { return Color(1.0f, 0.65f, 0.0f, 1.0f); }
    static Color Purple() { return Color(0.59f, 0.0f, 1.0f, 1.0f); }
    static Color Gold() { return Color(1.0f, 0.84f, 0.0f, 1.0f); }
    static Color Gray() { return Color(0.5f, 0.5f, 0.5f, 1.0f); }
};

class Overlay {
private:
    HWND hWnd;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    IDXGISwapChain* swapChain;
    ID3D11RenderTargetView* renderTarget;
    
    int screenWidth;
    int screenHeight;
    
    bool CreateOverlayWindow();
    bool InitializeD3D11();
    
public:
    Overlay();
    ~Overlay();
    
    bool Initialize();
    void BeginFrame();
    void EndFrame();
    void Shutdown();
    
    
    void DrawLine(const Vector2& start, const Vector2& end, const Color& color, float thickness = 1.0f);
    void DrawBox(const Vector2& topLeft, const Vector2& bottomRight, const Color& color, float thickness = 1.0f);
    void DrawBox3D(const std::vector<Vector2>& corners, const Color& color, float thickness = 1.0f);
    void DrawCircle(const Vector2& center, float radius, const Color& color, int segments = 32, float thickness = 1.0f);
    void DrawFilledRect(const Vector2& topLeft, const Vector2& bottomRight, const Color& color);
    void DrawText(const Vector2& position, const std::string& text, const Color& color, float size = 14.0f);
    
    
    void DrawHealthBar(const Vector2& position, float health, float maxHealth, float width, float height);
    void DrawSkeleton(const std::vector<Bone>& bones, const ViewMatrix& viewMatrix, const Color& color);
    
    int GetScreenWidth() const { return screenWidth; }
    int GetScreenHeight() const { return screenHeight; }
    HWND GetHWND() const { return hWnd; }
    
    bool IsRunning() const { return hWnd != nullptr; }
};
