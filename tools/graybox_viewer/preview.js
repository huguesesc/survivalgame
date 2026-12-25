// Legacy gameplay readouts mirror core/survival_core/src/simulation.cpp.
// Mistral is a viewer-only experiment.
// Sky colours and fog densities are illustrative viewer settings.
const profiles = {
  Clear:    { visibility: 1,    masking: 0,  sky: 0xb6d6e5, density: 0.00007 },
  Overcast: { visibility: 0.83, masking: 2,  sky: 0x99aab3, density: 0.00014 },
  "Mistral Wind": { visibility: 0.94, masking: 8, sky: 0x93c6ed, density: 0.00005 },
  Rain:     { visibility: 0.65, masking: 12, sky: 0x678094, density: 0.00020 },
  Fog:      { visibility: 0.35, masking: 3,  sky: 0xb9c7ca, density: 0.00036 },
  Storm:    { visibility: 0.45, masking: 20, sky: 0x4b596a, density: 0.00026 },
};

export function signals(minutes, weather) {
  const phase = (minutes % 1440) * Math.PI / 720;
  const elevation = -Math.PI / 2 * Math.cos(phase);
  const ambient = Math.min(1, Math.max(0.015, 0.12 + 0.88 * Math.sin(elevation)));
  const { visibility, masking, sky, density } = profiles[weather];
  const day = Math.max(0, Math.sin(elevation));
  const night = Math.max(0, -Math.sin(elevation));
  // Warm horizon, neutral midday and cooler diffuse light under cloud.
  const warmth = (1 - Math.sqrt(day)) * visibility;
  return {
    phase, elevation, ambient, visibility, masking, sky, density,
    direction: [Math.sin(phase), Math.sin(elevation), 0.48],
    sunlight: day * visibility * 2.45,
    moonlight: night * visibility * 0.32,
    diffuse: 0.09 + ambient * (0.8 + visibility * 0.5),
    sunRGB: [1, 0.96 - 0.52 * warmth, 1 - 0.82 * warmth],
    skyRGB: [0.48 + 0.52 * ambient * visibility, 0.66 + 0.31 * ambient, 1],
    twilight: (1 - Math.min(1, Math.abs(elevation) * 2)) * visibility,
  };
}

export function advance(minutes, elapsedMs, cycle) {
  return (minutes + elapsedMs * 1440 / (cycle * 60000)) % 1440;
}

// GEO-01 samples a square row-major grid from NW to SE with a NE–SW diagonal.
// Local inputs are east/north, while GLB positions are east/up/south.
export function surfaceHeight(positions) {
  const last = Math.sqrt(positions.count) - 1;
  if (!Number.isInteger(last) || last < 1) throw Error("Unexpected terrain grid");
  const min = positions.getX(0);
  const scale = last / (positions.getX(last) - min);
  const cell = value => Math.min(last, Math.max(0, (value - min) * scale));
  return (east, north) => {
    const x = cell(east), y = cell(-north);
    const i = Math.min(last - 1, Math.floor(x)), j = Math.min(last - 1, Math.floor(y));
    const u = x - i, v = y - j;
    const a = i + j * (last + 1);
    const ne = positions.getY(a + 1), sw = positions.getY(a + last + 1);
    if (u + v <= 1) return positions.getY(a) * (1 - u - v) + ne * u + sw * v;
    return positions.getY(a + last + 2) * (u + v - 1) + ne * (1 - v) + sw * (1 - u);
  };
}

// Ground height is linear between successive crossings of these grid edges.
export function triangleCuts(positions, x, n, dx, dn) {
  const last = Math.sqrt(positions.count) - 1;
  const min = positions.getX(0);
  const step = (positions.getX(last) - min) / last;
  const cuts = [1];
  for (const [start, delta] of [[x - min, dx], [-n - min, -dn], [x - n - 2 * min, dx - dn]]) {
    const a = start / step, b = (start + delta) / step;
    for (let k = Math.floor(Math.min(a, b)) + 1; k < Math.max(a, b); k++) {
      cuts.push((k - a) / (b - a));
    }
  }
  return cuts.sort((a, b) => a - b);
}

export function drape(paths, positions, height, lift) {
  const vertices = [];
  for (const path of paths) {
    for (let i = 1; i < path.length; ++i) {
      const [x, n] = path[i - 1], [endX, endN] = path[i];
      const dx = endX - x, dn = endN - n;
      let previous = [x, height(x, n) + lift, -n];
      for (const t of triangleCuts(positions, x, n, dx, dn)) {
        const east = x + t * dx, north = n + t * dn;
        const next = [east, height(east, north) + lift, -north];
        vertices.push(...previous, ...next);
        previous = next;
      }
    }
  }
  return vertices;
}
