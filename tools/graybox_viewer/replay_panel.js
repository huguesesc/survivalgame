import { createReplay, parseTrace } from "./replay.js";

const markerColors = { Encounter: "#ff986e", Vehicle: "#76ccff", Shelter: "#f7de72" };
const el = id => document.getElementById(id);
const pad = n => String(Math.floor(n)).padStart(2, "0");
const stamp = time => pad(time / 60) + ":" + pad(time % 60);

export function mountReplay() {
  let replay, trace, map, last, request, loadId = 0;
  const panel = el("replay");
  const slider = el("timeline");
  const event = el("event");
  const run = el("run");
  const picker = el("trace");
  for (const [type, color] of Object.entries(markerColors)) {
    const key = document.createElement("span");
    key.style.setProperty("--key", color);
    key.textContent = type;
    el("events").append(key);
  }

  function render() {
    const frame = replay.sample();
    slider.value = frame.t_s / 60;
    el("elapsed").value = stamp(frame.t_s);
    slider.setAttribute("aria-valuetext", stamp(frame.t_s));
    run.textContent = replay.playing ? "Pause" : "Play";
    for (const key of ["hunger", "thirst", "fatigue", "wetness"])
      el(key).textContent = (frame[key] * 100).toFixed(1) + "%";
    el("mode").textContent = frame.mode;
    el("body").textContent = frame.body_c.toFixed(1) + " °C";
    el("load").textContent = (frame.carried_g / 1000).toFixed(3) + " kg";
    el("ammo").textContent = frame.ammo;
    map?.moveMarker(frame);
  }
  function tick(now) {
    replay.tick((now - last) / 1000);
    last = now;
    render();
    if (replay.playing) request = requestAnimationFrame(tick);
  }
  function pause() {
    cancelAnimationFrame(request);
    replay?.pause();
    run.textContent = "Play";
  }
  run.onclick = () => {
    if (replay.playing) return pause();
    replay.play();
    last = performance.now();
    tick(last);
  };
  el("speed").onchange = () => replay.setSpeed(Number(el("speed").value));
  function scrub(time) {
    replay.seek(time);
    last = performance.now();
    if (!replay.playing) pause();
    render();
  }
  slider.oninput = () => scrub(slider.valueAsNumber * 60);
  event.onchange = () => {
    if (!event.value) return;
    const marker = trace.markers[Number(event.value)];
    pause();
    scrub(marker.t);
    map?.focusEvent(marker);
    event.value = "";
  };
  el("route").onclick = () => map?.frameRoute();

  async function load(file) {
    const id = ++loadId;
    try {
      if (file?.size > 2 * 1024 * 1024) throw Error("Trace exceeds 2 MiB.");
      const data = file ? JSON.parse(await file.text()) : await fetch("/api/trace").then(response => {
        if (!response.ok) throw Error("Sample unavailable.");
        return response.json();
      });
      if (id !== loadId) return;
      const parsed = parseTrace(data);
      pause();
      trace = parsed;
      replay = createReplay(trace);
      replay.setSpeed(Number(el("speed").value));
      el("source").textContent = file ? "Local trace" : "Gémenos · Sample trace";
      event.replaceChildren(new Option("Jump to event…", ""));
      trace.markers.forEach(({ type, t }, i) => event.add(new Option(stamp(t) + " · " + type, i)));
      event.disabled = !trace.markers.length;
      el("transport").disabled = false;
      map?.setRoute(trace, markerColors);
      if (!panel.hidden) map?.frameRoute();
      render();
    } catch (error) {
      if (id === loadId) el("source").textContent = "Cannot load trace. " +
        (error instanceof SyntaxError || error instanceof TypeError ? "Check JSON format." : error.message);
    }
  }
  el("sample").onclick = () => load();
  el("open-trace").onclick = () => picker.click();
  picker.onchange = () => {
    if (picker.files.length) load(picker.files[0]);
    picker.value = "";
  };
  function show(active) {
    panel.hidden = !active;
    el("environment").hidden = active;
    el("light-tab").setAttribute("aria-pressed", String(!active));
    el("replay-tab").setAttribute("aria-pressed", String(active));
    map?.showRoute(active);
    if (!active) pause();
    else if (trace) map?.frameRoute();
  }
  el("light-tab").onclick = () => show(false);
  el("replay-tab").onclick = () => show(true);
  load();
  return scene => {
    map = scene;
    if (trace) {
      map.setRoute(trace, markerColors);
      render();
    }
    show(!panel.hidden);
  };
}
