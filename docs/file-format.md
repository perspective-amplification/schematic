# File format notes

Saved-file versions, symbol fill support and the symbol-conflict review on opening. The settled rules are in [DECISIONS.md](../DECISIONS.md); this page describes what the format contains.

For a concise field-by-field guide to writing the current format (v15), with a worked example, see the [format reference](format-reference.md) and the [symbol catalogue](symbol-catalogue.md).

## Project format

Saved .schematic files use JSON format version 15. Version 15 removes the document drawing style fields (`drawingStyle`, `drawingVariation`, `drawingStrokes`, `drawingLooseness`): drawing style is now an application preference. Versions 11–14 still load; their drawing fields are validated and then ignored. Version 14 added centred symbol values, such as function blocks. It stores the centred label placement in the embedded symbol definition and an optional font size on the component. Version 13 added drawing looseness (0–3). Version 12 added Individual/Consistent drawing variation and Single/Double strokes. Version 11 added the document-wide drawing style (`standard` or `hand-drawn`). Version 9 adds plain multiline notes with stable IDs, positions and wrapping widths; note heights are derived and older builds reject newer formats. The symbols array contains each used symbol and all alternatives referenced by its layout controls, ordered by ID. Components, explicit nodes and orthogonal wire routes retain their identity-based connectivity. Documents resolve geometry and artwork from their own symbol snapshots. Versions 1-14 remain readable and upgrade on save, with no notes in versions 1-8. Version 4 introduced black and white symbol fills. Version 5 stores each component's ordered properties, including individual visibility, instead of separate reference/value strings. Reference and Value are mandatory reserved properties. Version 6 adds optional component-relative property-block offsets. Version 7 embeds layout controls and their alternatives so they remain editable without the installed library. Version 8 stores each component’s Left/Middle/Right property block justification; older builds reject v8. Older drawings retain Left justification. Older documents adopt the compact unified block layout when opened.

## Symbol fills

Symbol artwork supports transparent interiors, opaque white interiors, and opaque black interiors with the common black outline. In converted-symbol JSON, `filled` enables filling and optional `fillColor: "black"` selects black; omitted colour preserves legacy white fills. SVG import/export preserves `none`, white, and black fills, including group inheritance and compound-path fill rules. Other fill colours are rejected. Standalone black-fill symbol packages require this supporting build; older builds have no package-version guard and may ignore the new colour property.

Older SVG exports wrote black even for library shapes that displayed white. If such a source should remain white, re-export its stored library definition using this build or explicitly change the SVG fill to white before import. See the [black-fill design and compatibility notes](design/black-symbol-fills.md).

## Opening documents with different symbols

On opening v3 or later, differing or missing library symbols are reviewed together. Embedded definitions can remain document-local; compatible definitions can update the library or be replaced by the active library version. Different terminal signatures cannot update the library. Library changes are staged as a batch; packaged replacements require an explicit persisted override. Cancelled conflict review leaves the open document unchanged.
