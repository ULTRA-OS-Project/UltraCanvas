// libspecific/Cairo/UCTextLayout.cpp
// Pango text layout wrapper for UltraCanvas Framework
// Author: UltraCanvas Framework

#include "UCTextLayout.h"
#include "TextEngineLock.h"
#include <cmath>
#include <unordered_map>
#include "UltraCanvasApplication.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasUtilsUtf8.h"
#include "fmt/os.h"


#define PANGO_SCALE_D static_cast<double>(PANGO_SCALE)
namespace UltraCanvas {

    // ===== HELPER CONVERSION FUNCTIONS =====

    static PangoWeight ToPangoWeight(FontWeight fw) {
        switch (fw) {
            case FontWeight::Light:     return PANGO_WEIGHT_LIGHT;
            case FontWeight::Bold:      return PANGO_WEIGHT_BOLD;
            case FontWeight::ExtraBold: return PANGO_WEIGHT_HEAVY;
            default:                    return PANGO_WEIGHT_NORMAL;
        }
    }

    static PangoStyle ToPangoStyle(FontSlant fs) {
        switch (fs) {
            case FontSlant::Italic:  return PANGO_STYLE_ITALIC;
            case FontSlant::Oblique: return PANGO_STYLE_OBLIQUE;
            default:                 return PANGO_STYLE_NORMAL;
        }
    }

    static PangoAlignment ToPangoAlignment(TextAlignment align) {
        switch (align) {
            case TextAlignment::Center: return PANGO_ALIGN_CENTER;
            case TextAlignment::Right:  return PANGO_ALIGN_RIGHT;
            default:                    return PANGO_ALIGN_LEFT;
        }
    }

    static TextAlignment FromPangoAlignment(PangoAlignment align) {
        switch (align) {
            case PANGO_ALIGN_CENTER: return TextAlignment::Center;
            case PANGO_ALIGN_RIGHT:  return TextAlignment::Right;
            default:                 return TextAlignment::Left;
        }
    }

    static PangoEllipsizeMode ToPangoEllipsize(EllipsizeMode mode) {
        switch (mode) {
            case EllipsizeMode::EllipsizeStart:  return PANGO_ELLIPSIZE_START;
            case EllipsizeMode::EllipsizeMiddle: return PANGO_ELLIPSIZE_MIDDLE;
            case EllipsizeMode::EllipsizeEnd:    return PANGO_ELLIPSIZE_END;
            default:                               return PANGO_ELLIPSIZE_NONE;
        }
    }

    static EllipsizeMode FromPangoEllipsize(PangoEllipsizeMode mode) {
        switch (mode) {
            case PANGO_ELLIPSIZE_START:  return EllipsizeMode::EllipsizeStart;
            case PANGO_ELLIPSIZE_MIDDLE: return EllipsizeMode::EllipsizeMiddle;
            case PANGO_ELLIPSIZE_END:    return EllipsizeMode::EllipsizeEnd;
            default:                     return EllipsizeMode::EllipsizeNone;
        }
    }

    static PangoWrapMode ToPangoWrap(TextWrap wrap) {
        switch (wrap) {
            case TextWrap::WrapWord:     return PANGO_WRAP_WORD;
            case TextWrap::WrapChar:     return PANGO_WRAP_CHAR;
            case TextWrap::WrapWordChar: return PANGO_WRAP_WORD_CHAR;
            default:                     return PANGO_WRAP_WORD;
        }
    }

    static TextWrap FromPangoWrap(PangoWrapMode mode) {
        switch (mode) {
            case PANGO_WRAP_WORD:      return TextWrap::WrapWord;
            case PANGO_WRAP_CHAR:      return TextWrap::WrapChar;
            case PANGO_WRAP_WORD_CHAR: return TextWrap::WrapWordChar;
            default:                   return TextWrap::WrapWord;
        }
    }

    static PangoUnderline ToPangoUnderline(UCUnderlineType type) {
        switch (type) {
            case UCUnderlineType::UnderlineSingle: return PANGO_UNDERLINE_SINGLE;
            case UCUnderlineType::UnderlineDouble: return PANGO_UNDERLINE_DOUBLE;
            case UCUnderlineType::UnderlineLow:    return PANGO_UNDERLINE_LOW;
            case UCUnderlineType::UnderlineError:  return PANGO_UNDERLINE_ERROR;
            default:                               return PANGO_UNDERLINE_NONE;
        }
    }

    static PangoVariant ToPangoVariant(UCFontVariant variant) {
        switch (variant) {
            case UCFontVariant::VariantSmallCaps: return PANGO_VARIANT_SMALL_CAPS;
            default:                              return PANGO_VARIANT_NORMAL;
        }
    }

    static PangoStretch ToPangoStretch(UCFontStretch stretch) {
        switch (stretch) {
            case UCFontStretch::UltraCondensed: return PANGO_STRETCH_ULTRA_CONDENSED;
            case UCFontStretch::ExtraCondensed: return PANGO_STRETCH_EXTRA_CONDENSED;
            case UCFontStretch::Condensed:      return PANGO_STRETCH_CONDENSED;
            case UCFontStretch::SemiCondensed:  return PANGO_STRETCH_SEMI_CONDENSED;
            case UCFontStretch::SemiExpanded:   return PANGO_STRETCH_SEMI_EXPANDED;
            case UCFontStretch::Expanded:       return PANGO_STRETCH_EXPANDED;
            case UCFontStretch::ExtraExpanded:  return PANGO_STRETCH_EXTRA_EXPANDED;
            case UCFontStretch::UltraExpanded:  return PANGO_STRETCH_ULTRA_EXPANDED;
            default:                            return PANGO_STRETCH_NORMAL;
        }
    }

