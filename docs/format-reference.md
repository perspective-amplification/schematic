# `.schematic` format reference (v15)

A concise guide to writing drawings by hand or with an AI assistant. The full history of older versions is in [file-format.md](file-format.md); the loader in `core/documentjson.cpp` is authoritative.

## Workflow

1. Write the JSON below with `"symbols": []`. Pick symbols, terminal indices and sizes from the [symbol catalogue](symbol-catalogue.md).
2. Fill in the embedded symbol definitions:
   `python scripts/schematic_symbols.py embed drawing.schematic`
3. Check it: `schematic-cli --export-svg check.svg drawing.schematic` must exit with 0 and print no warnings. Errors name the failing field (for example `components[2] has an invalid rotation`).

## Coordinates

- Scene units; +x is right, **+y is down**. Symbols are drawn on a 10-unit grid, and every built-in terminal is a multiple of 10 from the symbol origin, so place components at multiples of 10 to keep wires on the grid.
- A component's terminal position is: local terminal offset → mirror (if `mirrored`, x becomes -x) → rotate **clockwise** → add the component `x, y`.
  - 0: (x, y) · 90: (-y, x) · 180: (-x, -y) · 270: (y, -x)
  - Example: a `Capacitor` (terminals (-20, 0) and (20, 0)) at (160, 40) rotated 90 has terminals at (160, 20) and (160, 60).
- Leave space using each symbol's extent in the catalogue. The reference/value label block is placed below the artwork automatically (about 10 units tall per visible row). Below a vertical part it would sit across a wire leaving downward, so move it beside the part with `propertyBlockOffset` (as C1 in the example).

## Top level

All keys are required.

| Key | Value |
|---|---|
| `formatVersion` | `15` |
| `grid` | `{"spacing": 10}`, positive number; snapping and grid lines only |
| `components` | array of components |
| `nodes` | array of branch points (may be empty) |
| `wires` | array of wire routes |
| `notes` | array of text notes (may be empty) |
| `symbols` | embedded definitions of exactly the symbols used, plus their layout alternatives (filled by the `embed` step); an unused definition is an error |

Drawing style (Standard/Hand-drawn) is an editor preference and is not stored.

## Components

```json
{"id": 1, "kind": "Resistor", "x": 100, "y": 0, "rotation": 0, "mirrored": false,
 "propertyBlockJustification": "left",
 "properties": [
   {"id": "reference", "value": "R1", "visible": true},
   {"id": "value", "value": "10k", "visible": true}]}
```

- `id`: unique positive integer. `kind`: a symbol ID from the catalogue.
- `rotation`: 0, 90, 180 or 270. `mirrored`: boolean (horizontal mirror, applied before rotation).
- `propertyBlockJustification`: `left`, `middle` or `right`.
- `properties`: the first two must be `reference` (non-empty, unique across the drawing) and `value`, without a `name`. Extra rows need an `id` matching `^[a-z][a-z0-9_]*$`, a unique non-empty `name`, a single-line `value` and `visible`, e.g. `{"id": "tolerance", "name": "Tolerance", "value": "1%", "visible": false}`. Use the catalogue's reference prefix (R, C, U, ...). For symbols whose reference is hidden by default (grounds, rails), set its `visible` to `false`.
- Optional: `propertyBlockOffset` `{"x": dx, "y": dy}` places the label block's anchor (top-left for `left` justification) at the component position plus this offset; omit it for automatic placement below the artwork; `valueFontSize` 1–72 for symbols whose value is drawn at the centre (omit or 0 for the default).

## Wires and nodes

```json
"nodes": [{"id": 1, "x": 160, "y": 0}],
"wires": [{"id": 1, "points": [[120, 0], [160, 0]],
           "start": {"component": 1, "terminal": 1}, "end": {"node": 1}}]
```

