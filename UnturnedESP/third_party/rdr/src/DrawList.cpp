#include "rdr/DrawList.h"

#include <algorithm>
#include <cmath>

namespace rdr {

namespace {
constexpr float kFringe = 1.0f;
constexpr float kMaxMiterScale = 16.0f;
}

DrawList::DrawList(const FontAtlas* atlas) : m_atlas(atlas) {
    m_clipStack.push_back(Rect(-16384.0f, -16384.0f, 16384.0f, 16384.0f));
}

void DrawList::Clear(const Rect& fullClip) {
    m_vtx.clear();
    m_idx.clear();
    m_cmds.clear();
    m_path.clear();
    m_clipStack.clear();
    m_clipStack.push_back(fullClip);
    m_whiteUV = m_atlas ? m_atlas->WhiteUV() : Vec2{};
}

void DrawList::ScaleAlpha(float factor) {
    if (factor >= 0.999f) return;
    const float f = Clamp(factor, 0.0f, 1.0f);
    for (Vertex& v : m_vtx) {
        const uint32_t a = static_cast<uint32_t>(static_cast<float>((v.color >> 24) & 0xFFu) * f + 0.5f);
        v.color = (v.color & 0x00FFFFFFu) | (a << 24);
    }
}

void DrawList::ScaleFromCenter(Vec2 origin, float scale) {
    if (std::fabs(scale - 1.0f) < 0.001f) return;
    for (Vertex& v : m_vtx) {
        v.pos = origin + (v.pos - origin) * scale;
    }
    for (DrawCmd& cmd : m_cmds) {
        cmd.clip.min = origin + (cmd.clip.min - origin) * scale;
        cmd.clip.max = origin + (cmd.clip.max - origin) * scale;
    }
}

void DrawList::PushClipRect(const Rect& rect, bool intersectWithCurrent) {
    Rect r = intersectWithCurrent ? rect.Intersect(m_clipStack.back()) : rect;
    r.max = Max(r.max, r.min);
    m_clipStack.push_back(r);
}

void DrawList::PopClipRect() {
    if (m_clipStack.size() > 1) m_clipStack.pop_back();
}

void DrawList::PrepareCmd(ID3D11ShaderResourceView* texture) {
    const Rect& clip = m_clipStack.back();
    if (!m_cmds.empty()) {
        DrawCmd& last = m_cmds.back();
        if (last.clip == clip && last.texture == texture) return;
        if (last.indexOffset == m_idx.size()) {
            last.clip = clip;
            last.texture = texture;
            return;
        }
    }
    DrawCmd cmd;
    cmd.clip = clip;
    cmd.texture = texture;
    cmd.indexOffset = static_cast<uint32_t>(m_idx.size());
    m_cmds.push_back(cmd);
}

void DrawList::PrimQuadIndices(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    m_idx.insert(m_idx.end(), {a, b, c, a, c, d});
}

void DrawList::PrimRectUV(const Vec2& a, const Vec2& c, const Vec2& uvA, const Vec2& uvC, uint32_t color) {
    const auto base = static_cast<uint32_t>(m_vtx.size());
    m_vtx.push_back({a, uvA, color});
    m_vtx.push_back({{c.x, a.y}, {uvC.x, uvA.y}, color});
    m_vtx.push_back({c, uvC, color});
    m_vtx.push_back({{a.x, c.y}, {uvA.x, uvC.y}, color});
    PrimQuadIndices(base, base + 1, base + 2, base + 3);
}

int DrawList::CircleSegments(float radius) const {
    constexpr float kMaxError = 0.3f;
    if (radius <= kMaxError) return 12;
    const float n = std::ceil(kPi / std::acos(1.0f - kMaxError / radius));
    return static_cast<int>(Clamp(n, 12.0f, 128.0f));
}

void DrawList::AddPolyline(const Vec2* points, size_t count, Color color, bool closed, float thickness) {
    if (!points || count < 2 || color.A() == 0 || !(thickness > 0.0f)) return;
    PrepareCmd(nullptr);

    const size_t segments = closed ? count : count - 1;
    m_normals.resize(count);
    for (size_t i = 0; i < segments; ++i) {
        const Vec2 d = Normalize(points[(i + 1) % count] - points[i]);
        m_normals[i] = {d.y, -d.x};
    }

    float offsets[4];
    uint32_t colors[4];
    int perPoint;
    const uint32_t solid = color.packed;
    const uint32_t clear = color.WithAlpha(0).packed;
    if (antiAliased) {
        if (thickness <= kFringe) {
            perPoint = 3;
            offsets[0] = kFringe;
            offsets[1] = 0.0f;
            offsets[2] = -kFringe;
            colors[0] = clear;
            colors[1] = thickness < 1.0f ? color.MulAlpha(thickness).packed : solid;
            colors[2] = clear;
        } else {
            const float half = (thickness - kFringe) * 0.5f;
            perPoint = 4;
            offsets[0] = half + kFringe;
            offsets[1] = half;
            offsets[2] = -half;
            offsets[3] = -half - kFringe;
            colors[0] = clear;
            colors[1] = solid;
            colors[2] = solid;
            colors[3] = clear;
        }
    } else {
        perPoint = 2;
        offsets[0] = thickness * 0.5f;
        offsets[1] = -thickness * 0.5f;
        colors[0] = solid;
        colors[1] = solid;
    }

    const auto base = static_cast<uint32_t>(m_vtx.size());
    for (size_t i = 0; i < count; ++i) {
        Vec2 n;
        if (!closed && i == 0) {
            n = m_normals[0];
        } else if (!closed && i == count - 1) {
            n = m_normals[count - 2];
        } else {
            n = (m_normals[(i + count - 1) % count] + m_normals[i]) * 0.5f;
            const float d2 = LengthSq(n);
            if (d2 > 1e-6f) n *= std::min(1.0f / d2, kMaxMiterScale);
        }
        for (int k = 0; k < perPoint; ++k) m_vtx.push_back({points[i] + n * offsets[k], m_whiteUV, colors[k]});
    }
    for (size_t i = 0; i < segments; ++i) {
        const uint32_t a = base + static_cast<uint32_t>(i * perPoint);
        const uint32_t b = base + static_cast<uint32_t>(((i + 1) % count) * perPoint);
        for (int k = 0; k < perPoint - 1; ++k) {
            const auto ku = static_cast<uint32_t>(k);
            PrimQuadIndices(a + ku, a + ku + 1, b + ku + 1, b + ku);
        }
    }
}

void DrawList::AddConvexPolyFilled(const Vec2* points, size_t count, Color color) {
    if (!points || count < 3 || color.A() == 0) return;
    PrepareCmd(nullptr);
    const auto base = static_cast<uint32_t>(m_vtx.size());

    if (!antiAliased) {
        for (size_t i = 0; i < count; ++i) m_vtx.push_back({points[i], m_whiteUV, color.packed});
        for (size_t i = 2; i < count; ++i)
            m_idx.insert(m_idx.end(), {base, base + static_cast<uint32_t>(i - 1), base + static_cast<uint32_t>(i)});
        return;
    }

    float area = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        const Vec2& p0 = points[i];
        const Vec2& p1 = points[(i + 1) % count];
        area += p0.x * p1.y - p1.x * p0.y;
    }
    const float sign = area < 0.0f ? -1.0f : 1.0f;

