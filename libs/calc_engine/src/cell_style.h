// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The cell format model (M99, D-115): everything SpreadsheetML's <xf> says
// about a cell — number format, font, fill, borders, alignment, protection —
// and the rich text inside one cell (runs with their own fonts, phonetic
// guides). It is the vocabulary of the file (ECMA-376 §18.8): a colour keeps
// the theme slot and tint the file named, a border is one of Excel's 13
// styles with a colour per side, an alignment is any of Excel's. Painting,
// printing, the clipboard, undo and the recovery journal all read it, so a
// value stored here is shown, saved and kept as it came.
//
// AGENT-CONTRACT: CellStyle is a value type compared and hashed as a whole
// (operator==, styleHash). Workbook::addStyle deduplicates through them, so
// a field added here is part of a style's identity automatically — but it
// must also be added to styleHash (cell_style.cpp), to the file mapping
// (calc_io: xlsx_styles_read / xlsx_styles_write) and to the JSON codec
// (calc_style_json.cpp: recovery and clipboard), or it silently stops
// travelling.
//
// Qt Core only (calc_engine never links Gui).

#include "value.h"

#include <QList>
#include <QString>

#include <memory>
#include <optional>

namespace QindaOffice::Calc {

// A colour as the file states it, with the RGB it paints as. A literal RGB
// is itself; a theme colour keeps the slot (SpreadsheetML theme index: 0
// Light 1, 1 Dark 1, 2 Light 2, 3 Dark 2, 4–9 Accent 1–6, 10 Hyperlink, 11
// Followed Hyperlink) and Excel's tint so a save writes the reference back,
// while `rgb` (the base class) is what the screen and the printer draw —
// resolved against the workbook theme when the file was read (theme_colors).
// Indexed is the legacy 64-colour palette; Auto is the system colour
// (indexed 64 / auto="1"): ink for text and borders, the paper for a fill.
struct StyleColor : Rgb {
    enum class Kind : quint8 { Rgb, Theme, Indexed, Auto };
    Kind kind = Kind::Rgb;
    qint16 index = 0;  // Theme: the slot; Indexed: the palette entry
    double tint = 0.0; // Theme: -1 (to black) … 1 (to white)

    constexpr StyleColor() = default;
    constexpr StyleColor(const Rgb &rgb) // NOLINT(google-explicit-constructor): a literal colour, as every caller wrote it
        : Rgb(rgb)
    {
    }
    [[nodiscard]] static StyleColor theme(int slot, double tint, const Rgb &resolved);
    [[nodiscard]] static StyleColor indexed(int entry, const Rgb &resolved);
    [[nodiscard]] static StyleColor automatic(const Rgb &resolved);
    [[nodiscard]] const Rgb &rgb() const { return *this; }
    bool operator==(const StyleColor &) const = default;
    // Against a plain RGB only the painted colour counts (the older callers').
    [[nodiscard]] bool operator==(const Rgb &other) const { return r == other.r && g == other.g && b == other.b; }
};

// ---- borders -----------------------------------------------------------

// ST_BorderStyle, in the schema's order.
enum class BorderStyle : quint8 {
    None,
    Thin,
    Medium,
    Dashed,
    Dotted,
    Thick,
    Double,
    Hair,
    MediumDashed,
    DashDot,
    MediumDashDot,
    DashDotDot,
    MediumDashDotDot,
    SlantDashDot,
};
inline constexpr int kBorderStyleCount = 14;

// The file's spelling ("mediumDashDotDot"); None is "none".
[[nodiscard]] QLatin1StringView borderStyleName(BorderStyle style);
[[nodiscard]] std::optional<BorderStyle> borderStyleFromName(QStringView name);
// How heavy Excel draws it, for the winner of a shared edge: the line's
// width in device-independent pixels (hair 1/2, thin 1, medium 2, thick 3,
// double 3) with the dashed kinds a hair below their solid width.
[[nodiscard]] double borderWeight(BorderStyle style);

struct BorderEdge {
    BorderStyle style = BorderStyle::None;
    std::optional<StyleColor> color; // none: automatic (ink)
    [[nodiscard]] bool visible() const { return style != BorderStyle::None; }
    bool operator==(const BorderEdge &) const = default;
};

struct CellBorders {
    BorderEdge left;
    BorderEdge right;
    BorderEdge top;
    BorderEdge bottom;
    BorderEdge diagonal;
    bool diagonalUp = false;   // the diagonal from the bottom-left corner up to the top-right
    bool diagonalDown = false; // from the top-left corner down to the bottom-right

