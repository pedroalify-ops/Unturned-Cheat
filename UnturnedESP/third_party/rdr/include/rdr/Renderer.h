#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

#include "DrawList.h"
#include "Font.h"
#include "Math.h"

#include <cstddef>
#include <vector>

namespace rdr {

class Renderer {
public:
    Renderer();
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool Initialize(ID3D11Device* device, ID3D11DeviceContext* context);
    void Shutdown();
    bool IsInitialized() const { return m_device != nullptr; }

    FontAtlas& Fonts() { return m_fonts; }

    bool BuildFonts();

    void NewFrame(Vec2 displaySize);
    DrawList& Background() { return m_background; }
    DrawList& Foreground() { return m_foreground; }

    void Submit(const DrawList& list);
    void Render(ID3D11RenderTargetView* target);

    Vec2 DisplaySize() const { return m_displaySize; }
    ID3D11Device* Device() const { return m_device.Get(); }
    ID3D11DeviceContext* Context() const { return m_context.Get(); }

private:
    bool CreateDeviceObjects();
    bool EnsureBuffers(size_t vertexCount, size_t indexCount);
    void SetupRenderState(ID3D11RenderTargetView* target);

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_layout;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_constantBuffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vertexBuffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_indexBuffer;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blend;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_raster;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depth;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
    size_t m_vertexCapacity = 0;
    size_t m_indexCapacity = 0;

    FontAtlas m_fonts;
    DrawList m_background;
    DrawList m_foreground;
    std::vector<const DrawList*> m_submitted;
    std::vector<const DrawList*> m_frameLists;
    Vec2 m_displaySize;
};

class BackBufferTarget {
public:
    ID3D11RenderTargetView* Acquire(ID3D11Device* device, IDXGISwapChain* swapChain, Vec2* sizeOut = nullptr);
    void Release();

private:
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv;
    Vec2 m_size;
};

}
