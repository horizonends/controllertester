const BUTTONS = [
  { id: "cross", index: 0, pressure: true },
  { id: "circle", index: 1, pressure: true },
  { id: "square", index: 2, pressure: true },
  { id: "triangle", index: 3, pressure: true },
  { id: "l1", index: 4, pressure: true },
  { id: "r1", index: 5, pressure: true },
  { id: "l2", index: 6, pressure: true },
  { id: "r2", index: 7, pressure: true },
  { id: "select", index: 8, pressure: false },
  { id: "start", index: 9, pressure: false },
  { id: "l3", index: 10, pressure: false },
  { id: "r3", index: 11, pressure: false },
  { id: "dup", index: 12, pressure: true },
  { id: "ddown", index: 13, pressure: true },
  { id: "dleft", index: 14, pressure: true },
  { id: "dright", index: 15, pressure: true },
];

/**
 * PS2 ELF padtest (jbit) coverage:
 * PS1 Original / Dual Analog / DualShock 1, PS2 DualShock 2
 * Digital + analog on 0–255 scale.
 */
const MODELS = {
  digital: {
    id: "digital",
    label: "Digital",
    brand: "DIGITAL",
    pressure: false,
    sticks: false,
    rumble: false,
    size: 0x4,
    terminal: 0x1,
  },
  dualanalog: {
    id: "dualanalog",
    label: "Dual Analog",
    brand: "DUAL ANALOG",
    pressure: false,
    sticks: true,
    rumble: false,
    size: 0x8,
    terminal: 0x5,
  },
  ds1: {
    id: "ds1",
    label: "DualShock",
    brand: "DUALSHOCK",
    pressure: false,
    sticks: true,
    rumble: true,
    size: 0x8,
    terminal: 0x7,
  },
  ds2: {
    id: "ds2",
    label: "DualShock 2",
    brand: "DUALSHOCK 2",
    pressure: true,
    sticks: true,
    rumble: true,
    size: 0x9,
    terminal: 0x7,
  },
};

const EXIT_HOLD_MS = 1500;
const PS_CENTER = 127;
const STRONG_MAX = 95; // 96 positions (0–95), per jbit padtest notes

const portsEl = document.getElementById("ports");
const template = document.getElementById("port-template");
const statusEl = document.getElementById("status");
const exitBar = document.getElementById("exit-bar");
const exitBarFill = document.getElementById("exit-bar-fill");
const exitScreen = document.getElementById("exit-screen");
const motorPanel = document.getElementById("motor-panel");
const strongLvlEl = document.getElementById("strong-lvl");
const weakLvlEl = document.getElementById("weak-lvl");
const modelButtons = [...document.querySelectorAll(".model-btn")];

let model = MODELS.ds2;
let exited = false;
let exitHoldStart = null;
let waitingRestart = false;

/** jbit rumble state */
let strongMotor = 0; // 0–95
let weakMotor = 0; // 0 or 1
let dpadLatch = { up: false, down: false };
let lastRumbleAt = 0;
let lastStrongAdjustAt = 0;

const ports = [createPort(0), createPort(1)];

function createPort(slot) {
  const node = template.content.firstElementChild.cloneNode(true);
  const glow = node.querySelector("filter");
  if (glow) glow.id = `glow-${slot}`;
  portsEl.appendChild(node);

  const svg = node.querySelector("svg");
  const style = document.createElementNS("http://www.w3.org/2000/svg", "style");
  style.textContent = `.btn.active,.btn.partial,.analog-led.active{filter:url(#glow-${slot})}`;
  svg.insertBefore(style, svg.firstChild);

  return {
    slot,
    node,
    typeEl: node.querySelector("[data-type]"),
    metaEl: node.querySelector("[data-meta]"),
    nameEl: node.querySelector("[data-name]"),
    brandEl: node.querySelector("[data-brand]"),
    vecsEl: node.querySelector("[data-vecs]"),
    buttons: new Map([...node.querySelectorAll(".btn[data-btn]")].map((el) => [el.dataset.btn, el])),
    pvals: new Map([...node.querySelectorAll("[data-pval]")].map((el) => [el.dataset.pval, el])),
    leftKnob: node.querySelector('[data-stick-knob="left"]'),
    rightKnob: node.querySelector('[data-stick-knob="right"]'),
    axes: {
      lx: node.querySelector('[data-axis="lx"]'),
      ly: node.querySelector('[data-axis="ly"]'),
      rx: node.querySelector('[data-axis="rx"]'),
      ry: node.querySelector('[data-axis="ry"]'),
    },
    index: null,
  };
}

function setModel(id) {
  model = MODELS[id] || MODELS.ds2;
  document.body.dataset.model = model.id;
  document.body.classList.toggle("no-sticks", !model.sticks);
  document.body.classList.toggle("no-rumble", !model.rumble);
  for (const btn of modelButtons) {
    btn.classList.toggle("active", btn.dataset.model === model.id);
  }
  for (const port of ports) {
    port.brandEl.textContent = model.brand;
  }
  motorPanel.hidden = !model.rumble;
  if (!model.rumble) {
    strongMotor = 0;
    weakMotor = 0;
    updateMotorReadout();
  }
}

