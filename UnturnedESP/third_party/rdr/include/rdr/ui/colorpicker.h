#pragma once

namespace rdr::ui {

bool Context::ColorEdit(const char* label, Color* color, bool editAlpha) {
    const Style& s = m_style;
    const uint32_t id = MakeId(label);
    const Rect r = ItemAlloc({std::max(50.0f, AvailableWidth()), std::max(m_font->LineHeight(), 16.0f)});
    const float cy = std::floor(r.Center().y);
    const Rect sw(r.max.x - 22.0f, cy - 5.5f, r.max.x, cy + 5.5f);

    bool hovered = false;
    const bool clicked = ButtonBehavior(sw, id, &hovered, nullptr);
    bool open = m_popupOwner == id;
    if (clicked) {
        if (open) {
            ClosePopup();
        } else {
            OpenPopup(id, sw);
            color->ToHSV(m_pickerH, m_pickerS, m_pickerV);
        }
        open = !open;
    }

    const float swHot = Animate(id ^ kHoverSalt, (hovered || open) ? 1.0f : 0.0f);
    DrawLabel(*m_list, {r.min.x, cy}, label, Color::Lerp(s.textDisabled, s.text, 0.72f + 0.28f * swHot));
    if (color->A() < 255) DrawChecker(*m_list, sw, 3.5f);
    m_list->AddRectFilled(sw.min, sw.max, *color, 3.5f);
    m_list->AddRect(sw.min, sw.max, Color::Lerp(s.border.MulAlpha(0.75f), s.accentHovered, swHot), 3.5f);

    bool changed = false;
    if (open) {
        constexpr float kPad = 10.0f;
        constexpr float kSquare = 128.0f;
        constexpr float kBar = 6.0f;
        constexpr float kGap = 10.0f;
        const float pw = kPad + kSquare + kGap + kBar + kPad;
        const float ph = kPad + kSquare + (editAlpha ? kGap + kBar : 0.0f) + kPad;
        const Rect desired(sw.max.x - pw, sw.max.y + 5.0f, sw.max.x, sw.max.y + 5.0f + ph);
        const Rect pr = FitPopup(desired, sw, m_displaySize);
        BeginPopupArea(pr);

        const Rect svR(pr.min + Vec2{kPad, kPad}, pr.min + Vec2{kPad + kSquare, kPad + kSquare});
        const Rect hueR(svR.max.x + kGap, svR.min.y, svR.max.x + kGap + kBar, svR.max.y);
        const Rect alphaR(svR.min.x, svR.max.y + kGap, hueR.max.x, svR.max.y + kGap + kBar);
        const Vec2 m = m_input->MousePos();
        float alpha = static_cast<float>(color->A()) / 255.0f;

        if (DragBehavior(svR, id ^ 0x11111111u)) {
            m_pickerS = Clamp((m.x - svR.min.x) / kSquare, 0.0f, 1.0f);
            m_pickerV = 1.0f - Clamp((m.y - svR.min.y) / kSquare, 0.0f, 1.0f);
            changed = true;
        }
        if (DragBehavior(hueR.Expand(4.0f), id ^ 0x22222222u)) {
            m_pickerH = Clamp((m.y - hueR.min.y) / kSquare, 0.0f, 0.9999f);
            changed = true;
        }
        if (editAlpha && DragBehavior(alphaR.Expand(4.0f), id ^ 0x33333333u)) {
            alpha = Clamp((m.x - alphaR.min.x) / alphaR.Width(), 0.0f, 1.0f);
            changed = true;
        }
        if (changed) *color = Color::FromHSV(m_pickerH, m_pickerS, m_pickerV, alpha);

        const float animS = Animate(id ^ 0x44444444u, m_pickerS);
        const float animV = Animate(id ^ 0x55555555u, m_pickerV);
        const float animH = Animate(id ^ 0x66666666u, m_pickerH);
        const float animA = Animate(id ^ 0x77777777u, alpha);

        DrawList& dl = *m_list;
        const Color white(255, 255, 255, 255);
        const Color black(0, 0, 0, 255);
        const Color hueColor = Color::FromHSV(animH, 1.0f, 1.0f);
        dl.AddRectFilledMultiColor(svR.min, svR.max, white, hueColor, hueColor, white);
        dl.AddRectFilledMultiColor(svR.min, svR.max, black.WithAlpha(0), black.WithAlpha(0), black, black);
        dl.AddRect(svR.min, svR.max, s.border.MulAlpha(0.6f), 2.0f);

        const Vec2 svMarker{svR.min.x + animS * kSquare, svR.min.y + (1.0f - animV) * kSquare};
        dl.AddCircleFilled(svMarker, 5.0f, black.MulAlpha(0.35f), 16);
        dl.AddCircle(svMarker, 4.0f, white, 16, 1.4f);

        for (int i = 0; i < 6; ++i) {
            const float y0 = hueR.min.y + kSquare * static_cast<float>(i) / 6.0f;
            const float y1 = hueR.min.y + kSquare * static_cast<float>(i + 1) / 6.0f;
            const Color c0 = Color::FromHSV(static_cast<float>(i) / 6.0f, 1.0f, 1.0f);
            const Color c1 = Color::FromHSV(static_cast<float>(i + 1) / 6.0f, 1.0f, 1.0f);
            dl.AddRectFilledMultiColor({hueR.min.x, y0}, {hueR.max.x, y1}, c0, c0, c1, c1);
        }
        const float hueY = hueR.min.y + animH * kSquare;
        dl.AddCircleFilled({hueR.Center().x, hueY}, 4.8f, black.MulAlpha(0.35f), 14);
        dl.AddCircleFilled({hueR.Center().x, hueY}, 3.8f, white, 14);

        if (editAlpha) {
            DrawChecker(dl, alphaR, 3.0f);
            const Color opaque = color->WithAlpha(255);
            dl.AddRectFilledMultiColor(alphaR.min, alphaR.max, opaque.WithAlpha(0), opaque, opaque, opaque.WithAlpha(0));
            const float ax = alphaR.min.x + animA * alphaR.Width();
            dl.AddCircleFilled({ax, alphaR.Center().y}, 4.8f, black.MulAlpha(0.35f), 14);
            dl.AddCircleFilled({ax, alphaR.Center().y}, 3.8f, white, 14);
        }
        EndPopupArea();
    }
    return changed;
}

}
