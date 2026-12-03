// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2025-2026 Oliver Gardiner

#ifndef DRAWINGOPTIONS_H
#define DRAWINGOPTIONS_H

#include <QSettings>
#include <cmath>

// How schematics are viewed: an application-wide editor preference, not part
// of any document. Canvas and SVG export share it; documents, undo history
// and the clean state are unaffected by changes.
enum class DrawingStyle { Standard, HandDrawn };
enum class DrawingVariation { Individual, Consistent };

struct DrawingOptions
{
    DrawingStyle style = DrawingStyle::Standard;
    DrawingVariation variation = DrawingVariation::Individual;
    int strokes = 1;          // 1 or 2
    qreal looseness = 1.0;    // 0 (exact geometry) to 3; 1 is the original look

    bool handDrawn() const { return style == DrawingStyle::HandDrawn; }
    bool consistent() const { return variation == DrawingVariation::Consistent; }
    bool operator==(const DrawingOptions &other) const
    {
        return style == other.style && variation == other.variation
            && strokes == other.strokes && looseness == other.looseness;
    }
    bool operator!=(const DrawingOptions &other) const { return !(*this == other); }

    // Invalid saved values fall back to their defaults individually.
    static DrawingOptions saved()
    {
        QSettings settings;
        DrawingOptions options;
        if (settings.value("drawing/style").toString() == QLatin1String("hand-drawn"))
            options.style = DrawingStyle::HandDrawn;
        if (settings.value("drawing/variation").toString() == QLatin1String("consistent"))
            options.variation = DrawingVariation::Consistent;
        bool ok = false;
        const int strokes = settings.value("drawing/strokes", 1).toInt(&ok);
        if (ok && (strokes == 1 || strokes == 2)) options.strokes = strokes;
        const qreal looseness = settings.value("drawing/looseness", 1.0).toDouble(&ok);
        if (ok && std::isfinite(looseness) && looseness >= 0 && looseness <= 3) options.looseness = looseness;
        return options;
    }
    static void saveStyle(DrawingStyle style)
    {
        QSettings().setValue("drawing/style", style == DrawingStyle::HandDrawn ? "hand-drawn" : "standard");
    }
    // Hand-drawn appearance; the style itself is saved by saveStyle().
    void saveAppearance() const
    {
        QSettings settings;
        settings.setValue("drawing/variation", variation == DrawingVariation::Consistent ? "consistent" : "individual");
        settings.setValue("drawing/strokes", strokes);
        settings.setValue("drawing/looseness", looseness);
    }
};

#endif // DRAWINGOPTIONS_H