    // Creates a PangoFontDescription from FontStyle (mirrors RenderContextCairo::CreatePangoFont)
    static PangoFontDescription* CreatePangoFontDesc(const FontStyle& style) {
        PangoFontDescription* desc = pango_font_description_new();
        if (!desc) return nullptr;

        // Resolve font family
        if (style.fontFamily.empty()) {
            auto* app = UltraCanvasApplication::GetInstance();
            std::string resolved = app ? app->GetSystemFontStyle().fontFamily : "Sans";
            pango_font_description_set_family(desc, resolved.c_str());
        } else {
            pango_font_description_set_family(desc, style.fontFamily.c_str());
        }

        double fontSize = (style.fontSize > 0) ? style.fontSize : 12.0;
        pango_font_description_set_size(desc, static_cast<int>(fontSize * PANGO_SCALE));
        pango_font_description_set_weight(desc, ToPangoWeight(style.fontWeight));
        pango_font_description_set_style(desc, ToPangoStyle(style.fontSlant));

        return desc;
    }

    // Convert UltraCanvas Color (0-255) to Pango color component (0-65535)
    static guint16 ColorToPango(uint8_t c) {
        return static_cast<guint16>(c) * 257;
    }

    // =========================================================================
    // UCTextAttribute
    // =========================================================================

    UCTextAttribute::~UCTextAttribute() {
        if (attr) {
            pango_attribute_destroy(attr);
        }
    }

    UCTextAttribute::UCTextAttribute(UCTextAttribute&& other) noexcept
        : attr(other.attr) {
        other.attr = nullptr;
    }

    UCTextAttribute& UCTextAttribute::operator=(UCTextAttribute&& other) noexcept {
        if (this != &other) {
            if (attr) pango_attribute_destroy(attr);
            attr = other.attr;
            other.attr = nullptr;
        }
        return *this;
    }

    ITextAttribute& UCTextAttribute::SetRange(int startIndex, int endIndex) {
        if (attr) {
            attr->start_index = static_cast<guint>(startIndex);
            attr->end_index = static_cast<guint>(endIndex);
        }
        return *this;
    }

    void* UCTextAttribute::Release() {
        PangoAttribute* released = attr;
        attr = nullptr;
        return released;
    }

    TextAttributeType UCTextAttribute::GetType() {
        if (attr) {
            return static_cast<TextAttributeType>(attr->klass->type);
        }
        return TextAttributeType::INVALID;
    }


    // --- Factory methods ---
    namespace TextAttributeFactory {
        std::unique_ptr<ITextAttribute> CreateFontStyle(const FontStyle &fontStyle) {
            PangoFontDescription *desc = CreatePangoFontDesc(fontStyle);
            if (!desc) return std::make_unique<UCTextAttribute>(nullptr);
            PangoAttribute *a = pango_attr_font_desc_new(desc);
            pango_font_description_free(desc);
            return std::make_unique<UCTextAttribute>(a);
        }

//        std::unique_ptr<ITextAttribute> CreateFontDescFromPango(const PangoFontDescription *desc) {
//            if (!desc) return std::make_unique<UCTextAttribute>(nullptr);
//            return std::make_unique<UCTextAttribute>(pango_attr_font_desc_new(desc));
//        }

        std::unique_ptr<ITextAttribute> CreateFontFamily(const std::string &family) {
            return std::make_unique<UCTextAttribute>(pango_attr_family_new(family.c_str()));
        }

        std::unique_ptr<ITextAttribute> CreateFontSize(float sizeInPoints) {
            return std::make_unique<UCTextAttribute>(pango_attr_size_new(static_cast<int>(sizeInPoints * PANGO_SCALE)));
        }

        std::unique_ptr<ITextAttribute> CreateAbsoluteFontSize(float sizeInPixels) {
            return std::make_unique<UCTextAttribute>(pango_attr_size_new_absolute(static_cast<int>(sizeInPixels * PANGO_SCALE)));
        }

        std::unique_ptr<ITextAttribute> CreateFontWeight(FontWeight weight) {
            return std::make_unique<UCTextAttribute>(pango_attr_weight_new(ToPangoWeight(weight)));
        }

        std::unique_ptr<ITextAttribute> CreateFontStyle(FontSlant slant) {
            return std::make_unique<UCTextAttribute>(pango_attr_style_new(ToPangoStyle(slant)));
        }

        std::unique_ptr<ITextAttribute> CreateVariant(UCFontVariant variant) {
            return std::make_unique<UCTextAttribute>(pango_attr_variant_new(ToPangoVariant(variant)));
        }

        std::unique_ptr<ITextAttribute> CreateStretch(UCFontStretch stretch) {
            return std::make_unique<UCTextAttribute>(pango_attr_stretch_new(ToPangoStretch(stretch)));
        }

        std::unique_ptr<ITextAttribute> CreateUnderline(UCUnderlineType type) {
            return std::make_unique<UCTextAttribute>(pango_attr_underline_new(ToPangoUnderline(type)));
        }

        std::unique_ptr<ITextAttribute> CreateUnderlineColor(const Color &color) {
            return std::make_unique<UCTextAttribute>(pango_attr_underline_color_new(
                    ColorToPango(color.r), ColorToPango(color.g), ColorToPango(color.b)));
        }

        std::unique_ptr<ITextAttribute> CreateStrikethrough(bool enabled) {
            return std::make_unique<UCTextAttribute>(pango_attr_strikethrough_new(enabled ? TRUE : FALSE));
        }

        std::unique_ptr<ITextAttribute> CreateStrikethroughColor(const Color &color) {
            return std::make_unique<UCTextAttribute>(pango_attr_strikethrough_color_new(
                    ColorToPango(color.r), ColorToPango(color.g), ColorToPango(color.b)));
        }

        std::unique_ptr<ITextAttribute> CreateForeground(const Color &color) {
            return std::make_unique<UCTextAttribute>(pango_attr_foreground_new(
                    ColorToPango(color.r), ColorToPango(color.g), ColorToPango(color.b)));
        }

        std::unique_ptr<ITextAttribute> CreateBackground(const Color &color) {
            return std::make_unique<UCTextAttribute>(pango_attr_background_new(
                    ColorToPango(color.r), ColorToPango(color.g), ColorToPango(color.b)));
        }

        std::unique_ptr<ITextAttribute> CreateForegroundAlpha(uint16_t alpha) {
            return std::make_unique<UCTextAttribute>(pango_attr_foreground_alpha_new(alpha));
        }

