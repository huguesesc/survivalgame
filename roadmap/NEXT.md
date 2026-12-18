# Next three work packages

**2026-12-18 · Package 2 ready for review** — [GEO-01](../tools/world_compiler/README.md) produced a real [map](../data/gemenos_pilot/map.png), [GLB](../data/gemenos_pilot/preview.glb) and [manifest](../data/gemenos_pilot/manifest.json). [Linux compiler tests](KPI_SCORECARD.md) passed. M0 remains open.

1. **M0 / DEV-01** — Next run the [Legion inventory and UE 5.5 verification](../unreal/README.md). Blocked here by the lack of Windows, PowerShell and UE5. Record SSD budget, tool versions, generation, editor build, launch and packaged smoke results. Establish K01–K03 with appropriate scenes before engine commitment. Then compare native first-person rendering and one locomotion path against the lightweight foundation. Lyra stays an architecture reference.
2. **M0 / GEO-01** — Review the proposed P/R squares with Hugues. Check whether 42 core building centroids give enough village play space. Verify 10 independent controls, datum, road grades, tile seams and [license evidence](../ASSET_PROVENANCE.md). Import one terrain into UE5 on Windows, check orientation and scale, then measure urban/rural streaming and package cost. Keep expansion gated.
3. **M1/M2 / UX-01** — Paper/interactive mockups for ONE inventory screen independent of tablet power; explore tablet framing without duplicate views. Keep action abstraction and controller focus; defer final button layout. Test 10 representative tasks at M2.

## Questions worth discussing next
- Select exact Gémenos / Saint-Pons 2×2 km pilot polygon. Later compare Montréal sample tile only if useful.
- When we reach UI work: what should ONE inventory view look like on screen (Q221)? No battery-dependent change of physical inventory layout.
- Should 120 minutes be the first adjustable solo day-cycle test (with optional 60/180 min profiles), or another cadence?
- What minimum acceptable input latency and interface speed feels right on your actual controller? Test rather than guess.

## Active risk register
| Risk | Mitigation |
|---|---|
| Scope/real-life time | Strict gates and vertical slice first; only 1–3 active work packages. |
| 8GB VRAM/32GB RAM | Tiled streaming, scalable visuals, no concurrent local inference; benchmark packaged build early. |
| Disk explosion | Shared library/instancing, per-cell cost logging, SSD cache budgets/NAS archive; no bulk maps yet. |
| AI-produced untested code | Reproducibility, tests, reviews, one editor writer, explicit run evidence. |
| Engine/plugin version mismatch | Pin known-compatible dependencies; native-first modular boundaries. |
| UI too complicated / controller retrofit | Test keyboard + controller early, shared transactions, manual control override. |
| Realism becomes tedious | Tune soft weight, long resource intervals, non-blocking inventory, accessible automation. |
| Licensing / map data | Separate source layers and manifests, review redistribution, avoid proprietary imagery/assets. |
| Multiplayer rework | Authority/API and stable IDs from day one, repeated small dev tests, no server scale promises. |
| Darkness balance | Perception model and gameplay-relevant lighting consistency; adjustable accessibility, later multiplayer exploits audit. |
