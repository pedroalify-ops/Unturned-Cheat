#include "rdr/Renderer.h"
#include "rdr/XorStr.h"

#include <d3dcompiler.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

using Microsoft::WRL::ComPtr;

namespace rdr {

namespace {

bool CompileShader(const char* entry, const char* target, ComPtr<ID3DBlob>& out) {
    const std::string src = RDR_STR(
        "cbuffer Transform : register(b0) { float4 ScaleTranslate; };"
        "struct VSIn  { float2 pos : POSITION; float2 uv : TEXCOORD0; float4 col : COLOR0; };"
        "struct PSIn  { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; float4 col : COLOR0; };"
        "PSIn VSMain(VSIn i) { PSIn o; o.pos = float4(i.pos * ScaleTranslate.xy + ScaleTranslate.zw, 0.0f, 1.0f); o.uv = i.uv; o.col = i.col; return o; }"
        "Texture2D Tex : register(t0); SamplerState Smp : register(s0);"
        "float4 PSMain(PSIn i) : SV_Target { return i.col * Tex.Sample(Smp, i.uv); }");
    ComPtr<ID3DBlob> errors;
    const HRESULT hr = D3DCompile(src.data(), src.size(), nullptr, nullptr, nullptr, entry, target,
                                  D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &out, &errors);
    if (FAILED(hr)) {
        if (errors) OutputDebugStringA(static_cast<const char*>(errors->GetBufferPointer()));
        return false;
    }
    return true;
}

constexpr UINT kMaxClassInstances = 256;

struct StateBackup {
    UINT scissorCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    UINT viewportCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    D3D11_RECT scissors[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
    D3D11_VIEWPORT viewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
    ID3D11RasterizerState* raster = nullptr;
    ID3D11BlendState* blend = nullptr;
    FLOAT blendFactor[4]{};
    UINT sampleMask = 0;
    ID3D11DepthStencilState* depth = nullptr;
    UINT stencilRef = 0;
    ID3D11ShaderResourceView* psSrv = nullptr;
    ID3D11SamplerState* psSampler = nullptr;
    ID3D11PixelShader* ps = nullptr;
    ID3D11VertexShader* vs = nullptr;
    ID3D11GeometryShader* gs = nullptr;
    ID3D11HullShader* hs = nullptr;
    ID3D11DomainShader* ds = nullptr;
    UINT psInstCount = kMaxClassInstances, vsInstCount = kMaxClassInstances, gsInstCount = kMaxClassInstances;
    UINT hsInstCount = kMaxClassInstances, dsInstCount = kMaxClassInstances;
    ID3D11ClassInstance* psInst[kMaxClassInstances]{};
    ID3D11ClassInstance* vsInst[kMaxClassInstances]{};
    ID3D11ClassInstance* gsInst[kMaxClassInstances]{};
    ID3D11ClassInstance* hsInst[kMaxClassInstances]{};
    ID3D11ClassInstance* dsInst[kMaxClassInstances]{};
    ID3D11Buffer* vsConstant = nullptr;
    D3D11_PRIMITIVE_TOPOLOGY topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    ID3D11Buffer* indexBuffer = nullptr;
    DXGI_FORMAT indexFormat = DXGI_FORMAT_UNKNOWN;
    UINT indexOffset = 0;
    ID3D11Buffer* vertexBuffer = nullptr;
    UINT vertexStride = 0;
    UINT vertexOffset = 0;
    ID3D11InputLayout* layout = nullptr;
    ID3D11RenderTargetView* rtvs[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
    ID3D11DepthStencilView* dsv = nullptr;

    void Capture(ID3D11DeviceContext* ctx) {
        ctx->RSGetScissorRects(&scissorCount, scissors);
        ctx->RSGetViewports(&viewportCount, viewports);
        ctx->RSGetState(&raster);
        ctx->OMGetBlendState(&blend, blendFactor, &sampleMask);
        ctx->OMGetDepthStencilState(&depth, &stencilRef);
        ctx->PSGetShaderResources(0, 1, &psSrv);
        ctx->PSGetSamplers(0, 1, &psSampler);
        ctx->PSGetShader(&ps, psInst, &psInstCount);
        ctx->VSGetShader(&vs, vsInst, &vsInstCount);
        ctx->GSGetShader(&gs, gsInst, &gsInstCount);
        ctx->HSGetShader(&hs, hsInst, &hsInstCount);
        ctx->DSGetShader(&ds, dsInst, &dsInstCount);
        ctx->VSGetConstantBuffers(0, 1, &vsConstant);
        ctx->IAGetPrimitiveTopology(&topology);
        ctx->IAGetIndexBuffer(&indexBuffer, &indexFormat, &indexOffset);
        ctx->IAGetVertexBuffers(0, 1, &vertexBuffer, &vertexStride, &vertexOffset);
        ctx->IAGetInputLayout(&layout);
        ctx->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, rtvs, &dsv);
    }

    template <typename T>
    static void SafeRelease(T*& p) {
        if (p) {
            p->Release();
            p = nullptr;
        }
    }

    static void ReleaseInstances(ID3D11ClassInstance** instances, UINT count) {
        for (UINT i = 0; i < count && i < kMaxClassInstances; ++i) SafeRelease(instances[i]);
    }

    void Restore(ID3D11DeviceContext* ctx) {
        ctx->RSSetScissorRects(scissorCount, scissors);
        ctx->RSSetViewports(viewportCount, viewports);
        ctx->RSSetState(raster);
        ctx->OMSetBlendState(blend, blendFactor, sampleMask);
        ctx->OMSetDepthStencilState(depth, stencilRef);
        ctx->PSSetShaderResources(0, 1, &psSrv);
        ctx->PSSetSamplers(0, 1, &psSampler);
        ctx->PSSetShader(ps, psInst, psInstCount);
        ctx->VSSetShader(vs, vsInst, vsInstCount);
        ctx->GSSetShader(gs, gsInst, gsInstCount);
        ctx->HSSetShader(hs, hsInst, hsInstCount);
        ctx->DSSetShader(ds, dsInst, dsInstCount);
        ctx->VSSetConstantBuffers(0, 1, &vsConstant);
        ctx->IASetPrimitiveTopology(topology);
        ctx->IASetIndexBuffer(indexBuffer, indexFormat, indexOffset);
        ctx->IASetVertexBuffers(0, 1, &vertexBuffer, &vertexStride, &vertexOffset);
        ctx->IASetInputLayout(layout);
        ctx->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, rtvs, dsv);

        SafeRelease(raster);
        SafeRelease(blend);
        SafeRelease(depth);
        SafeRelease(psSrv);
        SafeRelease(psSampler);
        SafeRelease(ps);
        SafeRelease(vs);
        SafeRelease(gs);
        SafeRelease(hs);
        SafeRelease(ds);
        ReleaseInstances(psInst, psInstCount);
        ReleaseInstances(vsInst, vsInstCount);
        ReleaseInstances(gsInst, gsInstCount);
        ReleaseInstances(hsInst, hsInstCount);
        ReleaseInstances(dsInst, dsInstCount);
        SafeRelease(vsConstant);
        SafeRelease(indexBuffer);
        SafeRelease(vertexBuffer);
        SafeRelease(layout);
        for (auto*& rtv : rtvs) SafeRelease(rtv);
        SafeRelease(dsv);
    }
};

}

Renderer::Renderer() : m_background(&m_fonts), m_foreground(&m_fonts) {}

Renderer::~Renderer() {
    Shutdown();
}

bool Renderer::Initialize(ID3D11Device* device, ID3D11DeviceContext* context) {
    Shutdown();
    if (!device || !context) return false;
    m_device = device;
    m_context = context;
    if (!CreateDeviceObjects()) {
        Shutdown();
        return false;
    }
    return true;
}

void Renderer::Shutdown() {
    m_vs.Reset();
    m_ps.Reset();
    m_layout.Reset();
    m_constantBuffer.Reset();
    m_vertexBuffer.Reset();
    m_indexBuffer.Reset();
    m_blend.Reset();
    m_raster.Reset();
    m_depth.Reset();
    m_sampler.Reset();
    m_vertexCapacity = 0;
    m_indexCapacity = 0;
    m_fonts.Clear();
    m_submitted.clear();
    m_frameLists.clear();
    m_context.Reset();
    m_device.Reset();
}

bool Renderer::CreateDeviceObjects() {
    ComPtr<ID3DBlob> vsBlob;
    ComPtr<ID3DBlob> psBlob;
    if (!CompileShader(RDR_CSTR("VSMain"), RDR_CSTR("vs_4_0"), vsBlob) ||
        !CompileShader(RDR_CSTR("PSMain"), RDR_CSTR("ps_4_0"), psBlob)) return false;
    if (FAILED(m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vs))) return false;
    if (FAILED(m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_ps))) return false;

    const std::string semPos = RDR_STR("POSITION");
    const std::string semUv = RDR_STR("TEXCOORD");
    const std::string semCol = RDR_STR("COLOR");
    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {semPos.c_str(), 0, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(Vertex, pos)), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {semUv.c_str(), 0, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(Vertex, uv)), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {semCol.c_str(), 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, static_cast<UINT>(offsetof(Vertex, color)), D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    if (FAILED(m_device->CreateInputLayout(layout, 3, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_layout))) return false;

    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth = 16;
    cb.Usage = D3D11_USAGE_DYNAMIC;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&cb, nullptr, &m_constantBuffer))) return false;

    D3D11_BLEND_DESC bd{};
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_device->CreateBlendState(&bd, &m_blend))) return false;

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.ScissorEnable = TRUE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(m_device->CreateRasterizerState(&rd, &m_raster))) return false;

    D3D11_DEPTH_STENCIL_DESC dd{};
    dd.DepthEnable = FALSE;
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dd.DepthFunc = D3D11_COMPARISON_ALWAYS;
    dd.StencilEnable = FALSE;
    dd.FrontFace.StencilFailOp = dd.FrontFace.StencilDepthFailOp = dd.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
    dd.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;
    dd.BackFace = dd.FrontFace;
    if (FAILED(m_device->CreateDepthStencilState(&dd, &m_depth))) return false;

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&sd, &m_sampler))) return false;

    return true;
}

