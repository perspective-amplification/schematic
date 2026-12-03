# Complete-schematic SVG export

Approved scope: File > SVG Export, Ctrl+E, and one shared File-toolbar action with a page/outward-arrow icon.

## Output

- Export the complete committed document, including component artwork, visible reference/value/custom property rows, wrapped text notes, wires and derived junction dots. Preserve transforms, property-block placement and justification, line weights, black fills and opaque white symbol fills.
- Use a separate, unselected `SchematicScene` bound to a document snapshot. This reuses the canvas geometry and label layout without reading or changing the live scene. The export scene stays in Select mode and has no background brush; canvas grid, terminal indicators, hover cues, selection colours and unfinished edits are excluded.
- Fit the SVG viewBox to the rendered item bounds plus a margin of at least 10 scene units on every side. The viewport rounds up to whole units with the extra space split equally across opposite sides. Export is independent of canvas zoom, pan and document grid. An opaque white rectangle covers the full viewBox beneath the schematic, including the margins. Drawing geometry remains vector; labels remain editable SVG text and use the canvas font settings for the current drawing style. Unless the font is embedded (below), other viewers need suitable fonts to reproduce text metrics.
- Generate through Qt SVG in the application layer. `schematiccore` continues to depend on Qt Core only. Document and clipboard formats do not change.

## Font embedding

Opt-in through Preferences > Appearance, **Embed the current style's font in SVG exports** (application setting `export/embedSvgFont`, default off). It is off by default because a font's licence may forbid redistribution even when its embedding flag allows it.

- Qt does not expose the file behind an installed family, so `SvgFontEmbedder` rebuilds a TTF/OTF from the tables the platform font engine supplies (outlines, metrics, hinting, OpenType layout, variation and colour tables; DSIG and bitmap strikes are dropped) and recomputes the table and head checksums. The family embedded is the one for the current drawing style (Standard or Hand-drawn). Only the regular face is embedded. The whole font is embedded; there is no subsetting.
- The font goes in a `<defs><style>` `@font-face` rule with a base64 data URI, inserted immediately after the root `<svg>` start tag. Text elements keep their existing `font-family` attributes. Browsers use the embedded face; Qt SVG ignores `@font-face`, and other editors may only use the font if it is installed.
- The OS/2 `fsType` must permit installable, preview & print or editable embedding. Restricted-licence and bitmap-only fonts, fonts without an OS/2 table, and families that are not installed (or are substituted) are not embedded. The export still succeeds without the font, and the status bar says why.



- A save dialog filters SVG files and supplies the `.svg` suffix. The initial filename follows the current schematic name, or `schematic.svg` for an unnamed document.
- Render into memory, then use `QSaveFile` without direct-write fallback to replace the destination atomically. Rendering and write failures produce feedback and do not replace an existing destination with partial output.
- Disable export for a document with no components, wires or notes. Note-only schematics are exportable, with wrapped text but no editing frames or handles. Export otherwise works independently of editing mode and selection; it does not change the schematic filename, document contents, undo history or clean state. Cancelling the dialog produces no export.
- PNG/PDF, page sizes, export settings and converting text to outlines are outside this change.

## Command-line export

`schematic-cli` is a separate console-subsystem executable, so shells wait for it and receive its exit code and output (the GUI `Schematic.exe` is a Windows GUI-subsystem program). Only its `main()` (`climain.cpp`) differs: document loading and the format come from `schematiccore`, and the scene, renderer, exporter, fonts, drawing options and symbol package store come from the shared `schematicapp` static library that the GUI also links. It uses the application's organisation and application names, so it reads the same preferences and user symbol packages.

- `schematic-cli --export-svg <output.svg> [--drawing-style standard|hand-drawn] <input.schematic>`, plus `--help` and `--version`. The option is `--drawing-style` because `QApplication` consumes `--style` as its widget-theme option.
- Export uses the saved drawing style, fonts and embedding preference through `SchematicSvgExporter::write`; `--drawing-style` overrides the style for that run without saving it.
- User symbol packages load into the application library first, so v1/v2 documents resolve imported symbols. Symbol conflicts use the embedded definitions (the GUI's default choice) and never change the library. Load warnings, conflicts and font-embedding problems go to stderr as warnings.
- Exit codes: 0 success, 1 load/render/write failure (atomic write; an existing destination is preserved), 2 usage error. Help and version go to stdout.
- No window is created. Windows and macOS use their native platform plugin (the offscreen plugin cannot see installed Windows fonts); on other Unix systems without `DISPLAY` or `WAYLAND_DISPLAY` the offscreen plugin is selected unless `QT_QPA_PLATFORM` is set.
- The logic is `CommandLineExport::run()` (`commandlineexport.*`), tested in-process for usage, load, write and warning cases, and end to end by running the built `schematic-cli`.

## Validation

Focused exporter checks cover XML validity, vector paths rather than embedded images, editable/escaped text and hidden properties, monochrome fills, opaque white margins, junction dots, tight bounds, rotated/mirrored artwork, exclusion of live selection/drafts, valid SVG reload and file-failure preservation. The window check covers a shared menu/toolbar action, icon, Ctrl+E, cancellation, the default suffix, and unchanged document/history/filename/selection.

## Verification record (8 November 2026)

The MinGW Release application build passed. The focused SVG exporter CTest suite passed offscreen with fonts available, and all six Qt Test results passed using the native Windows backend. The rendered native SVG preview was visually inspected. The full window CTest suite passed in both MinGW Release and Debug, including the SVG action/save-dialog/state checks. Integration also fixed the pre-existing undo-stack title callback during window destruction that caused the Debug type assertion and could corrupt memory in Release. No full manual application walkthrough was performed.

Note paragraph alignment, background fill and outline colours (including alpha) use the shared note renderer and are exported. Transient selection bounds remain excluded.