    // AGENT-NOTE: the older callers (report generators, tests) set borders
    // as a presence mask — bit 0 left, 1 right, 2 top, 3 bottom — and read
    // it back. `= 5` still means thin automatic left and top edges, the
    // rest cleared; `mask()` / int is which sides draw anything. The
    // diagonal is left alone by the mask assignment.
    CellBorders &operator=(int mask);
    [[nodiscard]] int mask() const;
    operator int() const { return mask(); } // NOLINT(google-explicit-constructor): the legacy presence mask
    [[nodiscard]] bool any() const { return mask() != 0 || diagonal.visible(); }
    bool operator==(const CellBorders &) const = default;
};

// ---- fill --------------------------------------------------------------

// ST_PatternType, in the schema's order. Solid paints the fill colour; the
// others draw the pattern in the fill colour over the pattern background.
enum class FillPattern : quint8 {
    None,
    Solid,
    MediumGray,
    DarkGray,
    LightGray,
    DarkHorizontal,
    DarkVertical,
    DarkDown,
    DarkUp,
    DarkGrid,
    DarkTrellis,
    LightHorizontal,
    LightVertical,
    LightDown,
    LightUp,
    LightGrid,
    LightTrellis,
    Gray125,
    Gray0625,
};
inline constexpr int kFillPatternCount = 19;
[[nodiscard]] QLatin1StringView fillPatternName(FillPattern pattern);
[[nodiscard]] std::optional<FillPattern> fillPatternFromName(QStringView name);

struct GradientStop {
    double position = 0.0; // 0 … 1
    StyleColor color;
    bool operator==(const GradientStop &) const = default;
};

// <gradientFill>: a linear gradient at `degree` (clockwise from left to
// right) or a path gradient growing from the rectangle left … right × top …
// bottom (fractions of the cell; 0.5/0.5/0.5/0.5 is the centre).
struct GradientFill {
    bool path = false;
    double degree = 0.0;
    double left = 0.0;
    double right = 0.0;
    double top = 0.0;
    double bottom = 0.0;
    QList<GradientStop> stops;
    bool operator==(const GradientFill &) const = default;
};

// ---- font --------------------------------------------------------------

// ST_UnderlineValues. Qt-style `if (style.underline)` and `= true` keep
// meaning "single underline" for the callers that predate the kinds.
class Underline {
public:
    enum Kind : quint8 { None, Single, Double, SingleAccounting, DoubleAccounting };
    constexpr Underline() = default;
    constexpr Underline(bool on) // NOLINT(google-explicit-constructor): `style.underline = true`
        : m_kind(on ? Single : None)
    {
    }
    constexpr Underline(Kind kind) // NOLINT(google-explicit-constructor)
        : m_kind(kind)
    {
    }
    constexpr operator bool() const { return m_kind != None; } // NOLINT(google-explicit-constructor)
    [[nodiscard]] constexpr Kind kind() const { return m_kind; }
    [[nodiscard]] constexpr bool isDouble() const { return m_kind == Double || m_kind == DoubleAccounting; }
    [[nodiscard]] constexpr bool isAccounting() const { return m_kind == SingleAccounting || m_kind == DoubleAccounting; }
    constexpr bool operator==(const Underline &) const = default;

private:
    Kind m_kind = None;
};
[[nodiscard]] QLatin1StringView underlineName(Underline underline); // "single", "double", …
[[nodiscard]] std::optional<Underline> underlineFromName(QStringView name);

enum class FontScript : quint8 { Baseline, Superscript, Subscript };

// What a <font> says that has no screen effect here but must come back
// unchanged: the font family class and charset, the theme font scheme (so
// a theme font change still reaches the text) and Mac-era toggles.
struct FontTraits {
    qint16 family = 0;   // <family val>: 1 roman … 5 decorative; 0 not stated
    qint16 charset = -1; // <charset val>; -1 not stated
    QString scheme;      // "major", "minor" or empty
    bool outline = false;
    bool shadow = false;
    bool condense = false;
    bool extend = false;
    bool operator==(const FontTraits &) const = default;
};

// ---- rich text inside one cell -------------------------------------------

// One run's font (an <rPr>): every property optional — an unstated one is
// the cell's own, so a run costs only what it changes.
struct RunFont {
    std::optional<QString> family;
    std::optional<double> size; // points
    std::optional<bool> bold;
    std::optional<bool> italic;
    std::optional<bool> strikeout;
    std::optional<Underline> underline;
    std::optional<FontScript> script;
    std::optional<StyleColor> color;
    std::optional<FontTraits> traits;
    [[nodiscard]] bool isEmpty() const { return *this == RunFont{}; }
    bool operator==(const RunFont &) const = default;
};

struct TextRun {
    QString text;
    RunFont font;
    bool operator==(const TextRun &) const = default;
};

// A phonetic guide (<rPh>, furigana): `text` is read over the base
// characters [start, end).
struct PhoneticRun {
    qint32 start = 0;
    qint32 end = 0;
    QString text;
    bool operator==(const PhoneticRun &) const = default;
};

// <phoneticPr>: how the guides are shown.
struct PhoneticSettings {
    bool present = false;
    std::optional<RunFont> font; // the guide's own font
    QString type;                // fullwidthKatakana (default), halfwidthKatakana, Hiragana, noConversion
    QString alignment;           // noControl (default), left, center, distributed
    bool operator==(const PhoneticSettings &) const = default;
};

// A cell's text with its runs. `runs` empty means one run in the cell's own
// font (a plain string that only carries phonetic guides). Immutable once
// stored (Cell holds it by shared pointer), so copying a cell is cheap and
// undo snapshots share it.
struct RichText {
    QList<TextRun> runs;
    QList<PhoneticRun> phonetic;
    PhoneticSettings phoneticSettings;

