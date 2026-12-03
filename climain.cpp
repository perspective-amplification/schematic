// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2025-2026 Oliver Gardiner

// schematic-cli: console entry point for windowless export. It shares all
// document, rendering and export code with the Schematic application through
// the schematiccore and schematicapp libraries.

#include "commandlineexport.h"

#include <QApplication>
#include <QTextStream>

#include <cstdio>

int main(int argc, char *argv[])
{
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    // Without a display server, render offscreen. Windows and macOS keep
    // their native platform: no window is shown, and on Windows the
    // offscreen platform cannot see installed fonts.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") && qEnvironmentVariableIsEmpty("DISPLAY")
        && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
#endif
    // The scene uses Qt Widgets graphics items; no window is created.
    QApplication app(argc, argv);
    // Match the application so saved preferences and user symbols are shared.
    QApplication::setOrganizationName("Perspective");
    QApplication::setApplicationName("Schematic");
    QApplication::setApplicationVersion(QStringLiteral(SCHEMATIC_VERSION));

    QTextStream out(stdout), err(stderr);
    return CommandLineExport::run(QApplication::arguments(), out, err);
}
