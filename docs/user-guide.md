# User guide

How to use Schematic. For building and installing see the [README](../README.md); for the saved-file format see [file-format.md](file-format.md).

## Text notes

Choose **Edit > Add Text Note** or the **T** tool, then click the canvas. The note is selected and its multiline text opens in Properties. Enter inserts a paragraph break; **Ctrl+Enter** applies text and Escape discards an uncommitted edit. Drag the note to move it, or drag either side handle of its selected box to change wrapping width; height adjusts automatically. Properties also provides a width control. Notes support box/group selection, clipboard actions, undo/redo and SVG export without the editing box.

Note Properties provides Left/Centre/Right icon buttons and Fill/Outline colour buttons, including **None** options. Format v10 persists note alignment and box colours; v9 notes retain transparent, borderless, left-aligned defaults. Component property-block justification also uses icon buttons.

## Recent files

Use **File > Open Recent** to reopen one of the ten most recently opened or saved schematics. The list is remembered between sessions, with the newest first. Entries show their folders to distinguish identical filenames and use the normal unsaved-change and symbol-review flow. Failed or cancelled operations do not change the list. Unavailable files remain listed so they can be retried later. **Clear Recent Files** clears only the history, not the files or the current document.

## Editing connections

In Select mode, double-click a component terminal or existing junction to switch to Draw Wire and start a connection there. Click a terminal, junction or wire to connect to it. Double-click a free point to finish at a snapped free endpoint while staying in Draw Wire; press Escape to cancel and return to Select. Double-clicking the component body still opens its properties.

Placing a new component by canvas click or palette drop connects terminals that land exactly on an existing wire or bare junction after snapping. For example, place a Power Rail so its terminal touches the rail wire: it connects and gains a junction dot. Placement and connection undo together. Separate wire crossings and points already occupied by another component terminal stay unconnected, with a status message. Moving, rotating, flipping or pasting a component so a terminal lands exactly on a wire or bare junction connects it in the same way, except to wires already attached to that component. Deleting a connected component preserves its wires in place, including the rail wire: terminal endpoints become free nodes, retaining connections between wires that shared the same terminal. Only explicitly selected wires are deleted.

In Select mode, click near a wire to select it; selected wires are red. Drag a segment of a single selected wire to reshape it: horizontal segments move up/down and vertical segments move left/right, snapping to the document grid. Adjacent segments stretch or shrink; terminal and junction positions stay fixed, with connecting bends added when dragging an end segment. Redundant collinear vertices form one straight segment. Crossings do not create connections.

After each edit, wiring is tidied without changing which terminals are connected. Two wires that leave a terminal or junction along the same line share that stretch as one wire, with the junction dot where they separate. Dragging a branch sideways along the wire it joins therefore carries its dot along. A wire that doubles back over a free end is shortened. A junction left with only two wires, for example after deleting a branch, becomes one continuous wire, and drawing on from a free end extends that wire.

Dragging previews the route without changing the document. Release commits one undoable edit; Escape cancels. Invalid routes are rejected. Mixed or multiple selections retain group movement.

## Editing properties

Select components to edit Reference, Value, and custom text properties in the Properties dock, which defaults beneath Symbols on the left. Each row has a visibility checkbox; hiding a property retains its value. Add, rename, or remove custom properties with the controls below the table. Double-click a component to focus Value; F2 focuses Reference. The View menu can show the dock again.

With several components selected, differing values show `[Multiple values]`; properties missing from some instances show `[Not set on all]`. Editing applies to all selected components in one undo step. Reference text and custom-name editing require a single component. Enter, Tab, or leaving a field commits it; Escape cancels uncommitted text. Changing selection or document cancels pending text. Visible custom labels appear below Value as `Name: value`.

Visible properties form one compact block below each symbol, starting with Reference. Drag any row to move the whole block freely without moving the component or wires. Use **Reset property position** in the block context menu or Properties dock to restore automatic placement. Custom block positions follow component movement and stay upright through rotation/flips. Existing saved dock layouts are preserved; drag the Properties dock beneath Symbols to change an older layout.

## Edit menu and clipboard

The Edit menu groups history, clipboard/delete, rotation, flips, and Rename. Use Ctrl+X/C/V for Cut/Copy/Paste, Delete to remove a selection, R / Shift+R to rotate right/left, and H / V to flip horizontally/vertically. Transform shortcuts apply on the canvas; property fields retain normal typing and text editing. Menu clipboard actions and Undo/Redo edit text while a text field has focus.

