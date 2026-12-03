// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2025-2026 Oliver Gardiner

#include "commandlineexport.h"

#include "document.h"
#include "documentloadresult.h"
#include "drawingoptions.h"
#include "schematicsvgexporter.h"
#include "symbollibrary.h"
#include "symbolpackagestore.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QTextStream>

namespace CommandLineExport {

int run(const QStringList &arguments, QTextStream &out, QTextStream &err)
{
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral(
        "Export a schematic to SVG without opening a window.\n"
        "The saved drawing style, fonts and font-embedding preference are used,\n"
        "as in File > SVG Export."));
    const QCommandLineOption help({QStringLiteral("h"), QStringLiteral("help")},
                                  QStringLiteral("Show this help."));
    const QCommandLineOption version({QStringLiteral("v"), QStringLiteral("version")},
                                     QStringLiteral("Show the version."));
    const QCommandLineOption exportSvg(QStringLiteral("export-svg"),
                                       QStringLiteral("Write the schematic as SVG to <output>."),
                                       QStringLiteral("output"));
    const QCommandLineOption style(QStringLiteral("drawing-style"),
                                   QStringLiteral("Drawing style for this export only: standard or hand-drawn."),
                                   QStringLiteral("style"));
    parser.addOptions({help, version, exportSvg, style});
    parser.addPositionalArgument(QStringLiteral("input"), QStringLiteral("The .schematic file to export."));

    const auto usageError = [&](const QString &message) {
        err << "schematic-cli: " << message << '\n'
            << "Try --help for usage.\n";
        err.flush();
        return UsageError;
    };
    if (!parser.parse(arguments)) return usageError(parser.errorText());
    if (parser.isSet(help)) { out << parser.helpText(); out.flush(); return Success; }
    if (parser.isSet(version)) {
        out << QCoreApplication::applicationName() << ' ' << QCoreApplication::applicationVersion() << '\n';
        out.flush();
        return Success;
    }
    if (!parser.isSet(exportSvg)) return usageError(QStringLiteral("--export-svg <output> is required."));
    const QStringList inputs = parser.positionalArguments();
    if (inputs.size() != 1) return usageError(QStringLiteral("Give exactly one input .schematic file."));
    const QString output = parser.value(exportSvg);
    if (output.isEmpty()) return usageError(QStringLiteral("The output path is empty."));

    DrawingOptions options = DrawingOptions::saved();
    if (parser.isSet(style)) {
        const QString value = parser.value(style);
        if (value == QLatin1String("standard")) options.style = DrawingStyle::Standard;
        else if (value == QLatin1String("hand-drawn")) options.style = DrawingStyle::HandDrawn;
        else return usageError(QStringLiteral("Unknown style \"%1\" (expected standard or hand-drawn).").arg(value));
    }

    const auto fail = [&](const QString &message) {
        err << "error: " << message << '\n';
        err.flush();
        return Failure;
    };
    const auto warn = [&](const QString &message) { err << "warning: " << message << '\n'; };

    // Older documents resolve symbols from the library, including imports.
    for (const QString &warning : SymbolPackageStore().loadInto(&applicationSymbolLibrary()))
        warn(warning);

    const QString input = inputs.first();
    QFile file(input);
    if (!file.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("Could not open \"%1\" for reading: %2").arg(input, file.errorString()));
    DocumentLoadResult loaded = Document::fromJsonBytes(file.readAll());
    if (!loaded.document)
        return fail(QStringLiteral("\"%1\" could not be loaded:\n%2").arg(input, loaded.errors.join('\n')));
    for (const QString &warning : loaded.warnings) warn(warning);
    if (!loaded.conflicts.isEmpty()) {
        QStringList ids;
        for (const auto &conflict : loaded.conflicts) ids.append(conflict.embedded.id.value());
        warn(QStringLiteral("Using the symbol definitions saved in the document for: %1").arg(ids.join(", ")));
    }

    QString error, warning;
    if (!SchematicSvgExporter::write(*loaded.document, output, options, &error, &warning))
        return fail(QStringLiteral("Could not export \"%1\": %2").arg(output, error));
    if (!warning.isEmpty()) warn(warning);
    err.flush();
    return Success;
}

} // namespace CommandLineExport
