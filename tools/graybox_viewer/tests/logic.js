import assert from "node:assert/strict";
import { decodeSurfaceGrid, ecologyFields, filterOverlays, surfaceLabel } from "../ecology_layer.js";
import { createInventory, isInventoryShortcut } from "../inventory_hud.js";
import { signals, advance, surfaceHeight, drape } from "../preview.js";

import test from "node:test";
import { cameraPose, exploreKey, look, move, spawn, toggleView } from "../explore.js";
import { fields, filterBuildings, joinBuildings, palette } from "../inspector.js";
import { createReplay, parseTrace } from "../replay.js";

const canvas = { tagName: "CANVAS", id: "world" };
const shortcut = (key, focus, modifiers) => isInventoryShortcut({ key, ...modifiers }, focus, canvas);
assert.equal(shortcut("Tab", canvas), true);
assert.equal(shortcut("Tab", canvas, { shiftKey: true }), false);
for (const id of ["", "hud", "close"]) {
  const button = { tagName: "BUTTON", id };
  assert.equal(shortcut("Tab", button), false);
  assert.equal(shortcut("i", button), true);
}
for (const tagName of ["SELECT", "INPUT", "TEXTAREA"]) {
  assert.equal(shortcut("i", { tagName }), false);
}
assert.equal(shortcut("i", { tagName: "SPAN", isContentEditable: true }), false);
assert.equal(shortcut("i", canvas, { ctrlKey: true }), false);

const model = createInventory();
const before = model.view();
assert.match(model.transfer(4, 0), /Weight/);
assert.match(model.transfer(3, 0), /Volume/);
assert.match(model.transfer(1, 42), /Invalid/);
assert.match(model.assign(99, 1), /Unknown/);
assert.match(model.assign(2, 0), /Invalid/);
assert.deepEqual(model.view(), before);
assert.equal(model.transfer(1, 2), null);
assert.equal(model.view().items.find(item => item.id === 1).location, 2);
assert.deepEqual(model.view().used, before.used);
assert.deepEqual(model.view().slots, before.slots);
assert.equal(model.assign(1, 4), null);
assert.deepEqual(model.view().slots, [null, 6, null, 1]);
assert.equal(model.assign(null, 4), null);
assert.deepEqual(model.view().slots, [null, 6, null, null]);

for (const [weather, visibility, masking] of [
  ["Clear", 1, 0], ["Overcast", 0.83, 2], ["Rain", 0.65, 12], ["Fog", 0.35, 3], ["Storm", 0.45, 20],
]) {
  const noon = signals(720, weather);
  assert.equal(noon.visibility, visibility);
  assert.equal(noon.masking, masking);
  assert.equal(noon.ambient, 1);
  assert.equal(signals(0, weather).ambient, 0.015);
  assert.equal(signals(1440, weather).ambient, 0.015);
  assert.ok(Math.abs(signals(360, weather).ambient - 0.12) < 1e-12);
}
for (const cycle of [60, 120, 180]) {
  assert.equal(advance(0, cycle * 30000, cycle), 720);
  assert.equal(advance(720, cycle * 30000, cycle), 0);
}

// A non-planar cell distinguishes both compiler triangles from bilinear interpolation.
const grid = { count: 4, getX: i => [-1, 1][i], getY: i => [0, 10, 20, 50][i] };
const height = surfaceHeight(grid);
assert.equal(height(-1, 1), 0);
assert.equal(height(1, -1), 50);
assert.equal(height(-0.5, 0.5), 7.5);
assert.equal(height(0.5, -0.5), 32.5);
assert.deepEqual(drape([[[-1, 1], [1, -1]]], grid, height, 1),
  [-1, 1, -1, 0, 16, -0, 0, 16, -0, 1, 51, 1]);

// Exercise the viewer's actual projection against the unmodified GEO-01 binary.
const { readFileSync } = await import("node:fs");
const asset = name => readFileSync(new URL("../../../data/gemenos_pilot/" + name, import.meta.url));
const glb = asset("preview.glb");
const end = 20 + glb.readUInt32LE(12);
const doc = JSON.parse(glb.subarray(20, end));
function positions(mesh) {
  const accessor = doc.accessors[mesh.primitives[0].attributes.POSITION];
  const start = end + 8 + doc.bufferViews[accessor.bufferView].byteOffset;
  return {
    count: accessor.count,
    getX: i => glb.readFloatLE(start + 12 * i),
    getY: i => glb.readFloatLE(start + 12 * i + 4),
  };
}
const [terrain, boxes] = doc.meshes.map(positions);
const ground = surfaceHeight(terrain);
for (const [i, row] of JSON.parse(asset("buildings.json")).entries()) {
  assert.ok(Math.abs(ground(...row.obb_xy) - boxes.getY(i * 8)) < 0.0001, row.id);
}
for (const layer of ["roads_trails.json", "waterways.json"]) {
  const paths = JSON.parse(asset(layer)).map(row => row.geometry.coordinates);
  const lines = drape(paths, terrain, ground, 1);
  assert.ok(lines.length > 0 && lines.length % 6 === 0);
  for (let i = 0; i < lines.length; i += 6) {
    const midX = (lines[i] + lines[i + 3]) / 2;
    const midY = (lines[i + 1] + lines[i + 4]) / 2;
    const midZ = (lines[i + 2] + lines[i + 5]) / 2;
    assert.ok(Math.abs(ground(midX, -midZ) + 1 - midY) < 1e-6);
  }
}