    m_normals.resize(count);
    for (size_t i = 0; i < count; ++i) {
        const Vec2 d = Normalize(points[(i + 1) % count] - points[i]);
        m_normals[i] = Vec2{d.y, -d.x} * sign;
    }

    const uint32_t solid = color.packed;
    const uint32_t clear = color.WithAlpha(0).packed;
    for (size_t i = 0; i < count; ++i) {
        Vec2 n = (m_normals[(i + count - 1) % count] + m_normals[i]) * 0.5f;
        const float d2 = LengthSq(n);
        if (d2 > 1e-6f) n *= std::min(1.0f / d2, kMaxMiterScale);
        n *= kFringe * 0.5f;
        m_vtx.push_back({points[i] - n, m_whiteUV, solid});
        m_vtx.push_back({points[i] + n, m_whiteUV, clear});
    }
    for (size_t i = 2; i < count; ++i)
        m_idx.insert(m_idx.end(), {base, base + static_cast<uint32_t>((i - 1) * 2), base + static_cast<uint32_t>(i * 2)});
    for (size_t i = 0; i < count; ++i) {
        const uint32_t inner0 = base + static_cast<uint32_t>(i * 2);
        const uint32_t inner1 = base + static_cast<uint32_t>(((i + 1) % count) * 2);
        m_idx.insert(m_idx.end(), {inner1, inner0, inner0 + 1, inner0 + 1, inner1 + 1, inner1});
    }
}

