// include/UltraCanvasTimePicker.h
// Time-of-day selection widget for UltraCanvas.
//
// UltraCanvasTimePicker is the time-of-day sibling of UltraCanvasDatePicker:
// a compact combobox-style field that shows the selected time as editable text
// and pops up a small panel of hour / minute (/ second) spinners plus an
// optional AM/PM selector. It reuses UltraCanvasSpinner for the popup fields.
//
// Supports 12- and 24-hour formats, optional seconds, a configurable minute
// step, min/max constraints, direct keyboard entry and the mouse wheel.
//
// Two popup styles are available: the spinner panel described above and a
// circular clock-face dial (UltraCanvasTimeClockView) with a Windows-10-style
// dual-ring 24-hour face.
//
// Version: 1.6.0 - cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
// Version: 1.5.0 - the picker's own hint ("Select time") is translated and follows a language switched at run
//                  time; SetPlaceholder reaches the field, which kept "Select time" whatever was set
// Version: 1.4.0 - ForgetDestroyedWindow reaches its popup, which SetWindow reaches too
// Version: 1.3.0 - TimePickerStyle::FromTheme, ApplyTheme on the picker and the clock view: they follow the
//                  theme; a SetStyle by hand stops the following; SetStyle reaches the field's editor
// Version: 1.2.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasRenderContext.h"
#include <string>
#include <functional>
#include <memory>

namespace UltraCanvas {
    class UltraCanvasTextInput;

// ===== UCTime: lightweight time-of-day value =====
// hour is 0-23, minute/second are 0-59. A default-constructed UCTime
// (present == false) is treated as "empty/unset".
    struct UCTime {
        int hour = 0;
        int minute = 0;
        int second = 0;
        bool present = false;   // false = empty/unset

        UCTime() = default;
        UCTime(int h, int m, int s = 0)
            : hour(h), minute(m), second(s), present(true) {}

        bool IsEmpty() const { return !present; }
        bool IsValid() const {
            return present && hour >= 0 && hour < 24 &&
                   minute >= 0 && minute < 60 && second >= 0 && second < 60;
        }

        int  ToSecondOfDay() const { return ((hour * 60) + minute) * 60 + second; }
        static UCTime FromSecondOfDay(int s) {
            s = ((s % 86400) + 86400) % 86400;   // wrap into a single day
            return UCTime(s / 3600, (s % 3600) / 60, s % 60);
        }
        UCTime AddSeconds(int n) const { return FromSecondOfDay(ToSecondOfDay() + n); }
        UCTime AddMinutes(int n) const { return AddSeconds(n * 60); }

        // 12-hour clock helpers.
        int  Hour12() const { int h = hour % 12; return h == 0 ? 12 : h; }
        bool IsPM() const { return hour >= 12; }

        static UCTime Now();

        // Format tokens: HH, H (24h), hh, h (12h), mm, m, ss, s, tt (AM/PM),
        // t (A/P). Anything else is copied literally.
        std::string Format(const std::string& fmt) const;
        // Loose parse: pulls the numeric groups out of the text (hour, minute,
        // optional second) and honours a trailing/leading AM/PM marker.
        // Returns false when no usable time can be read (out is left untouched).
        static bool Parse(const std::string& text, bool is24h, bool hasSeconds, UCTime& out);

        bool operator==(const UCTime& o) const {
            return present == o.present && hour == o.hour &&
                   minute == o.minute && second == o.second;
        }
        bool operator!=(const UCTime& o) const { return !(*this == o); }
        bool operator<(const UCTime& o) const { return ToSecondOfDay() < o.ToSecondOfDay(); }
        bool operator>(const UCTime& o) const { return o < *this; }
        bool operator<=(const UCTime& o) const { return !(o < *this); }
        bool operator>=(const UCTime& o) const { return !(*this < o); }
    };

// ===== TIME PICKER STYLE =====
    struct TimePickerStyle {
        // Field
        Color backgroundColor   = Colors::White;
        Color hoverColor        = Color(247, 250, 255, 255);
        Color disabledColor     = Color(245, 245, 245, 255);
        Color borderColor       = Color(180, 180, 180, 255);
        Color focusBorderColor  = Colors::Selection;
        Color textColor         = Colors::Black;
        Color placeholderColor  = Color(160, 160, 160, 255);
        Color disabledTextColor = Color(150, 150, 150, 255);
        Color iconColor         = Color(90, 90, 90, 255);
        Color caretColor        = Colors::Black;