        std::unique_ptr<ITextAttribute> CreateBackgroundAlpha(uint16_t alpha) {
            return std::make_unique<UCTextAttribute>(pango_attr_background_alpha_new(alpha));
        }

        std::unique_ptr<ITextAttribute> CreateLetterSpacing(double spacingInPixels) {
            return std::make_unique<UCTextAttribute>(pango_attr_letter_spacing_new(
                static_cast<int>(std::lround(spacingInPixels * PANGO_SCALE))));
        }

        std::unique_ptr<ITextAttribute> CreateRise(int riseInPixels) {
            return std::make_unique<UCTextAttribute>(pango_attr_rise_new(riseInPixels * PANGO_SCALE));
        }

        std::unique_ptr<ITextAttribute> CreateScale(double scaleFactor) {
            return std::make_unique<UCTextAttribute>(pango_attr_scale_new(scaleFactor));
        }


        std::unique_ptr<ITextAttribute> CreateFallback(bool enable) {
            return std::make_unique<UCTextAttribute>(pango_attr_fallback_new(enable ? TRUE : FALSE));
        }

        std::unique_ptr<ITextAttribute> CreateHypenation(bool enable) {
            return std::make_unique<UCTextAttribute>(pango_attr_insert_hyphens_new(enable ? TRUE : FALSE));
        }

        std::unique_ptr<ITextAttribute> CreateAllowBreaks(bool allow) {
            return std::make_unique<UCTextAttribute>(pango_attr_allow_breaks_new(allow ? TRUE : FALSE));
        }

        std::unique_ptr<ITextAttribute> CreateLanguage(const std::string &lang) {
            PangoLanguage *language = pango_language_from_string(lang.c_str());
            return std::make_unique<UCTextAttribute>(pango_attr_language_new(language));
        }

        std::unique_ptr<ITextAttribute> CreateShapeSpacer(double width) {
            PangoRectangle logical_rect = {0,0,static_cast<int>(width * PANGO_SCALE),0};
            PangoRectangle ink_rect = {0,0,0,0};
            return std::make_unique<UCTextAttribute>(pango_attr_shape_new(&ink_rect, &logical_rect));
        }

        std::unique_ptr<ITextAttribute> CreateShape(double width, double ascent, double descent) {
            PangoRectangle logical_rect = {0, static_cast<int>(-ascent * PANGO_SCALE),
                                           static_cast<int>(width * PANGO_SCALE),
                                           static_cast<int>((ascent + descent) * PANGO_SCALE)};
            PangoRectangle ink_rect = logical_rect;
            return std::make_unique<UCTextAttribute>(pango_attr_shape_new(&ink_rect, &logical_rect));
        }

        std::unique_ptr<ITextAttribute> CreateAbsoluteLineHeight(double lineHeight) {
            return std::make_unique<UCTextAttribute>(pango_attr_line_height_new_absolute(static_cast<int>(lineHeight * PANGO_SCALE)));
        }

        std::unique_ptr<ITextAttribute> CreateFontFeatures(const std::string& features) {
            return std::make_unique<UCTextAttribute>(pango_attr_font_features_new(features.c_str()));
        }
    }

    // =========================================================================
    // UCTextAttributeList
    // =========================================================================

//    UCTextAttributeList::UCTextAttributeList() {
//        attrList = pango_attr_list_new();
//    }
//
//    UCTextAttributeList::~UCTextAttributeList() {
//        if (attrList) {
//            pango_attr_list_unref(attrList);
//        }
//    }
//
//    UCTextAttributeList::UCTextAttributeList(UCTextAttributeList&& other) noexcept
//        : attrList(other.attrList) {
//        other.attrList = nullptr;
//    }
//
//    UCTextAttributeList& UCTextAttributeList::operator=(UCTextAttributeList&& other) noexcept {
//        if (this != &other) {
//            if (attrList) pango_attr_list_unref(attrList);
//            attrList = other.attrList;
//            other.attrList = nullptr;
//        }
//        return *this;
//    }
//
//    void UCTextAttributeList::Insert(UCTextAttribute& attr) {
//        if (attrList) {
//            PangoAttribute* raw = attr.Release();
//            if (raw) pango_attr_list_insert(attrList, raw);
//        }
//    }
//
//    void UCTextAttributeList::InsertBefore(UCTextAttribute& attr) {
//        if (attrList) {
//            PangoAttribute* raw = attr.Release();
//            if (raw) pango_attr_list_insert_before(attrList, raw);
//        }
//    }
//
//    void UCTextAttributeList::Change(UCTextAttribute& attr) {
//        if (attrList) {
//            PangoAttribute* raw = attr.Release();
//            if (raw) pango_attr_list_change(attrList, raw);
//        }
//    }
//
//    PangoAttrList* UCTextAttributeList::GetHandle() const {
//        return attrList;
//    }
//
//    bool UCTextAttributeList::IsValid() const {
//        return attrList != nullptr;
//    }
//
//    std::string UCTextAttributeList::ToString() const {
//        if (!attrList) return {};
//        char* str = pango_attr_list_to_string(attrList);
//        if (!str) return {};
//        std::string result(str);
//        g_free(str);
//        return result;
//    }
//
//    UCTextAttributeList UCTextAttributeList::FromString(const std::string& str) {
//        UCTextAttributeList list;
//        if (list.attrList) {
//            pango_attr_list_unref(list.attrList);
//        }
//        list.attrList = pango_attr_list_from_string(str.c_str());
//        return list;
//    }
//
//    // Trampoline for pango_attr_list_filter: forwards to the std::function stored in user_data
//    static gboolean AttrFilterFunc(PangoAttribute* attr, gpointer user_data) {
//        auto* predicate = static_cast<std::function<bool(const PangoAttribute*)>*>(user_data);
//        return (*predicate)(attr) ? TRUE : FALSE;
//    }
//
//    UCTextAttributeList UCTextAttributeList::Filter(std::function<bool(const PangoAttribute*)> predicate) {
//        UCTextAttributeList result;
//        if (!attrList) return result;
//        if (result.attrList) {
//            pango_attr_list_unref(result.attrList);
//        }
//        result.attrList = pango_attr_list_filter(attrList, AttrFilterFunc, &predicate);
//        return result;
//    }

