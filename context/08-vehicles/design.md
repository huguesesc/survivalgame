# Vehicles and logistics
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q098 | Frequency and maintenance | P | Balance depends on map size; useful rather than rare by fiat. |
| Q099 | Recoverability | C | Clearly distinguish repairable vehicles from scrap-only wrecks. |
| Q100 | Missing components | C/P | Some need parts; occasional working finds; battery/component restoration. |
| Q101 | Finite fuel-station reserves | D | Depletion policy TBD. |
| Q102 | Fuel recovery | C | Standard abstract in-game transfer/recovery from abandoned vehicles. |
| Q103 | Fuel types | P | Prefer simple gasoline category plus electric vehicles. |
| Q104 | EVs | C | Electric vehicles, rechargeable batteries; bikes/skateboards/e-scooters also interesting. |
| Q105 | Solar charging stations | C | Later electrical infrastructure supports mobility. |
| Q106 | Cargo handling | C/P | Load effects especially on bicycles, smaller scooters; strong vehicles not excessively penalized. |
| Q107 | Visible cargo | C | Cargo physically visible; open pickup beds exposed, optional lockable covers; theft/access rules later. |
| Q108 | Sleeping in vehicle | C | Suitable vehicles. |
| Q109 | Mobile bases | C/P | Vans/RVs customizable later. |
| Q110 | Towing/trailers | C | Support eventually. |
| Q111 | Transport vehicles | C | Pickup transporting bicycles/motorcycles, appropriate cargo. |
| Q112 | Boats | C/P | Open access to otherwise inaccessible areas. |
| Q113 | Bicycles | C | Quiet valuable mobility early and long-term. |
| Q114 | Driving feel | C | Realistic handling but automatic shifting/simple controls. |
| Q115 | Weather/terrain restrictions | C/P | Mud, snow, ice, floods influence passability, possible equipment modifiers. |

Additional: access cabin storage from seats; trunk from appropriate location; external straps/racks have separate access states. Vehicles generate noise/light/track events; persistence includes pose, cargo, condition, fuel/charge, components. R: one bicycle and one vehicle archetype first; abstract fuel transfer, no real-world siphoning instructions. Simulate cargo storage independently from cosmetic cargo rendering; materialize selected meshes, avoid physics for every stored prop.

## Package 5 experiment · 2026-12-18

Q102–106/Q113 · Bicycle, quiet EV and combustion utility profiles test cargo, energy and infected hearing. Charging uses supplied powered time. Drive steps enforce the same ±1e9 m per-axis limit as fleet restores. Q103 stays P and Q101 stays D. Physical access, handling and electrical infrastructure remain open. [Linux evidence](../../roadmap/KPI_SCORECARD.md).
