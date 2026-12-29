export const palette = {
  residential: "#f6ad67", rural_agricultural: "#ffe881", commercial: "#4bcbe4",
  civic_industrial: "#c1a0fd", ruin_shed: "#a09188",
};

// Preserve GLB face order. Gameplay template IDs differ from preview IDs.
export function joinBuildings(boxes, templates) {
  const byId = new Map(templates.buildings.map(kit => [kit.id, kit]));
  if (templates.schema !== 1 || byId.size !== boxes.length || byId.size !== templates.buildings.length)
    throw Error("Unexpected D-022 schema or building count.");
  return boxes.map(box => {
    const kit = byId.get(box.id);
    if (!kit || !Object.hasOwn(palette, kit.archetype)) throw Error("Invalid kit for " + box.id);
    byId.delete(box.id);
    return { ...box, kit };
  });
}

export function filterBuildings(buildings, archetype, search) {
  const term = search.trim().toLowerCase().replaceAll(" ", "_");
  return buildings.filter(({ id, kit }) => (!archetype || kit.archetype === archetype) &&
    (kit.template_id.includes(term) || id.includes(term)));
}

export function fields({ id, kit, variation_id, levels_estimated, height_estimated }) {
  const { barricade_slots: slots, shelter_viability: site } = kit;
  return [
    ["OSM ID", id], ["Archetype", kit.archetype], ["Variant", kit.variant],
    ["Template ID", kit.template_id], ["Variation ID", variation_id],
    ["Footprint", kit.footprint_m2.toFixed(2) + " m²"],
    ["Length × width", kit.length_m.toFixed(2) + " × " + kit.width_m.toFixed(2) + " m"],
    ["Orientation", kit.orientation_deg.toFixed(2) + "°"],
    ["Floors", kit.estimated_floors + (levels_estimated ? " est." : " tagged")],
    ["Height", kit.estimated_height_m + " m" + (height_estimated ? " est." : " tagged")],
    ["Barricade slots", slots.doors.length + " doors · " + slots.windows.length + " windows"],
    ["Loot zone", kit.loot_zone], ["Interior nodes", kit.loot_node_anchors.length],
    ["Shelter score", site.score.toFixed(3)], ["Defensibility", site.defensibility_tier],
    ["Solar estimate", site.solar_roof_kw_est.toFixed(2) + " kW"],
    ["Generator ventilation", site.generator_vent_ok ? "Yes" : "No"],
    ["Water catchment", site.water_catchment_ok ? "Yes" : "No"],
  ];
}
