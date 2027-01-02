import { surfaceLabel, surfaces } from "./ecology_layer.js";
import { spawn, exploreKey, look, move, cameraPose, toggleView } from "./explore.js";

export function navigation({ canvas, camera, controls, avatar, grid, height, buildings, sampleSurfaceAt, redraw, cancelFlight }) {
  const views = document.getElementById("views");
  const hint = document.getElementById("hint");
  const orbitHint = hint.textContent;
  const lock = document.getElementById("lock");
  const inventory = document.getElementById("inventory");
  const ground = document.getElementById("ground");
  const surface = document.getElementById("surface");
  let material;
  const keys = new Set();
  const player = {};
  let view = "orbit", drag = null, last = 0;
  const locked = () => document.pointerLockElement === canvas;

  function reset() {
    keys.clear();
    drag = null;
    if (locked()) document.exitPointerLock();
    redraw();
  }
  function guide() {
    hint.textContent = view === "orbit" ? orbitHint :
      "WASD move · Shift sprint · C crouch · V view · " + (locked() ? "Esc release" : "Drag to look");
    lock.hidden = view === "orbit" || locked() || !canvas.requestPointerLock;
  }
  function setView(next) {
    if (view === next) return;
    cancelFlight();
    if (view === "orbit") {
      const { x, z } = controls.target;
      const yaw = Math.atan2(x - camera.position.x, camera.position.z - z);
      Object.assign(player, spawn(x, -z, yaw, buildings), { pitch: -0.12 });
      move(player, keys, 0, grid, height);
      last = performance.now();
    }
    view = next;
    controls.enabled = view === "orbit";
    ground.hidden = controls.enabled;
    avatar.visible = view === "chase";
    camera.near = controls.enabled ? 0.5 : 0.045;
    camera.fov = controls.enabled ? 48 : 68;
    camera.updateProjectionMatrix();
    if (controls.enabled) {
      reset();
      controls.target.set(player.x, player.ground, -player.n);
      camera.position.set(player.x - 32 * Math.sin(player.yaw), player.ground + 42,
        -player.n + 32 * Math.cos(player.yaw));
      controls.update();
    } else {
      canvas.focus({ preventScroll: true });
    }
    for (const button of views.children) button.setAttribute("aria-pressed", String(button.value === view));
    guide();
    redraw();
  }
  for (const button of views.children) button.onclick = () => {
    setView(button.value);
    if (!controls.enabled) canvas.focus({ preventScroll: true });
  };
  views.disabled = false;

  document.addEventListener("keydown", event => {
    if (controls.enabled) return;
    const key = exploreKey(event, document.activeElement, inventory.open);
    if (!key) return;
    event.preventDefault();
    if (event.repeat) return;
    if (key === "v") setView(toggleView(view));
    else {
      if (!keys.size) last = performance.now();
      keys.add(key);
      redraw();
    }
  });
  document.addEventListener("keyup", event => {
    if (keys.delete(event.key.toLowerCase())) redraw();
  });
  window.addEventListener("blur", reset);
  document.addEventListener("focusin", event => { if (event.target !== canvas) reset(); });
  document.addEventListener("visibilitychange", () => { if (document.hidden) reset(); });
  lock.onclick = async () => {
    canvas.focus({ preventScroll: true });
    try { await canvas.requestPointerLock(); }
    catch { hint.textContent = "Mouse lock unavailable · Drag to look · V view"; }
  };
  document.addEventListener("pointerlockerror", () => {
    if (!controls.enabled) hint.textContent = "Mouse lock unavailable · Drag to look · V view";
  });
  document.addEventListener("pointerlockchange", () => {
    if (locked() && (controls.enabled || inventory.open)) reset();
    drag = null;
    keys.clear();
    guide();
    redraw();
  });
  document.addEventListener("mousemove", event => {
    if (!locked() || controls.enabled) return;
    look(player, event.movementX, event.movementY);
    redraw();
  });
  canvas.addEventListener("pointerdown", event => {
    if (controls.enabled || locked() || event.button !== 0 || !event.isPrimary) return;
    canvas.focus({ preventScroll: true });
    canvas.setPointerCapture(event.pointerId);
    drag = event;
  });
  canvas.addEventListener("pointermove", event => {
    if (event.pointerId !== drag?.pointerId) return;
    look(player, event.clientX - drag.clientX, event.clientY - drag.clientY);
    drag = event;
    redraw();
  });
  canvas.addEventListener("lostpointercapture", () => { drag = null; });

  function update(now) {
    if (controls.enabled) return;
    const seconds = Math.max(0, Math.min(0.1, (now - last) / 1000));
    last = now;
    move(player, keys, seconds, grid, height);
    const next = sampleSurfaceAt(player.x, player.n);
    if (material !== next) {
      material = next;
      surface.value = surfaceLabel(material);
      surface.style.setProperty("--key", surfaces[material].color);
    }
    const pose = cameraPose(player, view, grid, height);
    camera.position.set(pose.x, pose.y, -pose.n);
    camera.rotation.set(pose.pitch, -pose.yaw, 0, "YXZ");
    avatar.position.set(player.x, player.ground, -player.n);
    avatar.rotation.y = -player.yaw;
    avatar.scale.y = player.crouched ? 0.66 : 1;
    if (keys.size) redraw();
  }
  return { update, orbit: () => setView("orbit") };
}
