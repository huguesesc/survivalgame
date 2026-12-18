# Gémenos graybox viewer · Package 4

This lightweight browser preview is not UE5 and is not a Windows/RTX benchmark.
The inventory and weather controls use local JavaScript examples. They do not run the C++ core or save changes.

From the repository root, run

```sh
python3 tools/graybox_viewer/serve.py
```

The Python server binds only to `127.0.0.1` and opens [the viewer](http://127.0.0.1:8765/tools/graybox_viewer/index.html).
Use `--port 0 --no-browser` to print a free local URL without opening it. Stop with Ctrl+C.
The 3D view needs WebGL 2 and access to jsDelivr for `three@0.170.0` via the import map.

## Explore the pilot

- Drag to orbit, right-drag to pan and scroll to zoom. Select a landmark or its label to jump. **Overview** resets the camera.
- Toggle layers, click a building or filter by template and use the arrows to inspect dimensions, height estimates and variation IDs.
- Scrub time or press **Play**. Compare 60, 120 or 180 minutes per day and five weather profiles. The 120-minute default remains a recommendation (D-019).
- Click **Inventory** or press **I** outside form fields and editable text. **Tab** opens inventory only when the map canvas has focus after a click. Elsewhere Tab moves focus. **Esc** closes the dialog.
- Select an item, then **Move here** or a quick slot. Select an occupied slot without an item to clear it. At 0% tablet power only the electronic modules go offline.

## Local data

The [GEO-01 bundle](../../data/gemenos_pilot/manifest.json) covers the proposed 4 × 4 km Gémenos–Saint-Pons area with a 2 × 2 km core (P/R).
`preview.glb` combines IGN RGE ALTI® terrain with simplified building boxes. The viewer reads
`buildings.json` (2,148 buildings, all heights estimated), `roads_trails.json` (533 lines),
`waterways.json` (15 lines), `landmarks.geojson` (63 points) and `manifest.json` for the boundary and label priorities.
See [provenance](../../ASSET_PROVENANCE.md) for IGN (Licence Ouverte Etalab 2.0) and © OpenStreetMap contributors (ODbL 1.0).
