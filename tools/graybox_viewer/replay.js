// Project only the fields the viewer understands. Never render arbitrary event
// strings, summaries or counts from a simulation export.
const kinds = new Map([
  ["infected_encounter", "Encounter"], ["drive_start", "Vehicle"], ["enter_shelter", "Shelter"],
]);
const modes = new Set(["foot", "crouch", "vehicle", "shelter"]);
const continuous = ["x", "y", "hunger", "thirst", "fatigue", "wetness", "body_c"];
const required = ["t_s", ...continuous, "mode", "carried_g", "ammo"];
const point = ({ x, y }) => [x, y].every(v => Number.isFinite(v) && Math.abs(v) <= 2000);
const withinHour = t => Number.isFinite(t) && t >= 0 && t <= 3600;

export function parseTrace(data) {
  const { columns, samples, events, coordinates } = data;
  if (data.schema_version !== 1 || data.duration_s !== 3600 ||
      coordinates?.crs !== "EPSG:2154" || coordinates.units !== "m" ||
      coordinates.origin?.[0] !== 915200 || coordinates.origin?.[1] !== 6247550 ||
      !Array.isArray(columns) || new Set(columns).size !== columns.length ||
      !required.every(name => columns.includes(name)) ||
      !Array.isArray(samples) || samples.length < 2 || samples.length > 4000 ||
      !Array.isArray(events) || events.length > 2000) throw Error("Expected a Gémenos schema 1 hour.");
  const indices = required.map(name => [name, columns.indexOf(name)]);
  let previous;
  let distance = 0;
  const frames = samples.map(row => {
    if (!Array.isArray(row) || row.length !== columns.length) throw Error("Invalid sample row.");
    const frame = Object.fromEntries(indices.map(([key, index]) => [key, row[index]]));
    if (!withinHour(frame.t_s) || (previous ? frame.t_s <= previous.t_s : frame.t_s !== 0) ||
        !point(frame) || !modes.has(frame.mode) || !continuous.every(key => Number.isFinite(frame[key])) ||
        !["hunger", "thirst", "fatigue", "wetness"].every(key => frame[key] >= 0 && frame[key] <= 1) ||
        frame.body_c < 0 || frame.body_c > 60 ||
        ![frame.carried_g, frame.ammo].every(v => Number.isSafeInteger(v) && v >= 0))
      throw Error("Invalid time, position or telemetry.");
    if (previous) distance += Math.hypot(frame.x - previous.x, frame.y - previous.y);
    previous = frame;
    return frame;
  });
  // Bound the work for splitting long segments at terrain triangle edges.
  if (previous.t_s !== 3600 || distance > 200000) throw Error("Incomplete or oversized route.");
  const markers = [];
  for (const event of events) {
    const type = kinds.get(event.kind);
    if (!type) continue;
    if (!withinHour(event.t) || !point(event)) throw Error("Invalid event marker.");
    markers.push({ type, t: event.t, x: event.x, y: event.y });
  }
  return { frames, markers: markers.sort((a, b) => a.t - b.t) };
}

export function createReplay({ frames }) {
  let time = 0, playing = false, speed = 1;
  function seek(seconds) {
    if (!Number.isFinite(seconds)) throw Error("Invalid seek.");
    time = Math.max(0, Math.min(seconds, 3600));
    if (time === 3600) playing = false;
  }
  function sample() {
    // Find the latest complete snapshot. Inventory and mode change atomically.
    let low = 0, high = frames.length;
    while (low + 1 < high) {
      const mid = (low + high) >> 1;
      if (frames[mid].t_s <= time) low = mid;
      else high = mid;
    }
    const a = frames[low], b = frames[high];
    const frame = { ...a, t_s: time };
    if (b) {
      const f = (time - a.t_s) / (b.t_s - a.t_s);
      for (const key of continuous) frame[key] = a[key] + f * (b[key] - a[key]);
    }
    return frame;
  }
  return {
    seek, sample,
    get playing() { return playing; },
    play() { if (time === 3600) seek(0); playing = true; },
    pause() { playing = false; },
    setSpeed(rate) {
      if (![1, 5, 20, 60].includes(rate)) throw Error("Invalid playback rate.");
      speed = rate;
    },
    tick(seconds) { if (playing) seek(time + Math.max(0, seconds) * speed); },
  };
}
