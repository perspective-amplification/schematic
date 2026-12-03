#ifndef SCHEMATICFONT_H
#define SCHEMATICFONT_H

#include "drawingoptions.h"

#include <QFont>
#include <QSettings>

// Application-wide drawing text preferences, set separately for the Standard
// and Hand-drawn drawing styles. Sizes are scene units, so zoom and export
// scale text with the rest of the schematic. Each unset or invalid hand-drawn
// setting falls back to the corresponding Standard setting.
namespace SchematicFont {
inline int size(const char *key, int fallback)
{
    bool ok = false;
    const int value = QSettings().value(key, fallback).toInt(&ok);
    return ok && value >= 4 && value <= 72 ? value : fallback;
}
inline QString family(DrawingStyle style = DrawingStyle::Standard)
{
    if (style == DrawingStyle::HandDrawn) {
        const auto saved = QSettings().value("appearance/handDrawnFontFamily").toString().trimmed();
        return saved.isEmpty() ? family(DrawingStyle::Standard) : saved;
    }
    const auto saved = QSettings().value("appearance/schematicFontFamily").toString().trimmed();
    return saved.isEmpty() ? QFont().family() : saved;
}
inline int labelSize(DrawingStyle style = DrawingStyle::Standard)
{
    const int standard = size("appearance/labelFontSize", 8);
    return style == DrawingStyle::HandDrawn ? size("appearance/handDrawnLabelFontSize", standard) : standard;
}
inline int noteSize(DrawingStyle style = DrawingStyle::Standard)
{
    const int standard = size("appearance/noteFontSize", 10);
    return style == DrawingStyle::HandDrawn ? size("appearance/handDrawnNoteFontSize", standard) : standard;
}
inline QFont labels(DrawingStyle style = DrawingStyle::Standard)
{
    QFont font(family(style)); font.setPixelSize(labelSize(style)); return font;
}
inline QFont notes(DrawingStyle style = DrawingStyle::Standard)
{
    QFont font(family(style)); font.setPixelSize(noteSize(style)); return font;
}
// Off by default: an installed font's licence may forbid redistribution even
// when its embedding flag allows it, so the user opts in.
inline bool embedInSvg()
{
    return QSettings().value("export/embedSvgFont", false).toBool();
}
}
#endif