for (const btn of modelButtons) {
  btn.addEventListener("click", () => setModel(btn.dataset.model));
}

function btnValue(pad, index) {
  const b = pad.buttons[index];
  if (!b) return 0;
  return typeof b.value === "number" ? b.value : b.pressed ? 1 : 0;
}

function normalize(raw, supportsPressure) {
  // Always 0–255 scale; non-pressure pads snap to digital 0 or 255
  if (!model.pressure || !supportsPressure) return raw > 0.35 ? 1 : 0;
  return Math.min(1, Math.max(0, raw));
}

function toPsAxis(axis) {
  return Math.round(((axis + 1) / 2) * 255);
}

function applyDeadzone(x, y, dz = 0.08) {
  const mag = Math.hypot(x, y);
  if (mag < dz) return [0, 0];
  const scale = (mag - dz) / (1 - dz);
  return [(x / mag) * scale, (y / mag) * scale];
}

function updateMotorReadout() {
  strongLvlEl.textContent = String(strongMotor);
  weakLvlEl.textContent = String(weakMotor);
}

function setPortOffline(port) {
  port.index = null;
  port.node.classList.add("offline");
  port.typeEl.textContent = "Not connected";
  port.metaEl.textContent = "";
  port.nameEl.textContent = "";
  port.vecsEl.textContent = "L:(0.000, 0.000) · R:(0.000, 0.000)";
  for (const el of port.buttons.values()) {
    el.classList.remove("active", "partial");
    el.style.fillOpacity = "";
  }
  for (const el of port.pvals.values()) {
    el.textContent = "0";
    el.classList.remove("hot");
  }
  port.leftKnob.setAttribute("transform", "translate(0 0)");
  port.rightKnob.setAttribute("transform", "translate(0 0)");
  for (const el of Object.values(port.axes)) el.textContent = String(PS_CENTER);
}

function setBtn(port, id, raw, supportsPressure) {
  const norm = normalize(raw, supportsPressure);
  const byte = Math.round(norm * 255);
  const el = port.buttons.get(id);
  const pval = port.pvals.get(id);

  if (el) {
    const pressed = norm > 0.04;
    if (!model.pressure || !supportsPressure) {
      el.classList.toggle("active", pressed);
      el.classList.remove("partial");
      el.style.fillOpacity = "";
    } else {
      el.classList.toggle("active", norm > 0.5);
      el.classList.toggle("partial", pressed && norm <= 0.5);
      el.style.fillOpacity = pressed ? String(0.45 + norm * 0.55) : "";
    }
  }
  if (pval) {
    pval.textContent = String(byte);
    pval.classList.toggle("hot", byte > 0);
  }
}

/**
 * jbit vibration:
 * Hold Triangle, then:
 *  - Left stick down → strong motor level (96 positions: 0–95)
 *  - Left stick up → reduce strong motor
 *  - D-pad down → weak motor on, D-pad up → weak motor off (2 positions)
 */
function updateVibration(pad, now) {
  if (!model.rumble) return;

  const triangle = btnValue(pad, 3) > 0.5;
  const ly = pad.axes[1] ?? 0;
  const dup = btnValue(pad, 12) > 0.5;
  const ddown = btnValue(pad, 13) > 0.5;

  if (triangle) {
    // Strong motor (96 positions: 0–95)
    if (ly > 0.12) {
      strongMotor = Math.round(Math.min(1, (ly - 0.12) / 0.88) * STRONG_MAX);
    } else if (ly < -0.12 && now - lastStrongAdjustAt > 40) {
      lastStrongAdjustAt = now;
      const step = Math.max(1, Math.round(((-ly - 0.12) / 0.88) * 3));
      strongMotor = Math.max(0, strongMotor - step);
    }

    // Weak motor (2 positions): D-pad down = on, D-pad up = off
    if (ddown && !dpadLatch.down) weakMotor = 1;
    if (dup && !dpadLatch.up) weakMotor = 0;
  }

  dpadLatch.up = dup;
  dpadLatch.down = ddown;
  updateMotorReadout();

  const actuator = pad.vibrationActuator;
  if (!actuator?.playEffect) return;

  const strongMag = strongMotor / STRONG_MAX;
  const weakMag = weakMotor ? 1 : 0;
  if (strongMag <= 0 && weakMag <= 0) return;

  // Keep motors humming while levels are non-zero
  if (now - lastRumbleAt < 180) return;
  lastRumbleAt = now;
  actuator
    .playEffect("dual-rumble", {
      startDelay: 0,
      duration: 200,
      weakMagnitude: weakMag,
      strongMagnitude: strongMag,
    })
    .catch(() => {});
}

