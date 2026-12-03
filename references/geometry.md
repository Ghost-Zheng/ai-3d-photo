# Floor plan geometry

Use the original single-floor PNG as evidence. Trace wall positions, doorway gaps, window bays, and labeled zones. Treat labels, dimensions, and colored outlines as drawing annotations. Rooms without a drawn partition can have different floor finishes while remaining open.

Use normalized x and y coordinates from 0 to 1000 on each full image axis, including margins. x increases rightward, y downward. A rectangle is `[left, top, right, bottom]`. The renderer restores the image aspect ratio. Trace orthogonal geometry and split stepped footprints into disjoint rectangles. Keep walls, zones, and furniture inside the footprint.

```json
{
  "footprint": [[40, 60, 960, 940]],
  "walls": [
    {"rect": [40, 60, 960, 80], "side": "N"},
    {"rect": [40, 80, 60, 920], "side": "W"},
    {"rect": [940, 80, 960, 920], "side": "E"},
    {"rect": [40, 920, 960, 940], "side": "S"},
    {"rect": [450, 80, 464, 920], "side": "I"}
  ],
  "openings": [
    {"rect": [130, 60, 325, 80], "kind": "window"},
    {"rect": [450, 430, 464, 530], "kind": "door", "hinge": "start", "opens": "W"}
  ],
  "zones": [{"rect": [65, 85, 442, 910], "kind": "office"}],
  "furniture": [{"rect": [140, 240, 262, 360], "kind": "desk"}],
  "stairs": [{"rect": [660, 590, 760, 820], "up": "N", "steps": 10}]
}
```

- Wall rectangles extend straight across door and window gaps. The outward-facing side is `N`, `E`, `S`, or `W`. Inner walls use `I`. The local camera exposes the east and south facades.
- Trace each opening as a thin rectangle across the gap, clipped to the wall thickness. The renderer uses its coordinates to locate the wall. The older zero-based wall index and absolute span still work for existing geometry files. Supported types are `window`, `door`, and `passage`. Follow drawn door arcs when setting the optional hinge (`start` or `end`) and swing (`N` or `S` for horizontal walls, `W` or `E` for vertical walls). A door without a legible arc remains an open doorway.
- Zones use `office`, `wet`, `hall`, or `other`. Furniture uses `desk`, `table`, `chair`, `cabinet`, `sofa`, `fixture`, or `workstation`. Stair direction is the direction of ascent. Use empty arrays when a feature is absent.

For color grading, provide an object with only these numeric adjustments. Exposure is −0.10 to 0.10, contrast 0.85 to 1.20, saturation 0.75 to 1.25, and warmth −0.08 to 0.08. An identity grade is `{"exposure":0,"contrast":1,"saturation":1,"warmth":0}`. The CLI applies the grade to each pixel in place on a copy of the base image.
