#pragma once

#include "Color.h"
#include "DrawList.h"
#include "Font.h"
#include "Input.h"
#include "Math.h"
#include "ui/keybind_capture.h"

#include <cstdarg>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace rdr {
class Renderer;
}

namespace rdr::ui {

struct Style {
    Color text{236, 236, 244, 255};
    Color textDisabled{135, 135, 150, 255};
    Color windowBg{16, 16, 21, 248};
    Color titleBg{19, 19, 25, 255};
    Color border{40, 40, 52, 255};
    Color innerBorder{32, 32, 42, 255};
    Color childBg{22, 22, 29, 255};
    Color popupBg{24, 24, 32, 252};
    Color frameBg{32, 32, 42, 255};
    Color frameBgDark{25, 25, 33, 255};
    Color frameHovered{42, 42, 55, 255};
    Color frameActive{52, 52, 68, 255};
    Color accent{145, 95, 255, 255};
    Color accentDark{105, 62, 210, 255};
    Color accentHovered{172, 130, 255, 255};
    Color separator{36, 36, 46, 255};
    Color shadow{0, 0, 0, 95};

    float windowRounding = 8.0f;
    float childRounding = 8.0f;
    float frameRounding = 4.0f;
    float titleHeight = 32.0f;
    float frameHeight = 22.0f;
    float checkboxSize = 15.0f;
    float sliderTrackHeight = 4.0f;
    float shadowSize = 10.0f;
    Vec2 windowPadding{13.0f, 12.0f};
    Vec2 itemSpacing{10.0f, 8.0f};
    Vec2 framePadding{8.0f, 3.0f};
    Vec2 minWindowSize{540.0f, 360.0f};
    float animationSpeed = 14.0f;
};

enum WindowFlags : uint32_t {
    Window_None = 0,
    Window_NoTitleBar = 1u << 0,
    Window_NoMove = 1u << 1,
    Window_NoResize = 1u << 2,
    Window_NoBackground = 1u << 3,
    Window_NoCloseButton = 1u << 4,
};

enum class TabIcon : uint8_t {
    None = 0,
    Aim,
    Players,
    Loot,
    World,
    Palette,
    Settings,
};

enum class MediaIcon : uint8_t {
    Prev = 0,
    Play,
    Pause,
    Next,
    VolumeOn,
    VolumeOff,
};

struct KeybindEntry {
    const char* name = nullptr;
    const char* mode = "HOLD";
    int virtualKey = 0;
    bool active = false;
};

enum class NotifyType : uint8_t {
    Info = 0,
    Success,
    Warning,
    Error,
};

struct NotifyEntry {
    std::string title;
    std::string message;
    NotifyType type = NotifyType::Info;
    float duration = 3.2f;
    float elapsed = 0.0f;
    float animY = 0.0f;
    float animX = 0.0f;
    float animAlpha = 0.0f;
    bool initAnim = false;
};

class Context {
public:
    Context();
    ~Context();
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    void SetFonts(const Font* font, const Font* titleFont = nullptr);
    void SetSmallFont(const Font* smallFont) { m_smallFont = smallFont; }
    void SetIconFont(const Font* iconFont) { m_iconFont = iconFont; }
    Style& GetStyle() { return m_style; }

    void NewFrame(Renderer& renderer, const Input& input);

    void Render(Renderer& renderer);

    bool WantsMouse() const { return m_wantsMouse; }
    bool WantsKeyboard() const { return m_keybindWaitId != 0 || m_keybindInputConsumed || m_textFocusId != 0; }

    bool Begin(const char* title, bool* open, Vec2 initialPos, Vec2 initialSize, uint32_t flags = Window_None);
    void End();

    void BeginChild(const char* label, Vec2 size, bool showTitle = true);
    void EndChild();

    void SameLine(float spacing = -1.0f);
    void Spacing(float pixels = -1.0f);
    void Separator();
    Vec2 GetCursorPos() const;
    void SetCursorPos(Vec2 screenPos);
    float AvailableWidth() const;
    Rect LastItemRect() const;
    DrawList* GetWindowDrawList();

    void Text(const char* fmt, ...);
    void TextColored(Color color, const char* fmt, ...);
    void TextDisabled(const char* fmt, ...);
    bool Button(const char* label, Vec2 size = {0.0f, 0.0f});
    bool IconButton(const char* id, MediaIcon icon, Vec2 size = {24.0f, 22.0f});

    bool VolumeFlyout(const char* id, bool muted, float* volume01, bool* toggledMute = nullptr, Vec2 size = {24.0f, 22.0f});
    bool Checkbox(const char* label, bool* value);
    bool SliderFloat(const char* label, float* value, float min, float max, const char* format = "%.2f");
    bool SliderInt(const char* label, int* value, int min, int max, const char* format = "%d");
    bool Combo(const char* label, int* current, const char* const* items, int count);
    bool MultiCombo(const char* label, bool* flags, const char* const* items, int count);