    // =========================================================================
    // UCTextLayout
    // =========================================================================

    // Everything here that can lay text out, or let go of the fonts it is laid
    // out in, holds the TextEngineLock: a worker thread draws text too, and
    // the font files are shared by all threads (see TextEngineLock.h). What
    // only reads back a setting takes no lock.

    UCTextLayout::UCTextLayout(PangoContext *pangoCtx, bool exactGlyphPositions) {
        TextEngineLock textEngine;
        if (pangoCtx && exactGlyphPositions) {
            // A context like the given one - its fonts, options, resolution
            // and transform - that does not round glyph positions. The
            // layout keeps it alive.
            PangoContext* exact = pango_font_map_create_context(pango_context_get_font_map(pangoCtx));
            if (exact) {
                pango_cairo_context_set_font_options(exact, pango_cairo_context_get_font_options(pangoCtx));
                pango_cairo_context_set_resolution(exact, pango_cairo_context_get_resolution(pangoCtx));
                pango_context_set_matrix(exact, pango_context_get_matrix(pangoCtx));
                pango_context_set_language(exact, pango_context_get_language(pangoCtx));
                pango_context_set_base_dir(exact, pango_context_get_base_dir(pangoCtx));
                pango_context_set_base_gravity(exact, pango_context_get_base_gravity(pangoCtx));
                if (const PangoFontDescription* description = pango_context_get_font_description(pangoCtx)) {
                    pango_context_set_font_description(exact, description);
                }
                pango_context_set_round_glyph_positions(exact, FALSE);
                layout = pango_layout_new(exact);
                g_object_unref(exact);
                ownsContext = layout != nullptr;
                contextBaseDirection = pango_context_get_base_dir(pangoCtx);
            }
        } else if (pangoCtx) {
            layout = pango_layout_new(pangoCtx);
        }
        if (!layout) {
            throw std::runtime_error("ERROR: UCTextLayout - Failed to create Pango layout");
        }
        // Words first, then between characters when a word alone is wider
        // than the line - the framework's default (TextStyle::wrap). Pango's
        // own default wraps at words only, so a URL, a path or a hash given a
        // width ran on past it: a tooltip drew a tracking link over its own
        // border. A caller that wants another mode still sets it.
        pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
    }

    UCTextLayout::~UCTextLayout() {
        if (layout) {
            TextEngineLock textEngine;
            g_object_unref(layout);
            layout = nullptr;   // guard against an accidental second unref
        }
    }

//    UCTextLayout::UCTextLayout(UCTextLayout&& other) noexcept
//        : layout(other.layout) {
//        other.layout = nullptr;
//    }
//
//    UCTextLayout& UCTextLayout::operator=(UCTextLayout&& other) noexcept {
//        if (this != &other) {
//            if (layout) g_object_unref(layout);
//            layout = other.layout;
//            other.layout = nullptr;
//        }
//        return *this;
//    }

    bool UCTextLayout::IsValid() const {
        return layout != nullptr;
    }

    void* UCTextLayout::GetHandle() const {
        return layout;
    }

    // ===== TEXT CONTENT =====

    void UCTextLayout::SetText(const std::string& text) {
        TextEngineLock textEngine;
        extentsDirty = true;
        // Pango takes UTF-8 and nothing else: given anything else it logs
        // "Invalid UTF-8 string passed to pango_layout_set_text()" and lays out
        // nothing, so the text silently disappears from the screen. Widgets are
        // expected to hold valid UTF-8, but a single malformed byte anywhere
        // upstream must not cost the whole string - repair it here.
        const std::string safe = utf8_make_valid(text);
        pango_layout_set_text(layout, safe.c_str(), static_cast<int>(safe.length()));
    }

    std::string UCTextLayout::GetText() const {
        if (!layout) return {};
        const char* text = pango_layout_get_text(layout);
        return text ? std::string(text) : std::string();
    }

    void UCTextLayout::SetMarkup(const std::string& markup) {
        TextEngineLock textEngine;
        extentsDirty = true;
        // Not every string handed to the markup path is markup: widgets that
        // render plain user text through it (tree node labels, menu entries,
        // file names) routinely contain a bare "&" or "<". Pango rejects the
        // whole string then and leaves the layout EMPTY - the text simply
        // disappears. Parse first, and fall back to literal text when the
        // string turns out not to be well-formed markup.
        GError* error = nullptr;
        if (pango_parse_markup(markup.c_str(), static_cast<int>(markup.length()),
                               0, nullptr, nullptr, nullptr, &error)) {
            pango_layout_set_markup(layout, markup.c_str(),
                                    static_cast<int>(markup.length()));
            return;
        }
        if (error) g_error_free(error);
        const std::string safe = utf8_make_valid(markup);
        pango_layout_set_text(layout, safe.c_str(), static_cast<int>(safe.length()));
    }

    // ===== FONT =====

    void UCTextLayout::SetFontStyle(const FontStyle& fontStyle) {
        TextEngineLock textEngine;
        PangoFontDescription* desc = CreatePangoFontDesc(fontStyle);
        if (desc) {
            extentsDirty = true;
            pango_layout_set_font_description(layout, desc);
            pango_font_description_free(desc);
        }
    }

//    void UCTextLayout::SetFontDescriptionFromPango(const PangoFontDescription* desc) {
//        if (desc) {
//            pango_layout_set_font_description(layout, desc);
//        }
//    }

    // ===== DIMENSIONS =====

    void UCTextLayout::SetExplicitWidth(double widthPixels) {
        TextEngineLock textEngine;
        extentsDirty = true;
        pango_layout_set_width(layout, (widthPixels < 0) ? -1 : widthPixels * PANGO_SCALE);
    }

    double UCTextLayout::GetExplicitWidth() const {
        if (!layout) return -1;
        int w = pango_layout_get_width(layout);
        return (w < 0) ? -1 : w / PANGO_SCALE_D;
    }

