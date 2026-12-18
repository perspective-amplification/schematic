# Schematic

> **The Qt desktop editor is deprecated.** Open and edit existing `.schematic` files in [SchematicWeb](https://perspective-amplification.github.io/SchematicWeb/). Existing desktop releases remain available, and `schematic-cli` remains available for batch SVG export. See the [SchematicWeb repository](https://github.com/perspective-amplification/SchematicWeb) for current development.

Schematic is a Qt 6 desktop application for drawing clear, presentation-quality guitar pedal schematics. It focuses on the layout and communication of a circuit; it is not a PCB layout or circuit simulation tool. The schematics on [perspectiveamplification.co.uk](https://perspectiveamplification.co.uk/) are drawn with it.

| | |
|---|---|
| Licence | Software: GPL-3.0-or-later, see [LICENSE](LICENSE). Symbol artwork (`core/symbols`, `symbol-templates`): CC0-1.0, see [LICENSE-ARTWORK](LICENSE-ARTWORK) |
| Toolkit | C++17, Qt 6.5 or newer, CMake |
| Standard | [software-repo-standard](https://github.com/perspective-amplification/standards/blob/main/software-repo-standard.md) |

## What it does

- A canvas with grid snapping, pan and zoom, component placement, and orthogonal wires that stay connected to terminals when components move, with branches and junction dots.
- A data-driven symbol library of 74 definitions in `core/symbols/`: passives, diodes, transistors and FETs, op-amps and OTAs, valves, jacks and switches, power rails, grounds and ports, and block-schematic functions and filters.
- Editable reference, value and custom properties with movable label blocks, text notes, group selection and transforms, clipboard and undo/redo.
- Import and export of symbols as SVG, versioned `.schematic` JSON files, and SVG export of whole schematics, including an optional hand-drawn style, from the app or from the `schematic-cli` console program.

The [user guide](docs/user-guide.md) covers operation, and [file-format.md](docs/file-format.md) the saved format. To write drawings by hand or with an AI assistant, use the concise [format reference](docs/format-reference.md) and the [symbol catalogue](docs/symbol-catalogue.md). A summary of known issues and planned work is in [ROADMAP.md](ROADMAP.md).

## Build

Requirements: CMake, a C++17 compiler, and Qt 6.5 or newer with Core, Gui, Widgets, and SVG. Qt Test is needed when `BUILD_TESTING` is enabled (the default).

The checked-in `default` (Visual Studio 2026) and `mingw` presets contain no machine-specific paths, so CMake must be told where Qt is installed. If using Visual Studio 2022, override `generator` with `Visual Studio 17 2022` in your local configure preset. The MSVC output directory retains its historical `build-vs2022` name. After changing Visual Studio versions, run `cmake --fresh --preset local` (using your local preset name) before rebuilding to replace the old generator cache. Create a git-ignored `CMakeUserPresets.json` that inherits from a checked-in preset and sets `CMAKE_PREFIX_PATH`:

```json
{
  "version": 3,
  "configurePresets": [
    {
      "name": "local",
      "inherits": "default",
      "cacheVariables": { "CMAKE_PREFIX_PATH": "<path to your Qt kit, e.g. C:/Qt/6.x.y/msvc2022_64>" }
    }
  ],
  "buildPresets": [
    { "name": "local", "configurePreset": "local" }
  ]
}
```

Then configure and build:

```sh
cmake --preset local
cmake --build --preset local
```

Alternatively, pass `-DCMAKE_PREFIX_PATH=<Qt kit>` to `cmake --preset default` directly. A `mingw` preset is also provided (inherit from it the same way). If Qt Test is not installed, configure with `-DBUILD_TESTING=OFF` to build the application without the test target.

## Windows packages

Use the VS Code **Package Windows Release** task, or follow [Windows packaging](docs/design/windows-packaging.md), to build an NSIS installer and ZIP under `build-package/packages`. Both use the same Qt-deployed install tree. NSIS is needed only on the packaging machine.

## Project documentation

- [AGENTS.md](AGENTS.md): product goals and collaboration guidance.
- [DECISIONS.md](DECISIONS.md): settled technical and interaction decisions.
- [ROADMAP.md](ROADMAP.md): current review findings, open decisions, and later product ideas.
- [docs/user-guide.md](docs/user-guide.md): using the application.
- [docs/file-format.md](docs/file-format.md): saved-file versions and symbol fills.
- [docs/design/symbol-style-guide.md](docs/design/symbol-style-guide.md): drawing rules for library symbols.
- [docs/dev-environment.md](docs/dev-environment.md): the maintainer's build environment and working notes.

## Checking symbols

`scripts/check_symbols.py` checks library symbols against the style guide, verifies the manifest, and can render every symbol on one contact sheet. See the [style guide](docs/design/symbol-style-guide.md#automated-checks).
