import * as THREE from "three";
import { OrbitControls } from "three/examples/jsm/controls/OrbitControls.js";
import { RoundedBoxGeometry } from "three/examples/jsm/geometries/RoundedBoxGeometry.js";
import { FAILOVER_DELAY, readRun } from "./run.js";

const REPO = "https://github.com/SrinathhSatuluri/trine/blob/main/";
const $ = (id) => document.getElementById(id);
const still = matchMedia("(prefers-reduced-motion: reduce)").matches;

const RULES = [
  ["Saved when the main server has it", "Either backup takes over"],
  ["Saved when two servers have it", "Either backup takes over"],
  ["Saved when two servers have it", "The fullest log takes over"],
];

const PARTS = {
  client: {
    name: "You",
    at: [-4.7, 0, 0],
    size: 1.25,
    title: "What you were told",
    text: "Each outline is an edit you were told is saved. After the crash, every one of them must still exist.",
    file: "src/simulation.cpp",
  },
  primary: {
    name: "Main server",
    at: [-2.1, 0, 0],
    size: 1.6,
    title: "Main server",
    text: "Takes every write, sends it to both backups, and resends whatever they have not confirmed.",
    file: "include/trine/cluster.hpp",
  },
  network: {
    name: "Network",
    at: [0.75, 0, 0],
    title: "Network",
    text: "Loses, delays and reorders messages. One seed fixes all of it, so any crash can be replayed exactly.",
    file: "include/trine/network.hpp",
  },
  backup0: {
    name: "Backup 1",
    at: [3.5, 0, -2.15],
    size: 1.6,
    title: "Backups",
    text: "Each keeps its own copy of the log. A log refuses gaps, so a taller stack always contains the shorter one.",
    file: "include/trine/log.hpp",
  },
  backup1: {
    name: "Backup 2",
    at: [3.5, 0, 2.15],
    size: 1.6,
    title: "Backups",
    text: "Each keeps its own copy of the log. A log refuses gaps, so a taller stack always contains the shorter one.",
    file: "include/trine/log.hpp",
  },
};

const MOST = 9; // Tallest stack that still reads well.
const THICK = 0.2,
  STEP = 0.265,
  BASE = 0.16;
const heightOf = (n) => BASE + (n - 0.5) * STEP;

const clamp = (v) => Math.max(0, Math.min(1, v));
const smooth = (v) => ((v = clamp(v)), v * v * (3 - 2 * v));

// ---------- Scene ----------
const canvas = $("scene");
const renderer = new THREE.WebGLRenderer({ canvas, antialias: true, alpha: true });
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFShadowMap;
const scene = new THREE.Scene();
const camera = new THREE.OrthographicCamera(-1, 1, 1, -1, 0.1, 60);
camera.position.set(7.5, 8.2, 13);
const orbit = new OrbitControls(camera, canvas);
orbit.target.set(-0.35, 0.75, 0);
orbit.enableZoom = orbit.enablePan = false;
orbit.enableDamping = true;
orbit.minPolarAngle = 0.6;
orbit.maxPolarAngle = 1.4;
orbit.minAzimuthAngle = -0.5;
orbit.maxAzimuthAngle = 1.2;
canvas.style.touchAction = "pan-y";

scene.add(new THREE.HemisphereLight(0xffffff, 0xcfd8e2, 2.1));
const sun = new THREE.DirectionalLight(0xffffff, 1.9);
sun.position.set(-5, 11, 6);
sun.castShadow = true;
sun.shadow.mapSize.set(2048, 2048);
sun.shadow.radius = 5;
sun.shadow.normalBias = 0.03;
Object.assign(sun.shadow.camera, { left: -8, right: 8, top: 7, bottom: -7, far: 30 });
scene.add(sun);

const floor = new THREE.Mesh(new THREE.PlaneGeometry(60, 60), new THREE.ShadowMaterial({ opacity: 0.13 }));
floor.rotation.x = -Math.PI / 2;
floor.receiveShadow = true;
scene.add(floor);

const paint = {};
function readTheme() {
  const probe = document.createElement("i");
  document.body.append(probe);
  for (const name of ["ink", "mute", "line", "plate", "blue", "red", "low", "high"]) {
    probe.style.color = `var(--${name})`;
    paint[name] = new THREE.Color(getComputedStyle(probe).color);
  }
  probe.remove();
}
readTheme();

const solid = (color, opacity = 1) =>
  new THREE.MeshStandardMaterial({ color, roughness: 0.42, metalness: 0.02, transparent: true, opacity });
const wire = (color) => new THREE.LineBasicMaterial({ color, transparent: true });
const entryColor = (n) => paint.low.clone().lerp(paint.high, (n - 1) / Math.max(1, run.wrote.length - 2));