void DrawList::PathLineToMerge(const Vec2& p) {
    if (!m_path.empty() && LengthSq(m_path.back() - p) < 1e-4f) return;
    m_path.push_back(p);
}

void DrawList::PathArcTo(const Vec2& center, float radius, float angleMin, float angleMax, int segments) {
    if (radius <= 0.0f) {
        PathLineToMerge(center);
        return;
    }
    if (segments <= 0) {
        const float fraction = std::fabs(angleMax - angleMin) / (2.0f * kPi);
        segments = std::max(1, static_cast<int>(std::ceil(static_cast<float>(CircleSegments(radius)) * fraction)));
    }
    for (int i = 0; i <= segments; ++i) {
        const float a = angleMin + (angleMax - angleMin) * static_cast<float>(i) / static_cast<float>(segments);
        PathLineToMerge({center.x + std::cos(a) * radius, center.y + std::sin(a) * radius});
    }
}

void DrawList::PathRect(const Vec2& min, const Vec2& max, float rounding, uint32_t corners) {
    rounding = std::min(rounding, std::min(std::fabs(max.x - min.x), std::fabs(max.y - min.y)) * 0.5f);
    if (rounding < 0.5f || corners == Corner_None) {
        PathLineTo(min);
        PathLineTo({max.x, min.y});
        PathLineTo(max);
        PathLineTo({min.x, max.y});
        return;
    }
    const float rTL = (corners & Corner_TopLeft) ? rounding : 0.0f;
    const float rTR = (corners & Corner_TopRight) ? rounding : 0.0f;
    const float rBR = (corners & Corner_BottomRight) ? rounding : 0.0f;
    const float rBL = (corners & Corner_BottomLeft) ? rounding : 0.0f;
    PathArcTo({min.x + rTL, min.y + rTL}, rTL, kPi, kPi * 1.5f);
    PathArcTo({max.x - rTR, min.y + rTR}, rTR, kPi * 1.5f, kPi * 2.0f);
    PathArcTo({max.x - rBR, max.y - rBR}, rBR, 0.0f, kPi * 0.5f);
    PathArcTo({min.x + rBL, max.y - rBL}, rBL, kPi * 0.5f, kPi);
}

void DrawList::PathStroke(Color color, bool closed, float thickness) {
    if (closed && m_path.size() > 2 && LengthSq(m_path.back() - m_path.front()) < 1e-4f) m_path.pop_back();
    AddPolyline(m_path.data(), m_path.size(), color, closed, thickness);
    m_path.clear();
}

void DrawList::PathFillConvex(Color color) {
    if (m_path.size() > 3 && LengthSq(m_path.back() - m_path.front()) < 1e-4f) m_path.pop_back();
    AddConvexPolyFilled(m_path.data(), m_path.size(), color);
    m_path.clear();
}

void DrawList::AddLine(const Vec2& a, const Vec2& b, Color color, float thickness) {
    if (color.A() == 0) return;
    PathLineTo(a + Vec2{0.5f, 0.5f});
    PathLineTo(b + Vec2{0.5f, 0.5f});
    PathStroke(color, false, thickness);
}