        float borderWidth  = 1.0f;
        float cornerRadius  = ThemeRadius::Control;   // or a number of pixels
        float paddingLeft   = 8.0f;
        float buttonWidth   = 28.0f;

        // Popup panel
        Color popupBackgroundColor = Colors::White;
        Color popupBorderColor     = Color(180, 180, 180, 255);
        Color separatorTextColor   = Color(60, 60, 60, 255);
        Color footerTextColor      = Colors::Selection;

        std::string fontFamily;
        float fontSize      = 12.0f;

        // Clock-face popup (TimePickerPopupStyle::Clock)
        Color clockHeaderColor        = Color(0, 120, 215, 255);
        Color clockHeaderTextColor    = Colors::White;
        Color clockHeaderDimTextColor = Color(255, 255, 255, 150);
        Color clockFaceColor          = Color(234, 234, 234, 255);
        Color clockNumberColor        = Color(40, 40, 40, 255);
        Color clockSelectionColor     = Color(0, 120, 215, 255);
        Color clockSelectionTextColor = Colors::White;
        Color clockHoverColor         = Color(0, 120, 215, 60);
        float clockHeaderFontSize     = 26.0f;

        // The theme's roles: the well for the field with the control border
        // and the focus ring, the hover fill, the panel disabled, ink and the
        // caret in ink, faint ink for the hint, muted ink for the glyph and
        // the separators; the raised surface for the popup with a hairline,
        // the accent for the footer; the clock's header and selection in the
        // accent with text on it, its face in the pressed fill (the element
        // role "time-picker.clock-face" where a theme names it), its numbers
        // in ink; the interface font at the body size - over a base's own
        // shape (metrics, the header size), or a default one
        static TimePickerStyle FromTheme(const UltraCanvasTheme& theme, const TimePickerStyle& base);
        static TimePickerStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, TimePickerStyle()); }
        static TimePickerStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
    };

// Which kind of panel the field pops up.
    enum class TimePickerPopupStyle {
        Spinners,   // hour / minute (/ second) spinners + AM/PM list
        Clock       // circular clock-face dial (UltraCanvasTimeClockView)
    };

// ===== CLOCK FACE VIEW (circular time selector) =====
// A round clock dial with a header showing the pending time. The header
// components (hour / minute / second / AM/PM) are clickable; the active
// component is selected on the face below. In 24-hour mode the hour face has
// two rings: outer 00,13-23 and inner 12,01-11 (Windows 10 style); in 12-hour
// mode a single 12,1-11 ring plus AM/PM in the header. Minutes/seconds use a
// 00-55 ring labelled in 5s and snap to the configured step.
// Used by UltraCanvasTimePicker for TimePickerPopupStyle::Clock, but works as
// a standalone element too.
    class UltraCanvasTimeClockView : public UltraCanvasUIElement {
    public:
        enum class Section { Hours, Minutes, Seconds };

        // Fired on every change made through the dial or header (live).
        std::function<void(const UCTime&)> onTimeChanged;
        // Fired when the last section has been picked (time fully chosen).
        std::function<void(const UCTime&)> onAccepted;

        UltraCanvasTimeClockView(const std::string& identifier, float x, float y, float w, float h);

        void   SetTime(const UCTime& t);
        UCTime GetTime() const { return hasValue ? value : UCTime(); }

        void SetUse24HourFormat(bool use24);
        bool GetUse24HourFormat() const { return use24h; }
        void SetShowSeconds(bool show);
        bool GetShowSeconds() const { return showSeconds; }
        void SetMinuteStep(int step) { minuteStep = (step > 0 ? step : 1); }
        void SetSecondStep(int step) { secondStep = (step > 0 ? step : 1); }

        void SetSection(Section s);
        Section GetSection() const { return section; }

        // Shares the picker's style struct (clock* + font fields are used).
        void SetStyle(const TimePickerStyle& s) { StyleSetByHand(); style = s; RequestRedraw(); }
        const TimePickerStyle& GetStyle() const { return style; }
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(TimePickerStyle::FromTheme(theme, style)); }

        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;

    private:
        struct Layout {
            Rect2Df header;
            Rect2Df hourRect, minuteRect, secondRect;   // header hit areas
            Rect2Df amRect, pmRect;                     // 12h only
            std::string hourText, minuteText, secondText;
            float colonW  = 0;    // width of the ":" separators in the header
            Point2Df center;
            float faceR   = 0;    // face disc radius
            float outerR  = 0;    // outer number ring radius
            float innerR  = 0;    // inner number ring radius (24h hours)
        };
        Layout ComputeLayout(IRenderContext* ctx) const;

        void RenderHeader(IRenderContext* ctx, const Layout& l);
        void RenderFace(IRenderContext* ctx, const Layout& l);
        void DrawFaceNumber(IRenderContext* ctx, const Point2Df& pos, const std::string& text,
                            const Color& color);

        // Face hit-testing: returns true and the value for the active section
        // at a face-local point (also reports which ring for 24h hours).
        bool ValueAtPoint(const Layout& l, const Point2Df& p, int& outValue) const;
        Point2Df PointForValue(const Layout& l, int v, float* outRingR = nullptr) const;

        void ApplyFaceValue(int v, bool finishSection);
        void AdvanceSection();
        void EnsureValuePresent();
        void FireChanged();

        UCTime value;             // the pending time (always a concrete time)
        bool hasValue = false;    // false => header shows "--:--"
        bool use24h = true;
        bool showSeconds = false;
        int  minuteStep = 1;
        int  secondStep = 1;

        Section section = Section::Hours;
        bool dragging = false;
        int  hoverValue = -1;     // value under the pointer for the section
        int  headerHover = 0;     // 1=hour 2=minute 3=second 4=AM 5=PM

        TimePickerStyle style;
    };

