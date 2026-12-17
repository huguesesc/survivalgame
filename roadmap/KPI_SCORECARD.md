# KPIs and evidence — all observed values initially NOT RUN

Proposed target conditions: packaged Windows build on RTX 5070 Laptop GPU 8GB + 32GB RAM; CPU/storage to verify; 1080p internal render or explicit upscaling preset, stable plugged-in power mode, no heavy local AI model running, capture 3 repeated representative runs (state exact game version, settings, scene, duration and hardware). Adjust thresholds with owner once baselines available. Editor FPS separate from packaged FPS. Mandatory no-regression on invariants; performance targets provisional.

| KPI | Metric / method | Proposed acceptance target | Gate | Observed |
|---|---|---|---|---|
| K01 | Clean build/package; command exit, launch | Reproducible successful install/build/launch | M0+ | NOT RUN |
| K02 | Packaged FPS, 1% low, frame times; 3×5 min identical route | ≥60 avg, ≥30 1% low at 1080p balanced; report hitches | M1+ | NOT RUN |
| K03 | Peak RAM/VRAM, disk used via profiler | ≤26 GB RAM, ≤7.2 GB VRAM as planning budget, no paging/crash; disk budget measured | M0+ | NOT RUN |
| K04 | Map geometry QA, seam tests and counts | 10 reference points ≤5m horizontal (proposed); zero visible tile gaps, documented elevation tolerance | M0/M1 | NOT RUN |
| K05 | Input completion + motion comfort | 100% core movement/interact actions on both inputs; no trapped interaction in 20 trial cases; subjective owner check | M1 | NOT RUN |
| K06 | Inventory access/close; button count and time | Default/explicit open and instant close ≤1 deliberate input; transfer ≤2 inputs in common cases; ≥90% task completion in 10 scripted tasks on each input | M2 | NOT RUN |
| K07 | Battery fallback UI | 100% essential carry/equip/transfer actions available at 0% tablet; no hidden dependency | M2 | NOT RUN |
| K08 | Item consistency under transfers, nested storage | 0 duplicates/loss/cycles in 100 randomized transfers + conflicting attempts | M2+ | NOT RUN |
| K09 | Save/load state comparison | 20 save/reload runs, 100% expected persistent state restored; test interrupted save, keep last valid snapshot | M2+ | NOT RUN |
| K10 | Stealth/perception controlled scenarios | Intended dark/quiet vs illuminated/noisy ordering in ≥90% of repeatable scripted scenarios; avoid AI omniscience | M3 | NOT RUN |
| K11 | Infected workload | 25 active infected in pilot with K02 target (scale only after measured); count active/distant | M3+ | NOT RUN |
| K12 | Simulation clock and resource invariants | Deterministic clock/sleep and correct elapsed-time update; track objects expire within budget; no negative resources | M3 | NOT RUN |
| K13 | Fictional damage/destruction persistence | 100% scripted materials/object states agree with spec after save and restart | M4 | NOT RUN |
| K14 | Transport/base transactions | 20 load/unload/fuel transfer and restart scenarios; conservation, zero failed invariant; user can drive with controller | M5 | NOT RUN |
| K15 | Playability | Owner completes 30–60 min loop without game-breaking defects; document 3 major pain points and fixes | M6 | NOT RUN |
| K16 | Private co-op consistency | 2 clients minimum, then 4; 30-min sessions, 100 contested transfers no loss/dup, reconnect restores state | M8 | NOT RUN |
| K17 | Network reliability | Test 50/100/150ms artificial latency and packet loss; no state corruption; establish tick/traffic budgets from benchmark | M8 | NOT RUN |
| K18 | Map scalability | GB/km² by urban/rural cell, shared asset bytes, import time, streamed VRAM/RAM and FPS; expand only if core target sustained | M1/M7 | NOT RUN |
| K19 | Asset provenance | 100% distributed third-party assets/data with source, license/attribution, retrieval date/revision | All | NOT RUN |
| K20 | Regression discipline | All core invariant suites pass, build evidence and test settings recorded before merge | All | NOT RUN |

Evidence format: date, commit, test ID, exact command/scenario, hardware/settings, observed values, pass/fail, artifact location and reviewer. Baselines can be revised with owner; retain historical measurements. Performance improvement is not demonstrated by spec alone.
