#pragma once

namespace rdr::ui {

std::string Context::KeyName(int virtualKey) {
    switch (virtualKey) {
    case 0: return RDR_STR("None");
    case VK_LBUTTON: return RDR_STR("Mouse1");
    case VK_RBUTTON: return RDR_STR("Mouse2");
    case VK_MBUTTON: return RDR_STR("Mouse3");
    case VK_XBUTTON1: return RDR_STR("Mouse4");
    case VK_XBUTTON2: return RDR_STR("Mouse5");
    default: break;
    }
    UINT scan = MapVirtualKeyW(static_cast<UINT>(virtualKey), MAPVK_VK_TO_VSC);
    switch (virtualKey) {
    case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
    case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_DIVIDE: case VK_NUMLOCK:
    case VK_RCONTROL: case VK_RMENU: case VK_LWIN: case VK_RWIN: case VK_APPS:
        scan |= 0x100u;
        break;
    default: break;
    }
    const LONG lParam = static_cast<LONG>(((scan & 0xFFu) << 16) | ((scan & 0x100u) ? (1u << 24) : 0u));
    wchar_t wide[64]{};
    const int len = GetKeyNameTextW(lParam, wide, 64);
    if (len > 0) {
        char utf8[192]{};
        const int n = WideCharToMultiByte(CP_UTF8, 0, wide, len, utf8, sizeof(utf8) - 1, nullptr, nullptr);
        if (n > 0) return std::string(utf8, static_cast<size_t>(n));
    }
    char hex[16];
    std::snprintf(hex, sizeof(hex), "0x%02X", virtualKey);
    return hex;
}

bool Context::Keybind(const char* label, int* virtualKey, int* mode) {
    if (!virtualKey) return false;
    const Style& s = m_style;
    const uint32_t id = MakeId(label);
    const Rect r = ItemAlloc({std::max(50.0f, AvailableWidth()), s.frameHeight});
    bool waiting = m_keybindWaitId == id;
    const bool isAlways = (mode && *mode == 2);
    const std::string name = waiting ? RDR_STR("...") : (isAlways ? RDR_STR("Always") : KeyName(*virtualKey));
    const float bw = std::max(60.0f, m_font->MeasureText(name).x + s.framePadding.x * 2.0f);
    const Rect b(r.max.x - bw, r.min.y, r.max.x, r.max.y);

    bool hovered = false;
    if (!waiting && ButtonBehavior(b, id, &hovered, nullptr)) {
        m_keybindWaitId = id;
        m_keybindCapture.Start();
        m_keybindInputConsumed = true;
        m_textFocusId = 0;
        waiting = true;
        if (m_popupOwner == id) ClosePopup();
    }

    bool open = (mode != nullptr) && (m_popupOwner == id);
    if (mode && !m_keybindInputConsumed && Hoverable(b, id) && m_input->MouseClicked(1)) {
        if (open) ClosePopup();
        else OpenPopup(id, b);
        open = !open;
    }

    bool changed = false;
    if (m_keybindWaitId == id) {
        m_keybindLastFrame = m_frame;
        m_keybindInputConsumed = true;
        changed = m_keybindCapture.Update(
            [this](int key) { return m_input->KeyDown(key); },
            [this](int key) { return m_input->KeyPressed(key); }, *virtualKey);
        if (!m_keybindCapture.Active()) m_keybindWaitId = 0;
    }

    const float hot = Animate(id, (hovered || waiting || open) ? 1.0f : 0.0f);
    DrawLabel(*m_list, {r.min.x, r.Center().y}, label, Color::Lerp(s.textDisabled, s.text, 0.72f + 0.28f * hot));
    m_list->AddRectFilled(b.min, b.max, Color::Lerp(s.frameBg, s.frameHovered, hot), s.frameRounding);
    m_list->AddRect(b.min, b.max, (waiting || open) ? s.accent : Color::Lerp(s.border, s.accent, hot * 0.4f), s.frameRounding);
    m_list->AddText(m_font, b.Center(), (waiting || isAlways) ? s.accentHovered : s.textDisabled, name, Text_CenterX | Text_CenterY);

    if (open && mode) {
        const std::string m0 = RDR_STR("Hold"), m1 = RDR_STR("Toggle"), m2 = RDR_STR("Always");
        const char* kModeNames[3] = {m0.c_str(), m1.c_str(), m2.c_str()};
        const float itemH = s.frameHeight;
        const float pw = 88.0f;
        const Rect desired(b.max.x - pw, b.max.y + 4.0f, b.max.x, b.max.y + 4.0f + itemH * 3.0f + 4.0f);
        const Rect pr = FitPopup(desired, b, m_displaySize);
        BeginPopupArea(pr);
        for (int i = 0; i < 3; ++i) {
            const Rect ir(pr.min.x + 2.0f, pr.min.y + 2.0f + itemH * static_cast<float>(i), pr.max.x - 2.0f,
                          pr.min.y + 2.0f + itemH * static_cast<float>(i + 1));
            const uint32_t itemId = HashCombine(id, static_cast<uint32_t>(i) + 10u);
            bool itemHovered = false;
            if (ButtonBehavior(ir, itemId, &itemHovered, nullptr)) {
                *mode = i;
                changed = true;
                ClosePopup();
            }
            const float itemHot = Animate(itemId ^ kHoverSalt, itemHovered ? 1.0f : 0.0f);
            if (itemHot > 0.01f) m_list->AddRectFilled(ir.min, ir.max, s.frameHovered.MulAlpha(itemHot), s.frameRounding);
            const bool selected = (*mode == i);
            const Color tc = selected ? s.accentHovered : Color::Lerp(s.textDisabled, s.text, 0.55f + 0.45f * itemHot);
            m_list->AddText(m_font, {ir.min.x + s.framePadding.x + itemHot * 2.5f, ir.Center().y}, tc, kModeNames[i], Text_CenterY);
        }
        EndPopupArea();
        if (changed) m_popupDrawn = true;
    }
    return changed;
}

void Context::KeybindList(const char* title, const KeybindEntry* entries, int count, Vec2 initialPos, bool allowMove) {
    if (!entries || count <= 0) return;

    const Style saved = m_style;
    m_style.titleHeight = 22.0f;
    m_style.windowPadding = {9.0f, 6.0f};
    m_style.itemSpacing = {6.0f, 4.0f};
    m_style.windowRounding = 6.0f;

    const float rowH = m_font->LineHeight() + m_style.itemSpacing.y;
    const float h = m_style.titleHeight + m_style.windowPadding.y * 2.0f +
                    static_cast<float>(count) * rowH - m_style.itemSpacing.y + 2.0f;
    bool open = true;
    const uint32_t flags = Window_NoResize | Window_NoCloseButton | (allowMove ? Window_None : Window_NoMove);
    if (Begin(title, &open, initialPos, {168.0f, h}, flags)) {
        for (int i = 0; i < count; ++i) {
            const char* modeText = entries[i].active ? (entries[i].mode ? entries[i].mode : "ON") : "OFF";
            char buf[64];
            std::snprintf(buf, sizeof(buf), "[%s]", modeText);
            StatusRow(entries[i].name ? entries[i].name : "Bind", buf,
                      entries[i].active ? m_style.accentHovered : m_style.textDisabled);
        }
        End();
    }
    m_style = saved;
}

}