bool Renderer::BuildFonts() {
    if (!m_device) return false;
    if (m_fonts.Empty()) m_fonts.AddFont(FontConfig{});
    return m_fonts.Build(m_device.Get());
}

void Renderer::NewFrame(Vec2 displaySize) {
    m_displaySize = displaySize;
    const Rect full(0.0f, 0.0f, displaySize.x, displaySize.y);
    m_background.Clear(full);
    m_foreground.Clear(full);
    m_submitted.clear();
}

void Renderer::Submit(const DrawList& list) {
    m_submitted.push_back(&list);
}

bool Renderer::EnsureBuffers(size_t vertexCount, size_t indexCount) {
    if (!m_vertexBuffer || m_vertexCapacity < vertexCount) {
        m_vertexBuffer.Reset();
        m_vertexCapacity = vertexCount + 5000;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = static_cast<UINT>(m_vertexCapacity * sizeof(Vertex));
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(m_device->CreateBuffer(&desc, nullptr, &m_vertexBuffer))) {
            m_vertexCapacity = 0;
            return false;
        }
    }
    if (!m_indexBuffer || m_indexCapacity < indexCount) {
        m_indexBuffer.Reset();
        m_indexCapacity = indexCount + 10000;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = static_cast<UINT>(m_indexCapacity * sizeof(uint32_t));
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(m_device->CreateBuffer(&desc, nullptr, &m_indexBuffer))) {
            m_indexCapacity = 0;
            return false;
        }
    }
    return true;
}

