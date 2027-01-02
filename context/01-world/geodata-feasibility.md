# Real geodata feasibility study — 2026-12-17

**Pilot accepted by owner (2026-12-17), not a final whole-world setting:** establish a multi-scale regional world compiler around Marseille–Aix–Cassis, and build the first playable region around Gémenos / Saint-Pons / Sainte-Baume foothills. Montréal remains a serious alternative and useful portability test. A 2×2 km playable pilot and 4×4 km graybox are reasonable experiments. A much larger roughly 32×32 to 40×40 km envelope (1,024–1,600 km²) is a long-term scenario, not a surveyed bounds polygon or guaranteed feasible target. Select exact boundaries after a GIS extent and density audit.

## Candidate regions
- **Gémenos–Aubagne–Sainte-Baume:** preferred pilot. Mix of town, industrial/road infrastructure, garrigue, forest, elevation and rural outskirts; naturally expandable toward Marseille, Cassis, Aix. Gémenos / Saint-Pons has diverse vegetation and a valley/torrent; official references: https://departement13.fr/vivre-en-provence/espaces-naturels/parcs-et-domaines/les-parcs/saint-pons and https://www.tourisme-paysdaubagne.fr/decouvrir/nature/massif-de-la-sainte-baume/
- **Cassis / La Ciotat hinterland:** dramatic coastal and rural scenery, settlements, marine mobility potential; coastal access and vertical terrain are challenging. Pilot could confine itself to outskirts.
- **Hyères / Giens:** town, wetlands, coastline, peninsula and water travel; different biome and vehicle tradeoffs. https://hyeres.fr/presqu-ile-de-giens/
- **Sisteron / Durance valley:** mountains, river/transport corridor, compact urban surroundings, variation in climate/terrain; less urban asset burden than Marseille centre. https://provence-alpes-cotedazur.com/decouvrir/espaces-naturels/vallee-durance/

## Open data acquisition
1. IGN RGE ALTI (1 m or 5 m terrain) for heightfield; native projected coordinates in metres (Lambert-93 where appropriate), resample to engine-supported tiled dimensions, retain vertical datum and provenance. https://www.data.gouv.fr/datasets/rge-alti-r
2. IGN BD TOPO for buildings, roads, infrastructure and classifications; OSM for complementary road/path topology, labels and land use. IGN BD ORTHO for orthophoto references/land-cover derivation; optionally evaluate LiDAR HD for canopy/building height and missing elevation, after checking data terms, coverage and download volumes. https://www.data.gouv.fr/datasets/referentiel-a-grande-echelle-rge
3. Use open-data downloads/services and attribution; do not scrape proprietary satellite/Street View imagery. OSM is ODbL: attribution and derived database/produced-work obligations must be reviewed before distribution. Keep source layers separate and document license, download date, extent, transforms. https://www.openstreetmap.org/copyright and https://osmfoundation.org/wiki/Attribution_Guidelines and https://wiki.openstreetmap.org/wiki/Open_Data_License/Produced_Work_-_Guideline
4. QGIS/GDAL/Python extraction; tiled heights, projected road splines, footprints/height attributes, biome polygons. Build a deterministic intermediate JSON/GeoPackage manifest (tile IDs, bounding box, grid origin, source/provenance, seeds). Use OSM/IGN geometry for broad recognizable geography; create original modular facade/roof/building archetypes, not copyrighted assets or exact private interiors. Height from actual data where licensed/available, otherwise estimate and flag.
5. Unreal Landscape + World Partition and procedural vegetation; simplified exterior geometry first. Only authored accessible buildings get room geometry, interactions and persistent gameplay objects; progressively increase coverage. Native Landscape dimensions and component cost matter: https://dev.epicgames.com/documentation/unreal-engine/landscape-technical-guide-in-unreal-engine and https://dev.epicgames.com/documentation/unreal-engine/importing-and-exporting-landscape-heightmaps-in-unreal-engine
6. Store raw downloads/caches external to Git (NAS archive), active tiles and build caches on SSD. Keep scripts, manifests, attribution, reproducible configs and small fixtures in Git. Use separate artifact storage/LFS if necessary. This was the pre-acquisition plan. The [GEO-01 pilot](../../tools/world_compiler/README.md) now includes IGN and OSM derivatives, with raw archives kept separately.

## Storage calculation (decimal GB, uncompressed)
Heightfield = (width / sample interval) × (height / sample interval) × 2 bytes (16-bit, ignoring border). Orthophoto full-area RGB = same formula × 3 bytes. Actual compressed downloads, tile overlaps, mipmaps, masks, meshes, collision, navmesh, shader caches and packaging differ substantially. Orthophotos are useful offline, not necessarily baked into game textures.