    bool Keybind(const char* label, int* virtualKey, int* mode = nullptr);
    bool InputText(const char* label, char* buffer, size_t bufferSize, const char* placeholder = "", bool mask = false);
    bool ColorEdit(const char* label, Color* color, bool editAlpha = true);
    bool TabBar(const char* id, const char* const* labels, int count, int* current);
    bool TabBarVertical(const char* id, const char* const* labels, int count, int* current, float width = 132.0f, float height = 0.0f, const TabIcon* icons = nullptr);

    void Section(const char* label);
    void StatusRow(const char* label, const char* value, Color valueColor = Color(236, 236, 244, 255));
    void ProgressBar(float fraction, const char* overlay = nullptr, float height = 6.0f);
    bool SeekBar(const char* id, float fraction, float* outFraction, float height = 5.0f);
    void KeybindList(const char* title, const KeybindEntry* entries, int count, Vec2 initialPos = {20.0f, 490.0f}, bool allowMove = true);
    void Watermark(const char* brand, const char* info, Vec2 pos = {16.0f, 14.0f}, Vec2* dragPosition = nullptr, bool allowMove = false);
    void Notify(const char* title, const char* message, NotifyType type = NotifyType::Info, float duration = 3.2f);

    static std::string KeyName(int virtualKey);

private:
    struct WindowState;
    struct Layout {
        Rect content;
        Vec2 cursor;
        float lineY = 0.0f;
        float lineHeight = 0.0f;
        bool sameLine = false;
        float sameLineSpacing = 0.0f;
        Rect lastItem;
        uint32_t idSeed = 0;
        Rect childRect;
        float childStartY = 0.0f;
        float childScroll = 0.0f;
        float maxBottom = 0.0f;
    };

    uint32_t MakeId(const char* label) const;
    Vec2 NextItemPos() const;
    bool DragBehavior(const Rect& rect, uint32_t id);
    Layout& CurrentLayout() { return m_layouts.back(); }
    const Layout& CurrentLayout() const { return m_layouts.back(); }
    Rect ItemAlloc(Vec2 size);
    bool Hoverable(const Rect& rect, uint32_t id) const;
    bool ButtonBehavior(const Rect& rect, uint32_t id, bool* hovered, bool* held);
    float Animate(uint32_t id, float target);
    void DrawLabel(DrawList& list, const Vec2& pos, const char* label, Color color);
    void TextV(Color color, const char* fmt, va_list args);
    bool SliderScalar(const char* label, float* value, float min, float max, bool integer, const char* format);
    void OpenPopup(uint32_t owner, const Rect& ownerRect);
    void ClosePopup();
    bool BeginPopupArea(const Rect& rect);
    void EndPopupArea();
    void RenderNotifications(Renderer& renderer);
    WindowState* FindWindow(uint32_t id);

    Style m_style;
    const Font* m_font = nullptr;
    const Font* m_titleFont = nullptr;
    const Font* m_smallFont = nullptr;
    const Font* m_iconFont = nullptr;
    const FontAtlas* m_atlas = nullptr;
    const Input* m_input = nullptr;
    Vec2 m_displaySize;
    float m_dt = 0.0f;
    uint64_t m_frame = 0;

    std::vector<std::unique_ptr<WindowState>> m_windows;
    std::vector<WindowState*> m_zOrder;
    WindowState* m_current = nullptr;
    WindowState* m_hoveredWindow = nullptr;
    std::vector<Layout> m_layouts;
    DrawList* m_list = nullptr;

    uint32_t m_activeId = 0;
    Vec2 m_dragOffset;
    bool m_wantsMouse = false;

    uint32_t m_popupOwner = 0;
    Rect m_popupOwnerRect;
    Rect m_popupRect;
    Rect m_popupRectPrev;
    float m_popupAnim = 0.0f;
    float m_windowAlpha = 1.0f;
    float m_windowScale = 1.0f;
    Vec2 m_windowCenter;
    bool m_popupDrawn = false;
    bool m_inPopup = false;
    DrawList* m_popupSavedList = nullptr;
    std::unique_ptr<DrawList> m_overlay;
    std::unique_ptr<DrawList> m_notifyList;

    uint32_t m_keybindWaitId = 0;
    uint64_t m_keybindLastFrame = 0;
    detail::KeybindCapture m_keybindCapture;
    bool m_keybindInputConsumed = false;
    uint32_t m_textFocusId = 0;
    float m_textBlink = 0.0f;

    float m_pickerH = 0.0f, m_pickerS = 0.0f, m_pickerV = 0.0f;

    std::unordered_map<uint32_t, float> m_anim;
    std::unordered_map<uint32_t, float> m_scrollTarget;
    std::vector<NotifyEntry> m_notifications;
};

}