void Renderer::SetupRenderState(ID3D11RenderTargetView* target) {
    ID3D11DeviceContext* ctx = m_context.Get();

    D3D11_VIEWPORT vp{};
    vp.Width = m_displaySize.x;
    vp.Height = m_displaySize.y;
    vp.MaxDepth = 1.0f;
    ctx->RSSetViewports(1, &vp);

    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    ID3D11Buffer* vb = m_vertexBuffer.Get();
    ID3D11Buffer* cb = m_constantBuffer.Get();
    ID3D11SamplerState* sampler = m_sampler.Get();
    ctx->IASetInputLayout(m_layout.Get());
    ctx->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
    ctx->IASetIndexBuffer(m_indexBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(m_vs.Get(), nullptr, 0);
    ctx->VSSetConstantBuffers(0, 1, &cb);
    ctx->PSSetShader(m_ps.Get(), nullptr, 0);
    ctx->PSSetSamplers(0, 1, &sampler);
    ctx->GSSetShader(nullptr, nullptr, 0);
    ctx->HSSetShader(nullptr, nullptr, 0);
    ctx->DSSetShader(nullptr, nullptr, 0);

    const float blendFactor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    ctx->OMSetBlendState(m_blend.Get(), blendFactor, 0xFFFFFFFFu);
    ctx->OMSetDepthStencilState(m_depth.Get(), 0);
    ctx->RSSetState(m_raster.Get());
    ctx->OMSetRenderTargets(1, &target, nullptr);
}

void Renderer::Render(ID3D11RenderTargetView* target) {
    struct ClearOnExit {
        std::vector<const DrawList*>& v;
        ~ClearOnExit() { v.clear(); }
    } clearSubmitted{m_submitted};

    if (!m_device || !target || !m_fonts.IsBuilt()) return;
    if (!(m_displaySize.x >= 1.0f) || !(m_displaySize.y >= 1.0f)) return;

    m_frameLists.clear();
    m_frameLists.push_back(&m_background);
    m_frameLists.insert(m_frameLists.end(), m_submitted.begin(), m_submitted.end());
    m_frameLists.push_back(&m_foreground);

    size_t totalVertices = 0;
    size_t totalIndices = 0;
    for (const DrawList* list : m_frameLists) {
        totalVertices += list->Vertices().size();
        totalIndices += list->Indices().size();
    }
    if (totalVertices == 0 || totalIndices == 0) return;
    if (!EnsureBuffers(totalVertices, totalIndices)) return;

    ID3D11DeviceContext* ctx = m_context.Get();
    D3D11_MAPPED_SUBRESOURCE vtxMap{};
    D3D11_MAPPED_SUBRESOURCE idxMap{};
    if (FAILED(ctx->Map(m_vertexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &vtxMap))) return;
    if (FAILED(ctx->Map(m_indexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &idxMap))) {
        ctx->Unmap(m_vertexBuffer.Get(), 0);
        return;
    }
    auto* vtxDst = static_cast<Vertex*>(vtxMap.pData);
    auto* idxDst = static_cast<uint32_t*>(idxMap.pData);
    for (const DrawList* list : m_frameLists) {
        const auto& v = list->Vertices();
        const auto& i = list->Indices();
        if (!v.empty()) std::memcpy(vtxDst, v.data(), v.size() * sizeof(Vertex));
        if (!i.empty()) std::memcpy(idxDst, i.data(), i.size() * sizeof(uint32_t));
        vtxDst += v.size();
        idxDst += i.size();
    }
    ctx->Unmap(m_vertexBuffer.Get(), 0);
    ctx->Unmap(m_indexBuffer.Get(), 0);

    D3D11_MAPPED_SUBRESOURCE cbMap{};
    if (FAILED(ctx->Map(m_constantBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &cbMap))) return;
    const float transform[4] = {2.0f / m_displaySize.x, -2.0f / m_displaySize.y, -1.0f, 1.0f};
    std::memcpy(cbMap.pData, transform, sizeof(transform));
    ctx->Unmap(m_constantBuffer.Get(), 0);

    auto backup = std::make_unique<StateBackup>();
    backup->Capture(ctx);
    SetupRenderState(target);

    const Rect viewport(0.0f, 0.0f, m_displaySize.x, m_displaySize.y);
    size_t vtxBase = 0;
    size_t idxBase = 0;
    for (const DrawList* list : m_frameLists) {
        const auto& cmds = list->Commands();
        const size_t listIndices = list->Indices().size();
        for (size_t c = 0; c < cmds.size(); ++c) {
            const DrawCmd& cmd = cmds[c];
            const size_t end = (c + 1 < cmds.size()) ? cmds[c + 1].indexOffset : listIndices;
            if (end <= cmd.indexOffset) continue;
            const Rect clip = cmd.clip.Intersect(viewport);
            if (clip.Empty()) continue;

            const D3D11_RECT scissor{static_cast<LONG>(std::floor(clip.min.x)), static_cast<LONG>(std::floor(clip.min.y)),
                                     static_cast<LONG>(std::ceil(clip.max.x)), static_cast<LONG>(std::ceil(clip.max.y))};
            ctx->RSSetScissorRects(1, &scissor);
            ID3D11ShaderResourceView* srv = cmd.texture ? cmd.texture : m_fonts.Texture();
            ctx->PSSetShaderResources(0, 1, &srv);
            ctx->DrawIndexed(static_cast<UINT>(end - cmd.indexOffset), static_cast<UINT>(idxBase + cmd.indexOffset),
                             static_cast<INT>(vtxBase));
        }
        vtxBase += list->Vertices().size();
        idxBase += listIndices;
    }

    backup->Restore(ctx);
}

ID3D11RenderTargetView* BackBufferTarget::Acquire(ID3D11Device* device, IDXGISwapChain* swapChain, Vec2* sizeOut) {
    if (!m_rtv) {
        if (!device || !swapChain) return nullptr;
        ComPtr<ID3D11Texture2D> backBuffer;
        if (FAILED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer)))) return nullptr;

        D3D11_TEXTURE2D_DESC td{};
        backBuffer->GetDesc(&td);

        D3D11_RENDER_TARGET_VIEW_DESC rd{};
        D3D11_RENDER_TARGET_VIEW_DESC* rdPtr = nullptr;
        DXGI_FORMAT viewFormat = DXGI_FORMAT_UNKNOWN;
        switch (td.Format) {
        case DXGI_FORMAT_R8G8B8A8_TYPELESS: viewFormat = DXGI_FORMAT_R8G8B8A8_UNORM; break;
        case DXGI_FORMAT_B8G8R8A8_TYPELESS: viewFormat = DXGI_FORMAT_B8G8R8A8_UNORM; break;
        case DXGI_FORMAT_R10G10B10A2_TYPELESS: viewFormat = DXGI_FORMAT_R10G10B10A2_UNORM; break;
        case DXGI_FORMAT_R16G16B16A16_TYPELESS: viewFormat = DXGI_FORMAT_R16G16B16A16_FLOAT; break;
        default: break;
        }
        if (viewFormat != DXGI_FORMAT_UNKNOWN) {
            rd.Format = viewFormat;
            rd.ViewDimension = td.SampleDesc.Count > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D;
            rdPtr = &rd;
        }
        if (FAILED(device->CreateRenderTargetView(backBuffer.Get(), rdPtr, &m_rtv))) return nullptr;
        m_size = {static_cast<float>(td.Width), static_cast<float>(td.Height)};
    }
    if (sizeOut) *sizeOut = m_size;
    return m_rtv.Get();
}

void BackBufferTarget::Release() {
    m_rtv.Reset();
    m_size = {};
}

}
