// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2025-2026 Oliver Gardiner

#ifndef COMMANDLINEEXPORT_H
#define COMMANDLINEEXPORT_H

#include <QStringList>

class QTextStream;

// Windowless SVG export for the schematic-cli console program:
//   schematic-cli --export-svg <output.svg> [--drawing-style standard|hand-drawn] <input.schematic>
// Uses the saved drawing style, fonts and font-embedding preference, the
// same as File > SVG Export; --drawing-style overrides the style for this run
// only. (Not --style: QApplication consumes that as its widget-theme option.)
// Never shows dialogs: symbol conflicts use the definitions embedded in the
// document, and the user symbol library is not changed.
namespace CommandLineExport {

enum ExitCode { Success = 0, Failure = 1, UsageError = 2 };

// arguments includes the program name first, as QCoreApplication::arguments().
// Help and version text go to out; errors and warnings go to err.
int run(const QStringList &arguments, QTextStream &out, QTextStream &err);

} // namespace CommandLineExport

#endif // COMMANDLINEEXPORT_H
