import * as THREE from "three";
import { OrbitControls } from "three/addons/controls/OrbitControls.js";
import { GLTFLoader } from "three/addons/loaders/GLTFLoader.js";
import { overlays, surfaces } from "./ecology_layer.js";
import { navigation } from "./navigation.js";
import { palette } from "./inspector.js";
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
  const day = new THREE.Color(), dusk = new THREE.Color(0xf8aa79);
  return value => {
    sun.position.set(...value.direction);
    moon.position.copy(sun.position).negate();
    sun.color.setRGB(...value.sunRGB);
    sky.color.setRGB(...value.skyRGB);
    sun.intensity = value.sunlight;
    moon.intensity = value.moonlight;
    sky.intensity = value.diffuse;
    scene.background.setHex(0x0b162c).lerp(day.setHex(value.sky), value.ambient)
      .lerp(dusk, value.twilight * 0.54);
    scene.fog.color.copy(scene.background);
    scene.fog.density = value.density;
  };
}

function makeAvatar() {
  const avatar = new THREE.Group();
  function part(shape, color, y, z = 0) {
    const mesh = new THREE.Mesh(shape, new THREE.MeshStandardMaterial({ color }));
    mesh.position.set(0, y, z);
    avatar.add(mesh);
  }
  part(new THREE.CapsuleGeometry(0.27, 0.87, 8, 16), 0x385758, 0.705);
  part(new THREE.SphereGeometry(0.205, 20, 16), 0xe0c4a1, 1.58);
  part(new THREE.SphereGeometry(0.218, 20, 12, 0, 2 * Math.PI, 0, 1.45), 0x29434a, 1.58);
  part(new THREE.BoxGeometry(0.32, 0.035, 0.18), 0x29434a, 1.61, -0.19);
  part(new THREE.BoxGeometry(0.43, 0.56, 0.23), 0xb96d40, 0.98, 0.29);
  part(new THREE.BoxGeometry(0.35, 0.065, 0.025), 0xffcf81, 1.07, 0.41);
  part(new THREE.BoxGeometry(0.33, 0.2, 0.08), 0x975030, 0.86, 0.425);
  avatar.visible = false;
  return avatar;
}

function buildingColours(boxes, buildings) {
  const original = boxes.geometry.attributes.color;
  const coded = original.clone(), color = new THREE.Color();
  buildings.forEach(({ kit }, i) => {
    color.set(palette[kit.archetype]);
    for (let v = 0; v < 8; v++) coded.setXYZ(i * 8 + v, color.r, color.g, color.b);
  });
  return enabled => boxes.geometry.setAttribute("color", enabled ? coded : original);
}

// Map the NW-first grid onto the actual GLB triangles without resampling the 4 m cells.
function acousticMaterial(terrain, grid) {
  const { width, height, rows, materials, origin_nw_m: [west, north], cell_m: cell } = grid;
  const colors = {};
  for (const [code, key] of Object.entries(materials)) {
    const rgb = parseInt(surfaces[key].color.slice(1), 16);
    colors[code] = [rgb >> 16, (rgb >> 8) & 255, rgb & 255, 255];
  }
  const pixels = new Uint8Array(width * height * 4);
  let offset = 0;
  for (const row of rows) {
    for (const code of row) {
      pixels.set(colors[code], offset);
      offset += 4;
    }
  }
  const map = new THREE.DataTexture(pixels, width, height);
  map.colorSpace = THREE.SRGBColorSpace;
  map.needsUpdate = true;
  const vertices = terrain.geometry.attributes.position;
  const uv = new THREE.BufferAttribute(new Float32Array(vertices.count * 2), 2);
  for (let i = 0; i < vertices.count; i++) {
    uv.setXY(i, (vertices.getX(i) - west) / (width * cell), (vertices.getZ(i) + north) / (height * cell));
  }
  terrain.geometry.setAttribute("uv", uv);
  return new THREE.MeshBasicMaterial({ map, fog: false });
}

