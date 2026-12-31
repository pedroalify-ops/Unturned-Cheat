#pragma once

namespace rdr::ui {

bool Context::InputText(const char* label, char* buffer, size_t bufferSize, const char* placeholder, bool mask) {
    if (!buffer || bufferSize == 0) return false;
    const Style& s = m_style;
    const uint32_t id = MakeId(label);
    const std::string_view vis = VisibleLabel(label);
    const bool hasLabel = !vis.empty();
    const float lineH = m_font->LineHeight();
    const float h = (hasLabel ? (lineH + 3.0f) : 0.0f) + s.frameHeight + 4.0f;
    const Rect r = ItemAlloc({std::max(50.0f, AvailableWidth()), h});
    const Rect f(r.min.x, r.max.y - (s.frameHeight + 4.0f), r.max.x, r.max.y);

    bool hovered = false;
    const bool clicked = ButtonBehavior(f, id, &hovered, nullptr);
    if (clicked) {
        m_textFocusId = id;
        m_textBlink = 0.0f;
    } else if (m_textFocusId == id && (m_input->MouseClicked(0) || m_input->MouseClicked(1)) && !f.Contains(m_input->MousePos())) {
        m_textFocusId = 0;
    }

    const bool focused = (m_textFocusId == id);
    bool changed = false;
    if (focused) {
        m_textBlink += m_dt;
        size_t len = std::strlen(buffer);
        if (m_input->KeyPressed(VK_BACK) && len > 0) {
            while (len > 0 && (static_cast<unsigned char>(buffer[len - 1]) & 0xC0) == 0x80) --len;
            if (len > 0) --len;
            buffer[len] = '\0';
            m_textBlink = 0.0f;
            changed = true;
        }
        const bool ctrl = m_input->KeyDown(VK_CONTROL) || m_input->KeyDown(VK_LCONTROL) || m_input->KeyDown(VK_RCONTROL);
        if (ctrl && m_input->KeyPressed('V') && OpenClipboard(nullptr)) {
            if (HANDLE hData = GetClipboardData(CF_UNICODETEXT)) {
                if (const auto* wtext = static_cast<const wchar_t*>(GlobalLock(hData))) {
                    char utf8[512]{};
                    const int n = WideCharToMultiByte(CP_UTF8, 0, wtext, -1, utf8, sizeof(utf8) - 1, nullptr, nullptr);
                    if (n > 1) {
                        for (int i = 0; i < n - 1 && len + 1 < bufferSize; ++i) {
                            if (static_cast<unsigned char>(utf8[i]) >= 0x20) buffer[len++] = utf8[i];
                        }
                        buffer[len] = '\0';
                        m_textBlink = 0.0f;
                        changed = true;
                    }
                    GlobalUnlock(hData);
                }
            }
            CloseClipboard();
        }
        for (const char ch : m_input->TypedChars()) {
            if (len + 1 < bufferSize) {
                buffer[len++] = ch;
                buffer[len] = '\0';
                m_textBlink = 0.0f;
                changed = true;
            }
        }
        if (m_input->KeyPressed(VK_RETURN) || m_input->KeyPressed(VK_ESCAPE)) {
            m_textFocusId = 0;
        }
    }

    const float hot = Animate(id, (hovered || focused) ? 1.0f : 0.0f);

    if (hasLabel) {
        m_list->AddText(m_font, r.min, Color::Lerp(s.textDisabled, s.text, hot * 0.5f), vis);
    }
    m_list->AddRectFilled(f.min, f.max, Color::Lerp(s.frameBgDark, s.frameBg, hot * 0.5f), 5.0f);
    m_list->AddRect(f.min, f.max, Color::Lerp(s.border.MulAlpha(0.75f), s.accent, focused ? 0.85f : hot * 0.45f), 5.0f);

    std::string display;
    if (buffer[0] != '\0') {
        if (mask) display.assign(std::strlen(buffer), '*');
        else display = buffer;
    }

    m_list->PushClipRect(Rect(f.min.x + s.framePadding.x, f.min.y, f.max.x - s.framePadding.x, f.max.y));
    const float tx = f.min.x + s.framePadding.x + 1.0f;

    if (display.empty() && placeholder && placeholder[0] && !focused) {
        m_list->AddText(m_font, {tx, f.Center().y}, s.textDisabled.MulAlpha(0.7f), placeholder, Text_CenterY);
    } else if (!display.empty()) {
        m_list->AddText(m_font, {tx, f.Center().y}, s.text, display, Text_CenterY);
    }

    const float targetCaretX = tx + m_font->MeasureText(display).x + 1.0f;
    const float smoothCaretX = Animate(id ^ kSliderSalt, targetCaretX);
    if (focused) {
        const float pulse = 0.5f + 0.5f * std::cos(m_textBlink * 5.5f);
        m_list->AddRectFilled({smoothCaretX, f.min.y + 5.0f}, {smoothCaretX + 1.5f, f.max.y - 5.0f},
                              s.accentHovered.MulAlpha(0.3f + 0.7f * pulse), 0.75f);
    }
    m_list->PopClipRect();
    return changed;
}

}
