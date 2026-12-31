#pragma once

namespace rdr::ui {

bool Context::TabBar(const char* id, const char* const* labels, int count, int* current) {
    if (count <= 0) return false;
    const Style& s = m_style;
    const uint32_t barId = MakeId(id);
    const Rect r = ItemAlloc({std::max(50.0f, AvailableWidth()), s.frameHeight + 6.0f});
    const float tabW = r.Width() / static_cast<float>(count);
    m_list->AddRectFilled(r.min, r.max, s.childBg, s.frameRounding);

    bool changed = false;
    for (int i = 0; i < count; ++i) {
        const Rect t(std::floor(r.min.x + tabW * static_cast<float>(i)), r.min.y,
                     std::floor(r.min.x + tabW * static_cast<float>(i + 1)), r.max.y);
        const uint32_t tabId = HashCombine(barId, static_cast<uint32_t>(i) + 1u);
        bool hovered = false;
        if (ButtonBehavior(t, tabId, &hovered, nullptr) && *current != i) {
            *current = i;
            changed = true;
        }
        const float sel = Animate(tabId, *current == i ? 1.0f : 0.0f);
        const float hot = Animate(tabId ^ kHoverSalt, hovered ? 1.0f : 0.0f);
        if (sel > 0.01f) m_list->AddRectFilled(t.min, t.max, s.frameActive.MulAlpha(sel), s.frameRounding);
        else if (hot > 0.01f) m_list->AddRectFilled(t.min, t.max, s.frameHovered.MulAlpha(hot * 0.6f), s.frameRounding);
        if (sel > 0.01f) {
            const float half = (t.Width() * 0.5f - 10.0f) * sel;
            const float cx = t.Center().x;
            m_list->AddRectFilled({cx - half, t.max.y - 2.0f}, {cx + half, t.max.y}, s.accent.MulAlpha(sel), 1.0f);
        }
        m_list->AddText(m_font, t.Center(), Color::Lerp(s.textDisabled, s.text, std::max(sel, hot)), VisibleLabel(labels[i]),
                        Text_CenterX | Text_CenterY);
    }
    return changed;
}

bool Context::TabBarVertical(const char* id, const char* const* labels, int count, int* current, float width, float height, const TabIcon* icons) {
    if (count <= 0) return false;
    const Style& s = m_style;
    const uint32_t barId = MakeId(id);
    const Rect parent = CurrentLayout().content;
    const Vec2 pos = NextItemPos();
    const float h = height <= 0.0f ? std::max(40.0f, parent.max.y - pos.y) : height;
    const Rect r = ItemAlloc({width, h});

    constexpr float kPadY = 6.0f;
    constexpr float kGap = 4.0f;
    const float itemH = 30.0f;
    const float winLeft = r.min.x - s.windowPadding.x;
    const float railX = winLeft - 5.0f;
    const float railTop = r.min.y + kPadY + 2.0f;
    const float railBot = r.min.y + kPadY + static_cast<float>(count - 1) * (itemH + kGap) + itemH - 2.0f;
    constexpr float kCorner = 4.0f;
    bool changed = false;

    m_list->PushClipRect(Rect(railX - 4.0f, r.min.y, r.max.x, r.max.y));
    m_list->PathClear();
    m_list->PathLineTo({winLeft + 1.0f, railTop});
    m_list->PathArcTo({railX + kCorner, railTop + kCorner}, kCorner, kPi * 1.5f, kPi, 8);
    m_list->PathArcTo({railX + kCorner, railBot - kCorner}, kCorner, kPi, kPi * 0.5f, 8);
    m_list->PathLineTo({winLeft + 1.0f, railBot});
    m_list->PathStroke(s.border, false, 2.0f);

    for (int i = 0; i < count; ++i) {
        const float y0 = r.min.y + kPadY + static_cast<float>(i) * (itemH + kGap);
        const Rect t(r.min.x - 2.0f, y0, r.max.x - 4.0f, y0 + itemH);
        const uint32_t tabId = HashCombine(barId, static_cast<uint32_t>(i) + 1u);
        bool hovered = false;
        if (ButtonBehavior(t, tabId, &hovered, nullptr) && *current != i) {
            *current = i;
            changed = true;
        }
        const float sel = Animate(tabId, *current == i ? 1.0f : 0.0f);
        const float hot = Animate(tabId ^ kHoverSalt, hovered ? 1.0f : 0.0f);

        if (sel > 0.01f) {
            m_list->AddRectFilled(t.min, t.max, s.accent.MulAlpha(0.09f * sel), 5.0f);
        } else if (hot > 0.01f) {
            m_list->AddRectFilled(t.min, t.max, s.text.MulAlpha(0.035f * hot), 5.0f);
        }

        const float slideX = sel * 3.0f + hot * (1.0f - sel) * 1.5f;
        const bool hasIcon = icons && icons[i] != TabIcon::None;
        if (hasIcon) {
            const Color iconCol = Color::Lerp(s.textDisabled, s.accentHovered, std::max(sel, hot * 0.7f));
            const Vec2 iconPos{t.min.x + 15.0f + slideX, t.Center().y};
            if (m_iconFont) {
                if (const char* glyph = TabIconGlyph(icons[i])) {
                    m_list->AddText(m_iconFont, iconPos, iconCol, glyph, Text_CenterX | Text_CenterY);
                }
            } else {
                DrawVectorIcon(*m_list, icons[i], iconPos, iconCol);
            }
        }
        const float textOffsetX = hasIcon ? 29.0f : 10.0f;
        const Color textCol = Color::Lerp(s.textDisabled, s.text, std::max(sel, hot * 0.85f));
        m_list->AddText(m_font, {t.min.x + textOffsetX + slideX, t.Center().y}, textCol, VisibleLabel(labels[i]), Text_CenterY);
    }

    if (current && *current >= 0 && *current < count) {
        const float targetOffset = static_cast<float>(*current) * (itemH + kGap);
        const float indY = r.min.y + kPadY + Animate(barId ^ kIndicatorSalt, targetOffset);
        m_list->AddRectFilled({railX - 1.5f, indY + 6.0f}, {railX + 1.5f, indY + itemH - 6.0f}, s.accent, 1.5f);
    }
    m_list->PopClipRect();
    return changed;
}

}
