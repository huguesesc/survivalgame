# Next three work packages

As of 2026-12-17, documentation is established; no game engine installation or project implementation yet. No speculative bulk downloads.

1. **M0 / GEO-01** — Define candidate polygon/extent around Gémenos and 2×2/4×4 km nested test region; verify relevant IGN and OSM datasets/licensing; build data extraction/terrain importer design, estimate actual file counts and bytes. Deliver source manifest and tile benchmark, not an entire city. Owner to confirm pilot before final setting commitment.
2. **M0 / DEV-01** — Local hardware, SSD inventory and Unreal version/CLI/agent integration feasibility. A minimal project, repeatable compile/package, source-control/asset rules. Compare Lyra architecture vs small original foundation. Do not select experimental dependencies before license/compatibility checks.
3. **M1/M2 / UX-01** — Paper/interactive mockups for physical backpack fallback, tablet with context shortcuts, controller focus and quick wheel; test using 10 representative tasks with keyboard/mouse and controller, decide layout before binding actual gameplay.

## Questions worth discussing next
- Should we use the Gémenos / Saint-Pons pilot as first geography, with Marseille–Aix–Cassis as a long-term envelope, or pick a different region?
- Do you prefer physically opening a bag with a readable overlay, a compact terminal that still presents inventory when power is unavailable, or context switching between both?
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
