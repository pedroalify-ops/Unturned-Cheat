#pragma once

namespace rdr::ui {

bool Context::SliderScalar(const char* label, float* value, float min, float max, bool integer, const char* format) {
    const Style& s = m_style;
    const uint32_t id = MakeId(label);
    const float lineH = m_font->LineHeight();
    const float trackH = 11.0f;
    const Rect r = ItemAlloc({std::max(50.0f, AvailableWidth()), lineH + 4.0f + trackH});
    const Rect track(r.min.x, r.max.y - trackH, r.max.x, r.max.y);

    bool changed = false;
    if (DragBehavior(r, id) && max > min) {
        const float t = Clamp((m_input->MousePos().x - track.min.x) / std::max(1.0f, track.Width()), 0.0f, 1.0f);
        float v = min + (max - min) * t;
        if (integer) v = std::round(v);
        if (v != *value) {
            *value = v;
            changed = true;
        }
    }

    const bool active = m_activeId == id;
    const float hot = Animate(id, (active || Hoverable(r, id)) ? 1.0f : 0.0f);

    m_list->AddText(m_font, r.min, Color::Lerp(s.textDisabled, s.text, 0.72f + 0.28f * hot), VisibleLabel(label));

    const float frac = max > min ? Clamp((*value - min) / (max - min), 0.0f, 1.0f) : 0.0f;
    const float smoothFrac = Animate(id ^ kSliderSalt, frac);
    const float displayVal = (std::fabs(smoothFrac - frac) < 0.002f) ? *value : (min + (max - min) * smoothFrac);
    char buffer[64];
    if (integer) std::snprintf(buffer, sizeof(buffer), format, static_cast<int>(std::lround(displayVal)));
    else std::snprintf(buffer, sizeof(buffer), format, static_cast<double>(displayVal));

    const float fillX = track.min.x + track.Width() * smoothFrac;
    constexpr float kRound = 4.0f;

    m_list->AddRectFilled(track.min, track.max, Color(28, 28, 36, 255), kRound);
    if (fillX > track.min.x + kRound * 2.0f) {
        const Color fillCol = Color::Lerp(s.accentDark, s.accent, 0.65f + 0.35f * hot);
        m_list->AddRectFilled(track.min, {fillX, track.max.y}, fillCol, kRound);
    } else if (fillX > track.min.x + 1.0f) {
        m_list->AddRectFilled(track.min, {fillX, track.max.y}, Color::Lerp(s.accentDark, s.accent, 0.65f + 0.35f * hot), 2.0f);
    }
    m_list->AddRect(track.min, track.max, Color::Lerp(s.border.MulAlpha(0.45f), s.accent.MulAlpha(0.75f), hot), kRound);

    const Font* valFont = m_smallFont ? m_smallFont : m_font;
    m_list->PushClipRect(track);
    m_list->AddText(valFont, track.Center(), Color::Lerp(s.text.MulAlpha(0.85f), s.text, hot),
                    buffer, Text_CenterX | Text_CenterY);
    m_list->PopClipRect();
    return changed;
}

bool Context::SliderFloat(const char* label, float* value, float min, float max, const char* format) {
    return SliderScalar(label, value, min, max, false, format);
}

bool Context::SliderInt(const char* label, int* value, int min, int max, const char* format) {
    float v = static_cast<float>(*value);
    const bool changed = SliderScalar(label, &v, static_cast<float>(min), static_cast<float>(max), true, format);
    if (changed) *value = static_cast<int>(std::lround(v));
    return changed;
}

void Context::ProgressBar(float fraction, const char* overlay, float height) {
    const Style& s = m_style;
    const float h = std::max(4.0f, height);
    const Rect r = ItemAlloc({std::max(40.0f, AvailableWidth()), h});
    const float f = Clamp(fraction, 0.0f, 1.0f);
    m_list->AddRectFilled(r.min, r.max, s.frameBgDark, h * 0.5f);
    if (f > 0.0f) {
        m_list->AddRectFilledMultiColor(r.min, {r.min.x + r.Width() * f, r.max.y}, s.accentDark, s.accent, s.accent, s.accentDark);
    }
    m_list->AddRect(r.min, r.max, s.border.MulAlpha(0.75f), h * 0.5f);
    if (overlay && overlay[0]) {
        m_list->AddText(m_font, r.Center(), s.text, overlay, Text_CenterX | Text_CenterY);
    }
}

}