    void UCTextLayout::ApplyPangoHeight() {
        TextEngineLock textEngine;
        if (!layout) return;
        // A no-wrap layout stays one line per paragraph whatever box it is
        // vertically centred in — see the declaration for why a positive
        // Pango height would let it wrap instead.
        if (noWrap || explicitHeight < 0) {
            pango_layout_set_height(layout, -1);
        } else {
            pango_layout_set_height(layout, explicitHeight * PANGO_SCALE);
        }
    }

    void UCTextLayout::SetExplicitHeight(double heightPixels) {
        extentsDirty = true;
        explicitHeight = (heightPixels < 0) ? -1 : heightPixels;
        ApplyPangoHeight();
    }

    double UCTextLayout::GetExplicitHeight() const {
        // The requested height, not Pango's: a no-wrap layout deliberately
        // leaves Pango's own height unset.
        return (explicitHeight < 0) ? -1 : explicitHeight;
    }

    double UCTextLayout::GetLayoutVerticalOffset()  {
        TextEngineLock textEngine;
        auto ext = GetLayoutExtents();

        double offset = -ext.logical.y;
        if (explicitHeight > 0) {
            if (valign == VerticalAlignment::Middle) {
                // Centering the *logical* line box looks correct only when the
                // font's external leading is small and symmetric. On Windows UI
                // fonts (e.g. Segoe UI) the logical line box is much taller than
                // the visible glyphs and the extra space sits above the text, so
                // box-centering pushed single-line labels to the top of buttons.
                //
                // For a single line, centre the capitals instead: put the
                // middle of a capital letter (half-way between the cap top
                // and the baseline) on the middle of the box. That is tight,
                // content-independent, the same for every label in the font
                // and matches across platforms, and it is the line a checkbox
                // or icon centred beside the text sits on. Without a cap
                // height to measure, centre the ascent + descent band, which
                // is close.
                const bool singleLine = (pango_layout_get_line_count(layout) <= 1);
                const double capHeight = singleLine ? GetCapHeight() : 0;
                double ascent = 0, descent = 0;
                if (singleLine && capHeight <= 0) {
                    PangoFontMetrics* metrics = pango_context_get_metrics(
                        pango_layout_get_context(layout), pango_layout_get_font_description(layout), nullptr);
                    ascent  = pango_font_metrics_get_ascent(metrics)  / PANGO_SCALE_D;
                    descent = pango_font_metrics_get_descent(metrics) / PANGO_SCALE_D;
                    pango_font_metrics_unref(metrics);
                }
                if (singleLine && capHeight > 0) {
                    const double baseline = pango_layout_get_baseline(layout) / PANGO_SCALE_D;
                    offset = explicitHeight / 2.0 + capHeight / 2.0 - baseline;
                } else if (singleLine && ascent > 0 && descent > 0) {
                    const double baseline = pango_layout_get_baseline(layout) / PANGO_SCALE_D;
                    offset = (explicitHeight - (ascent + descent)) / 2.0 + ascent - baseline;
                } else {
                    offset = (explicitHeight - ext.logical.height) / 2 - ext.logical.y;
                }
            } else if (valign == VerticalAlignment::Bottom) {
                offset = explicitHeight - ext.logical.height - ext.logical.y;
            }
        }
        return offset;
    }

    // ===== ALIGNMENT & JUSTIFICATION =====

    void UCTextLayout::SetAlignment(TextAlignment align) {
        TextEngineLock textEngine;
        extentsDirty = true;
        if (align == TextAlignment::Justify) {
            // The last line on the side the lines start on: under a fixed
            // right-to-left direction Pango does not mirror the alignment.
            pango_layout_set_alignment(layout, baseDirection == TextBaseDirection::RightToLeft
                                               ? PANGO_ALIGN_RIGHT : PANGO_ALIGN_LEFT);
            pango_layout_set_justify(layout, TRUE);
        } else {
            pango_layout_set_justify(layout, FALSE);
            pango_layout_set_alignment(layout, ToPangoAlignment(align));
        }
    }

    TextAlignment UCTextLayout::GetAlignment() const {
        if (!layout) return TextAlignment::Left;
        if (pango_layout_get_justify(layout)) {
            return TextAlignment::Justify;
        }
        return FromPangoAlignment(pango_layout_get_alignment(layout));
    }

    void UCTextLayout::SetVerticalAlignment(VerticalAlignment align) {
        valign = align;
    }

    // ===== WRAPPING & ELLIPSIZATION =====

