import assert from "node:assert/strict";
import { createInventory, isInventoryShortcut } from "../inventory_hud.js";
import { signals, advance, surfaceHeight, drape } from "../preview.js";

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
