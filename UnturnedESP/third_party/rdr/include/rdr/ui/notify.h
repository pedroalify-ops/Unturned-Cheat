#pragma once

namespace rdr::ui {

namespace {

inline const char* NotifyGlyph(NotifyType type) {
    switch (type) {
    case NotifyType::Success: return fa::kShield;
    case NotifyType::Warning: return fa::kTriangleExclamation;
    case NotifyType::Error:   return fa::kXmark;
    case NotifyType::Info:
    default:                  return fa::kBolt;
    }
}

}

void Context::Notify(const char* title, const char* message, NotifyType type, float duration) {
    NotifyEntry entry;
    entry.title = title ? title : "";
    entry.message = message ? message : "";
    entry.type = type;
    entry.duration = std::max(1.8f, duration);
    entry.elapsed = 0.0f;
    entry.animY = 0.0f;
    entry.animX = 0.0f;
    entry.animAlpha = 0.0f;
    entry.initAnim = false;
    m_notifications.push_back(std::move(entry));
    if (m_notifications.size() > 5) {
        m_notifications.erase(m_notifications.begin());
    }
}

void Context::RenderNotifications(Renderer& renderer) {
    if (m_notifications.empty() || !m_atlas || !m_font) return;

    const float dt = Clamp(m_dt, 0.0f, 0.05f);
    for (auto it = m_notifications.begin(); it != m_notifications.end();) {
        it->elapsed += dt;
        if (it->elapsed >= it->duration) {
            it = m_notifications.erase(it);
        } else {
            ++it;
        }
    }
    if (m_notifications.empty()) return;

    const Style& s = m_style;
    const Font* bf = m_titleFont ? m_titleFont : m_font;
    const Font* sf = m_smallFont ? m_smallFont : m_font;

    DrawList& dl = *m_notifyList;
    dl.SetAtlas(m_atlas);
    dl.Clear(Rect(0.0f, 0.0f, m_displaySize.x, m_displaySize.y));

    constexpr float kMarginX = 16.0f;
    constexpr float kMarginY = 16.0f;
    constexpr float kCardH = 48.0f;
    constexpr float kGap = 8.0f;
    constexpr float kExitTime = 0.65f;

    const float stackK = 1.0f - std::exp(-7.5f * dt);
    const float enterXK = 1.0f - std::exp(-6.2f * dt);
    const float enterAK = 1.0f - std::exp(-7.5f * dt);
    const float exitXK = 1.0f - std::exp(-5.2f * dt);
    const float exitAK = 1.0f - std::exp(-6.5f * dt);

    float cursorY = m_displaySize.y - kMarginY;

    for (size_t i = m_notifications.size(); i-- > 0;) {
        NotifyEntry& e = m_notifications[i];
        const float targetY = cursorY - kCardH;
        cursorY = targetY - kGap;

        const Vec2 tSz = e.title.empty() ? Vec2{} : bf->MeasureText(e.title);
        const Vec2 mSz = e.message.empty() ? Vec2{} : sf->MeasureText(e.message);
        const float minW = (!e.title.empty() && !e.message.empty()) ? 218.0f : 165.0f;
        const float cardW = Clamp(std::max(tSz.x, mSz.x) + 64.0f, minW, 320.0f);
        const float offscreenX = cardW + kMarginX + 24.0f;

        if (!e.initAnim) {
            e.animY = targetY;
            e.animX = offscreenX;
            e.animAlpha = 0.0f;
            e.initAnim = true;
        } else {
            e.animY += (targetY - e.animY) * stackK;
        }

        const float remain = e.duration - e.elapsed;
        if (remain < kExitTime) {
            e.animX += (offscreenX - e.animX) * exitXK;
            e.animAlpha += (0.0f - e.animAlpha) * exitAK;
        } else {
            e.animX += (0.0f - e.animX) * enterXK;
            e.animAlpha += (1.0f - e.animAlpha) * enterAK;
        }

        const float alpha = Clamp(e.animAlpha, 0.0f, 1.0f);
        if (alpha <= 0.01f) continue;

        const float x0 = m_displaySize.x - kMarginX - cardW + e.animX;
        const float y0 = e.animY;
        const Rect card(x0, y0, x0 + cardW, y0 + kCardH);

        for (int k = 1; k <= 3; ++k) {
            dl.AddRect(card.min - Vec2{float(k), float(k)},
                       card.max + Vec2{float(k), float(k)},
                       s.shadow.MulAlpha((1.0f - float(k) / 4.0f) * alpha),
                       s.windowRounding + float(k));
        }

        dl.AddRectFilled(card.min, card.max, s.windowBg.MulAlpha(0.96f * alpha), s.windowRounding);
        dl.AddRect(card.min, card.max, s.border.MulAlpha(alpha), s.windowRounding);

        const Rect badge({card.min.x + 10.0f, card.min.y + 10.0f},
                         {card.min.x + 38.0f, card.min.y + 38.0f});
        dl.AddRectFilled(badge.min, badge.max, s.accent.MulAlpha(0.18f * alpha), 6.0f);
        if (m_iconFont) {
            dl.AddText(m_iconFont, badge.Center(), s.accentHovered.MulAlpha(alpha),
                       NotifyGlyph(e.type), Text_CenterX | Text_CenterY);
        } else {
            dl.AddCircleFilled(badge.Center(), 4.0f, s.accentHovered.MulAlpha(alpha), 14);
        }

        const float baseTextX = card.min.x + 48.0f;
        if (!e.title.empty() && !e.message.empty()) {
            dl.AddText(bf, {baseTextX, card.min.y + 9.0f}, s.text.MulAlpha(alpha), e.title);
            dl.AddText(sf, {baseTextX, card.min.y + 27.0f}, s.textDisabled.MulAlpha(alpha), e.message);
        } else {
            const std::string& single = !e.title.empty() ? e.title : e.message;
            dl.AddText(m_font, {baseTextX, card.Center().y}, s.text.MulAlpha(alpha), single, Text_CenterY);
        }
    }

    renderer.Submit(dl);
}

}