    // The characters of the runs, joined.
    [[nodiscard]] QString plainText() const;
    // True when no run changes the font and nothing is phonetic: such a
    // value is just its text and need not be kept.
    [[nodiscard]] bool isTrivial() const;
    // The guide text read over the whole string, in order (PHONETIC).
    [[nodiscard]] QString phoneticText() const;
    bool operator==(const RichText &) const = default;
};
using RichTextPtr = std::shared_ptr<const RichText>;

// ---- the cell format -----------------------------------------------------

// Horizontal alignment (CellStyle::alignment). The first four keep the
// values older documents and recovery journals stored (Fill is 3).
inline constexpr int kAlignGeneral = 0;
inline constexpr int kAlignCenter = 1;
inline constexpr int kAlignRight = 2;
inline constexpr int kAlignFill = 3;
inline constexpr int kAlignLeft = 4;             // explicit Left: numbers too
inline constexpr int kAlignJustify = 5;
inline constexpr int kAlignCenterContinuous = 6; // Center Across Selection
inline constexpr int kAlignDistributed = 7;
// Vertical alignment (CellStyle::vAlign).
inline constexpr int kVAlignTop = 0;
inline constexpr int kVAlignCenter = 1;
inline constexpr int kVAlignBottom = 2;
inline constexpr int kVAlignJustify = 3;
inline constexpr int kVAlignDistributed = 4;
// Text rotation as Excel encodes it (CellStyle::rotation): 0 horizontal,
// 1 … 90 counterclockwise degrees, 91 … 180 clockwise (value − 90 degrees),
// 255 vertical (the letters stacked upright).
inline constexpr int kRotationStacked = 255;

// Formatting record. NumberFormat code follows Excel syntax (plan section
// 7.2); font/fg/bg follow Qt conventions so the view can apply them directly.
struct CellStyle {
    QString numberFormat = QStringLiteral("General");
    // ---- font ----
    QString fontFamily;
    qreal fontSize = 0;
    bool bold = false;
    bool italic = false;
    Underline underline;
    bool strikeout = false;
    FontScript script = FontScript::Baseline;
    std::optional<StyleColor> fg; // font colour
    FontTraits fontTraits;
    // ---- fill ----
    // `bg` is the fill's colour — what a Solid fill paints, the ink of a
    // patterned one (the file's fgColor); `patternBg` is the paper under a
    // pattern (the file's bgColor). A gradient replaces both. No colour and
    // no gradient: no fill.
    std::optional<StyleColor> bg;
    FillPattern pattern = FillPattern::Solid;
    std::optional<StyleColor> patternBg;
    std::optional<GradientFill> gradient;
    // ---- alignment ----
    int alignment = kAlignGeneral; // k Align… above
    int vAlign = kVAlignCenter;    // k VAlign… (center matches the legacy painting)
    bool wrap = false;
    int indent = 0;                // Excel's unit: three spaces of the Normal font
    int rotation = 0;              // Excel's encoding, see kRotationStacked
    bool shrinkToFit = false;
    int readingOrder = 0;          // 0 context, 1 left to right, 2 right to left
    bool justifyLastLine = false;
    int relativeIndent = 0;
    // ---- borders ----
    CellBorders borders;
    // Cell protection (M66, D-075), in force while the sheet is protected:
    // a locked cell refuses edits, a hidden one keeps its formula out of
    // the formula bar. Excel's default is locked, not hidden.
    bool locked = true;
    bool hiddenFormula = false;
    // ---- the xf's other attributes ----
    bool quotePrefix = false; // text typed with a leading apostrophe
    qint32 parentStyle = 0;   // xfId: the named cell style (cellStyleXfs) it derives from

    // Whether anything paints behind the text: a gradient, a solid colour or
    // a pattern (which draws in automatic colours when it states none).
    [[nodiscard]] bool hasFill() const
    {
        return gradient.has_value() || bg.has_value() || (pattern != FillPattern::Solid && pattern != FillPattern::None);
    }
    [[nodiscard]] bool isSolidFill() const { return !gradient && pattern == FillPattern::Solid && bg.has_value(); }
    bool operator==(const CellStyle &) const = default;
};

// A hash over every field of the style (Workbook::addStyle's dedup).
[[nodiscard]] size_t styleHash(const CellStyle &style);

// The style's font as a run font (family and size only when the style states
// them), a run font laid over another (`top`'s stated properties win), and
// a run font laid over a style (the style's font fields take them).
[[nodiscard]] RunFont fontOf(const CellStyle &style);
[[nodiscard]] RunFont overlaid(const RunFont &base, const RunFont &top);
void applyFont(CellStyle *style, const RunFont &font);

} // namespace QindaOffice::Calc
