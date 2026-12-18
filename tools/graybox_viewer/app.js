import { mountInventory } from "./inventory_hud.js";
import { advance, signals } from "./preview.js";

const el = id => document.getElementById(id);
const urls = {
  model: "/data/gemenos_pilot/preview.glb",
  manifest: "/data/gemenos_pilot/manifest.json",
  roads: "/data/gemenos_pilot/roads_trails.json",
  water: "/data/gemenos_pilot/waterways.json",
  buildings: "/data/gemenos_pilot/buildings.json",
  landmarks: "/data/gemenos_pilot/landmarks.geojson",
};

function setupClock() {
  let minutes = el("time").valueAsNumber;
  let playing = false;
  let last = performance.now();
  let illuminate;

  function update() {
    const value = signals(minutes, el("weather").value);
    const pad = n => String(Math.floor(n)).padStart(2, "0");
    const time = pad(minutes / 60) + ":" + pad(minutes % 60);
    el("clock").value = time;
    el("time").setAttribute("aria-valuetext", time);
    el("light").textContent = (value.ambient * 100).toFixed(1) + "%";
    el("visibility").textContent = value.visibility.toFixed(2) + "×";
    el("masking").textContent = value.masking + " dB";
    illuminate?.(value);
  }
  function tick() {
    const now = performance.now();
    minutes = advance(minutes, now - last, Number(el("cycle").value));
    last = now;
    el("time").value = Math.floor(minutes);
    update();
  }
  let timer;
  el("play").onclick = () => {
    if (playing) {
      clearInterval(timer);
      tick();
    } else {
      last = performance.now();
      timer = setInterval(tick, 100);
    }
    playing = !playing;
    el("play").textContent = playing ? "Pause" : "Play";
  };
  el("time").oninput = () => {
    minutes = el("time").valueAsNumber;
    last = performance.now();
    update();
  };
  el("weather").onchange = update;
  update();
  return callback => { illuminate = callback; update(); };
}

function setupInspector(buildings, map) {
  const template = el("template");
  for (const id of [...new Set(buildings.map(b => b.template_id))].sort()) {
    template.add(new Option(id, id));
  }
  let matches = buildings;
  let current = -1;
  function show(building, fly) {
    if (template.value && building.template_id !== template.value) {
      template.value = "";
      matches = buildings;
    }
    current = matches.indexOf(building);
    el("result").value = `${current + 1} / ${matches.length}`;
    const fields = [
      ["OSM ID", building.id],
      ["Template ID", building.template_id],
      ["OBB length", building.length_m.toFixed(2) + " m"],
      ["OBB width", building.width_m.toFixed(2) + " m"],
      ["OBB yaw", building.yaw_deg.toFixed(2) + "°"],
      ["Floors", building.floors + (building.levels_estimated ? " est." : " tagged")],
      ["Height", building.height_m + " m" + (building.height_estimated ? " est." : " tagged")],
      ["Variation ID", building.variation_id],
    ];
    const metadata = el("metadata");
    metadata.replaceChildren();
    for (const [label, value] of fields) {
      const term = document.createElement("dt"), detail = document.createElement("dd");
      term.textContent = label;
      detail.textContent = value;
      metadata.append(term, detail);
    }
    el("model").checked = true;
    map.layer("model", true);
    map.highlight(building, fly);
    metadata.closest("aside").scrollTop = metadata.closest("aside").scrollHeight;
  }
  template.onchange = () => {
    matches = template.value ? buildings.filter(b => b.template_id === template.value) : buildings;
    show(matches[0], true);
  };
  el("prev").onclick = () => show(matches[current <= 0 ? matches.length - 1 : current - 1], true);
  el("next").onclick = () => show(matches[(current + 1) % matches.length], true);
  map.onPick(index => show(buildings[index], false));
}

async function start() {
  mountInventory();
  const connectClock = setupClock();
  // Local HUD and readouts stay available if CDN modules or WebGL are unavailable.
  const scene = await import("./scene.js").catch(error => {
    throw Error("Three.js unavailable. Check access to cdn.jsdelivr.net and reload.", { cause: error });
  });
  const data = {};
  await Promise.all(Object.entries(urls).map(async ([key, url]) => {
    if (key === "model") {
      data.model = await scene.loadModel(url);
      return;
    }
    const response = await fetch(url);
    if (!response.ok) throw Error(`${url} · HTTP ${response.status}`);
    data[key] = await response.json();
  }));
  const places = data.landmarks.features.map(feature => feature.properties);
  const map = scene.createMap(el("world"), el("markers"), data, places);
  setupInspector(data.buildings, map);
  connectClock(map.illuminate);
  const jump = el("jump");
  for (const place of places.slice().sort((a, b) => a.name.localeCompare(b.name, "fr"))) {
    const duplicate = places.some(p => p !== place && p.name === place.name);
    jump.add(new Option(duplicate ? place.name + " · " + place.id : place.name, place.id));
  }
  jump.onchange = () => {
    const place = places.find(p => p.id === jump.value);
    if (place) map.jump(place);
    jump.value = "";
  };
  el("home").onclick = map.overview;
  for (const input of document.querySelectorAll("#layers input")) {
    input.onchange = () => map.layer(input.id, input.checked);
    input.onchange();
  }
  el("status").hidden = true;
  el("home").disabled = el("map-tools").disabled = false;
}

start().catch(error => {
  console.error(error);
  el("status").textContent = "Map unavailable. " + error.message;
});