const near = (a, b) => assert.ok(Math.abs(a - b) < 1e-7, `${a} != ${b}`);
const buildings = JSON.parse(asset("buildings.json"));
const kits = JSON.parse(asset("building_templates.json"));
const sample = JSON.parse(readFileSync(new URL("../sample_trace_60m.json", import.meta.url)));

test("view toggle and movement leave editors, modifiers and the modal alone", () => {
  assert.equal(toggleView("orbit"), "orbit");
  assert.equal(toggleView("walk"), "chase");
  assert.equal(toggleView("chase"), "walk");
  for (const key of ["v", "C", "w", "a", "s", "d", "Shift"]) {
    assert.equal(exploreKey({ key, shiftKey: true }, canvas), key.toLowerCase());
    for (const tagName of ["INPUT", "SELECT", "TEXTAREA"])
      assert.equal(exploreKey({ key }, { tagName }), null);
    assert.equal(exploreKey({ key }, { isContentEditable: true }), null);
    assert.equal(exploreKey({ key, ctrlKey: true }, canvas), null);
    assert.equal(exploreKey({ key, isComposing: true }, canvas), null);
    assert.equal(exploreKey({ key }, canvas, true), null);
  }
});

test("walking, strafing, sprinting and crouching use one grounded body", () => {
  const p = spawn(-415, -321, 0, buildings);
  p.pitch = 0;
  move(p, new Set(["w"]), 1, terrain, ground);
  near(p.n, -318);
  move(p, new Set(["a", "shift"]), 1, terrain, ground);
  near(p.x, -421);
  move(p, new Set(["s", "d", "shift", "c"]), 1, terrain, ground);
  near(Math.hypot(p.n + 318, p.x + 421), 1.4);
  near(p.ground, ground(p.x, p.n));
  near(cameraPose(p, "walk", terrain, ground).y, p.ground + 1.08);
  move(p, new Set(["s", "w"]), 1, terrain, ground);
  near(cameraPose(p, "walk", terrain, ground).y, p.ground + 1.68);
  const chase = cameraPose(p, "chase", terrain, ground);
  assert.ok(chase.x > p.x && chase.n < p.n);
  look(p, 200 * Math.PI, 10000);
  near(p.yaw, Math.PI / 2);
  assert.ok(p.pitch > -Math.PI / 2);
  const x = p.x;
  move(p, new Set(["w"]), 1, terrain, ground);
  near(p.x, x + 3);
  move(p, new Set(["w", "d"]), 3000, terrain, ground);
  assert.deepEqual([p.x, p.n], [2000, -2000]);
  near(p.ground, terrain.getY(terrain.count - 1));
  near(ground(2050, -2250), p.ground);
  const [east, north] = buildings[0].obb_xy;
  assert.ok(spawn(east, north, 0, buildings).n < north);
});

test("chase pulls in before a ridge even when the end of the boom is clear", () => {
  const ridge = { count: 9, getX: i => i * 2 - 2, getY: i => i >= 3 && i < 6 ? 4 : 0 };
  const h = surfaceHeight(ridge);
  const p = { x: 0, n: 2, ground: 0, yaw: 0, pitch: 0 };
  assert.ok(h(0.6, -1.4) < 2);
  const pose = cameraPose(p, "chase", ridge, h);
  assert.ok(pose.n > 0 && pose.n < 2);
  near(pose.y - h(pose.x, pose.n), 0.35);
});

test("chase clearance across the actual 253 × 253 pilot grid", () => {
  for (let i = 0; i < terrain.count; ++i) {
    const x = terrain.getX(i), n = -terrain.getX(Math.floor(i / 253));
    const p = { x, n, ground: ground(x, n), yaw: i * 2.4, pitch: Math.sin(i), crouched: i % 2 };
    const pose = cameraPose(p, "chase", terrain, ground);
    assert.ok(pose.y >= ground(pose.x, pose.n) + 0.349999, String(i));
  }
});

