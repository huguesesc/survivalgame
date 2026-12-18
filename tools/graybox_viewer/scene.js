import * as THREE from "three";
import { OrbitControls } from "three/addons/controls/OrbitControls.js";
import { GLTFLoader } from "three/addons/loaders/GLTFLoader.js";
import { drape, surfaceHeight } from "./preview.js";

export async function loadModel(url) {
  return (await new GLTFLoader().loadAsync(url)).scene;
}

function overlay(paths, grid, height, color, lift) {
  const geometry = new THREE.BufferGeometry();
  geometry.setAttribute("position", new THREE.Float32BufferAttribute(drape(paths, grid, height, lift), 3));
  return new THREE.LineSegments(geometry, new THREE.LineBasicMaterial({ color }));
}

function corePath({ center_2154: [x, y], core }) {
  const [west, south, east, north] = core.bbox_2154;
  return [[west - x, north - y], [east - x, north - y], [east - x, south - y],
    [west - x, south - y], [west - x, north - y]];
}

function setupLighting(scene) {
  const sky = new THREE.HemisphereLight(0xfffdf3, 0x8795a0);
  const sun = new THREE.DirectionalLight(0xffedcd);
  const moon = new THREE.DirectionalLight(0x9dc0ff);
  scene.add(sky, sun, moon);
  scene.background = new THREE.Color();
  scene.fog = new THREE.FogExp2();
  const day = new THREE.Color();
  return ({ sky: color, density, ambient, phase, elevation, visibility }) => {
    const daylight = Math.max(0, Math.sin(elevation));
    const darkness = Math.max(0, -Math.sin(elevation));
    sun.position.set(Math.sin(phase), Math.sin(elevation), 0.48);
    moon.position.copy(sun.position).negate();
    sun.intensity = daylight * visibility * 2.45;
    moon.intensity = darkness * visibility * 0.32;
    sky.intensity = 0.09 + ambient * (0.8 + visibility * 0.5);
    scene.background.setHex(0x0b162c).lerp(day.setHex(color), ambient);
    scene.fog.color.copy(scene.background);
    scene.fog.density = density;
  };
}

function setupLabels(root, places, priority, height, jump) {
  const entries = places.map(place => {
    const button = document.createElement("button");
    button.className = "marker";
    button.textContent = place.name;
    button.title = place.id;
    button.onclick = () => jump(place);
    root.append(button);
    const [x, n] = place.xy;
    return { place, button, point: new THREE.Vector3(x, height(x, n) + 7, -n) };
  });
  // Resolve overlapping village labels in compiler map-label order, selected place first.
  const rank = id => priority.includes(id) ? priority.indexOf(id) : priority.length;
  entries.sort((a, b) => rank(a.place.id) - rank(b.place.id));
  for (const entry of entries) entry.width = entry.button.offsetWidth;
  const projected = new THREE.Vector3();
  return (camera, selected, distance) => {
    if (root.hidden) return;
    const width = root.clientWidth, height = root.clientHeight;
    const shown = [];
    const focused = entries.find(entry => entry.place === selected);
    for (const entry of focused ? [focused, ...entries.filter(e => e !== focused)] : entries) {
      const { button, point, place } = entry;
      button.hidden = true;
      if (distance > 1200 && entry !== focused && !priority.includes(place.id)) continue;
      projected.copy(point).project(camera);
      const x = (1 + projected.x) * width / 2, y = (1 - projected.y) * height / 2;
      if (Math.abs(projected.z) > 1 || y < 46 || y > height ||
          x < entry.width / 2 || x > width - entry.width / 2) continue;
      if (shown.some(s => Math.abs(x - s.x) < (s.width + entry.width) / 2 + 8 &&
                          Math.abs(y - s.y) < 44)) continue;
      shown.push({ x, y, width: entry.width });
      button.hidden = false;
      button.style.left = x + "px";
      button.style.top = y + "px";
    }
  };
}