const plates = {};
const slab = new RoundedBoxGeometry(1.32, THICK, 1.32, 4, 0.05);
const slabEdge = new THREE.EdgesGeometry(new THREE.BoxGeometry(1.32, THICK, 1.32));
const promiseEdge = new THREE.EdgesGeometry(new THREE.BoxGeometry(0.95, THICK, 0.95));
const promiseFill = new THREE.BoxGeometry(0.95, THICK, 0.95);
const parcel = new RoundedBoxGeometry(0.36, 0.14, 0.36, 3, 0.04);

for (const [key, part] of Object.entries(PARTS)) {
  if (!part.size) continue;
  const plate = new THREE.Mesh(new RoundedBoxGeometry(part.size, 0.12, part.size, 4, 0.05), solid(paint.plate));
  plate.position.set(part.at[0], 0.06, part.at[2]);
  plate.castShadow = plate.receiveShadow = true;
  plate.userData.part = key;
  plates[key] = plate;
  scene.add(plate);
}

// The network is a sheet of glass that messages have to cross.
const glass = new THREE.Mesh(
  new THREE.PlaneGeometry(5.4, 2.5),
  new THREE.MeshBasicMaterial({ color: paint.low, transparent: true, opacity: 0.1, side: THREE.DoubleSide, depthWrite: false }),
);
glass.rotation.y = Math.PI / 2;
glass.position.set(PARTS.network.at[0], 1.25, 0);
glass.userData.part = "network";
scene.add(glass);
const weave = [];
for (let i = 0; i <= 24; i++) weave.push(-2.7 + i * 0.225, -1.25, 0, -2.7 + i * 0.225, 1.25, 0);
for (let i = 0; i <= 11; i++) weave.push(-2.7, -1.25 + i * (2.5 / 11), 0, 2.7, -1.25 + i * (2.5 / 11), 0);
const net = new THREE.LineSegments(
  new THREE.BufferGeometry().setAttribute("position", new THREE.Float32BufferAttribute(weave, 3)),
  wire(paint.low),
);
net.material.opacity = 0.4;
glass.add(net);

// ---------- One run ----------
const world = new THREE.Group();
scene.add(world);
let run,
  rule = 1,
  shown = null,
  stacks,
  promises,
  missing,
  parcels;

const place = (key) => new THREE.Vector3(...PARTS[key].at);

function build() {
  world.traverse((o) => o.material?.dispose());
  world.clear();
  const addSlab = (key, n) => {
    const mesh = new THREE.Mesh(slab, solid(entryColor(n)));
    mesh.position.copy(place(key));
    mesh.castShadow = mesh.receiveShadow = true;
    mesh.userData.part = key;
    world.add(mesh);
    return mesh;
  };
  const total = run.wrote.length - 1;
  const each = (count, make) => Array.from({ length: count }, (_, i) => make(i + 1));
  stacks = {
    primary: each(total, (n) => addSlab("primary", n)),
    backup0: each(total, (n) => addSlab("backup0", n)),
    backup1: each(total, (n) => addSlab("backup1", n)),
  };
  promises = each(total, (n) => {
    const box = new THREE.Mesh(promiseFill, solid(paint.blue, 0.1));
    box.material.depthWrite = false;
    box.add(new THREE.LineSegments(promiseEdge, wire(paint.blue)));
    box.position.copy(place("client")).setY(heightOf(n));
    box.userData.part = "client";
    world.add(box);
    return box;
  });
  const chosen = "backup" + run.promoted;
  missing = each(total, (n) => {
    const box = new THREE.Mesh(slab, solid(paint.red, 0.12));
    box.material.depthWrite = false;
    box.add(new THREE.LineSegments(slabEdge, wire(paint.red)));
    box.position.copy(place(chosen)).setY(heightOf(n));
    world.add(box);
    return box;
  });
  parcels = run.packets.map((packet) => {
    const color = packet.kind === "ack" ? paint.blue : entryColor(packet.n);
    const mesh = new THREE.Mesh(parcel, solid(color));
    mesh.castShadow = true;
    if (packet.kind === "ack") mesh.scale.setScalar(0.5);
    world.add(mesh);
    const a = place("primary").setY(heightOf(packet.n) + 0.15),
      b = place("backup" + packet.who).setY(heightOf(packet.n) + 0.15);
    const [from, to] = packet.kind === "ack" ? [b, a] : [a, b];
    const middle = from.clone().lerp(to, 0.5);
    middle.y += packet.kind === "ack" ? 0.5 : 1.3;
    return { packet, mesh, color, path: new THREE.QuadraticBezierCurve3(from, middle, to) };
  });
}