- Each wire has a unique positive `id`, a `start` and an `end`. An endpoint is either `{"component": <id>, "terminal": <index>}` (index into the symbol's terminal list) or `{"node": <id>}`.
- `points` lists every vertex from start to end, including both ends: at least two, each segment horizontal or vertical (no diagonals), no zero-length segments, and no segment that doubles back along the previous one. Put a corner where the route turns.
- The first and last points must be the endpoint positions. Wrong ones are corrected with a warning, and the route must still be orthogonal afterwards.
- Connectivity comes only from endpoints. Wires that cross or touch are **not** connected. To branch, end wires at a shared node; a node needs at least one wire and gets a junction dot when three or more wire ends meet there. A terminal gets a dot when two or more wires end on it.

## Notes

```json
{"id": 1, "x": 40, "y": -60, "text": "RC low-pass", "width": 120,
 "justification": "left", "fillColor": "none", "outlineColor": "none"}
```

`x, y` is the top-left corner. `width` 20 or more; text wraps and the height is automatic. `text` is plain text; `\n` starts a new paragraph. `justification`: `left`, `middle` or `right`. Colours: `none`, `#rrggbb` or `#aarrggbb`.

## Example: RC low-pass

Input jack, series resistor, shunt capacitor to ground and output jack. Node 1 joins three wires, so it gets a junction dot. The ground wire has two corners, and C1's labels are moved beside it. After the `embed` step this exact file is [examples/rc-low-pass.schematic](examples/rc-low-pass.schematic).

```json
{
    "formatVersion": 15,
    "grid": {"spacing": 10},
    "components": [
        {"id": 1, "kind": "Jack", "x": 40, "y": 0, "rotation": 0, "mirrored": true,
         "propertyBlockJustification": "left",
         "properties": [{"id": "reference", "value": "J1", "visible": true},
                        {"id": "value", "value": "Input", "visible": true}]},
        {"id": 2, "kind": "Resistor", "x": 100, "y": 0, "rotation": 0, "mirrored": false,
         "propertyBlockJustification": "left",
         "properties": [{"id": "reference", "value": "R1", "visible": true},
                        {"id": "value", "value": "10k", "visible": true}]},
        {"id": 3, "kind": "Capacitor", "x": 160, "y": 40, "rotation": 90, "mirrored": false,
         "propertyBlockJustification": "left", "propertyBlockOffset": {"x": 14, "y": -14},
         "properties": [{"id": "reference", "value": "C1", "visible": true},
                        {"id": "value", "value": "10n", "visible": true}]},
        {"id": 4, "kind": "Ground", "x": 200, "y": 100, "rotation": 0, "mirrored": false,
         "propertyBlockJustification": "left",
         "properties": [{"id": "reference", "value": "GND1", "visible": false},
                        {"id": "value", "value": "", "visible": true}]},
        {"id": 5, "kind": "Jack", "x": 240, "y": 0, "rotation": 0, "mirrored": false,
         "propertyBlockJustification": "left",
         "properties": [{"id": "reference", "value": "J2", "visible": true},
                        {"id": "value", "value": "Output", "visible": true}]}
    ],
    "nodes": [{"id": 1, "x": 160, "y": 0}],
    "wires": [
        {"id": 1, "points": [[60, 0], [80, 0]],
         "start": {"component": 1, "terminal": 0}, "end": {"component": 2, "terminal": 0}},
        {"id": 2, "points": [[120, 0], [160, 0]],
         "start": {"component": 2, "terminal": 1}, "end": {"node": 1}},
        {"id": 3, "points": [[160, 0], [160, 20]],
         "start": {"node": 1}, "end": {"component": 3, "terminal": 0}},
        {"id": 4, "points": [[160, 0], [220, 0]],
         "start": {"node": 1}, "end": {"component": 5, "terminal": 0}},
        {"id": 5, "points": [[160, 60], [160, 70], [200, 70], [200, 80]],
         "start": {"component": 3, "terminal": 1}, "end": {"component": 4, "terminal": 0}}
    ],
    "notes": [
        {"id": 1, "x": 40, "y": -60, "text": "RC low-pass", "width": 120,
         "justification": "left", "fillColor": "none", "outlineColor": "none"}
    ],
    "symbols": []
}
```

Terminal positions used above: J1 is mirrored, so its tip (-20, 0) is at (60, 0); R1 (80, 0) and (120, 0); C1 rotated 90 (160, 20) and (160, 60); GND1 (200, 80); J2 tip (220, 0).