Copy includes selected components and explicitly selected wires. Copied branches retain their connectivity; endpoints on unselected components become detached nodes. Paste creates fresh identities and unique references, preserves properties and text placement, and centres the pasted group at the snapped canvas cursor position. Menu Paste uses the last canvas pointer position, or the visible canvas centre before any pointer activity. Repeated pastes use the cursor position without adding an offset. Cut and Paste each form one undo step. Cutting components preserves unselected incident wires as detached wire ends, just as Delete does. A symbol definition conflicting with one already used in the destination rejects the paste without changes.

## Preferences

Open **Edit > Preferences…** or press **Ctrl+,** for the tabbed Preferences dialog. **General > CAD-style mouse wheel** is enabled by default: wheel zooms and Ctrl+wheel scrolls vertically. Disable it for wheel scrolling and Ctrl+wheel zoom. Zoom stays anchored at the mouse pointer. Hold and drag with the middle mouse button to pan, or with the right mouse button over empty canvas in Select mode. **Appearance** sets the property block grid spacing (default **2 units**), independently of the document grid. **OK** saves and applies changes immediately and remembers them across sessions; **Cancel**, Escape, or window close discards them. Changing spacing does not reposition existing blocks.

**Drawing style** (Standard or Hand-drawn) is how you view schematics, not part of a schematic. Choose it from the **Drawing style** selector on the View toolbar or from **View > Drawing Style**; it applies to every open window and to SVG export, and is remembered across sessions. It does not modify the schematic or its undo history. **Preferences > Appearance > Hand-drawn style** sets the variation, strokes and looseness used by the hand-drawn style. Schematics saved by earlier versions with a stored drawing style open in your current style.

Preferences > Appearance also provides schematic font families, label/note sizes and previews, set separately for the Standard and Hand-drawn drawing styles. The fonts for the current style are used on the canvas and in SVG exports. Standard defaults are 8-unit labels and 10-unit notes; Hand-drawn follows Standard until you change it. Installed script fonts are available through the font picker.

## SVG export

Use **File > SVG Export**, **Ctrl+E**, or the page-and-arrow icon on the File toolbar. Export includes the whole committed schematic and its visible labels, fitted with a small margin on a transparent background. It preserves vector artwork and white symbol fills; text remains editable. Grid, selection highlights and unfinished edits are excluded. The save dialog supplies the `.svg` suffix. Export does not change the schematic filename or saved/undo state.

To make text look right on machines without your schematic font, enable **Embed the current style's font in SVG exports** in Preferences > Appearance. Exports then carry the font for the current drawing style (adding roughly the font file's size) and browsers display it. Only enable this for fonts whose licence allows redistribution, such as SIL Open Font Licence fonts like Patrick Hand. Fonts that forbid embedding are skipped with a status-bar message.

### Command-line export

`schematic-cli` exports a schematic to SVG without opening a window, for scripts and batch jobs. It is installed next to `Schematic` (in `bin` on Windows).

```powershell
schematic-cli --export-svg drawing.svg drawing.schematic
```

It uses your saved drawing style, fonts and font-embedding preference, exactly like **File > SVG Export**. Add `--drawing-style standard` or `--drawing-style hand-drawn` to override the style for that export only; your preference is not changed. `--help` lists the options and `--version` shows the version.

No dialogs are shown. If the drawing's saved symbols differ from your library, the definitions saved in the drawing are used and your library is left unchanged. Problems that do not stop the export, such as repaired wire endpoints or a font that cannot be embedded, are printed as warnings. The program exits with **0** on success, **1** when the drawing cannot be loaded or the SVG cannot be written (an existing output file is then left unchanged), and **2** for incorrect arguments.

## OTA bias position

Select a single OTA to change **Bias position: Below / Above** in Properties. The change preserves terminal roles, repairs attached orthogonal wires, and is undoable; invalid routes leave the document unchanged. Directions refer to the normal symbol pose before rotation/flipping. The palette shows one OTA for each supply configuration, initially with bias below; use the dropdown to choose Above. The Above definitions stay in the library and saved documents but are hidden from the palette. Existing embedded symbols without this metadata retain their saved artwork and do not gain the control silently; adopt the current library definition through symbol-conflict review if wanted.

## Symbol palette order

The [library manifest](core/symbols/manifest.json) declares the category tree. Each node has a `name`, an optional ordered `symbols` array of JSON filenames, and optional ordered `children`. A node's own symbols appear before its children. Hidden variants stay in their category but do not appear as tiles. Standalone symbol category paths must match collection placement. Writable libraries still read the older flat form and upgrade it on their next successful save. See the [manifest design](docs/design/category-tree-manifest.md) for validation and import ordering.
