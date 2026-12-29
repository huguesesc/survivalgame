# Gémenos pilot importer · UE 5.5 trial

The [Editor entry point](../../unreal/Content/Python/import_gemenos_pilot.py) loads the repository's stdlib-only planner. Keep the checkout layout intact. The importer and original mock tests come from this project's Package 6b branch at `08d3949`. The current branch includes the base GEO-01 bundle. Optional Package 15 data stays external.

## Before opening the Editor

Run the [host tests](../../core/survival_core/README.md) and [rebuild both Win64 libraries and SurvivalGameEditor](../../unreal/README.md). The project requests PythonScriptPlugin and EditorScriptingUtilities for Editor targets only. Work in a disposable level with one writer. Keep the manifest, original source credits and [provenance](../../ASSET_PROVENANCE.md) with the inputs. Keep imported content out of Git pending rights and size review.

In the Editor Output Log, select Python. Preview a plan before making changes.

```python
import import_gemenos_pilot as g
plan = g.plan_import(aoi="core")
print(len(plan["buildings"]), len(plan["ecology"]), list(plan["tables"]))
```

To use an external bundle, pass its directory as `bundle=` to the planner. In the same Python session apply the reviewed plan.

```python
import unreal
print(g.apply_plan(plan, unreal))
```

The single-call equivalent with the default bundle is `g.import_gemenos_pilot("core")`. The default AOI is `surround`. Importing again refuses to create duplicates. Only use `replace_existing=True` when replacing **all** actors carrying `GemenosPilot` in the loaded level, including actors from the other AOI. The default Landscape path logs the PNG, transform and resolution for manual Landscape Mode import. A transformed placeholder alone supplies no terrain. An optional `landscape_importer(spec, unreal)` may return a newly created actor instead.

## Building shells (Package 22)

The roofed exterior shells from [buildings_3d.json](../../data/gemenos_pilot/buildings_3d.json) are a separate step. Run the pilot importer first, then the [shell entry point](../../unreal/Content/Python/import_building_shells.py), which needs the GeometryScripting plugin enabled. Use the same `aoi` for both.

```python
import import_gemenos_pilot as g
import import_building_shells as s
g.import_gemenos_pilot("core")
plan = s.plan_shells(aoi="core")
s.apply_shells(plan)
```

`import_gemenos_pilot` does not call the shell import. The shells are graybox exteriors with no interiors, collision setup or materials, and they have only run against a mock `unreal` module on Linux. UE 5.5 Editor import is NOT RUN.

## Inputs and writes

- Verify every listed artifact. A missing declared optional file is an error. Unlisted optional inputs on a legacy bundle are schema-checked but lack manifest integrity evidence.
- Optional schema 1 `building_templates.json` joins `buildings` by source ID. Gameplay template, archetype, variant, loot zone and optional score become actor tags. The original dimensions, footprint key and variation remain available. No interiors, supplies or player-owned sites are generated.
- Use one schema 1 file named `ecology.json` or `ecology_zones.json`. Marker groups are `shelter_clusters`, `water_nodes` and `chokepoints`, with unique `id` and local `xy`. The corresponding tables can also supply these points independently. Heights come from the selected PNG.
- Any subset of the four [CSV schemas](datatables.py) may appear under `ue_datatables/`. Each full table is saved to `/Game/GemenosPilot/DataTables/DT_Gemenos…`. Only assets with the expected row struct and importer ownership metadata are updated. Absent tables leave existing assets untouched. The DataTables are shared across levels. Verify their contents after reopening the Editor.
- On spawn or table failure the importer attempts to remove new actors, delete newly created tables and restore previous table CSVs. Inspect rollback warnings before saving. Disk saves and removal of prior actors are not atomic. A failure in the final removal phase requires manual level recovery. The importer does not save the level.

## Host verification

From the repository root run `/tmp/sg-venv/bin/pytest -q tools/ue_importer`. To exercise an external pilot with the mock editor, set `PILOT` to its absolute directory and run the following on Linux.

```sh
PYTHONPATH=tools /tmp/sg-venv/bin/python - <<'PY'
import os
from ue_importer.tests.test_datatables import TableEditor, gp

ue = TableEditor()
for aoi in ("surround", "core"):
    result = gp.import_gemenos_pilot(aoi, os.environ["PILOT"], aoi == "core", ue)
    assert len(ue.level) == result["spawned"]
    print(result)
PY
```

The mock exercises planning and API calls. UHT, Editor import, landscape alignment, asset persistence and packaging require a real UE run.
