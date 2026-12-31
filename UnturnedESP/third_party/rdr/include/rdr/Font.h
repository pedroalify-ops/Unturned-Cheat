#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d11.h>
#include <wrl/client.h>

#include "Math.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace rdr {

struct Glyph {
    uint32_t codepoint = 0;

    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
    float advance = 0;
    bool visible = false;
};

struct GlyphRange {
    uint32_t first;
    uint32_t last;
};

struct FontConfig {
    std::wstring face = L"Verdana";
    int pixelHeight = 13;
    int weight = 400;
    bool italic = false;
    bool antialiased = true;
    int oversample = 2;
    std::vector<GlyphRange> ranges;
};

class Font {
public:
    const Glyph* FindGlyph(uint32_t codepoint) const;
    Vec2 MeasureText(std::string_view utf8) const;
    float LineHeight() const { return m_lineHeight; }
    float Ascent() const { return m_ascent; }
    const FontConfig& Config() const { return m_config; }

private:
    friend class FontAtlas;
    FontConfig m_config;
    std::vector<Glyph> m_glyphs;
    std::vector<int32_t> m_lookup;
    int32_t m_fallback = -1;
    float m_lineHeight = 0.0f;
    float m_ascent = 0.0f;
};

class FontAtlas {
public:
    FontAtlas() = default;
    ~FontAtlas();
    FontAtlas(const FontAtlas&) = delete;
    FontAtlas& operator=(const FontAtlas&) = delete;

    Font* AddFont(const FontConfig& config);

    Font* AddFontFromMemory(const void* data, size_t size, const FontConfig& config);

    bool Build(ID3D11Device* device);
    void Clear();

    bool IsBuilt() const { return m_srv != nullptr; }
    bool Empty() const { return m_fonts.empty(); }
    ID3D11ShaderResourceView* Texture() const { return m_srv.Get(); }
    Vec2 WhiteUV() const { return m_whiteUV; }
    Font* DefaultFont() const { return m_fonts.empty() ? nullptr : m_fonts.front().get(); }
    int Width() const { return m_width; }
    int Height() const { return m_height; }

private:
    std::vector<std::unique_ptr<Font>> m_fonts;
    std::vector<void*> m_memoryFonts;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
    Vec2 m_whiteUV;
    int m_width = 0;
    int m_height = 0;
};

uint32_t DecodeUtf8(const char*& it, const char* end);

}