test("daylight direction, warmth, sky, fog, wind and midnight rollover", () => {
  const noon = signals(720, "Clear"), dusk = signals(1080, "Clear");
  const night = signals(0, "Clear");
  assert.deepEqual(night, signals(1440, "Clear"));
  assert.ok(signals(360, "Clear").direction[0] > 0 && dusk.direction[0] < 0);
  assert.ok(noon.sunlight > 0 && night.sunlight === 0 && night.moonlight > 0);
  assert.ok(dusk.sunRGB[2] < noon.sunRGB[2] && dusk.twilight > noon.twilight);
  assert.ok(night.diffuse < noon.diffuse && night.skyRGB[0] < noon.skyRGB[0]);
  const profiles = ["Mistral Wind", "Clear", "Overcast", "Rain", "Fog"].map(w => signals(720, w));
  assert.equal(new Set(profiles.map(v => v.sky)).size, 5);
  assert.ok(profiles[0].masking > noon.masking);
  assert.ok(profiles.every((v, i) => !i || v.density > profiles[i - 1].density));
  assert.ok(profiles[4].sunlight < profiles[2].sunlight);
});

test("every D-022 record joins by full ID independently of mesh order", () => {
  const rows = joinBuildings(buildings, { schema: 1, buildings: [...kits.buildings].reverse() });
  const counts = JSON.parse(asset("manifest.json")).building_templates.archetype_counts;
  assert.equal(rows.length, 2148);
  for (const [i, row] of rows.entries()) {
    assert.equal(row.id, buildings[i].id);
    assert.equal(row.id, row.kit.id);
    assert.ok(fields(row).every(([, value]) => value != null));
  }
  for (const [name, count] of Object.entries(counts)) {
    assert.ok(palette[name]);
    assert.equal(filterBuildings(rows, name, "").length, count);
  }
  assert.equal(filterBuildings(rows, "", "Village House").length, 429);
  assert.equal(filterBuildings(rows, "commercial", "villa").length, 0);
  const [workshop] = filterBuildings(rows, "commercial", "way/1589185565");
  const info = Object.fromEntries(fields(workshop));
  assert.equal(info["Template ID"], "commercial.workshop");
  assert.equal(info["Shelter score"], "0.670");
  assert.equal(info["Solar estimate"], "6.66 kW");
  assert.equal(info["Interior nodes"], 2);
  assert.throws(() => joinBuildings(buildings, { schema: 1, buildings: kits.buildings.slice(1) }));
});

test("replay interpolates physiology and position but steps inventory at the sample", () => {
  const trace = parseTrace(sample);
  assert.equal(trace.frames.length, 320);
  assert.equal(trace.markers.length, 14);
  assert.deepEqual(new Set(trace.markers.map(m => m.type)), new Set(["Encounter", "Shelter", "Vehicle"]));
  const replay = createReplay(trace);
  let moving = false, changed = false;
  for (let i = 1; i < trace.frames.length; ++i) {
    const a = trace.frames[i - 1], b = trace.frames[i];
    replay.seek((a.t_s + b.t_s) / 2);
    const frame = replay.sample();
    for (const key of ["x", "y", "body_c", "thirst", "hunger", "fatigue", "wetness"])
      near(frame[key], (a[key] + b[key]) / 2);
    assert.equal(frame.carried_g, a.carried_g);
    assert.equal(frame.mode, a.mode);
    assert.equal(frame.ammo, a.ammo);
    moving ||= b.x !== a.x;
    changed ||= b.carried_g !== a.carried_g;
    replay.seek(b.t_s);
    assert.deepEqual(replay.sample(), b);
  }
  assert.ok(moving && changed);
});

test("scrubbing, pause, speed, end clamp and restart", () => {
  const replay = createReplay(parseTrace(sample));
  replay.seek(-5);
  replay.tick(1);
  assert.equal(replay.sample().t_s, 0);
  for (const rate of [1, 5, 20, 60]) {
    replay.seek(25);
    replay.setSpeed(rate);
    replay.play();
    replay.tick(2.5);
    replay.pause();
    replay.tick(1);
    near(replay.sample().t_s, 25 + rate * 2.5);
  }
  replay.play();
  replay.tick(70);
  assert.equal(replay.playing, false);
  assert.equal(replay.sample().t_s, 3600);
  replay.play();
  assert.equal(replay.sample().t_s, 0);
  assert.throws(() => replay.setSpeed(0));
  assert.throws(() => replay.seek(NaN));
});

