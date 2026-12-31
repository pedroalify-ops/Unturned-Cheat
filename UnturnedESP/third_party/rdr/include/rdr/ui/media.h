#pragma once

namespace rdr::ui {

bool Context::IconButton(const char* idStr, MediaIcon icon, Vec2 size) {
    const Style& s = m_style;
    const uint32_t id = MakeId(idStr);
    const Rect r = ItemAlloc(size);

    bool hovered = false;
    bool held = false;
    const bool pressed = ButtonBehavior(r, id, &hovered, &held);
    const float t = Animate(id, hovered ? 1.0f : 0.0f);
    const float p = Animate(id ^ kPressSalt, held ? 1.0f : 0.0f);
    const Color bg = Color::Lerp(s.frameBgDark.MulAlpha(0.7f), s.accent.MulAlpha(0.22f), std::max(t * 0.6f, p));
    const float inset = p * 1.0f;
    const Rect br(r.min + Vec2{inset, inset}, r.max - Vec2{inset, inset});
    m_list->AddRectFilled(br.min, br.max, bg, s.frameRounding);
    m_list->AddRect(br.min, br.max, Color::Lerp(s.border.MulAlpha(0.6f), s.accentHovered, std::max(p, t * 0.55f)), s.frameRounding);
    const Color ic = Color::Lerp(s.textDisabled, s.text, std::max(t, p));
    if (m_iconFont) {
        if (const char* glyph = MediaIconGlyph(icon)) {
            m_list->AddText(m_iconFont, br.Center(), ic, glyph, Text_CenterX | Text_CenterY);
        }
    } else {
        DrawMediaIcon(*m_list, icon, br.Center(), ic);
    }
    return pressed;
}

bool Context::VolumeFlyout(const char* idStr, bool muted, float* volume01, bool* toggledMute, Vec2 size) {
    const Style& s = m_style;
    const uint32_t id = MakeId(idStr);
    const uint32_t sliderId = id ^ kSliderSalt;
    const Rect r = ItemAlloc(size);

    bool btnHovered = false;
    bool btnHeld = false;
    const bool btnClicked = ButtonBehavior(r, id, &btnHovered, &btnHeld);
    if (toggledMute) *toggledMute = btnClicked;

    const Vec2 mouse = m_input->MousePos();
    const float flyW = 112.0f;
    const float flyH = 28.0f;
    const Rect flyRect(r.max.x + 6.0f, r.Center().y - flyH * 0.5f, r.max.x + 6.0f + flyW, r.Center().y + flyH * 0.5f);
    const Rect bridgeRect(r.min.x, flyRect.min.y - 4.0f, flyRect.max.x + 4.0f, flyRect.max.y + 4.0f);

    const bool sliderActive = (m_activeId == sliderId);
    auto itAnim = m_anim.find(id ^ kOpenSalt);
    const bool wasOpen = (itAnim != m_anim.end() && itAnim->second > 0.05f);
    const bool wantOpen = btnHovered || sliderActive || (wasOpen && bridgeRect.Contains(mouse));
    const float openAnim = Animate(id ^ kOpenSalt, wantOpen ? 1.0f : 0.0f);

    const float t = Animate(id, btnHovered ? 1.0f : 0.0f);
    const float p = Animate(id ^ kPressSalt, btnHeld ? 1.0f : 0.0f);
    const Color bg = Color::Lerp(s.frameBgDark.MulAlpha(0.7f), s.accent.MulAlpha(0.22f), std::max(t * 0.6f, p));
    const float inset = p * 1.0f;
    const Rect br(r.min + Vec2{inset, inset}, r.max - Vec2{inset, inset});
    m_list->AddRectFilled(br.min, br.max, bg, s.frameRounding);
    m_list->AddRect(br.min, br.max, Color::Lerp(s.border.MulAlpha(0.6f), s.accentHovered, std::max(p, std::max(t * 0.55f, openAnim * 0.5f))), s.frameRounding);
    const MediaIcon volIcon = muted ? MediaIcon::VolumeOff : MediaIcon::VolumeOn;
    const Color volCol = Color::Lerp(s.textDisabled, s.text, std::max(t, openAnim * 0.8f));
    if (m_iconFont) {
        if (const char* glyph = MediaIconGlyph(volIcon)) {
            m_list->AddText(m_iconFont, br.Center(), volCol, glyph, Text_CenterX | Text_CenterY);
        }
    } else {
        DrawMediaIcon(*m_list, volIcon, br.Center(), volCol);
    }

    bool volChanged = false;
    if (openAnim > 0.01f && volume01) {
        const float ease = SmoothStep(openAnim);
        const float slideX = std::round((1.0f - ease) * -8.0f);
        const Rect card(flyRect.min + Vec2{slideX, 0.0f}, flyRect.max + Vec2{slideX, 0.0f});

        DrawList* savedList = m_list;
        const bool savedInPopup = m_inPopup;
        m_list = m_overlay.get();
        m_inPopup = true;

        for (int i = 1; i <= 4; ++i) {
            m_list->AddRect(card.min - Vec2{float(i), float(i)}, card.max + Vec2{float(i), float(i)},
                            s.shadow.MulAlpha((1.0f - float(i) / 5.0f) * ease), 6.0f + float(i));
        }
        m_list->AddRectFilled(card.min, card.max, s.popupBg.MulAlpha(ease), 6.0f);
        m_list->AddRect(card.min, card.max, s.border.MulAlpha(ease), 6.0f);

        const Rect track(card.min.x + 12.0f, card.Center().y - 2.5f, card.max.x - 12.0f, card.Center().y + 2.5f);
        const Rect hit(card.min.x + 6.0f, card.min.y, card.max.x - 6.0f, card.max.y);
        if (DragBehavior(hit, sliderId)) {
            const float nv = Clamp((mouse.x - track.min.x) / std::max(1.0f, track.Width()), 0.0f, 1.0f);
            if (std::fabs(nv - *volume01) > 0.001f) {
                *volume01 = nv;
                volChanged = true;
            }
        }

        const float frac = Clamp(*volume01, 0.0f, 1.0f);
        const float smoothFrac = Animate(sliderId ^ 0x1234u, frac);
        const float fillX = track.min.x + track.Width() * smoothFrac;
        m_list->AddRectFilled(track.min, track.max, s.frameBgDark.MulAlpha(ease), 2.5f);
        if (fillX > track.min.x + 1.0f) {
            m_list->AddRectFilledMultiColor(track.min, {fillX, track.max.y},
                                            s.accentDark.MulAlpha(ease), s.accent.MulAlpha(ease),
                                            s.accent.MulAlpha(ease), s.accentDark.MulAlpha(ease));
        }
        const float knobR = sliderActive ? 4.8f : 4.0f;
        if (sliderActive) {
            m_list->AddCircleFilled({fillX, track.Center().y}, knobR + 2.5f, s.accent.MulAlpha(0.25f * ease), 14);
        }
        m_list->AddCircleFilled({fillX, track.Center().y}, knobR, Color(255, 255, 255, 255).MulAlpha(ease), 14);

        m_list = savedList;
        m_inPopup = savedInPopup;
    }
    return volChanged;
}

bool Context::SeekBar(const char* idStr, float fraction, float* outFraction, float height) {
    const Style& s = m_style;
    const uint32_t id = MakeId(idStr);
    const float hitH = std::max(12.0f, height + 6.0f);
    const Rect r = ItemAlloc({std::max(40.0f, AvailableWidth()), hitH});
    const float cy = r.Center().y;

    bool changed = false;
    float f = Clamp(fraction, 0.0f, 1.0f);
    if (DragBehavior(r, id)) {
        f = Clamp((m_input->MousePos().x - r.min.x) / std::max(1.0f, r.Width()), 0.0f, 1.0f);
        if (outFraction) *outFraction = f;
        changed = true;
    }

    const bool active = m_activeId == id;
    const float hot = Animate(id, (active || Hoverable(r, id)) ? 1.0f : 0.0f);
    const float barH = Lerp(height, height + 2.0f, hot);
    const Rect track(r.min.x, cy - barH * 0.5f, r.max.x, cy + barH * 0.5f);
    const float fillX = track.min.x + track.Width() * f;

    m_list->AddRectFilled(track.min, track.max, s.frameBgDark, barH * 0.5f);
    if (fillX > track.min.x + 1.0f) {
        m_list->AddRectFilledMultiColor(track.min, {fillX, track.max.y}, s.accentDark, s.accent, s.accent, s.accentDark);
    }
    m_list->AddRect(track.min, track.max, s.border.MulAlpha(0.65f), barH * 0.5f);

    if (hot > 0.02f) {
        const float knobR = Lerp(0.0f, 4.2f, hot);
        m_list->AddCircleFilled({fillX, cy}, knobR + 2.0f, s.accent.MulAlpha(0.25f * hot), 14);
        m_list->AddCircleFilled({fillX, cy}, knobR, Color(255, 255, 255, 255).MulAlpha(hot), 14);
    }
    return changed;
}

}
