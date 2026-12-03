// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2025-2026 Oliver Gardiner

#ifndef SVGFONTEMBEDDER_H
#define SVGFONTEMBEDDER_H

#include <QByteArray>
#include <QMap>
#include <QString>

// Embeds an installed font in exported SVG as a CSS @font-face data URI.
// Qt does not expose the file behind an installed family, so the font is
// rebuilt from the tables the platform font engine supplies. The whole font
// is embedded; subsetting is not performed.
namespace SvgFontEmbedder {

// True when the OS/2 fsType value permits embedding outlines in a
// distributed document (installable, preview & print, or editable).
bool embeddingPermitted(quint16 fsType);

// Assemble an sfnt (TTF/OTF) file from tag -> table data. Tags must be four
// bytes. Sets head.checkSumAdjustment when a head table is present.
QByteArray buildSfnt(const QMap<QByteArray, QByteArray> &tables);

// Rebuild the regular face of an installed family. Returns empty data and
// sets error when the family is unavailable, substituted or restricted.
QByteArray fontData(const QString &family, QString *error = nullptr);

// XML-ready <defs><style> element declaring family with the given font data.
QByteArray styleElement(const QString &family, const QByteArray &fontData);

// Insert the font for family after the root <svg> start tag. Returns false
// with error, leaving svg unchanged, when the font cannot be embedded.
bool embed(QByteArray &svg, const QString &family, QString *error = nullptr);

} // namespace SvgFontEmbedder

#endif // SVGFONTEMBEDDER_H
