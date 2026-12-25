// Illustrative footstep offsets from asphalt. Independent of weather and simulation.
export const surfaces = {
  asphalt:         { code: "A", label: "Asphalt",         db:  0, color: "#566785" },
  gravel_trail:    { code: "G", label: "Gravel Trail",    db:  4, color: "#f2bb62" },
  limestone_scree: { code: "L", label: "Limestone Scree", db:  6, color: "#d9cbbb" },
  pine_garrigue:   { code: "P", label: "Pine Garrigue",   db: -2, color: "#a5b765" },
  forest_floor:    { code: "F", label: "Forest Floor",    db: -4, color: "#367563" },
  urban_paved:     { code: "U", label: "Urban Paved",     db:  1, color: "#c38993" },
  stream_bank:     { code: "S", label: "Stream Bank",     db:  2, color: "#54c9f6" },
};

export function surfaceLabel(material) {
  const { label, db } = surfaces[material];
  return `${label} · ${db > 0 ? "+" : ""}${db} dB`;
}

export function decodeSurfaceGrid(layer) {
  const { rows, materials, origin_nw_m: origin, cell_m: cell, width, height } = layer.surface_grid;
  const entries = Object.entries(surfaces);
  if (layer.schema !== 1 || cell !== 4 || width !== 1000 || height !== 1000 ||
      !Array.isArray(origin) || origin.length !== 2 || origin[0] !== -2000 || origin[1] !== 2000 ||
      !materials || Object.keys(materials).length !== entries.length ||
      entries.some(([key, { code }]) => materials[code] !== key) ||
      !Array.isArray(rows) || rows.length !== height ||
      rows.some(row => typeof row !== "string" || row.length !== width || /[^AGLPFUS]/.test(row)))
    throw Error("Invalid Gémenos acoustic surface grid.");

  // Keep the ASCII rows compact. Index from the centre to preserve tiny offsets near zero.
  return function sampleSurfaceAt(x, y) {
    if (!Number.isFinite(x) || !Number.isFinite(y) || Math.abs(x) > 2000 || Math.abs(y) > 2000)
      throw RangeError("Outside Gémenos surround");
    const col = Math.min(width - 1, width / 2 + Math.floor(x / cell));
    const row = Math.min(height - 1, height / 2 + Math.floor(-y / cell));
    return materials[rows[row][col]];
  };
}

export const overlays = {
  water_nodes: "Water node", forage_pockets: "Foraging pocket",
  shelter_clusters: "Shelter cluster", chokepoints: "Chokepoint",
};

export function filterOverlays(layer, enabled, access = "all") {
  return Object.keys(overlays).filter(key => enabled.has(key)).flatMap(key =>
    layer[key].filter(row => key !== "chokepoints" || access === "all" ||
      row.vehicle === (access === "vehicle")).map(row => ({ key, row })));
}

export function ecologyFields({ key, row }) {
  const fields = [["Source ID", row.id], ["East / north", row.xy.join(" / ") + " m"]];
  if (row.kind) fields.push(["Kind", row.kind.replaceAll("_", " ")]);
  switch (key) {
    case "water_nodes":
      fields.push(["Waterway", row.waterway_id], ["Seasonal risk", row.seasonal_risk],
        ["Contamination", row.contamination_risk]);
      break;
    case "forage_pockets":
      fields.push(["Area", row.area_m2 + " m²"], ["Yields", row.yields.join(", ").replaceAll("_", " ")]);
      break;
    case "shelter_clusters":
      fields.push(["Radius", row.radius_m + " m"], ["High-tier sites", row.building_ids.length],
        ["Buildings", row.building_ids.join(", ")]);
      break;
    case "chokepoints":
      fields.push(["Access", row.vehicle ? "Vehicle candidate" : "Foot only"], ["Roads", row.road_ids.join(", ")],
        row.waterway_id ? ["Waterway", row.waterway_id] : ["Branches", row.branches]);
  }
  return fields;
}
