#include "schematicsvgexporter.h"
#include "schematicscene.h"
#include "schematicitems.h"
#include "schematicfont.h"
#include "svgfontembedder.h"

#include <QBuffer>
#include <QPainter>
#include <QSaveFile>
#include <QSvgGenerator>
#include <cmath>
#include <limits>

QByteArray SchematicSvgExporter::render(const Document &document, QString *error, QString *warning)
{
    return render(document, DrawingOptions::saved(), error, warning);
}

QByteArray SchematicSvgExporter::render(const Document &document, const DrawingOptions &options,
                                        QString *error, QString *warning)
{
    if (error) error->clear();
    if (warning) warning->clear();
    const auto fail = [error](const QString &message) {
        if (error) *error = message;
        return QByteArray{};
    };
    if (document.components().isEmpty() && document.wires().isEmpty() && document.notes().isEmpty())
        return fail(QStringLiteral("There is nothing to export."));
    Document snapshot = document;
    SchematicScene scene;
    scene.setDrawingOptions(options);
    scene.bindDocument(&snapshot); // Select mode: no terminal/hover overlays.
    scene.setBackgroundBrush(QBrush(Qt::NoBrush));
    constexpr qreal margin = 10.0;
    QRectF artworkBounds;
    for (const auto *item : scene.items()) {
        // Groups organise selection and may retain bounds from before their
        // children were positioned. Their children provide the export bounds.
        if (!item->isVisible() || item->type() == ComponentItem::Type
            || item->type() == PropertyBlockItem::Type)
            continue;
        artworkBounds = artworkBounds.united(item->sceneBoundingRect());
    }
    const QRectF padded = artworkBounds.adjusted(-margin, -margin, margin, margin);
    const qreal limit = std::numeric_limits<int>::max();
    if (!std::isfinite(padded.x()) || !std::isfinite(padded.y())
        || !std::isfinite(padded.width()) || !std::isfinite(padded.height())
        || padded.width() <= 0 || padded.height() <= 0
        || padded.width() > limit || padded.height() > limit)
        return fail(QStringLiteral("The drawing bounds are outside the supported SVG size."));

    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly))
        return fail(QStringLiteral("Could not prepare SVG output."));
    QSvgGenerator generator;
    generator.setOutputDevice(&buffer);
    generator.setResolution(96);
    const QSize size(int(std::ceil(padded.width())), int(std::ceil(padded.height())));
    const QRectF target(QPointF(0, 0), QSizeF(size));
    // Match the SVG viewport and background and distribute rounding equally.
    QRectF source = target;
    source.moveCenter(padded.center());
    generator.setViewBox(target);
    generator.setTitle(QStringLiteral("Schematic"));
    generator.setDescription(QStringLiteral("Exported from Schematic"));
    QPainter painter;
    if (!painter.begin(&generator)) return fail(QStringLiteral("Could not start SVG rendering."));
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.fillRect(target, Qt::white);
    scene.render(&painter, target, source, Qt::IgnoreAspectRatio);
    if (!painter.end() || bytes.isEmpty())
        return fail(QStringLiteral("Could not finish SVG rendering."));
    // QSvgGenerator writes physical dimensions when setSize() is used.
    // Explicit pixel dimensions keep the viewport aligned with the viewBox.
    const auto root = bytes.indexOf("<svg");
    if (root < 0) return fail(QStringLiteral("Could not write SVG dimensions."));
    bytes.insert(root + 4, " width=\"" + QByteArray::number(size.width())
        + "\" height=\"" + QByteArray::number(size.height()) + "\"");
    if (SchematicFont::embedInSvg()) {
        QString embedError;
        if (!SvgFontEmbedder::embed(bytes, SchematicFont::family(scene.drawingOptions().style), &embedError) && warning)
            *warning = QStringLiteral("The font was not embedded: %1").arg(embedError);
    }
    return bytes;
}

bool SchematicSvgExporter::write(const Document &document, const QString &path, QString *error,
                                 QString *warning)
{
    return write(document, path, DrawingOptions::saved(), error, warning);
}

bool SchematicSvgExporter::write(const Document &document, const QString &path, const DrawingOptions &options,
                                 QString *error, QString *warning)
{
    const QByteArray bytes = render(document, options, error, warning);
    if (bytes.isEmpty()) return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
        if (error) *error = file.errorString();
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (error) *error = file.errorString();
        return false;
    }
    return true;
}
