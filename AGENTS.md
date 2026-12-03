# Project context and working guidance

Schematic follows the [Perspective Amplification software standard](https://github.com/perspective-amplification/standards/blob/main/software-repo-standard.md). This file is the single source of agent guidance; `CLAUDE.md` only imports it. The maintainer's machine setup is in [docs/dev-environment.md](docs/dev-environment.md).

## Product goal

This project is a Qt 6 desktop application for drawing clear, presentation-quality guitar pedal schematics. Its priority is visual readability and layout control. It is a schematic drawing tool, not a PCB layout or circuit simulation tool.

The intended editor should provide a sensible configurable grid, standard symbols with editable reference/value labels, and wires that snap to terminals and remain connected when components move. Wires need corners, branches, and visible junctions. Crossings should remain distinct from joined connections.

## Current technical direction

- The user selected C++ and Qt 6 Widgets / Graphics View is the project direction.
- The repository currently uses CMake and Qt 6 Widgets, with `QGraphicsScene`/`QGraphicsView`-style scene and view classes (`schematicscene.*`, `schematicview.*`). Preserve the existing project conventions unless inspection gives a concrete reason to change them.
- Keep the schematic document model independent of Qt rendering items and input handling. The scene/view should display and edit the model, not be the source of truth.
- Represent components, terminals, and wire routes as structured objects. Electrical connectivity must be separate from route coordinates: use explicit terminal references and shared node identities for branches, and compute net groups from that identity graph rather than inferring connection from coincident coordinates. Crossings do not connect unless the user explicitly joins them.
- Use world/scene units for symbol geometry, component positions, and terminal positions. Grid spacing controls snapping and grid-line spacing; it does not scale symbols. Right-angle rotations preserve axis-aligned symbol geometry, but do not imply that every terminal lies on a grid intersection.
- Milestone-1 wire routes are orthogonal. The wire tool should insert deterministic corners for diagonal pointer movement. When loading, derive route endpoint coordinates from their terminal or node identities; warn on stale serialized endpoint coordinates and validate the resulting route geometry.
- Net groups and junction dots are derived from explicit topology; persistent net IDs and a separately persisted junction list are not required for milestone 1.
- Symbols are library data rather than hard-coded C++: each has a stable string ID, a category path, a reference prefix and named terminals, served by a registry in `schematiccore`. All entries should use the same definition, validation, lookup, and management path regardless of how they are distributed. The aim is a maintainable, extensible library (transistors, diode variants, valves, transconductance amps and more). A released symbol's terminal count, order, names, and positions must not change under the same ID, because saved wires refer to terminals by index; glyph artwork and presentation metadata may change without changing the ID. The initial collection is currently JSON under `core/symbols/`, embedded as Qt resources and listed in a manifest and the CMake resource list. This is packaging for the current collection, not a different kind of symbol. Until the SVG authoring workflow is implemented, adding an entry to that collection requires adding its file, updating the manifest and CMake resource list, and adding a test.
- Undo/redo was deferred from milestone 1 and is in milestone 2; its design note (ROADMAP chunk H) must be approved before implementation.

## First usable milestone

Keep the initial milestone focused on:

- A canvas with pan, zoom, and grid snapping.
- Configurable grid spacing, stored with the document and changeable through a simple UI control.
- Selection, moving, and deletion.
- Initial symbol library contents: resistor, capacitor, diode, ground, op-amp, potentiometer, and input/output jack.
- Editable component reference and value labels.
- Terminal-connected wires with corners, branches, and visible junction dots.
- Saving and reopening in a documented, versioned project format.

No PCB features, simulation, automatic routing, or general-purpose artwork editor are in scope for this milestone. SVG-based symbol authoring is planned separately in the roadmap.

## Collaboration and implementation workflow

- Direction and architecture are decided by the maintainer, often in discussion with an AI assistant. Any agent working in the repository (Claude Code, Codex or another) implements or reviews against the plans and approvals recorded here and does not set direction.
- For substantial feature work, first inspect the existing code and conventions and propose a short, reviewable implementation plan. Explain the model, symbol geometry and terminal placement, net/routing representation, and scene/view interaction. Call out choices that would be costly to change later.
- Do not begin implementation until the user has approved that plan. Once approved, implement only the agreed milestone and work in small, reviewable steps.
- Keep changes aligned with the approved scope. Prefer focused tests for connectivity, moving connected components, and save/load when implementing the model and persistence; do not expand into unrelated test infrastructure.
- Explain what changed and how it was checked when reporting completed work. Do not imply tests were run if they were not.

## Build and test choices

- The project uses C++17 and CMake. The `schematiccore` target should depend on Qt Core, not Qt Gui or Widgets.
- `BUILD_TESTING` defaults to `ON`, so the standard presets include the headless Qt Test suite and require the Qt Test component. An app-only configuration can set `-DBUILD_TESTING=OFF`; keep this option documented for users who do not have Qt Test installed.
- Run the smallest checks that give confidence in the change and report exactly what was run. Do not repeat a successful build or test run unless the code changed afterward, the result was inconclusive, or a later change could affect it. For documentation-only changes, check the Markdown diff and links; do not build or run tests.

## Repository notes

- The project is currently named `Schematic`; the product name is not settled.
- Build system: CMake. Qt requirement currently specified as Qt 6.5 with Core, Gui, and Widgets for the app; Qt Test is required only when `BUILD_TESTING` is enabled.
- Checked-in CMake presets (`default`, `mingw`) are portable; Qt kit paths belong in a git-ignored `CMakeUserPresets.json`, as described in the README.

## Library symbols

- Follow [docs/design/symbol-style-guide.md](docs/design/symbol-style-guide.md) and copy the nearest existing symbol or `symbol-templates/grid10` reference rather than starting from a blank file.
- A new symbol needs:
  1. its JSON file in `core/symbols/`;
  2. a manifest entry in the matching category;
  3. the CMake resource entry;
  4. a test;
  5. the authoring catalogue regenerated with `python scripts/schematic_symbols.py catalogue --write`. Do this for any change to a symbol's ID, name, reference prefix, terminals, artwork extent or layout alternatives; `check_symbols.py` reports a stale `docs/symbol-catalogue.md`.
- Run `python scripts/check_symbols.py` before reporting the work, and `--baseline origin/main` when editing a released symbol (terminals are frozen under a released ID). Use `--sheet` to render a contact sheet and compare the new symbol with its neighbours at the same scale. A clean run proves the mechanical rules only; look at the result.
- When the maintainer corrects a symbol, propose the matching rule for the style guide.
- Symbol artwork is CC0 ([LICENSE-ARTWORK](LICENSE-ARTWORK)). Draw new symbols from scratch to the style guide; do not trace or copy artwork from datasheets, other CAD libraries or other schematic tools.

## Working efficiently

- Work on one approved ROADMAP chunk per task. Do not start the next chunk without approval.
- Read the files named in the chunk brief and what they directly depend on. Do not scan the whole repo, and skip `LICENSE`, build directories and generated files.
- Prefer targeted edits to rewriting whole files, and do not re-read files already in context unless they changed.
- If the brief is ambiguous or the change would exceed its scope, stop and ask rather than exploring.
- Keep the final report short: what changed, what was run, what was not. These rules never override the testing and reporting requirements above.

## Documentation

- Keep this file focused on product goals and collaboration guidance.
- New source files carry `// SPDX-License-Identifier: GPL-3.0-or-later` and `// Copyright (c) 2025-2026 Oliver Gardiner`.
- `DECISIONS.md` records settled design choices; `ROADMAP.md` tracks unresolved defects, open choices, and later product ideas.
- The repository documentation is the source of truth. Keep claims about current behavior aligned with the code; identify known issues as unresolved until they are fixed and verified.