void DrawList::AddRect(const Vec2& min, const Vec2& max, Color color, float rounding, float thickness, uint32_t corners) {
    if (color.A() == 0) return;
    PathRect(min + Vec2{0.5f, 0.5f}, max - Vec2{0.5f, 0.5f}, rounding, corners);
    PathStroke(color, true, thickness);
}

void DrawList::AddRectFilled(const Vec2& min, const Vec2& max, Color color, float rounding, uint32_t corners) {
    if (color.A() == 0 || max.x <= min.x || max.y <= min.y) return;
    if (rounding < 0.5f || corners == Corner_None) {
        PrepareCmd(nullptr);
        PrimRectUV(min, max, m_whiteUV, m_whiteUV, color.packed);
        return;
    }
    PathRect(min, max, rounding, corners);
    PathFillConvex(color);
}

void DrawList::AddRectFilledMultiColor(const Vec2& min, const Vec2& max, Color topLeft, Color topRight, Color bottomRight, Color bottomLeft) {
    if (max.x <= min.x || max.y <= min.y) return;
    if (((topLeft.packed | topRight.packed | bottomRight.packed | bottomLeft.packed) & 0xFF000000u) == 0) return;
    PrepareCmd(nullptr);
    const auto base = static_cast<uint32_t>(m_vtx.size());
    m_vtx.push_back({min, m_whiteUV, topLeft.packed});
    m_vtx.push_back({{max.x, min.y}, m_whiteUV, topRight.packed});
    m_vtx.push_back({max, m_whiteUV, bottomRight.packed});
    m_vtx.push_back({{min.x, max.y}, m_whiteUV, bottomLeft.packed});
    PrimQuadIndices(base, base + 1, base + 2, base + 3);
}

void DrawList::AddTriangle(const Vec2& a, const Vec2& b, const Vec2& c, Color color, float thickness) {
    if (color.A() == 0) return;
    PathLineTo(a);
    PathLineTo(b);
    PathLineTo(c);
    PathStroke(color, true, thickness);
}

void DrawList::AddTriangleFilled(const Vec2& a, const Vec2& b, const Vec2& c, Color color) {
    const Vec2 pts[3] = {a, b, c};
    AddConvexPolyFilled(pts, 3, color);
}

void DrawList::AddCircle(const Vec2& center, float radius, Color color, int segments, float thickness) {
    if (color.A() == 0 || radius <= 0.0f) return;
    if (segments <= 0) segments = CircleSegments(radius);
    segments = std::max(segments, 3);
    for (int i = 0; i < segments; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(segments);
        PathLineTo({center.x + std::cos(a) * radius, center.y + std::sin(a) * radius});
    }
    PathStroke(color, true, thickness);
}

void DrawList::AddCircleFilled(const Vec2& center, float radius, Color color, int segments) {
    if (color.A() == 0 || radius <= 0.0f) return;
    if (segments <= 0) segments = CircleSegments(radius);
    segments = std::max(segments, 3);
    for (int i = 0; i < segments; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(segments);
        PathLineTo({center.x + std::cos(a) * radius, center.y + std::sin(a) * radius});
    }
    PathFillConvex(color);
}

void DrawList::RenderTextRaw(const Font* font, const Vec2& pos, Color color, std::string_view utf8) {
    PrepareCmd(nullptr);
    const Rect& clip = m_clipStack.back();
    const uint32_t col = color.packed;
    float x = pos.x;
    float y = pos.y;
    const char* it = utf8.data();
    const char* end = it + utf8.size();
    while (it < end) {
        const uint32_t cp = DecodeUtf8(it, end);
        if (cp == '\n') {
            x = pos.x;
            y += font->LineHeight();
            continue;
        }
        if (cp == '\r') continue;
        if (cp == '\t') {
            if (const Glyph* space = font->FindGlyph(' ')) x += space->advance * 4.0f;
            continue;
        }
        const Glyph* g = font->FindGlyph(cp);
        if (!g) continue;
        if (g->visible) {
            const Vec2 a{x + g->x0, y + g->y0};
            const Vec2 c{x + g->x1, y + g->y1};
            if (c.x > clip.min.x && a.x < clip.max.x && c.y > clip.min.y && a.y < clip.max.y)
                PrimRectUV(a, c, {g->u0, g->v0}, {g->u1, g->v1}, col);
        }
        x += g->advance;
    }
}

