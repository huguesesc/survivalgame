# Next three work packages

**2026-12-18 · Package 3 ready for review** — The [proposed C++20 core](../core/survival_core/README.md) implements D-002 separation. [Linux evidence](KPI_SCORECARD.md) covers 1,000 successful transfers, 25 canonical reloads and a 32-agent CPU run. M0–M3 remain open. The [GEO-01 map](../data/gemenos_pilot/map.png), [GLB](../data/gemenos_pilot/preview.glb) and [manifest](../data/gemenos_pilot/manifest.json) remain available for review.

1. **M0 / DEV-01** — Next run the [Legion inventory and UE 5.5 verification](../unreal/README.md). Blocked here by the lack of Windows, PowerShell and UE5. Record SSD budget, tool versions, generation, editor build, launch and packaged smoke results. Establish K01–K03 with appropriate scenes before engine commitment. Then compare native first-person rendering and one locomotion path against the lightweight foundation. Lyra stays an architecture reference.
2. **M0 / GEO-01** — Review the proposed P/R squares with Hugues. Check whether 42 core building centroids give enough village play space. Verify 10 independent controls, datum, road grades, tile seams and [license evidence](../ASSET_PROVENANCE.md). Import one terrain into UE5 on Windows, check orientation and scale, then measure urban/rural streaming and package cost. Keep expansion gated.
3. **M1–M3 / Package 3 review and UX-01** — Run the owner's adversarial review before commit. Review stale commands and restore failures, then test the single-writer adapter and interrupted disk saves. Use the same physical snapshot for one inventory mockup at both power levels. Try 10 representative tasks on each physical input, leaving button layout open. Verify the 32-agent workload in a rendered pilot when Windows and engine tooling are available.

## Questions worth discussing next
- Select exact Gémenos / Saint-Pons 2×2 km pilot polygon. Later compare Montréal sample tile only if useful.
- When we reach UI work: what should ONE inventory view look like on screen (Q221)? No battery-dependent change of physical inventory layout.
- Which cadence feels right in play after testing 60/120/180 minutes? The 120-minute prototype default remains R under D-019.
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
