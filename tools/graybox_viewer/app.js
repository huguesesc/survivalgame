import { decodeSurfaceGrid, ecologyFields, filterOverlays, overlays, surfaceLabel, surfaces } from "./ecology_layer.js";
import { joinBuildings, filterBuildings, fields, palette } from "./inspector.js";
import { mountReplay } from "./replay_panel.js";
import { mountInventory } from "./inventory_hud.js";
import { advance, signals } from "./preview.js";

const el = id => document.getElementById(id);
const urls = {
  model: "/data/gemenos_pilot/preview.glb",
  manifest: "/data/gemenos_pilot/manifest.json",
  roads: "/data/gemenos_pilot/roads_trails.json",
  water: "/data/gemenos_pilot/waterways.json",
  buildings: "/data/gemenos_pilot/buildings.json",
  ecology: "/data/gemenos_pilot/ecology_zones.json",
  templates: "/data/gemenos_pilot/building_templates.json",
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

function showFields(list, pairs) {
  list.replaceChildren();
  for (const [label, value] of pairs) {
    const term = document.createElement("dt"), detail = document.createElement("dd");
    term.textContent = label;
    detail.textContent = value;
    list.append(term, detail);
  }
}

function setupEcology({ ecology, sampleSurfaceAt }, map) {
  const sites = el("sites"), info = el("site-info"), access = el("access");
  const acoustic = el("acoustic");
  for (const [name, { color }] of Object.entries(surfaces)) {
    const label = document.createElement("span");
    label.style.setProperty("--key", color);
    label.textContent = surfaceLabel(name);
    el("surface-key").append(label);
  }
  acoustic.onchange = () => {
    el("surface-key").hidden = !acoustic.checked;
    map.acoustic(acoustic.checked);
  };
  acoustic.onchange();

  let entries = [], selected;
  function inspect(entry, focus = true) {
    selected = entry;
    sites.selectedIndex = entries.indexOf(entry) + 1;
    map.selectSite(entry);
    if (!entry) {
      info.replaceChildren();
      return;
    }
    if (!focus) return;
    const { row } = entry;
    showFields(info, [...ecologyFields(entry), ["Surface", surfaceLabel(sampleSurfaceAt(...row.xy))]]);
    el("ecology").querySelector("details").open = true;
    map.jump(row);
    info.scrollIntoView({ block: "nearest" });
  }
  function refresh() {
    const enabled = new Set(Object.keys(overlays).filter(key => el(key).checked));
    access.hidden = !enabled.has("chokepoints");
    entries = filterOverlays(ecology, enabled, access.value);
    sites.hidden = !entries.length;
    sites.replaceChildren(new Option("Inspect in Orbit…", ""));
    for (const { key, row } of entries) sites.add(new Option(overlays[key] + " · " + row.id));
    map.setSites(entries, inspect);
    inspect(entries.find(e => e.row === selected?.row), false);
  }
  for (const key of Object.keys(overlays)) {
    el(key).closest("label").querySelector("span").textContent = ecology[key].length;
    el(key).onchange = refresh;
  }
  sites.onchange = () => inspect(entries[sites.selectedIndex - 1]);
  access.onchange = refresh;
  refresh();
}

function setupInspector(buildings, map) {
  const archetype = el("template"), search = el("search"), metadata = el("metadata");
  for (const [family, color] of Object.entries(palette)) {
    const label = family.replaceAll("_", " ");
    archetype.add(new Option(label, family));
    const key = document.createElement("span");
    key.textContent = label;
    key.style.setProperty("--key", color);
    el("legend").append(key);
  }
  el("colours").onchange = () => {
    el("legend").hidden = !el("colours").checked;
    map.colours(el("colours").checked);
  };
  let matches = buildings, current = -1;
  function show(building, fly, picked = false) {
    el("prev").disabled = el("next").disabled = !building;
    if (!building) {
      metadata.replaceChildren();
      el("result").value = "No matches";
      map.clearHighlight();
      return;
    }
    if (!matches.includes(building)) {
      search.value = archetype.value = "";
      matches = buildings;
    }
    current = matches.indexOf(building);
    el("result").value = `${current + 1} / ${matches.length}`;
    showFields(metadata, fields(building));
    el("model").checked = true;
    map.layer("model", true);
    map.highlight(building, fly);
    if (picked) el("inspector").scrollIntoView({ block: "nearest" });
  }
  function filter() {
    matches = filterBuildings(buildings, archetype.value, search.value);
    show(matches[0], map.orbiting);
  }
  archetype.onchange = search.oninput = filter;
  search.onkeydown = event => {
    if (event.key === "Enter" && !event.isComposing && matches.length) show(matches[current], true);
  };
  el("prev").onclick = () => show(matches[current <= 0 ? matches.length - 1 : current - 1], true);
  el("next").onclick = () => show(matches[(current + 1) % matches.length], true);
  map.onPick(index => show(buildings[index], false, true));
}

async function start() {
  mountInventory();
  const connectClock = setupClock();
  const connectReplay = mountReplay();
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
  data.sampleSurfaceAt = decodeSurfaceGrid(data.ecology);
  data.buildings = joinBuildings(data.buildings, data.templates);
  const places = data.landmarks.features.map(feature => feature.properties);
  const map = scene.createMap(el("world"), el("markers"), data, places);
  setupInspector(data.buildings, map);
  setupEcology(data, map);
  connectClock(map.illuminate);
  connectReplay(map);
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