test("untrusted traces reject bad samples and only project permitted event types", () => {
  const extra = { ...sample, events: [...sample.events, { kind: "infected_down" }, { kind: "constructor" }] };
  assert.deepEqual(parseTrace(extra), parseTrace(sample));
  for (const change of [
    d => d.samples.pop(), d => d.samples[1][0] = 0, d => d.samples[2][1] = 2001,
    d => d.samples[5][2] = Infinity, d => d.samples[0][3] = "<img>", d => d.samples[0][4] = -1,
    d => d.columns.pop(), d => d.coordinates.origin.reverse(), d => d.events[0].t = 3601,
    d => d.samples[0][9] = -3, d => d.duration_s = 60,
  ]) {
    const data = structuredClone(sample);
    change(data);
    assert.throws(() => parseTrace(data));
  }
});

test("surface lookup matches every 4 m cell and samples one row per call", () => {
  const layer = JSON.parse(asset("ecology_zones.json"));
  const { rows, materials } = layer.surface_grid;
  let reads = 0;
  layer.surface_grid.rows = new Proxy(rows, {
    get(target, key) {
      ++reads;
      return target[key];
    },
  });
  const sampleSurfaceAt = decodeSurfaceGrid(layer);
  reads = 0;
  const counts = {};
  for (const [i, row] of rows.entries()) {
    for (let j = 0; j < row.length; j++) {
      const actual = sampleSurfaceAt(j * 4 - 1998, 1998 - i * 4);
      assert.equal(actual, materials[row[j]]);
      counts[actual] = (counts[actual] ?? 0) + 1;
    }
  }
  assert.equal(reads, 1000000);
  assert.deepEqual(counts, JSON.parse(asset("manifest.json")).ecology_zones.surface_counts);
  for (const name of Object.keys(counts)) assert.match(surfaceLabel(name), /^[A-Za-z ]+ · [+-]?\d+ dB$/);
  assert.equal(surfaceLabel(sampleSurfaceAt(-155.158, -353.838)), "Asphalt · 0 dB");
  assert.equal(surfaceLabel(sampleSurfaceAt(1015.457, -320.99)), "Stream Bank · +2 dB");
});

test("NW-first grid assigns east and south boundaries, includes outer edges and rejects bad inputs", () => {
  const layer = JSON.parse(asset("ecology_zones.json"));
  const grid = layer.surface_grid;
  grid.rows[499] = "P".repeat(499) + "FL" + "P".repeat(499);
  grid.rows[500] = "P".repeat(499) + "GA" + "P".repeat(499);
  grid.rows[501] = "P".repeat(1000);
  const at = decodeSurfaceGrid(layer);
  for (const [x, y, name] of [[-1e-14, 1e-14, "forest_floor"], [0, 1e-14, "limestone_scree"],
    [-4, 0, "gravel_trail"], [0, 0, "asphalt"], [4, 0, "pine_garrigue"], [0, -4, "pine_garrigue"]])
    assert.equal(at(x, y), name);
  for (const x of [-2000, 2000]) for (const y of [-2000, 2000])
    assert.equal(at(x, y), grid.materials[grid.rows[y > 0 ? 0 : 999][x < 0 ? 0 : 999]]);
  for (const bad of [2000.001, -2000.001, Infinity, NaN, null, "0"]) {
    assert.throws(() => at(bad, 0), RangeError);
    assert.throws(() => at(0, bad), RangeError);
  }
  for (const change of [{ origin_nw_m: [2000, -2000] }, { width: 999 }, { cell_m: 2 },
    { rows: grid.rows.slice(1) }, { rows: grid.rows.with(0, "?".repeat(1000)) },
    { materials: { ...grid.materials, A: "forest_floor" } }])
    assert.throws(() => decodeSurfaceGrid({ schema: 1, surface_grid: { ...grid, ...change } }));
});

test("ecology filters retain site identities and usable inspector details", () => {
  const layer = JSON.parse(asset("ecology_zones.json"));
  const counts = { water_nodes: 20, forage_pockets: 3, shelter_clusters: 57, chokepoints: 55 };
  assert.deepEqual(filterOverlays(layer, new Set()), []);
  const enabled = new Set(Object.keys(counts));
  assert.equal(filterOverlays(layer, enabled).length, 135);
  for (const [key, count] of Object.entries(counts)) {
    const entries = filterOverlays(layer, new Set([key]));
    assert.equal(entries.length, count);
    entries.forEach((entry, i) => {
      assert.equal(entry.row, layer[key][i]);
      const fields = ecologyFields(entry);
      assert.ok(fields.length >= 5 && fields.every(([, value]) => value != null));
      assert.equal(Object.fromEntries(fields)["Source ID"], entry.row.id);
    });
  }
  for (const [access, count] of [["vehicle", 34], ["foot", 21]]) {
    const entries = filterOverlays(layer, enabled, access);
    assert.equal(entries.length, 80 + count);
    assert.ok(entries.every(({ key, row }) => key !== "chokepoints" || row.vehicle === (access === "vehicle")));
  }
});
