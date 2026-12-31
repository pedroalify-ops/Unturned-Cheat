#pragma once

namespace rdr::ui {

bool Context::Combo(const char* label, int* current, const char* const* items, int count) {
    const Style& s = m_style;
    const uint32_t id = MakeId(label);
    const float lineH = m_font->LineHeight();
    const Rect r = ItemAlloc({std::max(50.0f, AvailableWidth()), lineH + 3.0f + s.frameHeight});
    const Rect f(r.min.x, r.max.y - s.frameHeight, r.max.x, r.max.y);

    bool hovered = false;
    const bool clicked = ButtonBehavior(f, id, &hovered, nullptr);
    bool open = m_popupOwner == id;
    if (clicked) {
        if (open) ClosePopup();
        else OpenPopup(id, f);
        open = !open;
    }

    const float hot = Animate(id, (hovered || open) ? 1.0f : 0.0f);
    const float openAnim = Animate(id ^ kOpenSalt, open ? 1.0f : 0.0f);
    m_list->AddText(m_font, r.min, Color::Lerp(s.textDisabled, s.text, std::max(hot * 0.5f, openAnim * 0.85f)), VisibleLabel(label));
    m_list->AddRectFilled(f.min, f.max, Color::Lerp(s.frameBgDark, s.frameBg, hot), 5.0f);
    m_list->AddRect(f.min, f.max, Color::Lerp(s.border.MulAlpha(0.75f), s.accent, std::max(openAnim, hot * 0.5f)), 5.0f);
    const char* preview = (current && *current >= 0 && *current < count) ? items[*current] : "-";
    m_list->PushClipRect(Rect(f.min.x, f.min.y, f.max.x - 22.0f, f.max.y));
    m_list->AddText(m_font, {f.min.x + s.framePadding.x + 1.0f, f.Center().y},
                    Color::Lerp(s.text.MulAlpha(0.88f), s.text, std::max(hot, openAnim)), preview, Text_CenterY);
    m_list->PopClipRect();

    const Vec2 c = Round(Vec2{f.max.x - 12.0f, f.Center().y});
    const float ang = openAnim * kPi;
    const float ca = std::cos(ang);
    const float sa = std::sin(ang);
    auto rot = [&](Vec2 p) -> Vec2 {
        return {c.x + p.x * ca - p.y * sa, c.y + p.x * sa + p.y * ca};
    };
    const Color arrowCol = Color::Lerp(s.textDisabled, s.accentHovered, std::max(openAnim, hot * 0.6f));
    m_list->AddLine(rot({-3.5f, -1.5f}), rot({0.0f, 2.0f}), arrowCol, 1.35f);
    m_list->AddLine(rot({0.0f, 2.0f}), rot({3.5f, -1.5f}), arrowCol, 1.35f);

    bool changed = false;
    if (open && count > 0) {
        const float itemH = s.frameHeight;
        const float pad = 4.0f;
        const Rect desired(f.min.x, f.max.y + 4.0f, f.max.x, f.max.y + 4.0f + itemH * static_cast<float>(count) + pad * 2.0f);
        const Rect pr = FitPopup(desired, f, m_displaySize);
        BeginPopupArea(pr);
        for (int i = 0; i < count; ++i) {
            const Rect ir(pr.min.x + pad, pr.min.y + pad + itemH * static_cast<float>(i), pr.max.x - pad,
                          pr.min.y + pad + itemH * static_cast<float>(i + 1));
            const uint32_t itemId = HashCombine(id, static_cast<uint32_t>(i) + 1u);
            bool itemHovered = false;
            if (ButtonBehavior(ir, itemId, &itemHovered, nullptr)) {
                *current = i;
                changed = true;
                ClosePopup();
            }
            const bool selected = *current == i;
            const float itemHot = Animate(itemId ^ kHoverSalt, itemHovered ? 1.0f : 0.0f);
            const float itemSel = Animate(itemId, selected ? 1.0f : 0.0f);
            if (itemSel > 0.01f) {
                m_list->AddRectFilled(ir.min, ir.max, s.accent.MulAlpha(0.14f * itemSel), 4.0f);
                m_list->AddRectFilled({ir.min.x + 2.0f, ir.min.y + 5.0f}, {ir.min.x + 4.5f, ir.max.y - 5.0f},
                                      s.accent.MulAlpha(itemSel), 1.25f);
            } else if (itemHot > 0.01f) {
                m_list->AddRectFilled(ir.min, ir.max, s.text.MulAlpha(0.05f * itemHot), 4.0f);
            }
            const Color tc = Color::Lerp(Color::Lerp(s.textDisabled, s.text, 0.55f + 0.45f * itemHot),
                                         s.accentHovered, itemSel);
            const float sx = itemSel * 4.0f + itemHot * 2.5f;
            m_list->AddText(m_font, {ir.min.x + s.framePadding.x + sx, ir.Center().y}, tc, items[i], Text_CenterY);
        }
        EndPopupArea();
        if (changed) m_popupDrawn = true;
    }
    return changed;
}

bool Context::MultiCombo(const char* label, bool* flags, const char* const* items, int count) {
    const Style& s = m_style;
    const uint32_t id = MakeId(label);
    const float lineH = m_font->LineHeight();
    const Rect r = ItemAlloc({std::max(50.0f, AvailableWidth()), lineH + 3.0f + s.frameHeight});
    const Rect f(r.min.x, r.max.y - s.frameHeight, r.max.x, r.max.y);

    bool hovered = false;
    const bool clicked = ButtonBehavior(f, id, &hovered, nullptr);
    bool open = m_popupOwner == id;
    if (clicked) {
        if (open) ClosePopup();
        else OpenPopup(id, f);
        open = !open;
    }

    std::string preview;
    for (int i = 0; i < count; ++i) {
        if (!flags[i]) continue;
        if (!preview.empty()) preview += ", ";
        preview += items[i];
    }
    if (preview.empty()) preview = "None";

    const float hot = Animate(id, (hovered || open) ? 1.0f : 0.0f);
    const float openAnim = Animate(id ^ kOpenSalt, open ? 1.0f : 0.0f);
    m_list->AddText(m_font, r.min, Color::Lerp(s.textDisabled, s.text, std::max(hot * 0.5f, openAnim * 0.85f)), VisibleLabel(label));
    m_list->AddRectFilled(f.min, f.max, Color::Lerp(s.frameBgDark, s.frameBg, hot), 5.0f);
    m_list->AddRect(f.min, f.max, Color::Lerp(s.border.MulAlpha(0.75f), s.accent, std::max(openAnim, hot * 0.5f)), 5.0f);
    m_list->PushClipRect(Rect(f.min.x, f.min.y, f.max.x - 22.0f, f.max.y));
    m_list->AddText(m_font, {f.min.x + s.framePadding.x + 1.0f, f.Center().y},
                    Color::Lerp(s.text.MulAlpha(0.88f), s.text, std::max(hot, openAnim)), preview, Text_CenterY);
    m_list->PopClipRect();

    const Vec2 c = Round(Vec2{f.max.x - 12.0f, f.Center().y});
    const float ang = openAnim * kPi;
    const float ca = std::cos(ang);
    const float sa = std::sin(ang);
    auto rot = [&](Vec2 p) -> Vec2 {
        return {c.x + p.x * ca - p.y * sa, c.y + p.x * sa + p.y * ca};
    };
    const Color arrowCol = Color::Lerp(s.textDisabled, s.accentHovered, std::max(openAnim, hot * 0.6f));
    m_list->AddLine(rot({-3.5f, -1.5f}), rot({0.0f, 2.0f}), arrowCol, 1.35f);
    m_list->AddLine(rot({0.0f, 2.0f}), rot({3.5f, -1.5f}), arrowCol, 1.35f);

    bool changed = false;
    if (open && count > 0) {
        const float itemH = s.frameHeight;
        const float pad = 4.0f;
        const Rect desired(f.min.x, f.max.y + 4.0f, f.max.x, f.max.y + 4.0f + itemH * static_cast<float>(count) + pad * 2.0f);
        const Rect pr = FitPopup(desired, f, m_displaySize);
        BeginPopupArea(pr);
        for (int i = 0; i < count; ++i) {
            const Rect ir(pr.min.x + pad, pr.min.y + pad + itemH * static_cast<float>(i), pr.max.x - pad,
                          pr.min.y + pad + itemH * static_cast<float>(i + 1));
            const uint32_t itemId = HashCombine(id, static_cast<uint32_t>(i) + 1u);
            bool itemHovered = false;
            if (ButtonBehavior(ir, itemId, &itemHovered, nullptr)) {
                flags[i] = !flags[i];
                changed = true;
            }
            const float itemHot = Animate(itemId ^ kHoverSalt, itemHovered ? 1.0f : 0.0f);
            const float itemOn = Animate(itemId, flags[i] ? 1.0f : 0.0f);
            if (itemOn > 0.01f) {
                m_list->AddRectFilled(ir.min, ir.max, s.accent.MulAlpha(0.11f * itemOn), 4.0f);
            } else if (itemHot > 0.01f) {
                m_list->AddRectFilled(ir.min, ir.max, s.text.MulAlpha(0.05f * itemHot), 4.0f);
            }
            const Vec2 dotC{ir.max.x - 12.0f, ir.Center().y};
            m_list->AddCircle(dotC, 4.0f, Color::Lerp(s.border, s.accent, itemOn), 14, 1.1f);
            if (itemOn > 0.02f) {
                m_list->AddCircleFilled(dotC, 2.5f * itemOn, s.accentHovered.MulAlpha(itemOn), 12);
            }
            m_list->AddText(m_font, {ir.min.x + s.framePadding.x + itemHot * 2.5f, ir.Center().y},
                            Color::Lerp(s.textDisabled, s.text, std::max(itemOn, itemHot * 0.8f)), items[i], Text_CenterY);
        }
        EndPopupArea();
    }
    return changed;
}

}
