#include "rdr/Font.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <algorithm>
#include <numeric>

#pragma comment(lib, "gdi32.lib")

namespace rdr {

uint32_t DecodeUtf8(const char*& it, const char* end) {
    const auto c = static_cast<unsigned char>(*it++);
    if (c < 0x80) return c;
    int extra = 0;
    uint32_t cp = 0;
    if ((c & 0xE0) == 0xC0) {
        extra = 1;
        cp = c & 0x1Fu;
    } else if ((c & 0xF0) == 0xE0) {
        extra = 2;
        cp = c & 0x0Fu;
    } else if ((c & 0xF8) == 0xF0) {
        extra = 3;
        cp = c & 0x07u;
    } else {
        return 0xFFFD;
    }
    for (int i = 0; i < extra; ++i) {
        if (it >= end || (static_cast<unsigned char>(*it) & 0xC0) != 0x80) return 0xFFFD;
        cp = (cp << 6) | (static_cast<unsigned char>(*it++) & 0x3Fu);
    }
    return cp;
}

const Glyph* Font::FindGlyph(uint32_t codepoint) const {
    if (codepoint < m_lookup.size()) {
        const int32_t index = m_lookup[codepoint];
        if (index >= 0) return &m_glyphs[static_cast<size_t>(index)];
    }
    return m_fallback >= 0 ? &m_glyphs[static_cast<size_t>(m_fallback)] : nullptr;
}

Vec2 Font::MeasureText(std::string_view utf8) const {
    float lineWidth = 0.0f;
    float maxWidth = 0.0f;
    int lines = utf8.empty() ? 0 : 1;
    const char* it = utf8.data();
    const char* end = it + utf8.size();
    while (it < end) {
        const uint32_t cp = DecodeUtf8(it, end);
        if (cp == '\n') {
            maxWidth = std::max(maxWidth, lineWidth);
            lineWidth = 0.0f;
            ++lines;
            continue;
        }
        if (cp == '\r') continue;
        if (cp == '\t') {
            if (const Glyph* space = FindGlyph(' ')) lineWidth += space->advance * 4.0f;
            continue;
        }
        if (const Glyph* g = FindGlyph(cp)) lineWidth += g->advance;
    }
    maxWidth = std::max(maxWidth, lineWidth);
    return {maxWidth, static_cast<float>(lines) * m_lineHeight};
}

FontAtlas::~FontAtlas() {
    Clear();
}

Font* FontAtlas::AddFont(const FontConfig& config) {
    auto font = std::make_unique<Font>();
    font->m_config = config;
    if (font->m_config.ranges.empty()) font->m_config.ranges = {{0x20, 0x7E}, {0xA0, 0xFF}};
    if (font->m_config.pixelHeight < 4) font->m_config.pixelHeight = 4;
    m_srv.Reset();
    m_fonts.push_back(std::move(font));
    return m_fonts.back().get();
}

Font* FontAtlas::AddFontFromMemory(const void* data, size_t size, const FontConfig& config) {
    if (!data || size == 0 || size > MAXDWORD) return nullptr;
    DWORD installed = 0;
    HANDLE handle = AddFontMemResourceEx(const_cast<void*>(data), static_cast<DWORD>(size), nullptr, &installed);
    if (!handle) return nullptr;
    if (installed == 0) {
        RemoveFontMemResourceEx(handle);
        return nullptr;
    }
    m_memoryFonts.push_back(handle);
    return AddFont(config);
}

void FontAtlas::Clear() {
    m_fonts.clear();
    m_srv.Reset();
    for (void* handle : m_memoryFonts) RemoveFontMemResourceEx(handle);
    m_memoryFonts.clear();
    m_width = 0;
    m_height = 0;
    m_whiteUV = {};
}

namespace {

struct RasterGlyph {
    Font* font = nullptr;
    size_t glyphIndex = 0;
    int w = 0;
    int h = 0;
    int x = 0;
    int y = 0;
    std::vector<uint8_t> alpha;
};

uint32_t NextPow2(uint32_t v) {
    uint32_t p = 1;
    while (p < v) p <<= 1;
    return p;
}

class ScopedDC {
public:
    ScopedDC() : m_dc(CreateCompatibleDC(nullptr)) {}
    ~ScopedDC() {
        if (m_dc) DeleteDC(m_dc);
    }
    ScopedDC(const ScopedDC&) = delete;
    ScopedDC& operator=(const ScopedDC&) = delete;
    HDC Get() const { return m_dc; }

private:
    HDC m_dc;
};

class ScopedFontSelect {
public:
    ScopedFontSelect(HDC dc, HFONT font) : m_dc(dc), m_font(font), m_old(SelectObject(dc, font)) {}
    ~ScopedFontSelect() {
        SelectObject(m_dc, m_old);
        DeleteObject(m_font);
    }
    ScopedFontSelect(const ScopedFontSelect&) = delete;
    ScopedFontSelect& operator=(const ScopedFontSelect&) = delete;

private:
    HDC m_dc;
    HFONT m_font;
    HGDIOBJ m_old;
};

bool RasterizeFont(HDC dc, Font& font, const FontConfig& cfg, std::vector<Glyph>& glyphs, std::vector<int32_t>& lookup,
                   float& ascent, float& lineHeight, std::vector<RasterGlyph>& rasters) {
    const int scale=cfg.antialiased ? std::clamp(cfg.oversample,1,4) : 1;
    HFONT hfont = CreateFontW(-cfg.pixelHeight*scale, 0, 0, 0, cfg.weight, cfg.italic ? TRUE : FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                              cfg.antialiased ? ANTIALIASED_QUALITY : NONANTIALIASED_QUALITY,
                              DEFAULT_PITCH | FF_DONTCARE, cfg.face.c_str());
    if (!hfont) return false;
    ScopedFontSelect select(dc, hfont);

    TEXTMETRICW tm{};
    if (!GetTextMetricsW(dc, &tm)) return false;
    ascent = static_cast<float>(tm.tmAscent)/scale;
    lineHeight = static_cast<float>(tm.tmHeight)/scale;

    uint32_t maxCodepoint = 0;
    for (const GlyphRange& r : cfg.ranges) maxCodepoint = std::max(maxCodepoint, std::min(r.last, 0xFFFFu));
    lookup.assign(static_cast<size_t>(maxCodepoint) + 1, -1);

    const MAT2 identity = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    const UINT format = cfg.antialiased ? GGO_GRAY8_BITMAP : GGO_BITMAP;
    std::vector<uint8_t> buffer;

    for (const GlyphRange& range : cfg.ranges) {
        for (uint32_t cp = range.first; cp <= range.last && cp <= 0xFFFFu; ++cp) {
            if (lookup[cp] >= 0) continue;

            WCHAR wc = static_cast<WCHAR>(cp);
            WORD glyphIndex = 0;
            if (GetGlyphIndicesW(dc, &wc, 1, &glyphIndex, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || glyphIndex == 0xFFFF)
                continue;

            GLYPHMETRICS gm{};
            const DWORD needed = GetGlyphOutlineW(dc, cp, format, &gm, 0, nullptr, &identity);
            if (needed == GDI_ERROR) continue;

            Glyph glyph;
            glyph.codepoint = cp;
            glyph.advance = static_cast<float>(gm.gmCellIncX)/scale;

            RasterGlyph raster;
            if (needed > 0 && gm.gmBlackBoxX > 0 && gm.gmBlackBoxY > 0) {
                buffer.assign(needed, 0);
                if (GetGlyphOutlineW(dc, cp, format, &gm, needed, buffer.data(), &identity) == GDI_ERROR) continue;
                const int w = static_cast<int>(gm.gmBlackBoxX);
                const int h = static_cast<int>(gm.gmBlackBoxY);
                const size_t pitch = needed / static_cast<size_t>(h);
                const size_t minPitch = cfg.antialiased ? static_cast<size_t>(w) : static_cast<size_t>((w + 7) / 8);
                if (pitch < minPitch) continue;

                raster.w = w;
                raster.h = h;
                raster.alpha.resize(static_cast<size_t>(w) * static_cast<size_t>(h));
                for (int y = 0; y < h; ++y) {
                    const uint8_t* row = buffer.data() + static_cast<size_t>(y) * pitch;
                    for (int x = 0; x < w; ++x) {
                        uint8_t a;
                        if (cfg.antialiased) {
                            const unsigned v = row[x];
                            a = v >= 64 ? 255 : static_cast<uint8_t>((v * 255u + 32u) / 64u);
                        } else {
                            a = ((row[x >> 3] >> (7 - (x & 7))) & 1) ? 255 : 0;
                        }
                        raster.alpha[static_cast<size_t>(y) * w + x] = a;
                    }
                }
                glyph.x0 = static_cast<float>(gm.gmptGlyphOrigin.x)/scale;
                glyph.y0 = ascent - static_cast<float>(gm.gmptGlyphOrigin.y)/scale;
                glyph.x1 = glyph.x0 + static_cast<float>(w)/scale;
                glyph.y1 = glyph.y0 + static_cast<float>(h)/scale;
                glyph.visible = true;
            }

            const size_t index = glyphs.size();
            glyphs.push_back(glyph);
            lookup[cp] = static_cast<int32_t>(index);
            if (glyph.visible) {
                raster.font = &font;
                raster.glyphIndex = index;
                rasters.push_back(std::move(raster));
            }
        }
    }
    return true;
}

}

bool FontAtlas::Build(ID3D11Device* device) {
    m_srv.Reset();
    if (!device || m_fonts.empty()) return false;

    ScopedDC dc;
    if (!dc.Get()) return false;

    std::vector<RasterGlyph> rasters;
    {
        RasterGlyph white;
        white.w = 4;
        white.h = 4;
        white.alpha.assign(16, 255);
        rasters.push_back(std::move(white));
    }

    for (auto& fontPtr : m_fonts) {
        Font& font = *fontPtr;
        font.m_glyphs.clear();
        font.m_lookup.clear();
        font.m_fallback = -1;
        if (!RasterizeFont(dc.Get(), font, font.m_config, font.m_glyphs, font.m_lookup, font.m_ascent, font.m_lineHeight, rasters))
            return false;
        if ('?' < font.m_lookup.size()) font.m_fallback = font.m_lookup['?'];
    }

    constexpr int kPad = 1;
    size_t area = 0;
    int widest = 0;
    for (const RasterGlyph& r : rasters) {
        area += static_cast<size_t>(r.w + kPad) * static_cast<size_t>(r.h + kPad);
        widest = std::max(widest, r.w);
    }
    uint32_t width = 256;
    while (width < 8192 && (static_cast<size_t>(width) * width < area * 2 || static_cast<int>(width) < widest + 2 * kPad)) width *= 2;
    if (static_cast<int>(width) < widest + 2 * kPad) return false;

    std::vector<size_t> order(rasters.size());
    std::iota(order.begin(), order.end(), size_t{0});
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return rasters[a].h > rasters[b].h; });