void DrawList::AddText(const Font* font, const Vec2& pos, Color color, std::string_view utf8, uint32_t flags, Color effect) {
    if (!font || utf8.empty() || color.A() == 0) return;
    Vec2 p = pos;
    if (flags & (Text_CenterX | Text_CenterY | Text_Right)) {
        const Vec2 size = font->MeasureText(utf8);
        if (flags & Text_CenterX) p.x -= size.x * 0.5f;
        else if (flags & Text_Right) p.x -= size.x;
        if (flags & Text_CenterY) p.y -= size.y * 0.5f;
    }
    p = Round(p);
    const Color fx = effect.MulAlpha(static_cast<float>(color.A()) / 255.0f);
    if (flags & Text_Outline) {
        static constexpr float kOffsets[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
        for (const auto& o : kOffsets) RenderTextRaw(font, {p.x + o[0], p.y + o[1]}, fx, utf8);
    } else if (flags & Text_Shadow) {
        RenderTextRaw(font, {p.x + 1.0f, p.y + 1.0f}, fx, utf8);
    }
    RenderTextRaw(font, p, color, utf8);
}

void DrawList::AddImage(ID3D11ShaderResourceView* texture, const Vec2& min, const Vec2& max, const Vec2& uv0, const Vec2& uv1, Color tint) {
    if (!texture || tint.A() == 0) return;
    PrepareCmd(texture);
    PrimRectUV(min, max, uv0, uv1, tint.packed);
}

void DrawList::AddCornerBox(const Vec2& min, const Vec2& max, Color color, float thickness, float cornerFraction) {
    if (color.A() == 0) return;
    const Vec2 a = min + Vec2{0.5f, 0.5f};
    const Vec2 b = max - Vec2{0.5f, 0.5f};
    const float lx = (b.x - a.x) * Clamp(cornerFraction, 0.0f, 0.5f);
    const float ly = (b.y - a.y) * Clamp(cornerFraction, 0.0f, 0.5f);
    const Vec2 tl[3] = {{a.x + lx, a.y}, {a.x, a.y}, {a.x, a.y + ly}};
    const Vec2 tr[3] = {{b.x - lx, a.y}, {b.x, a.y}, {b.x, a.y + ly}};
    const Vec2 br[3] = {{b.x, b.y - ly}, {b.x, b.y}, {b.x - lx, b.y}};
    const Vec2 bl[3] = {{a.x + lx, b.y}, {a.x, b.y}, {a.x, b.y - ly}};
    AddPolyline(tl, 3, color, false, thickness);
    AddPolyline(tr, 3, color, false, thickness);
    AddPolyline(br, 3, color, false, thickness);
    AddPolyline(bl, 3, color, false, thickness);
}

void DrawList::AddOutlinedBox(const Vec2& min, const Vec2& max, Color color, Color outline, float thickness) {
    const Vec2 t{thickness, thickness};
    AddRect(min - t, max + t, outline, 0.0f, thickness);
    AddRect(min + t, max - t, outline, 0.0f, thickness);
    AddRect(min, max, color, 0.0f, thickness);
}

void DrawList::AddBar(const Vec2& min, const Vec2& max, float fraction, Color fill, Color background, Color outline, bool vertical) {
    fraction = Clamp(fraction, 0.0f, 1.0f);
    AddRectFilled(min - Vec2{1.0f, 1.0f}, max + Vec2{1.0f, 1.0f}, outline);
    AddRectFilled(min, max, background);
    if (vertical) {
        const float top = max.y - (max.y - min.y) * fraction;
        AddRectFilled({min.x, top}, max, fill);
    } else {
        const float right = min.x + (max.x - min.x) * fraction;
        AddRectFilled(min, {right, max.y}, fill);
    }
}

}
