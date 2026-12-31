#pragma once

namespace rdr::ui {

bool Context::Button(const char* label, Vec2 size) {
    const Style& s = m_style;
    const uint32_t id = MakeId(label);
    const std::string_view vis = VisibleLabel(label);
    const Vec2 textSize = m_font->MeasureText(vis);
    Vec2 sz = size;
    if (sz.x == 0.0f) sz.x = textSize.x + s.framePadding.x * 2.0f;
    else if (sz.x < 0.0f) sz.x = AvailableWidth();
    if (sz.y <= 0.0f) sz.y = s.frameHeight + 4.0f;
    const Rect r = ItemAlloc(sz);

    bool hovered = false;
    bool held = false;
    const bool pressed = ButtonBehavior(r, id, &hovered, &held);
    const float t = Animate(id, hovered ? 1.0f : 0.0f);
    const float p = Animate(id ^ kPressSalt, held ? 1.0f : 0.0f);
    const float liftY = -2.0f * t + p * 1.5f;
    const Rect br(r.min + Vec2{0.0f, liftY}, r.max + Vec2{0.0f, liftY});

    if (t > 0.02f && p < 0.9f) {
        m_list->AddRectFilled({br.min.x + 2.0f, br.max.y}, {br.max.x - 2.0f, br.max.y + 2.5f * t},
                              s.shadow.MulAlpha(0.45f * t * (1.0f - p)), s.frameRounding);
    }
    const Color baseBg = Color::Lerp(s.frameBg, s.frameHovered, t);
    const Color bg = Color::Lerp(baseBg, s.accent.MulAlpha(0.28f), p);
    m_list->AddRectFilled(br.min, br.max, bg, s.frameRounding);
    m_list->AddRect(br.min, br.max, Color::Lerp(s.border, s.accentHovered, std::max(p, t * 0.65f)), s.frameRounding);
    m_list->AddText(m_font, br.Center(), Color::Lerp(s.textDisabled, s.text, 0.75f + 0.25f * std::max(t, p)),
                    vis, Text_CenterX | Text_CenterY);
    return pressed;
}

bool Context::Checkbox(const char* label, bool* value) {
    const Style& s = m_style;
    const uint32_t id = MakeId(label);
    const std::string_view vis = VisibleLabel(label);
    constexpr float kSwitchW = 26.0f;
    constexpr float kSwitchH = 14.0f;
    const Rect r = ItemAlloc({std::max(60.0f, AvailableWidth()), std::max(kSwitchH, m_font->LineHeight())});

    bool hovered = false;
    const bool clicked = ButtonBehavior(r, id, &hovered, nullptr);
    if (clicked) *value = !*value;

    const float cy = std::floor(r.Center().y);
    const Rect sw(r.max.x - kSwitchW, cy - kSwitchH * 0.5f, r.max.x, cy + kSwitchH * 0.5f);
    const float on = Animate(id, *value ? 1.0f : 0.0f);
    const float hot = Animate(id ^ kHoverSalt, hovered ? 1.0f : 0.0f);

    const Color offTrack = Color::Lerp(s.frameBgDark, s.frameBg, hot);
    const Color trackCol = Color::Lerp(offTrack, s.accent, on);
    const Color borderCol = Color::Lerp(s.border.MulAlpha(0.75f), s.accentHovered.MulAlpha(0.5f), on);
    m_list->AddRectFilled(sw.min, sw.max, trackCol, kSwitchH * 0.5f);
    m_list->AddRect(sw.min, sw.max, borderCol, kSwitchH * 0.5f);

    const float knobX = Lerp(sw.min.x + kSwitchH * 0.5f, sw.max.x - kSwitchH * 0.5f, on);
    const float knobR = Lerp(3.3f, 3.9f, on);
    const Color knobCol = Color::Lerp(Color(120, 120, 136, 255), Color(14, 14, 18, 255), on);
    m_list->AddCircleFilled({knobX, cy}, knobR, knobCol, 16);

    m_list->AddText(m_font, {r.min.x, cy}, Color::Lerp(s.textDisabled, s.text, std::max(on, hot * 0.85f)), vis, Text_CenterY);
    return clicked;
}

}
