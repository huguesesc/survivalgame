# Gémenos visual assets

## Poly Haven

The [Poly Haven asset license](https://polyhaven.com/license) covers the textures, models and HDRI listed below under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). The [API terms](https://polyhaven.com/our-api) cover metadata access separately. The cache uses the files endpoint for each asset. The tool does not copy website images or text.

| ID | Category | Source | License |
|---|---|---|---|
| `withered_grass` | Terrain texture | [Poly Haven](https://polyhaven.com/a/withered_grass) | CC0 1.0 |
| `aerial_grass_rock` | Terrain texture | [Poly Haven](https://polyhaven.com/a/aerial_grass_rock) | CC0 1.0 |
| `cliff_side` | Terrain texture | [Poly Haven](https://polyhaven.com/a/cliff_side) | CC0 1.0 |
| `brown_mud_rocks_01` | Terrain texture | [Poly Haven](https://polyhaven.com/a/brown_mud_rocks_01) | CC0 1.0 |
| `bicolour_gravel` | Terrain texture | [Poly Haven](https://polyhaven.com/a/bicolour_gravel) | CC0 1.0 |
| `beige_wall_001` | Building texture | [Poly Haven](https://polyhaven.com/a/beige_wall_001) | CC0 1.0 |
| `beige_wall_002` | Building texture | [Poly Haven](https://polyhaven.com/a/beige_wall_002) | CC0 1.0 |
| `white_stucco` | Building texture | [Poly Haven](https://polyhaven.com/a/white_stucco) | CC0 1.0 |
| `clay_roof_tiles` | Building texture | [Poly Haven](https://polyhaven.com/a/clay_roof_tiles) | CC0 1.0 |
| `clay_roof_tiles_02` | Building texture | [Poly Haven](https://polyhaven.com/a/clay_roof_tiles_02) | CC0 1.0 |
| `byzantine_stone_wall` | Building texture | [Poly Haven](https://polyhaven.com/a/byzantine_stone_wall) | CC0 1.0 |
| `asphalt_01` | Road texture | [Poly Haven](https://polyhaven.com/a/asphalt_01) | CC0 1.0 |
| `asphalt_04` | Road texture | [Poly Haven](https://polyhaven.com/a/asphalt_04) | CC0 1.0 |
| `fir_tree_01` | Foliage model | [Poly Haven](https://polyhaven.com/a/fir_tree_01) | CC0 1.0 |
| `fir_sapling_medium` | Foliage model | [Poly Haven](https://polyhaven.com/a/fir_sapling_medium) | CC0 1.0 |
| `island_tree_01` | Foliage model | [Poly Haven](https://polyhaven.com/a/island_tree_01) | CC0 1.0 |
| `fern_02` | Foliage model | [Poly Haven](https://polyhaven.com/a/fern_02) | CC0 1.0 |
| `grass_medium_01` | Foliage model | [Poly Haven](https://polyhaven.com/a/grass_medium_01) | CC0 1.0 |
| `didelta_spinosa` | Foliage model | [Poly Haven](https://polyhaven.com/a/didelta_spinosa) | CC0 1.0 |
| `boulder_01` | Rock model | [Poly Haven](https://polyhaven.com/a/boulder_01) | CC0 1.0 |
| `namaqualand_boulder_02` | Rock model | [Poly Haven](https://polyhaven.com/a/namaqualand_boulder_02) | CC0 1.0 |
| `namaqualand_boulder_03` | Rock model | [Poly Haven](https://polyhaven.com/a/namaqualand_boulder_03) | CC0 1.0 |
| `street_lamp_01` | Town model | [Poly Haven](https://polyhaven.com/a/street_lamp_01) | CC0 1.0 |
| `painted_wooden_bench` | Town model | [Poly Haven](https://polyhaven.com/a/painted_wooden_bench) | CC0 1.0 |
| `modular_chainlink_fence` | Town model | [Poly Haven](https://polyhaven.com/a/modular_chainlink_fence) | CC0 1.0 |
| `fire_hydrant` | Town model | [Poly Haven](https://polyhaven.com/a/fire_hydrant) | CC0 1.0 |
| `covered_car` | Town model | [Poly Haven](https://polyhaven.com/a/covered_car) | CC0 1.0 |
| `ammo_box` | Loot model | [Poly Haven](https://polyhaven.com/a/ammo_box) | CC0 1.0 |
| `old_military_crate` | Loot model | [Poly Haven](https://polyhaven.com/a/old_military_crate) | CC0 1.0 |
| `plastic_crate_01` | Loot model | [Poly Haven](https://polyhaven.com/a/plastic_crate_01) | CC0 1.0 |
| `aarfontein_dawn` | HDRI | [Poly Haven](https://polyhaven.com/a/aarfontein_dawn) | CC0 1.0 |

## Epic Games

License for this project — [Unreal Engine EULA](https://www.unrealengine.com/eula/unrealengine), Unreal-only use. Use an authorized local UE 5.5 installation. Keep the loose packages outside Git. Review the applicable agreement and package dependencies before distribution.

| Source under the UE 5.5 installation | Project mount | Purpose |
|---|---|---|
| `Templates/TemplateResources/High/Characters/Content/Mannequins` | `/Game/Characters/Mannequins` | UE5 skeletons, meshes, animations, materials and animation blueprints |
| `Templates/TemplateResources/High/Characters/Content/Mannequin_UE4` | `/Game/Characters/Mannequin_UE4` | Legacy rig dependencies |
| `Templates/TemplateResources/{High,Standard}/StarterContent/Content/StarterContent` or loose StarterContent | `/Game/StarterContent` | Optional starter materials and props |
| `Templates/TP_FirstPerson/Content/FirstPerson` | `/Game/FirstPerson` | Optional first-person content |
| Standard Characters, TP_ThirdPerson, TP_ThirdPersonBP and legacy StarterContent locations | `/Game/ExternalAssets` | Existing compatibility copies |
| `Engine/Content/BasicShapes` | `/Engine/BasicShapes` | In-place trim, pallets and missing-asset fallbacks |

## Reproduction and checks

From the repository root, run the [fetcher](../tools/assets/fetch_free_assets.py) and [template sync](../tools/ue_importer/sync_engine_assets.py). Substitute the local engine path.

```powershell
python tools/assets/fetch_free_assets.py --dry-run
python tools/assets/fetch_free_assets.py
python tools/assets/fetch_free_assets.py --offline-check
python tools/ue_importer/sync_engine_assets.py --ue-root "C:\Epic Games\UE_5.5" --project-root unreal
```

The cache at `data/assets_cache/polyhaven` contains 2k files and a sorted `manifest.json` with relative paths, exact URLs, byte sizes, map roles, groups and SHA-256 digests. The first download checks the provider's size and MD5 where published. SHA-256 pins subsequent reads locally. Keep a copy of the manifest with build evidence. To use a subset, repeat `--asset ID` for both fetch and offline check. The default check requires the whole catalog.

Run [import_free_assets.py](../unreal/Content/Python/import_free_assets.py) in the UE 5.5 Editor before [building the map](../unreal/Content/Python/build_gemenos_pilot_level.py). Use one editor writer at a time. The importer reads the verified cache and skips existing packages unless passed `--force`. Use `GEMENOS_ASSET_CACHE` for a custom cache and the existing `GEMENOS_SHELLS_PLAN_JSON` when Shapely is unavailable in UE.

```powershell
$editor = "C:\Epic Games\UE_5.5\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$project = (Resolve-Path unreal/SurvivalGame.uproject).Path
& $editor $project -run=pythonscript "-script=$PWD/unreal/Content/Python/import_free_assets.py" -unattended -nop4
if ($LASTEXITCODE -ne 0) { throw "Asset import failed" }
& $editor $project -run=pythonscript "-script=$PWD/unreal/Content/Python/build_gemenos_pilot_level.py" -unattended -nop4
```

The importer uses separate alpha maps for masked surfaces and inverts the green channel for OpenGL normals such as `beige_wall_002`. For multi-variant FBX files it writes derived assemblies under `selected/` in the ignored cache. The original source files stay intact. The fir and island trees stand in for local species. The dawn HDRI is available for look development. The level uses dynamic sky capture. Decorative supplies sit beside the gameplay containers so opening lids and interaction IDs remain independent.

### M0 and M1 evidence, 2027-01-02

The Linux cache check verified 193 files across 31 assets, totaling 750,895,826 bytes. The placement check uses the pilot data and mock editor objects. Native package resolution, shader compilation, collision, visual quality and packaged performance require UE 5.5 verification. Confirm Lumen and Virtual Shadow Maps in the target renderer, inspect all five verification views and record resolution, scalability, GPU memory and frame times on the RTX 5070. The targets are at least 60 FPS and less than 8 GB VRAM. No rendered baseline or observation for this revision is available here.