// ===== TIME PICKER (dropdown popup) =====
    // A container, not a bare element: the editable field is a real
    // UltraCanvasTextInput child (caret, selection, clipboard, undo, IME)
    // rather than a private buffer painted by hand. The popup's spinners
    // were always real elements; the field is one now too.
    class UltraCanvasTimePicker : public UltraCanvasContainer {
    public:
        // ===== CALLBACKS =====
        std::function<void(const UCTime&)> onTimeChanged;
        std::function<void()> onPopupOpened;
        std::function<void()> onPopupClosed;

        UltraCanvasTimePicker(const std::string& identifier, float x, float y, float w, float h);
        UltraCanvasTimePicker(const std::string& identifier, float w, float h)
            : UltraCanvasTimePicker(identifier, -1, -1, w, h) {}
        explicit UltraCanvasTimePicker(const std::string& identifier)
            : UltraCanvasTimePicker(identifier, -1, -1, -1, -1) {}
        ~UltraCanvasTimePicker() override;

        // ===== VALUE =====
        void   SetTime(const UCTime& t, bool runCallbacks = false);
        UCTime GetTime() const { return value; }
        void   Clear(bool runCallbacks = false);
        void   SetNow(bool runCallbacks = true) { SetTime(UCTime::Now(), runCallbacks); }

        // ===== CONFIG =====
        void SetUse24HourFormat(bool use24);
        bool GetUse24HourFormat() const { return use24h; }

        void SetShowSeconds(bool show);
        bool GetShowSeconds() const { return showSeconds; }

        void SetMinuteStep(int step) { minuteStep = (step > 0 ? step : 1); }
        int  GetMinuteStep() const { return minuteStep; }
        void SetSecondStep(int step) { secondStep = (step > 0 ? step : 1); }
        int  GetSecondStep() const { return secondStep; }

        // Explicit format string overrides the derived one (see UCTime::Format).
        void SetTimeFormat(const std::string& fmt) { explicitFormat = fmt; RequestRedraw(); }
        std::string GetTimeFormat() const { return EffectiveFormat(); }

        // The hint shown while no time is in, set at any time. Until one is
        // set it is "Select time" in the current language, again when that
        // changes.
        void SetPlaceholder(const std::string& text);
        const std::string& GetPlaceholder() const { return placeholder; }

        void SetAllowTextInput(bool allow);
        bool GetAllowTextInput() const { return allowTextInput; }

        // Optional constraints; an empty UCTime means unbounded on that side.
        void SetMinTime(const UCTime& t) { minTime = t; }
        void SetMaxTime(const UCTime& t) { maxTime = t; }

        // Spinner panel (default) or circular clock-face dial.
        void SetPopupStyle(TimePickerPopupStyle s);
        TimePickerPopupStyle GetPopupStyle() const { return popupStyle; }

        // ===== POPUP STATE =====
        void OpenPopup();
        void ClosePopup();
        bool IsPopupOpen() const { return popupOpen; }

        // ===== STYLE =====
        // The field's text, caret, hint and font go to the editor too
        void SetStyle(const TimePickerStyle& s);
        const TimePickerStyle& GetStyle() const { return style; }
        void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(TimePickerStyle::FromTheme(theme, style)); }

        // ===== OVERRIDES =====
        void SetWindow(UltraCanvasWindowBase* win) override;
        void ForgetDestroyedWindow() override;
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
        bool OnEvent(const UCEvent& event) override;
        bool AcceptsFocus() const override { return true; }
        bool SetFocus(bool focus = true) override;

    private:
        // ----- rendering / geometry -----
        void RenderField(IRenderContext* ctx);
        void RenderClockIcon(IRenderContext* ctx, const Rect2Df& rect, const Color& color);
        Rect2Df ButtonRect() const;
        Rect2Df TextRect() const;
        Point2Df CalculatePopupPosition() const;

        // ----- value / text -----
        std::string EffectiveFormat() const;
        std::string BuildDisplayText() const;   // formatted value (or empty)
        void ApplyConstraints(UCTime& t) const; // clamp into [minTime, maxTime]
        void CommitTextInput();                  // parse the field -> value

        // ----- popup -----
        void BuildPopup();               // (re)create the popup container + spinners
        void BuildClockPopup();          // popup variant hosting the clock dial
        void SyncSpinnersFromValue();    // push value into the spinners / dial
        void RecomputeFromSpinners();    // pull value back out of the spinners

        // ----- events -----
        bool HandleMouseDown(const UCEvent& event);
        bool HandleKeyDown(const UCEvent& event);
        bool HandleWheel(const UCEvent& event);

        // ----- state -----
        UCTime value;                    // may be empty (present == false)
        bool use24h = true;
        bool showSeconds = false;
        int  minuteStep = 1;
        int  secondStep = 1;
        std::string explicitFormat;      // empty => derive from flags
        std::string placeholder;         // "Select time", translated, until the application sets one
        bool customPlaceholder = false;
        int languageHandler = 0;         // UltraLocalisation change handler, removed in the destructor
        bool allowTextInput = true;
        UCTime minTime, maxTime;         // empty => unbounded

        // popup
        TimePickerPopupStyle popupStyle = TimePickerPopupStyle::Spinners;
        std::shared_ptr<UltraCanvasContainer> popup;
        std::shared_ptr<UltraCanvasSpinner> hourSpin, minuteSpin, secondSpin, ampmSpin;
        std::shared_ptr<UltraCanvasTimeClockView> clockView;
        bool popupOpen = false;
        bool updatingSpinners = false;   // guard: suppress spinner/dial feedback

        // The editable field. Always present; read-only while
        // SetAllowTextInput(false) makes the picker popup-only.
        std::shared_ptr<UltraCanvasTextInput> textInput;
        void BuildTextInput();
        void SyncTextInputFromValue();   // value -> field text
        void PositionTextInput();        // field geometry -> child bounds
        bool syncingText = false;        // guard: suppress onTextChanged feedback

        TimePickerStyle style;
    };

// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasTimePicker> CreateTimePicker(
            const std::string& identifier, float x, float y, float w, float h = 26) {
        return std::make_shared<UltraCanvasTimePicker>(identifier, x, y, w, h);
    }

    inline std::shared_ptr<UltraCanvasTimePicker> CreateTimePicker24h(
            const std::string& identifier, float x, float y, float w, float h = 26,
            bool showSeconds = false) {
        auto p = std::make_shared<UltraCanvasTimePicker>(identifier, x, y, w, h);
        p->SetUse24HourFormat(true);
        p->SetShowSeconds(showSeconds);
        return p;
    }

    inline std::shared_ptr<UltraCanvasTimePicker> CreateTimePicker12h(
            const std::string& identifier, float x, float y, float w, float h = 26,
            bool showSeconds = false) {
        auto p = std::make_shared<UltraCanvasTimePicker>(identifier, x, y, w, h);
        p->SetUse24HourFormat(false);
        p->SetShowSeconds(showSeconds);
        return p;
    }

    // Picker whose popup is the circular clock-face dial.
    inline std::shared_ptr<UltraCanvasTimePicker> CreateClockTimePicker(
            const std::string& identifier, float x, float y, float w, float h = 26,
            bool use24h = true, bool showSeconds = false) {
        auto p = std::make_shared<UltraCanvasTimePicker>(identifier, x, y, w, h);
        p->SetUse24HourFormat(use24h);
        p->SetShowSeconds(showSeconds);
        p->SetPopupStyle(TimePickerPopupStyle::Clock);
        return p;
    }

} // namespace UltraCanvas