    void UCTextLayout::SetWrap(TextWrap wrap) {
        TextEngineLock textEngine;
        extentsDirty = true;
        noWrap = (wrap == TextWrap::WrapNone);
        if (noWrap) {
            pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
        } else {
            pango_layout_set_wrap(layout, ToPangoWrap(wrap));
            pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_NONE);
        }
        // The wrap mode decides whether an explicit height reaches Pango, so
        // re-apply it — SetWrap may well come after SetExplicitHeight.
        ApplyPangoHeight();
    }

    TextWrap UCTextLayout::GetWrap() const {
        if (!layout) return TextWrap::WrapWordChar;
        if (noWrap) return TextWrap::WrapNone;
        return FromPangoWrap(pango_layout_get_wrap(layout));
    }

    void UCTextLayout::SetEllipsize(EllipsizeMode mode) {
        TextEngineLock textEngine;
        extentsDirty = true;
        pango_layout_set_ellipsize(layout, ToPangoEllipsize(mode));
    }

    EllipsizeMode UCTextLayout::GetEllipsize() const {
        if (!layout) return EllipsizeMode::EllipsizeNone;
        return FromPangoEllipsize(pango_layout_get_ellipsize(layout));
    }

    // ===== SPACING & INDENTATION =====

    void UCTextLayout::SetIndent(int indentPixels) {
        TextEngineLock textEngine;
        extentsDirty = true;
        pango_layout_set_indent(layout, indentPixels * PANGO_SCALE);
    }

    int UCTextLayout::GetIndent() const {
        if (!layout) return 0;
        return pango_layout_get_indent(layout) / PANGO_SCALE;
    }

    void UCTextLayout::SetLineSpacing(float factor) {
        TextEngineLock textEngine;
        extentsDirty = true;
        pango_layout_set_line_spacing(layout, factor);
    }

    float UCTextLayout::GetLineSpacing() const {
        if (!layout) return 1.0f;
        return pango_layout_get_line_spacing(layout);
    }

    void UCTextLayout::SetSpacing(int spacingPixels) {
        TextEngineLock textEngine;
        extentsDirty = true;
        pango_layout_set_spacing(layout, spacingPixels * PANGO_SCALE);
    }

    int UCTextLayout::GetSpacing() const {
        if (!layout) return 0;
        return pango_layout_get_spacing(layout) / PANGO_SCALE;
    }

    // ===== MODE =====

    void UCTextLayout::SetSingleParagraphMode(bool single) {
        TextEngineLock textEngine;
        extentsDirty = true;
        pango_layout_set_single_paragraph_mode(layout, single ? TRUE : FALSE);
    }

    bool UCTextLayout::GetSingleParagraphMode() const {
        if (!layout) return false;
        return pango_layout_get_single_paragraph_mode(layout) != FALSE;
    }

    void UCTextLayout::SetAutoDir(bool autoDir) {
        TextEngineLock textEngine;
        extentsDirty = true;
        pango_layout_set_auto_dir(layout, autoDir ? TRUE : FALSE);
    }

    bool UCTextLayout::GetAutoDir() const {
        if (!layout) return true;
        return pango_layout_get_auto_dir(layout) != FALSE;
    }

    bool UCTextLayout::SetBaseDirection(TextBaseDirection direction) {
        TextEngineLock textEngine;
        if (!layout) return false;
        // Pango takes a fixed direction from the layout's context, which only
        // a layout with a context of its own may change.
        if (direction != TextBaseDirection::Auto && !ownsContext) return false;
        baseDirection = direction;
        if (ownsContext) {
            pango_context_set_base_dir(pango_layout_get_context(layout),
                                       direction == TextBaseDirection::RightToLeft ? PANGO_DIRECTION_RTL
                                       : direction == TextBaseDirection::LeftToRight ? PANGO_DIRECTION_LTR
                                       : contextBaseDirection);
        }
        pango_layout_set_auto_dir(layout, direction == TextBaseDirection::Auto ? TRUE : FALSE);
        pango_layout_context_changed(layout);
        if (pango_layout_get_justify(layout)) SetAlignment(TextAlignment::Justify);
        extentsDirty = true;
        return true;
    }

    // ===== ATTRIBUTES =====

    void UCTextLayout::InsertAttribute(std::unique_ptr<ITextAttribute> attr) {
        TextEngineLock textEngine;
        auto atr = static_cast<PangoAttribute *>(attr->Release());
        PangoAttrList *attrsList = pango_layout_get_attributes(layout);
        if (!attrsList) {
            attrsList = pango_attr_list_new();
            pango_layout_set_attributes(layout, attrsList);
            pango_attr_list_unref(attrsList);
        }
        pango_attr_list_insert(attrsList, atr);
        pango_layout_context_changed(layout);
        extentsDirty = true;
    }

    void UCTextLayout::ChangeAttribute(std::unique_ptr<ITextAttribute> attr) {
        TextEngineLock textEngine;
        auto atr = static_cast<PangoAttribute *>(attr->Release());
        PangoAttrList *attrsList = pango_layout_get_attributes(layout);
        if (!attrsList) {
            attrsList = pango_attr_list_new();
            pango_layout_set_attributes(layout, attrsList);
            pango_attr_list_unref(attrsList);
        }
        pango_attr_list_change(attrsList, atr);
        pango_layout_context_changed(layout);
        extentsDirty = true;
    }

    void UCTextLayout::SetAttributesFromString(const std::string& str) {
        TextEngineLock textEngine;
        PangoAttrList *attrsList = pango_attr_list_from_string(str.c_str());
        pango_layout_set_attributes(layout, attrsList);
        pango_attr_list_unref(attrsList);
        extentsDirty = true;
    }

    std::string UCTextLayout::GetAttributesAsString() {
        auto alist = pango_layout_get_attributes(layout);
        char* attrsStr = pango_attr_list_to_string(alist);
        std::string result = attrsStr;
        g_free(attrsStr);
        return result;
    }
    
    void UCTextLayout::UpdateAttributesAccordingToText(int textBytePos, int addedTextBytes, int removedTextBytes) {
        TextEngineLock textEngine;
        PangoAttrList *attrsList = pango_layout_get_attributes(layout);
        if (attrsList) {
            pango_attr_list_update(attrsList, textBytePos, addedTextBytes, removedTextBytes);
            pango_layout_context_changed(layout);
        }
    }

    void UCTextLayout::RemoveAllAttributes() {
        TextEngineLock textEngine;
        pango_layout_set_attributes(layout, nullptr);
        extentsDirty = true;
    }

