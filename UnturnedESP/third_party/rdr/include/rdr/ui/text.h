#pragma once

namespace rdr::ui {

void Context::TextV(Color color, const char* fmt, va_list args) {
    char buffer[1024];
    std::vsnprintf(buffer, sizeof(buffer), fmt, args);
    Vec2 size = m_font->MeasureText(buffer);
    size.y = std::max(size.y, m_font->LineHeight());
    const Rect r = ItemAlloc(size);
    m_list->AddText(m_font, r.min, color, buffer);
}

void Context::Text(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    TextV(m_style.text, fmt, args);
    va_end(args);
}

void Context::TextColored(Color color, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    TextV(color, fmt, args);
    va_end(args);
}

void Context::TextDisabled(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    TextV(m_style.textDisabled, fmt, args);
    va_end(args);
}

void Context::Section(const char* label) {
    const Style& s = m_style;
    const float w = std::max(40.0f, AvailableWidth());
    const Rect r = ItemAlloc({w, m_font->LineHeight() + 4.0f});
    const std::string_view vis = VisibleLabel(label);
    const float tw = m_font->MeasureText(vis).x;
    m_list->AddText(m_font, {r.min.x, r.Center().y}, s.accentHovered, vis, Text_CenterY);
    if (tw + 8.0f < w) {
        m_list->AddRectFilled({r.min.x + tw + 8.0f, r.Center().y}, {r.max.x, r.Center().y + 1.0f}, s.separator);
    }
}

void Context::StatusRow(const char* label, const char* value, Color valueColor) {
    const Style& s = m_style;
    const Rect r = ItemAlloc({std::max(40.0f, AvailableWidth()), m_font->LineHeight()});
    m_list->AddText(m_font, {r.min.x, r.Center().y}, s.textDisabled, VisibleLabel(label), Text_CenterY);
    m_list->AddText(m_font, {r.max.x, r.Center().y}, valueColor, value ? value : "", Text_Right | Text_CenterY);
}

}