function pose(at) {
  const dead = smooth((at - run.crashAt) / 5),
    over = smooth((at - run.crashAt - FAILOVER_DELAY) / 5);
  const chosen = "backup" + run.promoted;
  const lists = { primary: run.wrote, backup0: run.held[0], backup1: run.held[1] };

  for (const [key, meshes] of Object.entries(stacks)) {
    const fade = key === "primary" ? dead * 0.86 : key === chosen ? 0 : over * 0.72;
    meshes.forEach((mesh, i) => {
      const age = at - (lists[key][i + 1] ?? Infinity),
        come = smooth(age / 4);
      mesh.visible = age >= 0;
      mesh.position.y = heightOf(i + 1) + (1 - come) * 0.55;
      mesh.material.opacity = come * (1 - fade);
      mesh.castShadow = fade < 0.5;
      // The dead stack slips out of line.
      const lean = key === "primary" ? dead : 0;
      mesh.position.x = PARTS[key].at[0] + lean * Math.sin(i * 2.3) * 0.13;
      mesh.rotation.y = lean * Math.sin(i * 1.7) * 0.22;
    });
    plates[key].material.color.copy(paint.plate).lerp(paint.blue, key === chosen ? over * 0.55 : 0);
    plates[key].material.opacity = 1 - fade * 0.6;
  }
  promises.forEach((box, i) => {
    const come = smooth((at - (run.told[i + 1] ?? Infinity)) / 4),
      gone = i + 1 > run.recovered ? over : 0,
      color = paint.blue.clone().lerp(paint.red, gone);
    box.visible = come > 0;
    box.material.opacity = 0.14 * come;
    box.material.color.copy(color);
    box.children[0].material.opacity = come;
    box.children[0].material.color.copy(color);
  });
  missing.forEach((box, i) => {
    const lost = i + 1 > run.recovered && i + 1 <= run.saved;
    box.visible = lost && over > 0;
    box.material.opacity = 0.16 * over;
    box.children[0].material.opacity = over;
  });
  for (const { packet, mesh, path, color } of parcels) {
    const t = (at - packet.from) / (packet.to - packet.from);
    mesh.visible = t > 0 && t < 1;
    if (!mesh.visible) continue;
    mesh.material.opacity = 1;
    if (packet.kind === "drop") {
      const hit = 0.42,
        fall = clamp((t - hit) / (1 - hit));
      path.getPoint(Math.min(t, hit) * (0.5 / hit), mesh.position);
      mesh.position.y = Math.max(0.1, mesh.position.y - fall * fall * 3.4);
      mesh.rotation.set(fall * 2, 0, fall * 1.4);
      mesh.material.color.copy(color).lerp(paint.red, smooth(fall * 5));
      mesh.material.opacity = 1 - smooth((fall - 0.7) / 0.3);
    } else {
      path.getPoint(smooth(t), mesh.position);
    }
  }
}

// ---------- Labels and text ----------
const labels = {};
for (const [key, part] of Object.entries(PARTS)) {
  const button = document.createElement("button");
  button.innerHTML = `<b>${part.name}</b><small></small>`;
  button.onclick = () => select(key);
  $("labels").append(button);
  labels[key] = button;
}
function select(key) {
  const part = PARTS[key];
  shown = key;
  $("about").innerHTML =
    `<h2>${part.title}</h2><p>${part.text}</p><a href="${REPO + part.file}">${part.file}</a>`;
  for (const [k, button] of Object.entries(labels)) button.setAttribute("aria-pressed", k === key);
}
const count = (list, at) => list.filter((t) => t <= at).length;
const entries = (n) => `${n} ${n === 1 ? "edit" : "edits"}`;
const point = new THREE.Vector3();
let said = "";
function write(at) {
  const over = at >= run.crashAt + FAILOVER_DELAY,
    dead = at >= run.crashAt;
  const status = {
    client: `${count(run.told, at)} marked saved`,
    primary: dead ? "dead" : entries(count(run.wrote, at)),
    network: "loses and delays",
  };
  for (const b of [0, 1]) {
    const lead = over && run.promoted === b;
    status["backup" + b] = lead ? "takes over" : entries(count(run.held[b], at));
    labels["backup" + b].className = lead ? "lead" : "";
  }
  labels.primary.className = dead ? "dead" : "";
  const w = canvas.clientWidth,
    h = canvas.clientHeight;
  for (const [key, button] of Object.entries(labels)) {
    const note = button.lastChild;
    if (note.textContent !== status[key]) note.textContent = status[key];
    const [x, , z] = PARTS[key].at,
      reach = key === "network" ? 2.75 : PARTS[key].size / 2;
    point.set(x, 0, z + reach).project(camera);
    button.style.transform = `translate(${((point.x + 1) / 2) * w}px, ${((1 - point.y) / 2) * h + 8}px) translateX(-50%)`;
  }
  const step = run.steps.findLastIndex((s) => s.at <= at);
  const text =
    step < 0
      ? "Watch what happens to your edits."
      : `${run.steps[step].text}<small>Step ${step + 1} of ${run.steps.length}</small>`;
  if (text !== said) $("say").innerHTML = said = text;
}

