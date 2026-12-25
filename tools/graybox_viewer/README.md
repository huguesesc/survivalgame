# Gémenos graybox viewer · Package 15

Run from the repository root with Python 3.

```sh
python3 tools/graybox_viewer/serve.py
```

The server opens [the viewer](http://127.0.0.1:8765/tools/graybox_viewer/index.html). Use `--port 0 --no-browser` to print a free local URL. Stop with Ctrl+C. It binds to IPv4 `127.0.0.1`, checks the peer and a single loopback Host, and serves a fixed list of viewer and pilot files. There are no uploads, repository listings or path parameters. WebGL 2 and access to the existing [pinned Three.js modules](../../ASSET_PROVENANCE.md) on jsDelivr are needed for 3D. Inventory, lighting readouts and replay telemetry can run without WebGL.

## Navigate

| Control | Effect |
|---|---|
| **Orbit** | Drag to rotate, right-drag to pan, scroll to zoom. Click a label or use Landmark jump. **Overview** returns to the valley view. |
| **1st-Person Walk** / **3rd-Person Chase** | Enter at the orbit pivot. The viewer looks for an open starting point toward the camera if a proxy occupies the pivot. **V** switches perspective in place. |
| **W A S D**, hold **Shift** or **C** | Walk, sprint or crouch. Crouch wins over sprint. Click the terrain to return keyboard focus after editing a control. |
| Drag or **Lock mouse** | Look around. **Esc** releases the pointer. Drag works without pointer lock. |
| **I** or **Inventory** | Open the D-021 dialog. **Tab** opens it only from the focused canvas. **Esc** closes it. Select an item, then **Move here** or a quick slot. At 0% power only electronics go offline. |

The current speeds (3, 6 and 1.4 m/s) and standing/crouched eye heights (1.68 and 1.08 m) are viewer settings. A procedural capsule, head and pack show the same body in chase. The right-shoulder camera shortens its boom against terrain. Walking stays inside the 4 × 4 km surround. Boxes are visual proxies and can be walked through. There is no stamina, building collision, controller implementation or connection to authoritative game commands here.

## Ecology and Ground Surface

In **Orbit**, expand **Ecology** and toggle a layer. Click a terrain marker or choose **Inspect in Orbit** to centre a site and read its details. Use the picker for overlapping sites at valley scale. The markers hide during Walk and Chase. Choosing a site returns to Orbit.

| Layer | Pilot | Inspect |
|---|---:|---|
| Water nodes | 20 | Spring, river or stream, waterway ID, seasonal and contamination risks |
| Foraging pockets | 3 | Farmland area and possible yields |
| Shelter clusters | 57 | Leader ID, radius and high-tier member IDs for the building search |
| Chokepoints | 55 | Filter 34 vehicle candidates or 21 foot-only sites. Review roads and the waterway or branch count. |

Enable **Acoustic surfaces** to colour the terrain by 4 m cell. Keep Terrain / Buildings GLB enabled. The overlay uses nearest sampling and the same seven-colour key as the **Ground Surface** HUD. The HUD works with the overlay off. In Walk or Chase it samples the player’s feet, so pressing **V** in place preserves the reading. Try the vehicle crossing `crossing/-155.158/-353.838`. Let the flight settle, enter Walk and strafe left from asphalt onto stream bank.

The [decoder](ecology_layer.js) verifies the schema, dimensions and material codes once. `const sampleSurfaceAt = decodeSurfaceGrid(layer)` returns an O(1) lookup in local east/north metres. It rejects nonfinite coordinates and points beyond ±2,000 m. The 1,000 strings run north to south. Boundaries select the cell east or south, including the last cell at the outside edge. A colour texture is built only on first use.

Relative footstep estimates use asphalt 0 dB, gravel trail +4, limestone scree +6, pine garrigue −2, forest floor −4, urban paved +1 and stream bank +2. These are illustrative viewer offsets. The source grid has no acoustic measurements. Weather masking stays separate. The viewer emits no sounds or AI events and makes no resource, shelter or passability guarantees.

## Inspect D-022 and lighting

Click a visible building with the pointer free, or filter the 2,148 components by archetype. Search is a case-insensitive substring match on gameplay template or source ID. Try `village house`, `commercial.workshop` or `way/1589185565`. Enter or the previous/next arrows frame the result in Orbit. Typing during exploration leaves the camera in place. **Colour by archetype** replaces the six preview colours with the five gameplay families and a legend.

The [inspector](inspector.js) joins `building_templates.json` by full component ID to the GLB box order in `buildings.json`. Compare footprint and orientation, floor and height estimates, opening counts, loot zone and interior nodes, shelter score, tier and utilities. These are procedural candidates. A roof estimate grants no power, and a slot grants no installed barricade.

Under **Lighting**, scrub 00:00–24:00 or play a 60/120/180-minute day. The 120-minute default remains R (D-019). Compare Clear, Overcast, Mistral Wind, Rain and Fog. Sun direction, light colour and intensity, sky and exponential fog respond to the settings. Mistral is a viewer experiment. The readouts do not drive AI or reproduce a recorded weather history.

## Replay a solo hour

**Replay** frames the route. The turquoise line follows the ground, the white square tracks the player, and the legend identifies encounter, vehicle and shelter locations. **Jump to event** pauses and frames the event location, which can differ from the player position. **Frame route** restores the full path. Scrub 0–60 minutes or use 1×, 5×, 20× or 60×. Play from the end restarts. Returning to Lighting pauses and hides the replay.

**Sample** reads the fixed, read-only [sample](sample_trace_60m.json) through `GET /api/trace`. **Open JSON** reads a local file in the browser. Invalid input leaves the last valid trace loaded. The [controller](replay.js) accepts a compact subset or a full schema 1 export with these fields.

- `schema_version: 1`, `duration_s: 3600`, and `coordinates` with `crs` EPSG:2154, `origin` [915200, 6247550], `units` m. Local x is east and y is north, within ±2,000 m.
- `columns` names the fields of each array in `samples`. Include strictly increasing `t_s` from 0 to 3600, `x`, `y`, `mode` (foot, crouch, vehicle, shelter), `hunger`, `thirst`, `fatigue`, `wetness` (fractions), `body_c`, `carried_g` and `ammo`. Position and physiology interpolate linearly. Mode and inventory hold the latest completed snapshot.
- `events` entries use `kind`, `t` in seconds, `x`, `y`. Only `infected_encounter`, `drive_start` and `enter_shelter` produce markers. No arbitrary labels, combat results or summaries are displayed (D-008). The inventory totals are read-only and separate from the interactive inventory fixture.
- Browser review limits are 2 MiB per picked file, 4,000 samples, 2,000 events and 200 km cumulative travel. They bound local parsing and terrain subdivision.

### Data and reproduction

The [GEO-01 manifest](../../data/gemenos_pilot/manifest.json) describes the P/R surround and 2 × 2 km core. The 253² terrain in `preview.glb` comes from every fourth sample of the IGN surround elevation grid. [Terrain math](preview.js) follows the rendered triangles in east/up/−north metres. Roads, waterways, replay and chase clearance use the same edges. See [provenance](../../ASSET_PROVENANCE.md) for IGN RGE ALTI® (Licence Ouverte Etalab 2.0), © OpenStreetMap contributors (ODbL 1.0) and Three.js r170.

The 23,915-byte sample is a projection of a local Package 10 `gemenos_solo_hour` export, seed 20261225, SHA-256 `7622e396adf48e83b521ea538f26aada234824fe1fb9c7fcf0c4b57f9c7d2a79`. From 721 rows retain each whole minute and each row where position, mode, mass or ammunition differs from either adjacent row. Keep the 11 columns above and the three event types with time and location. This yields 320 rows and 14 events. Stationary physiology can differ between retained samples. The viewer neither reruns the simulation nor writes saves.

```sh
/tmp/sg-venv/bin/pytest -q
node tools/graybox_viewer/tests/logic.js
node --test tools/graybox_viewer/tests/logic.js
# Optional with existing Python Playwright, Chrome and CDN access
python3 tools/graybox_viewer/tests/browser_smoke.py
```

The smoke script checks the seven-class legend, a foraging marker, vehicle filtering and the crossing in both directions before exercising inventory, camera and replay. It accepts a compatible JSON path as an optional argument to exercise the file picker. See the [scorecard](../../roadmap/KPI_SCORECARD.md) for the measured scope. UE5, packaged performance and physical inputs have separate gates.