function updatePort(port, pad) {
  const slotId = port.slot === 0 ? "1A" : "2A";
  port.node.classList.remove("offline");
  port.index = pad.index;
  port.nameEl.textContent = pad.id || "";
  port.typeEl.textContent = `${slotId}: ${model.label}`;
  port.metaEl.textContent = `(Size:${model.size.toString(16)} Terminal:${model.terminal.toString(16)})`;
  port.brandEl.textContent = model.brand;

  for (const btn of BUTTONS) {
    setBtn(port, btn.id, btnValue(pad, btn.index), btn.pressure);
  }

  if (!model.sticks) {
    port.leftKnob.setAttribute("transform", "translate(0 0)");
    port.rightKnob.setAttribute("transform", "translate(0 0)");
    for (const el of Object.values(port.axes)) el.textContent = "—";
    port.vecsEl.textContent = "L:(—, —) · R:(—, —)";
    port.buttons.get("mode")?.classList.remove("active");
    return;
  }

  let lx = pad.axes[0] ?? 0;
  let ly = pad.axes[1] ?? 0;
  let rx = pad.axes[2] ?? 0;
  let ry = pad.axes[3] ?? 0;
  if (pad.axes.length >= 6 && Math.abs(pad.axes[3]) < 0.01 && Math.abs(pad.axes[5] || 0) > 0.01) {
    ry = pad.axes[5];
  }

  const [dlx, dly] = applyDeadzone(lx, ly);
  const [drx, dry] = applyDeadzone(rx, ry);
  const travel = 12;
  port.leftKnob.setAttribute("transform", `translate(${dlx * travel} ${dly * travel})`);
  port.rightKnob.setAttribute("transform", `translate(${drx * travel} ${dry * travel})`);

  port.axes.lx.textContent = String(toPsAxis(lx));
  port.axes.ly.textContent = String(toPsAxis(ly));
  port.axes.rx.textContent = String(toPsAxis(rx));
  port.axes.ry.textContent = String(toPsAxis(ry));
  port.vecsEl.textContent = `L:(${dlx.toFixed(3)}, ${dly.toFixed(3)}) · R:(${drx.toFixed(3)}, ${dry.toFixed(3)})`;

  const modeLed = port.buttons.get("mode");
  if (modeLed) {
    const live = Math.hypot(dlx, dly) > 0.05 || Math.hypot(drx, dry) > 0.05;
    modeLed.classList.toggle("active", live || btnValue(pad, 10) > 0.5 || btnValue(pad, 11) > 0.5);
  }
}

function hideExitProgress() {
  exitHoldStart = null;
  exitBar.hidden = true;
  exitBarFill.style.width = "0%";
}

function doExit() {
  if (exited) return;
  exited = true;
  waitingRestart = true;
  strongMotor = 0;
  weakMotor = 0;
  updateMotorReadout();
  hideExitProgress();
  exitScreen.hidden = false;
  statusEl.textContent = "Exited";
  statusEl.classList.remove("ok");
  try {
    window.close();
  } catch {
    /* blocked */
  }
}

function restartFromExit() {
  exited = false;
  waitingRestart = false;
  exitScreen.hidden = true;
}

function updateExit(pad, now) {
  const holding = btnValue(pad, 8) > 0.5 && btnValue(pad, 9) > 0.5;
  if (!holding) {
    hideExitProgress();
    return;
  }
  if (exitHoldStart === null) exitHoldStart = now;
  const progress = Math.min(1, (now - exitHoldStart) / EXIT_HOLD_MS);
  exitBar.hidden = false;
  exitBarFill.style.width = `${progress * 100}%`;
  if (progress >= 1) doExit();
}

function assignPads(gamepads) {
  const live = [...gamepads].filter(Boolean);
  live.sort((a, b) => a.index - b.index);
  return [live[0] || null, live[1] || null];
}

function frame(now = performance.now()) {
  if (!navigator.getGamepads) {
    statusEl.textContent = "Gamepad API not supported";
    return;
  }

  const [pad0, pad1] = assignPads(navigator.getGamepads());

  if (exited) {
    const pad = pad0 || pad1;
    if (waitingRestart && pad) {
      const any = pad.buttons.some((b) => b?.pressed || (b?.value ?? 0) > 0.5);
      const selectStart = btnValue(pad, 8) > 0.5 && btnValue(pad, 9) > 0.5;
      if (any && !selectStart) restartFromExit();
    }
    requestAnimationFrame(frame);
    return;
  }

  if (pad0) updatePort(ports[0], pad0);
  else setPortOffline(ports[0]);

  if (pad1) updatePort(ports[1], pad1);
  else setPortOffline(ports[1]);

  const primary = pad0 || pad1;
  if (primary) {
    statusEl.textContent = `Connected · ${[pad0, pad1].filter(Boolean).length} pad(s) · 0–255`;
    statusEl.classList.add("ok");
    updateVibration(primary, now);
    updateExit(primary, now);
  } else {
    statusEl.textContent = "Waiting for gamepad…";
    statusEl.classList.remove("ok");
    hideExitProgress();
  }

  requestAnimationFrame(frame);
}

setModel("ds2");
setPortOffline(ports[0]);
setPortOffline(ports[1]);
requestAnimationFrame(frame);
