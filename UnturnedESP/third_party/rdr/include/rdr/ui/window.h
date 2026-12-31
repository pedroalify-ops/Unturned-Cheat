#pragma once

namespace rdr::ui {

bool Context::Begin(const char* title, bool* open, Vec2 initialPos, Vec2 initialSize, uint32_t flags) {
    const uint32_t id = Fnv1a(title, 0);
    WindowState* w = FindWindow(id);
    const bool wantOpen = !open || *open;
    if (!w) {
        if (!wantOpen) return false;
        auto created = std::make_unique<WindowState>();
        created->id = id;
        created->pos = initialPos;
        created->size = initialSize;
        created->targetSize = initialSize;
        created->openAnim = 0.0f;
        w = created.get();
        m_windows.push_back(std::move(created));
        m_zOrder.push_back(w);
    }

    w->closing = !wantOpen;
    if (flags & Window_NoResize) w->targetSize = initialSize;
    const float k = 1.0f - std::exp(-14.0f * std::max(0.0f, m_dt));
    w->openAnim += ((wantOpen ? 1.0f : 0.0f) - w->openAnim) * k;
    if (!wantOpen && w->openAnim <= 0.01f) {
        w->openAnim = 0.0f;
        if (m_hoveredWindow == w) m_hoveredWindow = nullptr;
        return false;
    }

    const float ease = SmoothStep(w->openAnim);
    m_windowAlpha = ease;
    m_windowScale = Lerp(0.88f, 1.0f, ease);

    w->flags = flags;
    w->lastFrame = m_frame;
    w->list.SetAtlas(m_atlas);
    w->list.Clear(Rect(0.0f, 0.0f, m_displaySize.x, m_displaySize.y));
    m_current = w;
    m_list = &w->list;

    const Style& s = m_style;
    const Vec2 mouse = m_input->MousePos();
    const float titleH = (flags & Window_NoTitleBar) ? 0.0f : s.titleHeight;
    const uint32_t moveId = id ^ kMoveSalt;
    const uint32_t sizeId = id ^ kSizeSalt;
    const bool hovered = !w->closing && m_hoveredWindow == w && !m_keybindInputConsumed;

    Rect wr(w->pos, w->pos + w->size);
    const Rect titleRect(wr.min, {wr.max.x, wr.min.y + titleH});
    const Rect closeRect({wr.max.x - titleH, wr.min.y}, {wr.max.x, wr.min.y + titleH});
    const Rect gripRect(wr.max - Vec2{14.0f, 14.0f}, wr.max);

    if (m_activeId == 0 && hovered && m_input->MouseClicked(0)) {
        if (!(flags & Window_NoResize) && gripRect.Contains(mouse)) {
            m_activeId = sizeId;
            m_dragOffset = mouse - wr.max;
        } else if (!(flags & Window_NoMove) && titleH > 0.0f && titleRect.Contains(mouse) &&
                   !((open && !(flags & Window_NoCloseButton)) && closeRect.Contains(mouse))) {
            m_activeId = moveId;
            m_dragOffset = mouse - w->pos;
        }
    }
    if (m_activeId == moveId) {
        if (m_input->MouseDown(0)) w->pos = mouse - m_dragOffset;
        else m_activeId = 0;
    } else if (m_activeId == sizeId) {
        if (m_input->MouseDown(0)) w->targetSize = Max(mouse - m_dragOffset - w->pos, s.minWindowSize);
        else m_activeId = 0;
    }
    if (!(flags & Window_NoResize)) {
        w->targetSize = Max(w->targetSize, s.minWindowSize);
    }
    const float resizeK = 1.0f - std::exp(-22.0f * std::max(0.0f, m_dt));
    w->size += (w->targetSize - w->size) * resizeK;
    w->pos.x = Clamp(w->pos.x, 40.0f - w->size.x, std::max(0.0f, m_displaySize.x - 40.0f));
    w->pos.y = Clamp(w->pos.y, 0.0f, std::max(0.0f, m_displaySize.y - std::max(titleH, 20.0f)));
    w->pos = Round(w->pos);
    w->size = Round(w->size);

    wr = Rect(w->pos, w->pos + w->size);
    w->rect = wr;
    m_windowCenter = wr.Center();
    DrawList& dl = w->list;

    if (!(flags & Window_NoBackground)) {
        const int shadowSteps = static_cast<int>(s.shadowSize);
        for (int i = 1; i <= shadowSteps; ++i) {
            const float f = static_cast<float>(i);
            dl.AddRect(wr.min - Vec2{f, f}, wr.max + Vec2{f, f}, s.shadow.MulAlpha(1.0f - f / (s.shadowSize + 1.0f)),
                       s.windowRounding + f);
        }
        dl.AddRectFilled(wr.min, wr.max, s.windowBg, s.windowRounding);
        if (titleH > 0.0f) {
            dl.AddRectFilled(wr.min, {wr.max.x, wr.min.y + titleH}, s.titleBg, s.windowRounding, Corner_Top);
            dl.AddRectFilled({wr.min.x + s.windowPadding.x, wr.min.y + 8.0f},
                             {wr.min.x + s.windowPadding.x + 3.0f, wr.min.y + titleH - 8.0f}, s.accent, 1.5f);
            dl.AddText(m_titleFont, {wr.min.x + s.windowPadding.x + 9.0f, wr.min.y + titleH * 0.5f}, s.text,
                       VisibleLabel(title), Text_CenterY);
            dl.AddRectFilled({wr.min.x + 1.0f, wr.min.y + titleH - 1.0f}, {wr.max.x - 1.0f, wr.min.y + titleH}, s.separator);
            if (open && !(flags & Window_NoCloseButton)) {
                const bool closeHovered = hovered && m_activeId == 0 && closeRect.Contains(mouse);
                const float t = Animate(id ^ kCloseSalt, closeHovered ? 1.0f : 0.0f);
                const Vec2 c = Round(closeRect.Center());
                const Color xc = Color::Lerp(s.textDisabled, s.accentHovered, t);
                dl.AddLine(c - Vec2{4.0f, 4.0f}, c + Vec2{4.0f, 4.0f}, xc, 1.4f);
                dl.AddLine({c.x - 4.0f, c.y + 4.0f}, {c.x + 4.0f, c.y - 4.0f}, xc, 1.4f);
                if (closeHovered && m_input->MouseClicked(0)) *open = false;
            }
        }
        dl.AddRect(wr.min, wr.max, s.border, s.windowRounding);
        if (!(flags & Window_NoResize)) {
            const bool gripHot = m_activeId == sizeId || (hovered && m_activeId == 0 && gripRect.Contains(mouse));
            const float gripAnim = Animate(sizeId, gripHot ? 1.0f : 0.0f);
            const Color gripCol = Color::Lerp(s.textDisabled.MulAlpha(0.45f), s.accentHovered, gripAnim);
            const float rCorner = std::max(4.0f, s.windowRounding);
            const Vec2 arcCenter{wr.max.x - rCorner - 2.5f, wr.max.y - rCorner - 2.5f};
            dl.PathClear();
            dl.PathArcTo(arcCenter, rCorner, 0.08f, kPi * 0.5f - 0.08f, 12);
            dl.PathStroke(gripCol, false, 1.35f + 0.45f * gripAnim);
        }
    }

    Layout l;
    l.content = Rect(wr.min.x + s.windowPadding.x, wr.min.y + titleH + s.windowPadding.y, wr.max.x - s.windowPadding.x,
                     wr.max.y - s.windowPadding.y);
    l.cursor = l.content.min;
    l.lineY = l.cursor.y;
    l.idSeed = id;
    m_layouts.clear();
    m_layouts.push_back(l);
    dl.PushClipRect(Rect(wr.min.x - 10.0f, wr.min.y + titleH, wr.max.x, wr.max.y));
    return true;
}

void Context::End() {
    if (m_list) {
        m_list->PopClipRect();
        if (m_windowScale < 0.999f) m_list->ScaleFromCenter(m_windowCenter, m_windowScale);
        if (m_windowAlpha < 0.999f) m_list->ScaleAlpha(m_windowAlpha);
    }
    m_windowAlpha = 1.0f;
    m_windowScale = 1.0f;
    m_layouts.clear();
    m_current = nullptr;
    m_list = nullptr;
}

void Context::BeginChild(const char* label, Vec2 size, bool showTitle) {
    const Style& s = m_style;
    const uint32_t id = MakeId(label);
    const Vec2 p = NextItemPos();
    const Rect parent = CurrentLayout().content;
    Vec2 sz = size;
    if (sz.x <= 0.0f) sz.x = parent.max.x - p.x;
    if (sz.y <= 0.0f) sz.y = parent.max.y - p.y;
    sz = Max(sz, {20.0f, 20.0f});
    const Rect r = ItemAlloc(sz);

    DrawList& dl = *m_list;
    dl.AddRectFilled(r.min, r.max, s.childBg, s.childRounding);
    dl.AddRect(r.min, r.max, s.border.MulAlpha(0.85f), s.childRounding);
    float header = 0.0f;
    if (showTitle) {
        header = std::floor(m_font->LineHeight() + 14.0f);
        const float cy = r.min.y + header * 0.5f + 1.0f;
        dl.AddRectFilled({r.min.x + s.windowPadding.x, cy - 5.0f},
                         {r.min.x + s.windowPadding.x + 2.5f, cy + 5.0f}, s.accent, 1.25f);
        dl.AddText(m_font, {r.min.x + s.windowPadding.x + 8.0f, cy}, Color::Lerp(s.textDisabled, s.text, 0.78f),
                   VisibleLabel(label), Text_CenterY);
    }

    Layout l;
    l.content = Rect(r.min.x + s.windowPadding.x, r.min.y + header + s.windowPadding.y * 0.6f, r.max.x - s.windowPadding.x,
                     r.max.y - s.windowPadding.y);
    const float targetScroll = m_scrollTarget[id];
    const float scroll = Animate(id ^ kScrollSalt, targetScroll);
    l.childRect = r;
    l.childStartY = l.content.min.y;
    l.childScroll = scroll;
    l.maxBottom = l.content.min.y - scroll;
    l.cursor = {l.content.min.x, l.content.min.y - scroll};
    l.lineY = l.cursor.y;
    l.idSeed = id;
    m_layouts.push_back(l);
    dl.PushClipRect(Rect(r.min.x + 1.0f, r.min.y + header + 1.0f, r.max.x - 1.0f, r.max.y - 1.0f));
}

void Context::EndChild() {
    if (m_layouts.size() > 1) {
        const Layout& l = m_layouts.back();
        const float contentH = std::max(0.0f, l.maxBottom - (l.childStartY - l.childScroll));
        const float viewH = std::max(1.0f, l.content.Height());
        const float maxScroll = std::max(0.0f, contentH - viewH);
        float& target = m_scrollTarget[l.idSeed];
        target = Clamp(target, 0.0f, maxScroll);

        const bool childHovered = (m_hoveredWindow == m_current) && !m_inPopup &&
                                  l.childRect.Contains(m_input->MousePos()) &&
                                  !(m_popupOwner && m_popupRectPrev.Contains(m_input->MousePos()));
        if (maxScroll > 1.0f && childHovered && std::fabs(m_input->Wheel()) > 0.001f) {
            target = Clamp(target - m_input->Wheel() * 32.0f, 0.0f, maxScroll);
        }

        if (maxScroll > 1.0f) {
            const float trackTop = l.content.min.y;
            const float trackBot = l.childRect.max.y - 6.0f;
            const float trackH = std::max(12.0f, trackBot - trackTop);
            const float thumbH = std::max(18.0f, trackH * (viewH / contentH));
            const float frac = Clamp(l.childScroll / maxScroll, 0.0f, 1.0f);
            const float thumbY = trackTop + (trackH - thumbH) * frac;
            const float sbX = l.childRect.max.x - 5.0f;
            const float hot = Animate(l.idSeed ^ 0x5B5B5B5Bu, childHovered ? 1.0f : 0.0f);
            m_list->AddRectFilled({sbX, thumbY}, {sbX + 2.5f, thumbY + thumbH},
                                  Color::Lerp(m_style.separator, m_style.accent, 0.35f + 0.55f * hot), 1.25f);
        }
    }
    m_list->PopClipRect();
    if (m_layouts.size() > 1) m_layouts.pop_back();
}

void Context::SameLine(float spacing) {
    Layout& l = CurrentLayout();
    l.sameLine = true;
    l.sameLineSpacing = spacing < 0.0f ? m_style.itemSpacing.x : spacing;
}

void Context::Spacing(float pixels) {
    Layout& l = CurrentLayout();
    l.sameLine = false;
    l.cursor.y += pixels < 0.0f ? m_style.itemSpacing.y : pixels;
}

void Context::Separator() {
    const Vec2 p = NextItemPos();
    const Rect r = ItemAlloc({std::max(1.0f, CurrentLayout().content.max.x - p.x), 1.0f});
    m_list->AddRectFilled(r.min, r.max, m_style.separator);
}

Vec2 Context::GetCursorPos() const {
    return NextItemPos();
}

void Context::SetCursorPos(Vec2 screenPos) {
    Layout& l = CurrentLayout();
    l.cursor = screenPos;
    l.sameLine = false;
}

float Context::AvailableWidth() const {
    return std::max(0.0f, CurrentLayout().content.max.x - NextItemPos().x);
}

Rect Context::LastItemRect() const {
    return CurrentLayout().lastItem;
}

DrawList* Context::GetWindowDrawList() {
    return m_list;
}

}