//    void UCTextLayout::SetAttributes(const UCTextAttributeList& attrs) {
//        if (layout && attrs.IsValid()) {
//            pango_layout_set_attributes(layout, attrs.GetHandle());
//        }
//    }
//
//    PangoAttrList* UCTextLayout::GetAttributesHandle() const {
//        if (!layout) return nullptr;
//        return pango_layout_get_attributes(layout);
//    }

    // ===== TABS =====

    void UCTextLayout::ResetTabs() {
        TextEngineLock textEngine;
        if (layout) {
            pango_layout_set_tabs(layout, nullptr);
            extentsDirty = true;
        }
    }

    void UCTextLayout::SetTabs(const std::vector<UCLayoutTabPos>& tabs) {
        TextEngineLock textEngine;
        if (layout) {
            if (tabs.empty()) {
                pango_layout_set_tabs(layout, nullptr);
            } else {
                PangoTabArray *tabArray = pango_tab_array_new(tabs.size(), true);
                for(int i = 0; i < tabs.size(); i++) {
                    pango_tab_array_set_tab(tabArray, i, static_cast<PangoTabAlign>(tabs[i].align), tabs[i].xPos);
                }
                pango_layout_set_tabs(layout, tabArray);
                pango_tab_array_free(tabArray);
            }
            extentsDirty = true;   // tab positions move text: re-measure
        }
    }

    std::vector<UCLayoutTabPos> UCTextLayout::GetTabs() {
        std::vector<UCLayoutTabPos> tabs;
        if (!layout) return tabs;

        PangoTabArray *tabArray = pango_layout_get_tabs(layout);
        if (!tabArray) return tabs;

        gint tabsSize = pango_tab_array_get_size(tabArray);
        for(gint i = 0; i < tabsSize; i++) {
            UCLayoutTabPos tab;
            pango_tab_array_get_tab(tabArray, i, reinterpret_cast<PangoTabAlign *>(&tab.align), &tab.xPos);
            tabs.push_back(tab);
        }
        pango_tab_array_free(tabArray);
        return tabs;
    }

    // ===== MEASUREMENT =====

    UCLayoutExtents UCTextLayout::GetLayoutExtents() {
        if (extentsDirty) {
            TextEngineLock textEngine;
            PangoRectangle ink, logical;
            pango_layout_get_extents(layout, &ink, &logical);
            extents.ink = Rect2Dd(ink.x / PANGO_SCALE_D, ink.y / PANGO_SCALE_D, ink.width / PANGO_SCALE_D, ink.height / PANGO_SCALE_D);
            extents.logical = Rect2Dd(logical.x / PANGO_SCALE_D, logical.y / PANGO_SCALE_D, logical.width / PANGO_SCALE_D, logical.height / PANGO_SCALE_D);

            extentsDirty = false;
        }
        return extents;
    }

//    void UCTextLayout::GetSize(int& widthPangoUnits, int& heightPangoUnits) const {
//        if (!layout) {
//            widthPangoUnits = 0;
//            heightPangoUnits = 0;
//            return;
//        }
//        pango_layout_get_size(layout, &widthPangoUnits, &heightPangoUnits);
//    }

    double UCTextLayout::GetBaseline() const {
        TextEngineLock textEngine;
        return pango_layout_get_baseline(layout) / PANGO_SCALE_D;
    }

    namespace {
        // Cap heights measured on one PangoContext, keyed by font description.
        // The map hangs off the context itself (GObject data), so it lives and
        // dies with the context, never outlives it to be found by a reused
        // pointer, and is per context: the same font can measure differently
        // on two contexts (resolution, font options, device scale), and a
        // change to one context's settings clears only that context's map.
        using CapHeightCache = std::unordered_map<std::string, double>;
        constexpr const char* kCapHeightCacheKey = "ultracanvas-cap-height-cache";

        CapHeightCache* GetCapHeightCache(PangoContext* ctx) {
            auto* cache = static_cast<CapHeightCache*>(g_object_get_data(G_OBJECT(ctx), kCapHeightCacheKey));
            if (!cache) {
                cache = new CapHeightCache();
                g_object_set_data_full(G_OBJECT(ctx), kCapHeightCacheKey, cache,
                                       [](gpointer data) { delete static_cast<CapHeightCache*>(data); });
            }
            return cache;
        }
    }

    void UCTextLayout::InvalidateFontMetricsCache(PangoContext* pangoCtx) {
        TextEngineLock textEngine;
        if (!pangoCtx) return;
        // Setting the slot to null runs the destroy notify on the old map.
        g_object_set_data(G_OBJECT(pangoCtx), kCapHeightCacheKey, nullptr);
    }

    double UCTextLayout::GetCapHeight() {
        TextEngineLock textEngine;
        // Pango's font metrics carry no cap height, so it is measured once per
        // font from the ink of a capital H and kept: every layout in that
        // font asks for the same number, and a menu or list asks per row.
        PangoContext* ctx = pango_layout_get_context(layout);
        const PangoFontDescription* baseDesc = pango_layout_get_font_description(layout);
        if (!baseDesc) baseDesc = pango_context_get_font_description(ctx);
        if (!baseDesc) return 0;

        // The font the text starts in: the layout's own, overridden by any
        // family, size, weight or style attribute over its first character
        // (ChangeAttribute). Measuring the layout's font alone gave a layout
        // sized by an attribute the default size's capitals.
        PangoFontDescription* desc = pango_font_description_copy(baseDesc);
        if (PangoAttrList* attrs = pango_layout_get_attributes(layout)) {
            PangoAttrIterator* it = pango_attr_list_get_iterator(attrs);
            pango_attr_iterator_get_font(it, desc, nullptr, nullptr);
            pango_attr_iterator_destroy(it);
        }

        std::string key;
        {
            gchar* descStr = pango_font_description_to_string(desc);
            key = descStr ? descStr : "";
            g_free(descStr);
        }

        CapHeightCache* cache = GetCapHeightCache(ctx);
        auto found = cache->find(key);
        if (found != cache->end()) {
            pango_font_description_free(desc);
            return found->second;
        }

        double capHeight = 0;
        PangoLayout* probe = pango_layout_new(ctx);
        if (probe) {
            pango_layout_set_font_description(probe, desc);
            pango_layout_set_text(probe, "H", 1);
            PangoRectangle ink, logical;
            pango_layout_get_extents(probe, &ink, &logical);
            if (ink.height > 0) {
                capHeight = (pango_layout_get_baseline(probe) - ink.y) / PANGO_SCALE_D;
            }
            g_object_unref(probe);
        }

        pango_font_description_free(desc);
        cache->emplace(key, capHeight);
        return capHeight;
    }