export function createMap(canvas, markers, data, places) {
  const { model, buildings, manifest } = data;
  const terrain = model.getObjectByName("Terrain");
  const boxes = model.getObjectByName("Buildings");
  const grid = terrain.geometry.attributes.position;
  // render.py emits eight vertices and twelve consecutive triangles per JSON row.
  if (boxes.geometry.index.count !== buildings.length * 36 ||
      boxes.geometry.attributes.position.count !== buildings.length * 8) {
    throw Error("The building mesh and metadata do not match.");
  }
  const height = surfaceHeight(grid);
  terrain.geometry.computeVertexNormals();
  for (const mesh of [terrain, boxes]) {
    // The compiler writes palette bytes directly from sRGB hex values.
    const colors = mesh.geometry.attributes.color;
    const color = new THREE.Color();
    for (let i = 0; i < colors.count; ++i) {
      color.fromBufferAttribute(colors, i).convertSRGBToLinear();
      colors.setXYZ(i, color.r, color.g, color.b);
    }
    mesh.material = new THREE.MeshStandardMaterial({ vertexColors: true, flatShading: mesh === boxes });
  }

  const renderer = new THREE.WebGLRenderer({ canvas, antialias: true });
  renderer.setPixelRatio(Math.min(window.devicePixelRatio, 1.5));
  const scene = new THREE.Scene();
  const camera = new THREE.PerspectiveCamera(48, 1, 0.5, 20000);
  const controls = new OrbitControls(camera, canvas);
  controls.minDistance = 12;
  controls.maxDistance = 9500;
  controls.maxPolarAngle = Math.PI * 0.48;
  controls.screenSpacePanning = false;
  const lighting = setupLighting(scene);
  const paths = rows => rows.map(row => row.geometry.coordinates);
  const layers = {
    model,
    roads: overlay(paths(data.roads), grid, height, 0xffe19a, 0.55),
    water: overlay(paths(data.water), grid, height, 0x32baff, 0.8),
    core: overlay([corePath(manifest.aoi)], grid, height, 0xff7954, 2),
  };
  scene.add(...Object.values(layers));
  const outline = new THREE.LineSegments(new THREE.EdgesGeometry(new THREE.BoxGeometry()),
    new THREE.LineBasicMaterial({ color: 0x53ffdc, depthTest: false, fog: false }));
  outline.visible = false;
  outline.renderOrder = 1;
  model.add(outline);

  const center = new THREE.Vector3(-250, height(-250, 0), 0);
  const offset = new THREE.Vector3(-1800, 2480, 2550);
  controls.target.copy(center);
  camera.position.copy(center).add(offset);
  controls.update();

  let flight = null;
  let selectedPlace = null;
  let navigating = false;
  let pending = false;
  function redraw() {
    if (!pending) requestAnimationFrame(frame);
    pending = true;
  }
  function fly(target, delta) {
    navigating = false;
    flight = {
      start: performance.now(), from: controls.target.clone(), eye: camera.position.clone(),
      target, end: target.clone().add(delta),
    };
    redraw();
  }
  function jump(place) {
    selectedPlace = place;
    const [x, n] = place.xy;
    fly(new THREE.Vector3(x, height(x, n), -n), new THREE.Vector3(-110, 310, 235));
  }
  const labels = setupLabels(markers, places, manifest.map_labels, height, jump);
  function frame(now) {
    pending = false;
    if (flight) {
      const t = THREE.MathUtils.clamp((now - flight.start) / 950, 0, 1);
      const smooth = t * t * (3 - 2 * t);
      controls.target.lerpVectors(flight.from, flight.target, smooth);
      camera.position.lerpVectors(flight.eye, flight.end, smooth);
      controls.update();
      if (t === 1) flight = null;
      else redraw();
    }
    if (navigating) {
      // Ground the pivot after horizontal panning so the next zoom follows the relief.
      const pivot = controls.target;
      const ground = height(pivot.x, -pivot.z);
      camera.position.y += ground - pivot.y;
      pivot.y = ground;
      const floor = height(camera.position.x, -camera.position.z) + 2;
      if (camera.position.y < floor) {
        camera.position.y = floor;
        controls.update();
      }
    }
    renderer.render(scene, camera);
    labels(camera, selectedPlace, controls.getDistance());
  }
  controls.addEventListener("change", redraw);
  controls.addEventListener("start", () => { flight = null; navigating = true; });
  new ResizeObserver(() => {
    const { clientWidth: width, clientHeight: height } = canvas;
    if (!width || !height) return;
    renderer.setSize(width, height, false);
    camera.aspect = width / height;
    camera.updateProjectionMatrix();
    redraw();
  }).observe(canvas);

  function onPick(select) {
    const ray = new THREE.Raycaster();
    let down;
    canvas.addEventListener("pointerdown", event => {
      down = event.isPrimary && event.button === 0 ? event : null;
    });
    canvas.addEventListener("pointerup", event => {
      if (!down || !model.visible || event.pointerId !== down.pointerId ||
          Math.hypot(event.clientX - down.clientX, event.clientY - down.clientY) > 5) return;
      const rect = canvas.getBoundingClientRect();
      ray.setFromCamera(new THREE.Vector2(
        (event.clientX - rect.left) / rect.width * 2 - 1,
        1 - (event.clientY - rect.top) / rect.height * 2,
      ), camera);
      const [hit] = ray.intersectObjects([terrain, boxes], false);
      if (hit?.object === boxes) select(Math.floor(hit.faceIndex / 12));
    });
  }

  return {
    onPick, jump,
    overview() { selectedPlace = null; fly(center, offset); },
    layer(id, visible) {
      if (id === "places") markers.hidden = !visible;
      else layers[id].visible = visible;
      redraw();
    },
    illuminate(value) { lighting(value); redraw(); },
    highlight(building, focus) {
      const { obb_xy: [x, n], height_m: h, length_m: length, width_m: width, yaw_deg } = building;
      outline.position.set(x, height(x, n) + h / 2, -n);
      outline.rotation.y = THREE.MathUtils.degToRad(yaw_deg);
      outline.scale.set(length, h, width);
      outline.visible = true;
      selectedPlace = null;
      if (focus) {
        const distance = Math.max(24, length * 1.65, h * 2);
        fly(outline.position, new THREE.Vector3(-0.5, 1, 0.8).multiplyScalar(distance));
      }
      redraw();
    },
  };
}