    int x = kPad;
    int y = kPad;
    int shelfHeight = 0;
    for (size_t i : order) {
        RasterGlyph& r = rasters[i];
        if (x + r.w + kPad > static_cast<int>(width)) {
            x = kPad;
            y += shelfHeight + kPad;
            shelfHeight = 0;
        }
        r.x = x;
        r.y = y;
        x += r.w + kPad;
        shelfHeight = std::max(shelfHeight, r.h);
    }
    const uint32_t height = NextPow2(static_cast<uint32_t>(y + shelfHeight + kPad));
    if (height > 16384) return false;

    std::vector<uint32_t> pixels(static_cast<size_t>(width) * height, 0x00FFFFFFu);
    for (const RasterGlyph& r : rasters) {
        for (int yy = 0; yy < r.h; ++yy) {
            uint32_t* dst = pixels.data() + static_cast<size_t>(r.y + yy) * width + r.x;
            const uint8_t* src = r.alpha.data() + static_cast<size_t>(yy) * r.w;
            for (int xx = 0; xx < r.w; ++xx) dst[xx] = 0x00FFFFFFu | (static_cast<uint32_t>(src[xx]) << 24);
        }
    }

    const float invW = 1.0f / static_cast<float>(width);
    const float invH = 1.0f / static_cast<float>(height);
    for (const RasterGlyph& r : rasters) {
        if (!r.font) {
            m_whiteUV = {(static_cast<float>(r.x) + 2.0f) * invW, (static_cast<float>(r.y) + 2.0f) * invH};
            continue;
        }
        Glyph& g = r.font->m_glyphs[r.glyphIndex];
        g.u0 = static_cast<float>(r.x) * invW;
        g.v0 = static_cast<float>(r.y) * invH;
        g.u1 = static_cast<float>(r.x + r.w) * invW;
        g.v1 = static_cast<float>(r.y + r.h) * invH;
    }

    D3D11_TEXTURE2D_DESC td{};
    td.Width = width;
    td.Height = height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA sd{};
    sd.pSysMem = pixels.data();
    sd.SysMemPitch = width * 4;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    if (FAILED(device->CreateTexture2D(&td, &sd, &texture))) return false;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = td.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    if (FAILED(device->CreateShaderResourceView(texture.Get(), &srvDesc, &m_srv))) return false;

    m_width = static_cast<int>(width);
    m_height = static_cast<int>(height);
    return true;
}

}
