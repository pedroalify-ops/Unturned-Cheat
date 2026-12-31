#pragma once

namespace rdr::ui {

void Context::Watermark(const char* brand, const char* info, Vec2 pos, Vec2* dragPosition, bool allowMove) {
    if (!m_atlas || !m_font) return;
    const Style& s = m_style;
    const Font* bf = m_titleFont ? m_titleFont : m_font;
    const float h = 28.0f;

    std::vector<std::string> segments;
    if (info && info[0]) {
        std::string_view sv(info);
        while (!sv.empty()) {
            const size_t sep = sv.find('|');
            std::string_view part = (sep == std::string_view::npos) ? sv : sv.substr(0, sep);
            sv = (sep == std::string_view::npos) ? std::string_view{} : sv.substr(sep + 1);
            while (!part.empty() && part.front() == ' ') part.remove_prefix(1);
            while (!part.empty() && part.back() == ' ') part.remove_suffix(1);
            if (!part.empty()) segments.emplace_back(part);
        }
    }

    const bool hasBrand = brand && brand[0];
    const Vec2 bSz = hasBrand ? bf->MeasureText(brand) : Vec2{};
    float totalW = hasBrand ? (16.0f + bSz.x + 11.0f) : 0.0f;
    for (const auto& seg : segments) {
        const Vec2 sSz = m_font->MeasureText(seg);
        totalW += 10.0f + sSz.x + 10.0f;
    }
    if (totalW <= 0.0f) return;

    if(dragPosition && allowMove && m_input) {
        const auto dragId=Fnv1a("##watermark_drag",0);
        const bool hovered=Rect(pos,pos+Vec2{totalW,h}).Contains(m_input->MousePos()) && !m_hoveredWindow && !m_popupOwner;
        if(hovered && m_input->MouseClicked(0) && !m_activeId) {
            m_activeId=dragId; m_dragOffset=m_input->MousePos()-pos;
        }
        if(m_activeId==dragId) {
            if(m_input->MouseDown(0)) pos=m_input->MousePos()-m_dragOffset;
            else m_activeId=0;
        }
        pos.x=Clamp(pos.x,0.f,std::max(0.f,m_displaySize.x-totalW));
        pos.y=Clamp(pos.y,0.f,std::max(0.f,m_displaySize.y-h));
        *dragPosition=pos;
        m_wantsMouse=m_wantsMouse || hovered || m_activeId==dragId;
    }
    const Rect r(pos, pos + Vec2{totalW, h});
    m_overlay->AddRectFilled(r.min, r.max, s.windowBg.MulAlpha(0.92f), 6.0f);
    m_overlay->AddRect(r.min, r.max, s.border, 6.0f);

    float x = r.min.x;
    bool needDivider = false;
    if (hasBrand) {
        m_overlay->AddRectFilled({x + 8.0f, r.min.y + 7.0f}, {x + 10.5f, r.max.y - 7.0f}, s.accent, 1.25f);
        m_overlay->AddText(bf, {x + 16.0f, r.Center().y}, s.text, brand, Text_CenterY);
        x += 16.0f + bSz.x + 11.0f;
        needDivider = true;
    }

    for (const auto& seg : segments) {
        if (needDivider) {
            m_overlay->AddLine({x, r.min.y}, {x, r.max.y}, s.border, 1.0f);
        }
        const Vec2 sSz = m_font->MeasureText(seg);
        m_overlay->AddText(m_font, {x + 10.0f, r.Center().y}, s.textDisabled, seg, Text_CenterY);
        x += 10.0f + sSz.x + 10.0f;
        needDivider = true;
    }
}

}
