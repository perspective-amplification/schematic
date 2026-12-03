// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2025-2026 Oliver Gardiner

#include "svgfontembedder.h"

#include <QFont>
#include <QFontDatabase>
#include <QFontInfo>
#include <QRawFont>
#include <QtEndian>

namespace {

quint32 tableChecksum(const QByteArray &data)
{
    quint32 sum = 0;
    const auto *bytes = reinterpret_cast<const uchar *>(data.constData());
    for (qsizetype i = 0; i < data.size(); i += 4) {
        quint32 word = 0;
        for (int b = 0; b < 4; ++b)
            word = (word << 8) | (i + b < data.size() ? bytes[i + b] : 0);
        sum += word;
    }
    return sum;
}

void put16(QByteArray &out, quint16 value)
{
    char bytes[2]; qToBigEndian(value, bytes); out.append(bytes, 2);
}

void put32(QByteArray &out, quint32 value)
{
    char bytes[4]; qToBigEndian(value, bytes); out.append(bytes, 4);
}

// Tables carried into the rebuilt font. DSIG is omitted because rebuilding
// invalidates any signature; embedded bitmap strikes are not needed for SVG.
constexpr const char *copiedTables[] = {
    "cmap", "head", "hhea", "hmtx", "maxp", "name", "OS/2", "post",
    "glyf", "loca", "cvt ", "fpgm", "prep", "gasp", "hdmx", "kern", "LTSH", "VDMX",
    "vhea", "vmtx", "GDEF", "GPOS", "GSUB", "BASE", "JSTF", "MATH",
    "CFF ", "CFF2", "VORG",
    "fvar", "gvar", "avar", "cvar", "HVAR", "VVAR", "MVAR", "STAT",
    "meta", "COLR", "CPAL",
};

} // namespace

namespace SvgFontEmbedder {

bool embeddingPermitted(quint16 fsType)
{
    if (fsType & 0x0200) return false; // Bitmap embedding only.
    const quint16 usage = fsType & 0x000F;
    // Restricted License, unless a less restrictive bit is also set
    // (permitted in OS/2 versions before 3; the least restrictive wins).
    return !((usage & 0x0002) && !(usage & 0x000C));
}

QByteArray buildSfnt(const QMap<QByteArray, QByteArray> &tables)
{
    const auto count = quint16(tables.size());
    quint16 power = 1, selector = 0;
    while (power * 2 <= count) { power *= 2; ++selector; }
    const bool cff = tables.contains("CFF ") || tables.contains("CFF2");

    QByteArray out;
    put32(out, cff ? 0x4F54544Fu : 0x00010000u); // 'OTTO' or TrueType.
    put16(out, count);
    put16(out, quint16(power * 16));
    put16(out, selector);
    put16(out, quint16(count * 16 - power * 16));

    qsizetype offset = 12 + qsizetype(count) * 16;
    qsizetype headOffset = -1;
    QByteArray body;
    for (auto it = tables.cbegin(); it != tables.cend(); ++it) {
        QByteArray data = it.value();
        if (it.key() == "head" && data.size() >= 12) {
            data.replace(8, 4, QByteArray(4, '\0'));
            headOffset = offset + body.size();
        }
        out.append(it.key().left(4).leftJustified(4, ' '));
        put32(out, tableChecksum(data));
        put32(out, quint32(offset + body.size()));
        put32(out, quint32(data.size()));
        body.append(data);
        body.append(QByteArray((4 - data.size() % 4) % 4, '\0'));
    }
    out.append(body);
    if (headOffset >= 0) {
        const quint32 adjustment = 0xB1B0AFBAu - tableChecksum(out);
        qToBigEndian(adjustment, out.data() + headOffset + 8);
    }
    return out;
}

QByteArray fontData(const QString &family, QString *error)
{
    if (error) error->clear();
    const auto fail = [error](const QString &message) {
        if (error) *error = message;
        return QByteArray{};
    };
    QFont font(family);
    font.setStyleStrategy(QFont::NoFontMerging);
    // Reject substitution before creating the raw font: QRawFont::familyName()
    // can crash when the font database is empty.
    if (!QFontDatabase::hasFamily(family)
        || QFontInfo(font).family().compare(family, Qt::CaseInsensitive) != 0)
        return fail(QStringLiteral("The font \"%1\" is not installed.").arg(family));
    const QRawFont raw = QRawFont::fromFont(font);
    if (!raw.isValid())
        return fail(QStringLiteral("The font data for \"%1\" is not available.").arg(family));

    QMap<QByteArray, QByteArray> tables;
    for (const char *tag : copiedTables) {
        const QByteArray data = raw.fontTable(tag);
        if (!data.isEmpty()) tables.insert(QByteArray(tag), data);
    }
    const bool outlines = (tables.contains("glyf") && tables.contains("loca"))
        || tables.contains("CFF ") || tables.contains("CFF2");
    for (const char *tag : {"cmap", "head", "hhea", "hmtx", "maxp", "name", "post"}) {
        if (!tables.contains(tag))
            return fail(QStringLiteral("The font data for \"%1\" is not available.").arg(family));
    }
    if (!outlines)
        return fail(QStringLiteral("The font data for \"%1\" is not available.").arg(family));
    const QByteArray os2 = tables.value("OS/2");
    if (os2.size() < 10)
        return fail(QStringLiteral("The font \"%1\" does not state its embedding permissions.").arg(family));
    if (!embeddingPermitted(qFromBigEndian<quint16>(os2.constData() + 8)))
        return fail(QStringLiteral("The licence of \"%1\" does not permit embedding.").arg(family));
    return buildSfnt(tables);
}

QByteArray styleElement(const QString &family, const QByteArray &fontData)
{
    const bool cff = fontData.startsWith("OTTO");
    QString name = family;
    name.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('\''), QLatin1String("\\'"));
    const QString css = QStringLiteral("@font-face{font-family:'%1';font-weight:normal;font-style:normal;"
                                       "src:url(data:%2;base64,%3) format('%4');}")
        .arg(name, cff ? QStringLiteral("font/otf") : QStringLiteral("font/ttf"),
             QString::fromLatin1(fontData.toBase64()),
             cff ? QStringLiteral("opentype") : QStringLiteral("truetype"));
    return "<defs><style type=\"text/css\">" + css.toHtmlEscaped().toUtf8() + "</style></defs>\n";
}

bool embed(QByteArray &svg, const QString &family, QString *error)
{
    const QByteArray data = fontData(family, error);
    if (data.isEmpty()) return false;
    const auto root = svg.indexOf("<svg");
    const auto end = root < 0 ? -1 : svg.indexOf('>', root);
    if (end < 0) {
        if (error) *error = QStringLiteral("Could not find the SVG root element.");
        return false;
    }
    svg.insert(end + 1, "\n" + styleElement(family, data));
    return true;
}

} // namespace SvgFontEmbedder
