
#include "../include/overlay.h"
#include <d3dcompiler.h>
#include <iostream>
#include <dwmapi.h>

#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dwmapi.lib")

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

Overlay::Overlay() 
    : hWnd(nullptr), device(nullptr), context(nullptr), 
      swapChain(nullptr), renderTarget(nullptr),
      screenWidth(1920), screenHeight(1080) {}

Overlay::~Overlay() {
    Shutdown();
}

bool Overlay::CreateOverlayWindow() {
    screenWidth = GetSystemMetrics(SM_CXSCREEN);
    screenHeight = GetSystemMetrics(SM_CYSCREEN);
    
    WNDCLASSEX wc = {0};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"UnturnedOverlay";
    
    if (!RegisterClassEx(&wc)) {
        return false;
    }
    
    hWnd = CreateWindowEx(
        WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        L"UnturnedOverlay",
        L"Overlay",
        WS_POPUP,
        0, 0, screenWidth, screenHeight,
        nullptr, nullptr, wc.hInstance, nullptr
    );
    
    if (!hWnd) {
        return false;
    }
    
    SetLayeredWindowAttributes(hWnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
    
    MARGINS margins = {-1, -1, -1, -1};
    DwmExtendFrameIntoClientArea(hWnd, &margins);
    
    ShowWindow(hWnd, SW_SHOW);
    UpdateWindow(hWnd);
    
    return true;
}

bool Overlay::InitializeD3D11() {
    DXGI_SWAP_CHAIN_DESC scd = {0};
    scd.BufferCount = 1;
    scd.BufferDesc.Width = screenWidth;
    scd.BufferDesc.Height = screenHeight;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator = 60;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = hWnd;
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    
    D3D_FEATURE_LEVEL featureLevel;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0,
        nullptr,
        0,
        D3D11_SDK_VERSION,
        &scd,
        &swapChain,
        &device,
        &featureLevel,
        &context
    );
    
    if (FAILED(hr)) {
        return false;
    }
    
    ID3D11Texture2D* backBuffer = nullptr;
    swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&backBuffer);
    
    if (backBuffer) {
        device->CreateRenderTargetView(backBuffer, nullptr, &renderTarget);
        backBuffer->Release();
    }
    
    return renderTarget != nullptr;
}

bool Overlay::Initialize() {
    if (!CreateOverlayWindow()) {
        std::cerr << "[!] Failed to create overlay window" << std::endl;
        return false;
    }
    
    if (!InitializeD3D11()) {
        std::cerr << "[!] Failed to initialize D3D11" << std::endl;
        return false;
    }
    
    return true;
}

void Overlay::BeginFrame() {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    float clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    context->OMSetRenderTargets(1, &renderTarget, nullptr);
    context->ClearRenderTargetView(renderTarget, clearColor);
}

void Overlay::EndFrame() {
    swapChain->Present(1, 0);
}

void Overlay::Shutdown() {
    if (renderTarget) renderTarget->Release();
    if (swapChain) swapChain->Release();
    if (context) context->Release();
    if (device) device->Release();
    if (hWnd) DestroyWindow(hWnd);
}

void Overlay::DrawLine(const Vector2& start, const Vector2& end, const Color& color, float thickness) {
    
}

void Overlay::DrawBox(const Vector2& topLeft, const Vector2& bottomRight, const Color& color, float thickness) {
    DrawLine(Vector2(topLeft.x, topLeft.y), Vector2(bottomRight.x, topLeft.y), color, thickness);
    DrawLine(Vector2(bottomRight.x, topLeft.y), Vector2(bottomRight.x, bottomRight.y), color, thickness);
    DrawLine(Vector2(bottomRight.x, bottomRight.y), Vector2(topLeft.x, bottomRight.y), color, thickness);
    DrawLine(Vector2(topLeft.x, bottomRight.y), Vector2(topLeft.x, topLeft.y), color, thickness);
}

void Overlay::DrawCircle(const Vector2& center, float radius, const Color& color, int segments, float thickness) {
    
}

void Overlay::DrawFilledRect(const Vector2& topLeft, const Vector2& bottomRight, const Color& color) {
    
}

void Overlay::DrawText(const Vector2& position, const std::string& text, const Color& color, float size) {
    
}

void Overlay::DrawHealthBar(const Vector2& position, float health, float maxHealth, float width, float height) {
    float percentage = health / maxHealth;
    
    DrawFilledRect(position, Vector2(position.x + width, position.y + height), Color(0.2f, 0.2f, 0.2f, 1.0f));
    
    Color barColor = percentage > 0.5f ? Color::Green() : (percentage > 0.25f ? Color::Yellow() : Color::Red());
    DrawFilledRect(position, Vector2(position.x + width, position.y + height * percentage), barColor);
}

void Overlay::DrawSkeleton(const std::vector<Bone>& bones, const ViewMatrix& viewMatrix, const Color& color) {
    
}