// Project buttons from terrain anchors like the landmark labels. Keep an independent
// layer so switching off landmarks never hides ecology picks.
function setupSites(root, height) {
  let pins = [];
  const projected = new THREE.Vector3();
  return {
    setSites(entries, inspect) {
      root.replaceChildren();
      pins = entries.map(entry => {
        const { key, row } = entry;
        const button = document.createElement("button");
        button.className = "site " + key;
        button.title = overlays[key] + " · " + row.id;
        button.setAttribute("aria-label", button.title);
        button.append(document.querySelector("#ecology ." + key + " svg").cloneNode(true));
        button.onclick = () => inspect(entry);
        root.append(button);
        const [x, n] = row.xy;
        return { entry, button, point: new THREE.Vector3(x, height(x, n), -n) };
      });
    },
    selectSite(selected) {
      for (const { entry, button } of pins) button.setAttribute("aria-pressed", String(entry === selected));
    },
    draw(camera, orbiting, distance) {
      root.hidden = !orbiting;
      if (!orbiting) return;
      root.classList.toggle("distant", distance > 1200);
      for (const { point, button } of pins) {
        projected.copy(point).project(camera);
        button.hidden = Math.max(Math.abs(projected.x), Math.abs(projected.y), Math.abs(projected.z)) > 1;
        if (button.hidden) continue;
        button.style.left = (1 + projected.x) * 50 + "%";
        button.style.top = (1 - projected.y) * 50 + "%";
      }
    },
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

  const originalTerrain = terrain.material;
  let surfaceMaterial;
  const sites = setupSites(document.getElementById("ecology-markers"), height);
  const paint = buildingColours(boxes, buildings);
  const avatar = makeAvatar();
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
  scene.add(avatar, ...Object.values(layers));
  const outline = new THREE.LineSegments(new THREE.EdgesGeometry(new THREE.BoxGeometry()),
    new THREE.LineBasicMaterial({ color: 0x53ffdc, depthTest: false, fog: false }));
  outline.visible = false;
  outline.renderOrder = 1;
  model.add(outline);

  const center = new THREE.Vector3(-415, height(-415, -321), 321);
  const offset = new THREE.Vector3(-1800, 2480, 2550);
  controls.target.copy(center);
  camera.position.copy(center).add(offset);
  controls.update();

  let flight = null;
  let showPlaces = true;
  let selectedPlace = null;
  let navigating = false;
  let pending = false;
  function redraw() {
    if (!pending) requestAnimationFrame(frame);
    pending = true;
  }
  const explorer = navigation({
    canvas, camera, controls, avatar, grid, height, buildings, redraw, sampleSurfaceAt: data.sampleSurfaceAt,
    cancelFlight() { navigating = false; flight = null; },
  });
  function fly(target, delta) {
    explorer.orbit();
    navigating = false;
    flight = {
      start: performance.now(), from: controls.target.clone(), eye: camera.position.clone(),
      target: target.clone(), end: target.clone().add(delta),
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
    explorer.update(now);
    markers.hidden = !controls.enabled || !showPlaces;
    renderer.render(scene, camera);
    labels(camera, selectedPlace, controls.getDistance());
    sites.draw(camera, controls.enabled, controls.getDistance());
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
      if (document.pointerLockElement || !down || !model.visible || event.pointerId !== down.pointerId ||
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

  const route = new THREE.Group();
  route.visible = false;
  scene.add(route);
  let cursor, routeBounds;
  function setRoute({ frames, markers }, colors) {
    route.traverse(child => {
      child.geometry?.dispose();
      child.material?.dispose();
    });
    route.clear();
    const path = frames.map(f => [f.x, f.y]);
    const line = overlay([path], grid, height, 0x34ffe4, 1.5);
    // Draw these review annotations above roofs, including indoor stops.
    Object.assign(line.material, { depthTest: false, depthWrite: false, fog: false });
    line.renderOrder = 2;
    route.add(line);
    routeBounds = new THREE.Box3().setFromObject(line);
    function points(positions, color, size, order) {
      const geometry = new THREE.BufferGeometry().setFromPoints(positions);
      const mesh = new THREE.Points(geometry, new THREE.PointsMaterial({
        color, size, sizeAttenuation: false, depthTest: false, depthWrite: false, fog: false,
      }));
      mesh.renderOrder = order;
      return mesh;
    }
    for (const [type, color] of Object.entries(colors)) {
      const positions = markers.filter(m => m.type === type)
        .map(m => new THREE.Vector3(m.x, height(m.x, m.y) + 1.5, -m.y));
      if (positions.length) route.add(points(positions, 0x13262a, 13, 3), points(positions, color, 9, 4));
    }
    cursor = new THREE.Group();
    cursor.add(points([new THREE.Vector3()], 0x13262a, 18, 5),
      points([new THREE.Vector3()], 0xffffff, 12, 6));
    route.add(cursor);
  }

  return {
    onPick, jump, setRoute,
    selectSite: sites.selectSite,
    setSites(entries, inspect) { sites.setSites(entries, inspect); redraw(); },
    acoustic(enabled) {
      if (enabled) surfaceMaterial ??= acousticMaterial(terrain, data.ecology.surface_grid);
      terrain.material = enabled ? surfaceMaterial : originalTerrain;
      redraw();
    },
    get orbiting() { return controls.enabled; },
    showRoute(active) { route.visible = active; redraw(); },
    moveMarker({ x, y }) {
      cursor.position.set(x, height(x, y) + 1.5, -y);
      if (route.visible) redraw();
    },
    frameRoute() {
      const size = routeBounds.getSize(new THREE.Vector3());
      const width = canvas.clientWidth - (window.innerWidth > 1000 ? 620 : 0);
      const aspect = Math.max(0.35, width / canvas.clientHeight);
      const distance = 1.26 * Math.max(size.x / aspect, size.z + size.y, 100);
      fly(routeBounds.getCenter(new THREE.Vector3()), new THREE.Vector3(0, distance, distance * 0.28));
    },
    focusEvent({ x, y }) {
      fly(new THREE.Vector3(x, height(x, y), -y), new THREE.Vector3(0, 105, 65));
    },
    colours(enabled) { paint(enabled); redraw(); },
    clearHighlight() { outline.visible = false; redraw(); },
    overview() { selectedPlace = null; fly(center, offset); },
    layer(id, visible) {
      if (id === "places") showPlaces = visible;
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