//    int UCTextLayout::GetBaselinePangoUnits() const {
//        if (!layout) return 0;
//        return pango_layout_get_baseline(layout);
//    }

    int UCTextLayout::GetLineCount() const {
        TextEngineLock textEngine;
        return pango_layout_get_line_count(layout);
    }

    // ===== HIT TESTING & POSITION =====

    UCLayoutHitResult UCTextLayout::XYToIndex(int pixelX, int pixelY) const {
        TextEngineLock textEngine;
        UCLayoutHitResult result{-1, 0, false};
        if (!layout) return result;
        int index, trailing;
        gboolean inside = pango_layout_xy_to_index(layout,
            pixelX * PANGO_SCALE, pixelY * PANGO_SCALE, &index, &trailing);
        result.index = index;
        result.trailing = trailing;
        result.inside = inside != FALSE;
        return result;
    }

    Rect2Di UCTextLayout::IndexToPos(int byteIndex) const {
        TextEngineLock textEngine;
        if (!layout) return {};
        PangoRectangle pos;
        pango_layout_index_to_pos(layout, byteIndex, &pos);
        return Rect2Di(pos.x / PANGO_SCALE, pos.y / PANGO_SCALE,
                       pos.width / PANGO_SCALE, pos.height / PANGO_SCALE);
    }

    double UCTextLayout::IndexToBaseline(int byteIndex) const {
        TextEngineLock textEngine;
        if (!layout) return 0.0;
        int line = 0, xPos = 0;
        pango_layout_index_to_line_x(layout, byteIndex, FALSE, &line, &xPos);
        PangoLayoutIter* iter = pango_layout_get_iter(layout);
        double baseline = 0.0;
        for (int i = 0; ; ++i) {
            baseline = pango_layout_iter_get_baseline(iter) / static_cast<double>(PANGO_SCALE);
            if (i >= line || !pango_layout_iter_next_line(iter)) break;
        }
        pango_layout_iter_free(iter);
        return baseline;
    }

    UCLayoutLineXPos UCTextLayout::IndexToLineX(int byteIndex, bool trailing) const {
        TextEngineLock textEngine;
        UCLayoutLineXPos result{0, 0};
        if (!layout) return result;
        int line, xPos;
        pango_layout_index_to_line_x(layout, byteIndex, trailing ? TRUE : FALSE, &line, &xPos);
        result.line = line;
        result.xPos = xPos / PANGO_SCALE;
        return result;
    }

    UCCursorPos UCTextLayout::GetCursorPos(int byteIndex) const {
        TextEngineLock textEngine;
        UCCursorPos result{};
        if (!layout) return result;
        PangoRectangle strong, weak;
        pango_layout_get_cursor_pos(layout, byteIndex, &strong, &weak);
        result.strongPos = Rect2Di(strong.x / PANGO_SCALE, strong.y / PANGO_SCALE,
                                   strong.width / PANGO_SCALE, strong.height / PANGO_SCALE);
        result.weakPos = Rect2Di(weak.x / PANGO_SCALE, weak.y / PANGO_SCALE,
                                 weak.width / PANGO_SCALE, weak.height / PANGO_SCALE);
        return result;
    }

    Rect2Df UCTextLayout::GetCursorRect(int byteIndex) const {
        TextEngineLock textEngine;
        if (!layout) return {};
        PangoRectangle strong;
        pango_layout_get_cursor_pos(layout, byteIndex, &strong, nullptr);
        const float scale = static_cast<float>(PANGO_SCALE);
        return Rect2Df(static_cast<float>(strong.x) / scale, static_cast<float>(strong.y) / scale,
                       static_cast<float>(strong.width) / scale, static_cast<float>(strong.height) / scale);
    }

    UCCursorMoveResult UCTextLayout::MoveCursorVisually(bool strongCursor, int oldIndex,
                                                        int oldTrailing, int direction) const {
        TextEngineLock textEngine;
        UCCursorMoveResult result{oldIndex, oldTrailing};
        if (!layout) return result;
        int newIndex, newTrailing;
        pango_layout_move_cursor_visually(layout, strongCursor ? TRUE : FALSE,
            oldIndex, oldTrailing, direction, &newIndex, &newTrailing);
        result.newIndex = newIndex;
        result.newTrailing = newTrailing;
        return result;
    }

    // ===== LINE ACCESS =====

    std::vector<LayoutLineRange> UCTextLayout::GetLineByteRanges() const {
        TextEngineLock textEngine;
        std::vector<LayoutLineRange> ranges;
        if (!layout) return ranges;
        int lineCount = pango_layout_get_line_count(layout);
        ranges.reserve(lineCount);
        for (int i = 0; i < lineCount; i++) {
            PangoLayoutLine* line = pango_layout_get_line_readonly(layout, i);
            if (line) {
                ranges.push_back({line->start_index, line->length});
            }
        }
        return ranges;
    }

    std::vector<LayoutLineExtent> UCTextLayout::GetLineExtents() const {
        TextEngineLock textEngine;
        std::vector<LayoutLineExtent> extents;
        if (!layout) return extents;
        PangoLayoutIter* iter = pango_layout_get_iter(layout);
        if (!iter) return extents;
        do {
            PangoLayoutLine* line = pango_layout_iter_get_line_readonly(iter);
            int y0 = 0, y1 = 0;
            pango_layout_iter_get_line_yrange(iter, &y0, &y1);
            LayoutLineExtent extent;
            extent.startByte = line ? line->start_index : 0;
            extent.lengthBytes = line ? line->length : 0;
            extent.top = static_cast<float>(y0) / PANGO_SCALE;
            extent.height = static_cast<float>(y1 - y0) / PANGO_SCALE;
            // The fonts' own height, line gap included: what Pango spaces
            // lines by when the layout has a line spacing factor.
            int fontHeight = 0;
            if (line) pango_layout_line_get_height(line, &fontHeight);
            extent.fontHeight = static_cast<float>(fontHeight) / PANGO_SCALE;
            extents.push_back(extent);
        } while (pango_layout_iter_next_line(iter));
        pango_layout_iter_free(iter);
        return extents;
    }

    std::string FontStyle::ToFontDesc() {
        std::string slant = "Normal";
        std::string weight = "Regular";
        switch(fontSlant) {
            case FontSlant::Normal:
                break;
            case FontSlant::Italic:
                slant = "Italic";
                break;
            case FontSlant::Oblique:
                slant = "Oblique";
                break;
        }
        switch(fontWeight) {
            case FontWeight::Normal:
                break;
            case FontWeight::Bold:
                weight = "Bold";
                break;
            case FontWeight::Light:
                weight = "Light";
                break;
            case FontWeight::ExtraBold:
                weight = "Extra-Bold";
                break;
        }
        return fmt::format("{} {} {} {:.1f}pt", fontFamily, slant, weight, fontSize);
    }
} // namespace UltraCanvas