| Square extent | Area | Height 1m | Height 2m | Height 5m | RGB imagery 0.5m | RGB imagery 0.25m |
|---|---:|---:|---:|---:|---:|---:|
| 2×2 km | 4 km² | 8 MB | 2 MB | 0.32 MB | 48 MB | 192 MB |
| 4×4 km | 16 km² | 32 MB | 8 MB | 1.28 MB | 192 MB | 768 MB |
| 16×16 km | 256 km² | 512 MB | 128 MB | 20.48 MB | 3.07 GB | 12.29 GB |
| 32×32 km | 1,024 km² | 2.048 GB | 512 MB | 81.92 MB | 12.288 GB | 49.152 GB |
| 40×40 km | 1,600 km² | 3.2 GB | 800 MB | 128 MB | 19.2 GB | 76.8 GB |

Terrain geometry is not the main storage risk. Detailed unique buildings, high-resolution material libraries, foliage, interiors, impostors, navigation, caches and synthesized meshes dominate. Shared meshes/materials and instance placement make repeated structures relatively cheap; photogrammetry per building or fully unique textures/interiors are expensive. As **budget caps for experiments, not predictions**, target 10–30 GB packaged pilot and 40–80 GB active working project excluding engine/toolchain; measure actual GB per km² by density (urban versus rural) and shared library. Reserve 200–350 GB free SSD for engine, toolchain, active project, temporary build/cache, verify actual machine capacity before installing. Full metro may cost hundreds of GB in development assets, packaged size cannot responsibly be predicted until tile profiling. Maintain source archive separate and stream only active cells. A map that is geographically large but sparsely populated is much cheaper than one with fully unique accessible interiors.

## First measurable map study (M0/M1)
- Author three AOI manifests: 2×2 km chosen pilot, 4×4 km surrounding graybox, regional envelope (tentative).
- Extract heights/footprints/roads, count buildings, road length, coverage and missing height attributes; log per tile. No private interior scraping.
- Generate tiled heightmap and simplified building/road geometry at correct coordinates. Verify 10 reference landmarks against source with threshold ≤5 m horizontal in the pilot (proposed), elevation agreement within source/resampling limits; test seam and road slope QA.
- Report source bytes, generated bytes, import and build time, packaged bytes, runtime RAM/VRAM, 1% lows, streaming hitches. Compare urban/rural cells and extrapolate with uncertainty, not linear copy count.
- Establish target LOD/HLOD and asset reuse policy, 1 small accessible settlement, then expand only after performance gate. 

## Alternative — Montréal
Municipal open-data portal publishes CC BY 4.0 2020 textured LOD2 CityGML building models (roof photogrammetry, extrapolated walls), a DTM and a surface model. This could reduce exterior graybox labor compared with footprint extrusion, but coverage/file sizes, texture rights, mesh quality, conversion, interiors and dense urban runtime cost still require tile testing. Data and conversion links: [pipeline research](../15-technical/animation-and-geodata.md). Do not abandon Gémenos merely because another data source looks promising.

## 2026-12-18 · M0 / GEO-01 measurement

D-010 / D-018, Q001–004. The [nested squares and both CRS envelopes](../../tools/world_compiler/README.md) are **P/R**. GIS centre 915200 E, 6247550 N places the valley entrance, Maison du Parc and abbey in the core. The proposed core has 42 building centroids and 12 named features (11 distinct names). The denser village centre lies in the surround. Review the [map](../../data/gemenos_pilot/map.png) for the desired town/forest balance before selecting a polygon. No final setting change.

The [Linux experiment](../../roadmap/KPI_SCORECARD.md) now measures real IGN terrain and OSM coverage. First-pass geometry is limited by the source, particularly building heights. BD TOPO, road grades, independent location checks, UE import and streaming costs remain open.

## Package 22 · Building height and roof sources · 2026-12-29

| Source | Retrieved | Licence | Pilot coverage |
|---|---|---|---|
| IGN BD TOPO® V3 `batiment`, Géoplateforme WFS `BDTOPO_V3:batiment` | 2026-12-29 | Licence Ouverte Etalab 2.0 | 2,408 buildings in the surround envelope; 2,352 with `hauteur`; 1,060 with `nombre_d_etages`; roof and ground altitudes for most |
| Overture Maps buildings, release 2026-12-16.0, public S3 GeoParquet | 2026-12-29 | ODbL 1.0 (OpenStreetMap, Microsoft ML Buildings) | 2,526 buildings; 545 with height; 18 with floors; 1 with `roof_shape`; 0 `building_part` |
| OSM building tags via Overpass (check only) | 2026-12-29 | ODbL 1.0 | 2,465 elements; 1 `roof:shape`; 0 `building:part` |

BD TOPO is the preferred height source in France. Overture adds little height here and almost no roof information, but its footprint match rate is high because it largely republishes the same OSM/cadastre footprints. Raw extracts stay outside Git with SHA-256 sidecars; only the derived layer and its provenance are committed. Redistribution of the derived ODbL portion needs the usual attribution and share-alike review before any packaged release.
