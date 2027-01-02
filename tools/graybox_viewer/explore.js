import { triangleCuts } from "./preview.js";

const clamp = (x, min, max) => Math.max(min, Math.min(x, max));

export function toggleView(view) {
  if (view === "orbit") return view;
  return view === "walk" ? "chase" : "walk";
}

export function exploreKey(event, focus, modalOpen) {
  if (modalOpen || event.isComposing || event.altKey || event.metaKey || event.ctrlKey ||
      focus?.isContentEditable || ["INPUT", "SELECT", "TEXTAREA"].includes(focus?.tagName)) return null;
  const key = event.key.toLowerCase();
  return ["v", "c", "w", "a", "s", "d", "shift"].includes(key) ? key : null;
}

// East and north in metres. Yaw increases clockwise from north.
// A landmark or inspector target can be inside a proxy. Back up toward
// the orbit camera to find a clear starting point before walking.
export function spawn(x, n, yaw, buildings) {
  for (let back = 0; back <= 100; back += 2) {
    const east = x - Math.sin(yaw) * back, north = n - Math.cos(yaw) * back;
    const blocked = buildings.some(({ obb_xy, yaw_deg, length_m, width_m }) => {
      const dx = east - obb_xy[0], dn = north - obb_xy[1];
      const angle = yaw_deg * Math.PI / 180, c = Math.cos(angle), s = Math.sin(angle);
      return Math.abs(dx * c + dn * s) < length_m / 2 + 2 &&
        Math.abs(dn * c - dx * s) < width_m / 2 + 2;
    });
    if (!blocked) return { x: east, n: north, yaw };
  }
  return { x, n, yaw };
}

export function look(player, dx, dy) {
  player.yaw += dx * 0.0025;
  player.pitch = clamp(player.pitch - dy * 0.0025, -1.35, 1.35);
}

export function move(player, keys, seconds, grid, height) {
  const forward = Number(keys.has("w")) - Number(keys.has("s"));
  const right = Number(keys.has("d")) - Number(keys.has("a"));
  player.crouched = keys.has("c");
  const speed = player.crouched ? 1.4 : keys.has("shift") ? 6 : 3;
  const step = speed * seconds / Math.max(1, Math.hypot(forward, right));
  const sin = Math.sin(player.yaw), cos = Math.cos(player.yaw);
  const edge = grid.getX(Math.sqrt(grid.count) - 1);
  player.x = clamp(player.x + (forward * sin + right * cos) * step, -edge, edge);
  player.n = clamp(player.n + (forward * cos - right * sin) * step, -edge, edge);
  player.ground = height(player.x, player.n);
}

export function cameraPose(player, view, grid, height) {
  const { x, n, ground, yaw, pitch, crouched } = player;
  const eye = ground + (crouched ? 1.08 : 1.68);
  if (view === "walk") return { x, n, y: eye, yaw, pitch };

  const back = 3.4 * Math.cos(pitch);
  const dx = 0.6 * Math.cos(yaw) - back * Math.sin(yaw);
  const dn = -0.6 * Math.sin(yaw) - back * Math.cos(yaw);
  const dy = 0.18 - 3.4 * Math.sin(pitch);
  // Stop the boom at the first clearance crossing, even if the far end
  // clears the terrain again. The small near plane fits inside this margin.
  const margin = 0.35;
  let t = 0, gap = eye - ground - margin;
  for (const end of triangleCuts(grid, x, n, dx, dn)) {
    const next = eye + end * dy - height(x + end * dx, n + end * dn) - margin;
    if (next < 0) {
      t += (end - t) * gap / (gap - next);
      break;
    }
    t = end;
    gap = next;
  }
  return { x: x + t * dx, n: n + t * dn, y: eye + t * dy, yaw, pitch };
}