// ---------- Playback ----------
const runs = window.TRINE.runs.filter((raw) => {
  const entries = readRun(raw, 0).wrote.length - 1;
  return entries >= 4 && entries <= MOST;
});
let raw = runs.find((r) => r.s === 29) ?? runs[0],
  now = 0,
  hold = 0, // Seconds left to read the current step.
  playing = !still;

const manual = () => $("speed").value === "step";
const pace = () => (manual() ? 0.6 : +$("speed").value);
// Time to read a caption at an easy pace.
const reading = (text) => (1.2 + text.replace(/<[^>]+>/g, "").split(" ").length * 0.27) * (0.6 / pace());

function load() {
  run = readRun(raw, rule);
  build();
  now = still ? run.end : 0;
  hold = 0;
}
function setPlaying(on) {
  playing = on;
  $("play").textContent = on ? "Pause" : manual() ? "Next" : "Play";
}
function pickRule(k) {
  rule = k;
  [...$("rules").children].forEach((b, i) => b.setAttribute("aria-pressed", i === k));
  load();
  if (!still) setPlaying(true);
}
$("rules").innerHTML = RULES.map(([when, who]) => `<button>${when}<span>${who}</span></button>`).join("");
[...$("rules").children].forEach((b, k) => (b.onclick = () => pickRule(k)));
$("play").onclick = () => {
  if (!playing && now >= run.end) now = 0;
  setPlaying(!playing);
};
$("speed").onchange = () => setPlaying(playing);
$("scrub").oninput = (e) => {
  hold = 0;
  now = (e.target.value / 1000) * run.end;
  setPlaying(false);
};
$("next").onclick = () => {
  raw = runs[(runs.indexOf(raw) + 1) % runs.length];
  load();
  if (!still) setPlaying(true);
};

// A click, not a drag, picks the part under the pointer.
const ray = new THREE.Raycaster();
let down = null;
canvas.addEventListener("pointerdown", (e) => (down = [e.clientX, e.clientY]));
canvas.addEventListener("pointerup", (e) => {
  if (!down || Math.hypot(e.clientX - down[0], e.clientY - down[1]) > 4) return;
  const box = canvas.getBoundingClientRect();
  ray.setFromCamera(
    new THREE.Vector2(((e.clientX - box.left) / box.width) * 2 - 1, 1 - ((e.clientY - box.top) / box.height) * 2),
    camera,
  );
  const hit = ray.intersectObjects(scene.children).find((h) => h.object.visible && h.object.userData.part);
  if (hit) select(hit.object.userData.part);
});

function resize() {
  const w = canvas.clientWidth,
    h = canvas.clientHeight;
  renderer.setPixelRatio(Math.min(devicePixelRatio || 1, 2));
  renderer.setSize(w, h, false);
  // Fit the scene to whichever side is tighter.
  const half = Math.max(3.35, 5.6 / (w / h));
  Object.assign(camera, { left: (-half * w) / h, right: (half * w) / h, top: half, bottom: -half });
  camera.updateProjectionMatrix();
}
new ResizeObserver(resize).observe(canvas);
matchMedia("(prefers-color-scheme: dark)").addEventListener("change", () => {
  readTheme();
  net.material.color.copy(paint.low);
  glass.material.color.copy(paint.low);
  plates.client.material.color.copy(paint.plate);
  build();
});

let last = 0;
function frame(time) {
  const step = Math.min(0.05, (time - last) / 1000 || 0);
  last = time;
  if (playing && hold > 0) hold -= step;
  else if (playing) {
    const before = now;
    // Slow down around the crash, where the story is.
    now += step * pace() * (now > run.crashAt - 4 ? 7 : run.crashAt / 11);
    const stop = run.steps.find((s) => s.at > before && s.at <= now);
    if (stop) {
      now = stop.at;
      if (manual()) setPlaying(false);
      else hold = reading(stop.text);
    }
    if (now >= run.end) {
      now = run.end;
      setPlaying(false);
    }
    $("scrub").value = (now / run.end) * 1000;
  }
  orbit.update();
  pose(now);
  write(now);
  renderer.render(scene, camera);
  requestAnimationFrame(frame);
}
resize();
select("primary");
pickRule(1);
if (still) setPlaying(false);
$("scrub").value = (now / run.end) * 1000;
requestAnimationFrame(frame);
