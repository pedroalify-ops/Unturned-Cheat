#pragma once

#include "Color.h"
#include "Font.h"
#include "Math.h"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace rdr {

struct Vertex {
    Vec2 pos;
    Vec2 uv;
    uint32_t color;
};
static_assert(sizeof(Vertex) == 20, "Vertex must match the D3D11 input layout");

struct DrawCmd {
    Rect clip;
    ID3D11ShaderResourceView* texture = nullptr;
    uint32_t indexOffset = 0;
};

enum TextFlags : uint32_t {
    Text_None = 0,
    Text_Shadow = 1u << 0,
    Text_Outline = 1u << 1,
    Text_CenterX = 1u << 2,
    Text_CenterY = 1u << 3,
    Text_Right = 1u << 4,
};

enum CornerFlags : uint32_t {
    Corner_None = 0,
    Corner_TopLeft = 1u << 0,
    Corner_TopRight = 1u << 1,
    Corner_BottomRight = 1u << 2,
    Corner_BottomLeft = 1u << 3,
    Corner_Top = Corner_TopLeft | Corner_TopRight,
    Corner_Bottom = Corner_BottomLeft | Corner_BottomRight,
    Corner_All = 0xFu,
};

class DrawList {
public:
    explicit DrawList(const FontAtlas* atlas = nullptr);

    void SetAtlas(const FontAtlas* atlas) { m_atlas = atlas; }
    void Clear(const Rect& fullClip);
    void ScaleAlpha(float factor);
    void ScaleFromCenter(Vec2 origin, float scale);

    bool antiAliased = true;

    void PushClipRect(const Rect& rect, bool intersectWithCurrent = true);
    void PopClipRect();
    const Rect& CurrentClip() const { return m_clipStack.back(); }

    void AddLine(const Vec2& a, const Vec2& b, Color color, float thickness = 1.0f);
    void AddRect(const Vec2& min, const Vec2& max, Color color, float rounding = 0.0f, float thickness = 1.0f, uint32_t corners = Corner_All);
    void AddRectFilled(const Vec2& min, const Vec2& max, Color color, float rounding = 0.0f, uint32_t corners = Corner_All);
    void AddRectFilledMultiColor(const Vec2& min, const Vec2& max, Color topLeft, Color topRight, Color bottomRight, Color bottomLeft);
    void AddTriangle(const Vec2& a, const Vec2& b, const Vec2& c, Color color, float thickness = 1.0f);
    void AddTriangleFilled(const Vec2& a, const Vec2& b, const Vec2& c, Color color);
    void AddCircle(const Vec2& center, float radius, Color color, int segments = 0, float thickness = 1.0f);
    void AddCircleFilled(const Vec2& center, float radius, Color color, int segments = 0);
    void AddPolyline(const Vec2* points, size_t count, Color color, bool closed, float thickness = 1.0f);
    void AddConvexPolyFilled(const Vec2* points, size_t count, Color color);
    void AddText(const Font* font, const Vec2& pos, Color color, std::string_view utf8, uint32_t flags = Text_None, Color effect = Color(0, 0, 0, 255));
    void AddImage(ID3D11ShaderResourceView* texture, const Vec2& min, const Vec2& max,
                  const Vec2& uv0 = {0.0f, 0.0f}, const Vec2& uv1 = {1.0f, 1.0f}, Color tint = Color(255, 255, 255, 255));

    void AddCornerBox(const Vec2& min, const Vec2& max, Color color, float thickness = 1.0f, float cornerFraction = 0.25f);
    void AddOutlinedBox(const Vec2& min, const Vec2& max, Color color, Color outline, float thickness = 1.0f);
    void AddBar(const Vec2& min, const Vec2& max, float fraction, Color fill, Color background, Color outline, bool vertical);

    void PathClear() { m_path.clear(); }
    void PathLineTo(const Vec2& p) { m_path.push_back(p); }
    void PathArcTo(const Vec2& center, float radius, float angleMin, float angleMax, int segments = 0);
    void PathRect(const Vec2& min, const Vec2& max, float rounding = 0.0f, uint32_t corners = Corner_All);
    void PathStroke(Color color, bool closed, float thickness = 1.0f);
    void PathFillConvex(Color color);

    const std::vector<Vertex>& Vertices() const { return m_vtx; }
    const std::vector<uint32_t>& Indices() const { return m_idx; }
    const std::vector<DrawCmd>& Commands() const { return m_cmds; }

private:
    void PrepareCmd(ID3D11ShaderResourceView* texture);
    void PrimRectUV(const Vec2& a, const Vec2& c, const Vec2& uvA, const Vec2& uvC, uint32_t color);
    void PrimQuadIndices(uint32_t a, uint32_t b, uint32_t c, uint32_t d);
    void RenderTextRaw(const Font* font, const Vec2& pos, Color color, std::string_view utf8);
    void PathLineToMerge(const Vec2& p);
    int CircleSegments(float radius) const;

    const FontAtlas* m_atlas = nullptr;
    Vec2 m_whiteUV;
    std::vector<Vertex> m_vtx;
    std::vector<uint32_t> m_idx;
    std::vector<DrawCmd> m_cmds;
    std::vector<Rect> m_clipStack;
    std::vector<Vec2> m_path;
    std::vector<Vec2> m_normals;
};

}
