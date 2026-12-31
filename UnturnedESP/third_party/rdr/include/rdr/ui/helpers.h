#pragma once

namespace rdr::ui {

struct Context::WindowState {
    uint32_t id = 0;
    Vec2 pos;
    Vec2 size;
    Vec2 targetSize;
    uint32_t flags = 0;
    Rect rect;
    uint64_t lastFrame = 0;
    float openAnim = 0.0f;
    bool closing = false;
    DrawList list;
};

namespace {

constexpr uint32_t kMoveSalt = 0x4D4F5645u;
constexpr uint32_t kSizeSalt = 0x53495A45u;
constexpr uint32_t kCloseSalt = 0x434C4F53u;
constexpr uint32_t kHoverSalt = 0x484F5652u;
constexpr uint32_t kIndicatorSalt = 0x494E4449u;
constexpr uint32_t kSliderSalt = 0x534C4452u;
constexpr uint32_t kPressSalt = 0x50524553u;
constexpr uint32_t kOpenSalt = 0x4F50454Eu;
constexpr uint32_t kScrollSalt = 0x5343524Cu;

float SmoothStep(float t) {
    t = Clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

uint32_t Fnv1a(std::string_view s, uint32_t seed) {
    uint32_t h = 2166136261u ^ seed;
    for (const char c : s) {
        h ^= static_cast<uint8_t>(c);
        h *= 16777619u;
    }
    return h ? h : 1u;
}

uint32_t HashCombine(uint32_t id, uint32_t value) {
    const uint32_t h = id ^ (value + 0x9E3779B9u + (id << 6) + (id >> 2));
    return h ? h : 1u;
}

std::string_view VisibleLabel(const char* label) {
    const char* hidden = std::strstr(label, "##");
    return hidden ? std::string_view(label, static_cast<size_t>(hidden - label)) : std::string_view(label);
}

Rect FitPopup(Rect r, const Rect& anchor, Vec2 display) {
    const float h = r.Height();
    if (r.max.y > display.y && anchor.min.y - 4.0f - h >= 0.0f) {
        r.min.y = anchor.min.y - 4.0f - h;
        r.max.y = anchor.min.y - 4.0f;
    }
    if (r.max.x > display.x) {
        const float shift = r.max.x - display.x;
        r.min.x -= shift;
        r.max.x -= shift;
    }
    if (r.min.x < 0.0f) {
        r.max.x -= r.min.x;
        r.min.x = 0.0f;
    }
    return Rect(Round(r.min), Round(r.max));
}

void DrawChecker(DrawList& dl, const Rect& r, float cell) {
    dl.AddRectFilled(r.min, r.max, Color(200, 200, 200, 255));
    dl.PushClipRect(r);
    int row = 0;
    for (float y = r.min.y; y < r.max.y; y += cell, ++row) {
        int col = row & 1;
        for (float x = r.min.x; x < r.max.x; x += cell, ++col)
            if (col & 1) dl.AddRectFilled({x, y}, {x + cell, y + cell}, Color(130, 130, 130, 255));
    }
    dl.PopClipRect();
}

void DrawVectorIcon(DrawList& dl, TabIcon icon, Vec2 c, Color col) {
    switch (icon) {
    case TabIcon::Aim: {
        dl.AddCircle(c, 4.5f, col, 20, 1.25f);
        dl.AddLine({c.x - 6.5f, c.y}, {c.x - 2.5f, c.y}, col, 1.25f);
        dl.AddLine({c.x + 2.5f, c.y}, {c.x + 6.5f, c.y}, col, 1.25f);
        dl.AddLine({c.x, c.y - 6.5f}, {c.x, c.y - 2.5f}, col, 1.25f);
        dl.AddLine({c.x, c.y + 2.5f}, {c.x, c.y + 6.5f}, col, 1.25f);
        break;
    }
    case TabIcon::Players: {
        dl.AddCircle({c.x, c.y - 2.8f}, 2.5f, col, 16, 1.25f);
        dl.PathClear();
        dl.PathArcTo({c.x, c.y + 5.8f}, 5.0f, kPi * 1.15f, kPi * 1.85f, 12);
        dl.PathStroke(col, false, 1.25f);
        break;
    }
    case TabIcon::Loot: {
        const Vec2 boxMin{c.x - 5.0f, c.y - 4.5f};
        const Vec2 boxMax{c.x + 5.0f, c.y + 5.0f};
        dl.AddRect(boxMin, boxMax, col, 1.5f, 1.25f);
        dl.AddLine({boxMin.x + 0.5f, c.y - 1.2f}, {boxMax.x - 0.5f, c.y - 1.2f}, col, 1.15f);
        dl.AddLine({c.x - 2.0f, c.y + 1.2f}, {c.x + 2.0f, c.y + 1.2f}, col, 1.25f);
        break;
    }
    case TabIcon::World: {
        dl.AddCircle(c, 5.5f, col, 24, 1.25f);
        dl.AddLine({c.x - 5.2f, c.y}, {c.x + 5.2f, c.y}, col, 1.1f);
        dl.AddLine({c.x, c.y - 5.2f}, {c.x, c.y + 5.2f}, col, 1.1f);
        break;
    }
    default:
        break;
    }
}

void DrawMediaIcon(DrawList& dl, MediaIcon icon, Vec2 c, Color col) {
    switch (icon) {
    case MediaIcon::Prev:
        dl.AddRectFilled({c.x - 5.0f, c.y - 4.5f}, {c.x - 3.3f, c.y + 4.5f}, col, 0.8f);
        dl.AddTriangleFilled({c.x - 2.0f, c.y}, {c.x + 4.5f, c.y - 4.5f}, {c.x + 4.5f, c.y + 4.5f}, col);
        break;
    case MediaIcon::Play:
        dl.AddTriangleFilled({c.x - 3.5f, c.y - 5.0f}, {c.x + 5.0f, c.y}, {c.x - 3.5f, c.y + 5.0f}, col);
        break;
    case MediaIcon::Pause:
        dl.AddRectFilled({c.x - 4.0f, c.y - 4.5f}, {c.x - 1.5f, c.y + 4.5f}, col, 0.8f);
        dl.AddRectFilled({c.x + 1.5f, c.y - 4.5f}, {c.x + 4.0f, c.y + 4.5f}, col, 0.8f);
        break;
    case MediaIcon::Next:
        dl.AddTriangleFilled({c.x - 4.5f, c.y - 4.5f}, {c.x + 2.0f, c.y}, {c.x - 4.5f, c.y + 4.5f}, col);
        dl.AddRectFilled({c.x + 3.3f, c.y - 4.5f}, {c.x + 5.0f, c.y + 4.5f}, col, 0.8f);
        break;
    case MediaIcon::VolumeOn: {
        const Vec2 body[4] = {{c.x - 5.0f, c.y - 2.2f}, {c.x - 2.2f, c.y - 2.2f},
                              {c.x + 1.0f, c.y - 4.8f}, {c.x + 1.0f, c.y + 4.8f}};
        dl.AddRectFilled({c.x - 5.2f, c.y - 2.0f}, {c.x - 2.2f, c.y + 2.0f}, col);
        dl.AddTriangleFilled({c.x - 2.5f, c.y}, {c.x + 1.0f, c.y - 4.5f}, {c.x + 1.0f, c.y + 4.5f}, col);
        dl.PathClear();
        dl.PathArcTo({c.x + 1.5f, c.y}, 3.2f, -0.7f, 0.7f, 8);
        dl.PathStroke(col, false, 1.2f);
        dl.PathClear();
        dl.PathArcTo({c.x + 1.5f, c.y}, 5.5f, -0.75f, 0.75f, 8);
        dl.PathStroke(col, false, 1.2f);
        (void)body;
        break;
    }
    case MediaIcon::VolumeOff:
        dl.AddRectFilled({c.x - 5.2f, c.y - 2.0f}, {c.x - 2.2f, c.y + 2.0f}, col);
        dl.AddTriangleFilled({c.x - 2.5f, c.y}, {c.x + 1.0f, c.y - 4.5f}, {c.x + 1.0f, c.y + 4.5f}, col);
        dl.AddLine({c.x + 2.5f, c.y - 2.5f}, {c.x + 6.5f, c.y + 2.5f}, col, 1.3f);
        dl.AddLine({c.x + 2.5f, c.y + 2.5f}, {c.x + 6.5f, c.y - 2.5f}, col, 1.3f);
        break;
    }
}

const char* TabIconGlyph(TabIcon icon) {
    switch (icon) {
    case TabIcon::Aim:     return fa::kCrosshairs;
    case TabIcon::Players: return fa::kUsers;
    case TabIcon::Loot:    return fa::kBoxOpen;
    case TabIcon::World:   return fa::kGlobe;
    case TabIcon::Palette: return "\xEF\x94\xBF"; 
    case TabIcon::Settings:return "\xEF\x80\x93"; 
    default:               return nullptr;
    }
}

const char* MediaIconGlyph(MediaIcon icon) {
    switch (icon) {
    case MediaIcon::Prev:      return fa::kBackward;
    case MediaIcon::Play:      return fa::kPlay;
    case MediaIcon::Pause:     return fa::kPause;
    case MediaIcon::Next:      return fa::kForward;
    case MediaIcon::VolumeOn:  return fa::kVolumeHigh;
    case MediaIcon::VolumeOff: return fa::kVolumeX;
    }
    return nullptr;
}

}

Context::Context() : m_overlay(std::make_unique<DrawList>()), m_notifyList(std::make_unique<DrawList>()) {}

Context::~Context() = default;

void Context::SetFonts(const Font* font, const Font* titleFont) {
    m_font = font;
    m_titleFont = titleFont ? titleFont : font;
}

Context::WindowState* Context::FindWindow(uint32_t id) {
    for (auto& w : m_windows)
        if (w->id == id) return w.get();
    return nullptr;
}

void Context::NewFrame(Renderer& renderer, const Input& input) {
    m_input = &input;
    m_atlas = &renderer.Fonts();
    m_displaySize = renderer.DisplaySize();
    m_dt = input.DeltaTime();
    ++m_frame;
    m_keybindInputConsumed = m_keybindWaitId != 0;
    if (!m_font) m_font = m_atlas->DefaultFont();
    if (!m_titleFont) m_titleFont = m_font;
    if (!m_smallFont) m_smallFont = m_font;

    const Rect full(0.0f, 0.0f, m_displaySize.x, m_displaySize.y);
    m_overlay->SetAtlas(m_atlas);
    m_overlay->Clear(full);

    if (m_popupOwner && !m_popupDrawn) ClosePopup();
    m_popupRectPrev = m_popupOwner ? m_popupRect : Rect{};
    m_popupDrawn = false;

    const Vec2 mouse = input.MousePos();
    const bool mouseOnPopup = m_popupOwner != 0 && m_popupRectPrev.Contains(mouse);
    m_hoveredWindow = nullptr;
    if (!mouseOnPopup) {
        for (auto it = m_zOrder.rbegin(); it != m_zOrder.rend(); ++it) {
            WindowState* w = *it;
            if (!w->closing && w->lastFrame + 1 == m_frame && w->rect.Contains(mouse)) {
                m_hoveredWindow = w;
                break;
            }
        }
    }
    if (m_hoveredWindow && input.MouseClicked(0) && m_activeId == 0) {
        auto it = std::find(m_zOrder.begin(), m_zOrder.end(), m_hoveredWindow);
        if (it != m_zOrder.end()) {
            m_zOrder.erase(it);
            m_zOrder.push_back(m_hoveredWindow);
        }
    }
    if (m_activeId && !input.MouseDown(0) && !input.MouseReleased(0)) m_activeId = 0;

    m_wantsMouse = m_hoveredWindow != nullptr || mouseOnPopup || m_activeId != 0 || m_keybindInputConsumed;
    m_current = nullptr;
    m_list = nullptr;
    m_layouts.clear();
}

void Context::Render(Renderer& renderer) {
    if (m_keybindWaitId && m_keybindLastFrame != m_frame) {
        m_keybindWaitId = 0;
        m_keybindCapture.Cancel();
    }
    if (m_input && m_popupOwner && (m_input->MouseClicked(0) || m_input->MouseClicked(1))) {
        const Vec2 m = m_input->MousePos();
        if (!m_popupRect.Contains(m) && !m_popupOwnerRect.Contains(m)) ClosePopup();
    }
    if (m_popupOwner) {
        const float k = 1.0f - std::exp(-18.0f * std::max(0.0f, m_dt));
        m_popupAnim += (1.0f - m_popupAnim) * k;
    }
    for (WindowState* w : m_zOrder)
        if (w->lastFrame == m_frame) renderer.Submit(w->list);
    if (m_popupOwner && m_popupAnim < 0.999f) {
        const float ease = SmoothStep(m_popupAnim);
        m_overlay->ScaleFromCenter(m_popupRect.Center(), Lerp(0.94f, 1.0f, ease));
        m_overlay->ScaleAlpha(ease);
    }
    renderer.Submit(*m_overlay);
    RenderNotifications(renderer);
}

uint32_t Context::MakeId(const char* label) const {
    const uint32_t seed = m_layouts.empty() ? 0u : m_layouts.back().idSeed;
    return Fnv1a(label, seed);
}

Vec2 Context::NextItemPos() const {
    const Layout& l = CurrentLayout();
    return l.sameLine ? Vec2{l.lastItem.max.x + l.sameLineSpacing, l.lineY} : l.cursor;
}

Rect Context::ItemAlloc(Vec2 size) {
    Layout& l = CurrentLayout();
    Vec2 p;
    if (l.sameLine) {
        p = {l.lastItem.max.x + l.sameLineSpacing, l.lineY};
        l.lineHeight = std::max(l.lineHeight, size.y);
    } else {
        p = l.cursor;
        l.lineY = p.y;
        l.lineHeight = size.y;
    }
    l.sameLine = false;
    p = Round(p);
    const Rect r(p, p + size);
    l.cursor = {l.content.min.x, l.lineY + l.lineHeight + m_style.itemSpacing.y};
    l.lastItem = r;
    l.maxBottom = std::max(l.maxBottom, r.max.y);
    return r;
}

bool Context::Hoverable(const Rect& rect, uint32_t id) const {
    if (m_keybindInputConsumed && m_keybindWaitId != id) return false;
    const Vec2 m = m_input->MousePos();
    if (!rect.Contains(m)) return false;
    if (!m_list->CurrentClip().Contains(m)) return false;
    if (m_activeId != 0 && m_activeId != id) return false;
    if (m_inPopup) return true;
    if (m_hoveredWindow != m_current) return false;
    if (m_popupOwner && m_popupRectPrev.Contains(m)) return false;
    return true;
}

bool Context::ButtonBehavior(const Rect& rect, uint32_t id, bool* hovered, bool* held) {
    const bool h = Hoverable(rect, id);
    if (h && m_input->MouseClicked(0) && m_activeId == 0) m_activeId = id;
    bool pressed = false;
    bool down = false;
    if (m_activeId == id) {
        down = m_input->MouseDown(0);
        if (!down) {
            pressed = rect.Contains(m_input->MousePos());
            m_activeId = 0;
        }
    }
    if (hovered) *hovered = h || m_activeId == id;
    if (held) *held = down;
    return pressed;
}

bool Context::DragBehavior(const Rect& rect, uint32_t id) {
    if (Hoverable(rect, id) && m_input->MouseClicked(0) && m_activeId == 0) m_activeId = id;
    if (m_activeId != id) return false;
    const bool apply = m_input->MouseDown(0) || m_input->MouseClicked(0);
    if (!m_input->MouseDown(0)) m_activeId = 0;
    return apply;
}

float Context::Animate(uint32_t id, float target) {
    auto [it, inserted] = m_anim.try_emplace(id, target);
    float& v = it->second;
    if (!inserted) {
        const float k = 1.0f - std::exp(-m_style.animationSpeed * std::max(0.0f, m_dt));
        v += (target - v) * k;
    }
    return v;
}

void Context::DrawLabel(DrawList& list, const Vec2& pos, const char* label, Color color) {
    list.AddText(m_font, pos, color, VisibleLabel(label), Text_CenterY);
}

void Context::OpenPopup(uint32_t owner, const Rect& ownerRect) {
    m_popupOwner = owner;
    m_popupOwnerRect = ownerRect;
    m_popupRect = {};
    m_popupAnim = 0.0f;
    m_popupDrawn = true;
}

void Context::ClosePopup() {
    m_popupOwner = 0;
    m_popupRect = {};
    m_popupOwnerRect = {};
    m_popupAnim = 0.0f;
}

bool Context::BeginPopupArea(const Rect& rect) {
    m_popupDrawn = true;
    m_popupRect = rect;
    m_popupSavedList = m_list;
    m_list = m_overlay.get();
    m_inPopup = true;
    const float slide = (1.0f - SmoothStep(m_popupAnim)) * 6.0f;
    const Rect animRect(rect.min + Vec2{0.0f, slide}, rect.max + Vec2{0.0f, slide});
    const Style& s = m_style;
    for (int i = 1; i <= 5; ++i)
        m_list->AddRect(animRect.min - Vec2{float(i), float(i)}, animRect.max + Vec2{float(i), float(i)},
                        s.shadow.MulAlpha(1.0f - float(i) / 6.0f), s.frameRounding + float(i));
    m_list->AddRectFilled(animRect.min, animRect.max, s.popupBg, s.frameRounding);
    m_list->AddRect(animRect.min, animRect.max, s.border, s.frameRounding);
    m_list->PushClipRect(animRect);
    return true;
}

void Context::EndPopupArea() {
    m_list->PopClipRect();
    m_list = m_popupSavedList;
    m_popupSavedList = nullptr;
    m_inPopup = false;
}

}
