import { panel, parse } from "./menu.js?v=menus9";
/** @typedef {import("./menu.js").Entry} Entry */

/** @param {string} id */
function element(id) {
  const node = document.getElementById(id);
  if (!node) throw new Error("Missing controller element");
  return node;
}

const welcome = element("welcome");
const wheel = element("wheel");
const start = /** @type {HTMLButtonElement} */ (element("start"));
const action = /** @type {HTMLButtonElement} */ (element("action"));
const repair = /** @type {HTMLButtonElement} */ (element("repair"));
const look = /** @type {HTMLButtonElement} */ (element("view"));
const message = element("message");
const mph = element("mph");
const gear = element("gear");
const steering = element("steering");
const needle = element("needle");
const slide = element("slide");
const again = element("again");
const level = element("level");
const nextRace = element("next");
const join = element("join");

// Survives a reload of this tab. Some browsers refuse storage.
/** @param {string} key @param {string} [value] */
function remember(key, value) {
  try {
    if (value !== undefined) sessionStorage.setItem(key, value);
    return sessionStorage.getItem(key);
  } catch {
    return null;
  }
}

function pairingFromFragment() {
  const known = remember("code");
  const fragment = location.hash || known || "";
  if (location.hash) history.replaceState(null, "", location.pathname);
  if (location.origin !== "https://racing-project-gamma.vercel.app" || !/^\/wheel\/?$/.test(location.pathname)) return null;
  const match = /^#(\d{1,3}(?:\.\d{1,3}){3}):([1-9]\d{0,4})\/([\w-]{21}[AQgw])\/([\w-]{42}[AEIMQUYcgkosw048])(?:\/([2345]))?$/.exec(fragment);
  if (!match) return null;

  const [, address, port, token, pin, version] = match;
  const octets = address.split(".").map(Number);
  if (octets.join(".") !== address || octets.some(n => n > 255) || Number(port) > 65535) return null;
  const [a, b] = octets;
  if (!(a === 10 || (a === 172 && b >= 16 && b <= 31) ||
        (a === 192 && b === 168) || (a === 169 && b === 254))) return null;

  const bytes = atob(pin.replace(/-/g, "+").replace(/_/g, "/") + "=");
  const value = Uint8Array.from(bytes, c => c.charCodeAt(0));
  // What the game on this Mac understands. Older ones refuse anything newer.
  const latest = version >= "4";
  let url = `https://${address}:${port}/drive/${token}`;
  const back = latest && fragment === known;
  if (latest) {
    // The code works once. This secret lets the same tab back in after an interruption.
    const own = back && remember("own") ||
      btoa(String.fromCharCode(...crypto.getRandomValues(new Uint8Array(16)))).replace(/\+/g, "-").replace(/\//g, "_").slice(0, 22);
    remember("code", fragment);
    remember("own", own);
    url += "/" + own;
  }
  return { url, value, back, canRepair: !!version, canDrift: version >= "3", latest, menus: version >= "5" };
}

const pairing = pairingFromFragment();
window.addEventListener("hashchange", () => {
  if (location.hash) location.reload();
});
const scanAgain = "Scan a new code on your Mac.";
const unsupported = "Open the code in Safari 26.4 or later, or the latest Chrome.";

/** @param {string} text @param {boolean} retry */
function showStart(text, retry) {
  wheel.hidden = true;
  welcome.hidden = false;
  message.textContent = text;
  start.hidden = !retry;
  start.disabled = !retry;
  start.textContent = "Start";
}

if (!pairing) {
  showStart(scanAgain, false);
} else if (!window.isSecureContext || !window.WebTransport || window.top !== window) {
  showStart(unsupported, false);
} else {
  start.disabled = false;
  start.addEventListener("click", connect);
}

const NONE = 0, DRIVE = 1, PAUSE = 2, DISCONNECT = 3, REPAIR = 4,
  UP = 5, DOWN = 6, LEFT = 7, RIGHT = 8, SELECT = 9, BACK = 10, AGAIN = 11, LEVEL = 12, NEXT = 13, EXIT = 14, JOIN = 15, TOUCH = 16;
// Elsewhere only the Mac itself helps. Newer games take the keys of their menus.
const PAIRED = 0, DRIVING = 1, PAUSED = 2, ELSEWHERE = 3, MENU = 4;
// What the thumbs on the handbrake and the nitro do elsewhere. The Mac names the vehicle.
/** @type {Record<string, string[]>} */
const names = { Plane: ["Nose down", "Nose up"], Boat: ["Slide", "Nitro"] };
const levels = ["Rookie", "Club", "Sport", "Expert", "Elite"];
/** @param {number} value */
const clamp = value => Math.max(-1, Math.min(1, value));

async function enableMotion(preferOrientation = false) {
  const sensor = preferOrientation && window.DeviceOrientationEvent || window.DeviceMotionEvent || window.DeviceOrientationEvent;
  if (!sensor) return false;
  try {
    if ("requestPermission" in sensor && typeof sensor.requestPermission === "function" &&
        await sensor.requestPermission() !== "granted") return false;
    return true;
  } catch {
    return false;
  }
}

// Fullscreen and orientation locking are optional on mobile browsers.
// The wheel uses a rotated layout when the OS keeps the tab in portrait.
async function landscape() {
  const orientation = /** @type {ScreenOrientation & {lock?: (mode: string) => Promise<void>}} */ (screen.orientation);
  if (!orientation?.lock || !matchMedia("(pointer: coarse)").matches) return;
  if (!document.fullscreenElement && document.fullscreenEnabled) {
    try { await document.documentElement.requestFullscreen({ navigationUI: "hide" }); } catch {}
  }
  const face = orientation.type?.startsWith("landscape") ? orientation.type : "landscape";
  try { await orientation.lock(face); } catch {
    if (face !== "landscape") {
      try { await orientation.lock("landscape"); } catch {}
    }
  }
}

async function connect() {
  if (start.disabled || !pairing) return;
  start.disabled = true;
  start.textContent = "Connecting…";
  message.textContent = "";

  const permission = enableMotion();
  void landscape();
  const motion = await permission;
  if (document.hidden) {
    showStart("", true);
    return;
  }

  // The newest game takes the same phone back after a break in the Wi-Fi, a call or a reload.
  let paired = pairing.back, resume = true, lost = performance.now();
  for (;;) {
    const ended = await session(motion, resume, paired ? 4000 : 10000);
    if (ended) {
      paired = true;
      resume = ended.resume;
      lost = performance.now();
    }
    if (!paired || !pairing.latest || performance.now() - lost > 20000) break;
    showStart("", true);
    start.disabled = true;
    start.textContent = "Connecting…";
    await new Promise(done => setTimeout(done, 300));
    if (document.hidden) {
      await new Promise(done => document.addEventListener("visibilitychange", done, { once: true }));
      lost = performance.now();
    }
  }
  try { screen.orientation?.unlock?.(); } catch {}
  if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
  if (paired) showStart("Disconnected. " + scanAgain, pairing.latest);
  else showStart("Join your Mac’s Wi-Fi and allow local network access in Settings. You can still drive on your Mac.", true);
}

/**
 * One connection from beginning to end. Null when it never came about.
 * @param {boolean} motion @param {boolean} resume Drive on as soon as the game can. @param {number} patience
 */
async function session(motion, resume, patience) {
  if (!pairing) return null;
  const events = new AbortController();
  const { signal } = events;
  /** @type {WebTransport | undefined} */
  let transport;
  let timeout = 0;
  /** @type {ReturnType<typeof controller> | undefined} */
  let controls;
  /** @type {WakeLockSentinel | undefined} */
  let wakeLock;

  function close() {
    if (signal.aborted) return;
    events.abort();
    clearTimeout(timeout);
    clearInterval(awake);
    wakeLock?.release().catch(() => {});
    transport?.close();
  }

  async function keepAwake() {
    if (!navigator.wakeLock || document.hidden || (wakeLock && !wakeLock.released)) return;
    try {
      wakeLock = await navigator.wakeLock.request("screen");
      if (signal.aborted) await wakeLock.release();
    } catch {
      // Power saving can disable the screen lock.
    }
  }
  // The phone can take the lock away at any time. Ask again during long drives.
  const awake = setInterval(keepAwake, 10000);

  try {
    transport = new WebTransport(pairing.url, {
      allowPooling: false,
      requireUnreliable: true,
      serverCertificateHashes: [{ algorithm: "sha-256", value: pairing.value }],
    });
    transport.closed.then(close, close);
    timeout = setTimeout(close, patience);
    await transport.ready;
    if (signal.aborted || document.hidden) return null;
    clearTimeout(timeout);
    /** @type {WebTransportDatagramDuplexStream & {createWritable?: () => WritableStream<Uint8Array>}} */
    const datagrams = transport.datagrams;
    datagrams.incomingMaxAge = 160;
    datagrams.outgoingMaxAge = 80;
    const reader = datagrams.readable.getReader();
    const writer = (datagrams.createWritable?.() ?? datagrams.writable).getWriter();
    controls = controller(writer, signal, close, motion, resume);

    document.addEventListener("visibilitychange", () => {
      if (!document.hidden) keepAwake();
    }, { signal });
    keepAwake();
    if (pairing.menus) read(transport, controls.show).then(close, close);

    while (!signal.aborted) {
      const { value, done } = await reader.read();
      if (done) break;
      if (!signal.aborted && [5, 7, 8].includes(value.byteLength) && value[0] <= MENU && value[1] <= 9) {
        controls.receive(new DataView(value.buffer, value.byteOffset, value.byteLength));
      }
    }
  } catch {
    // Browser errors may contain the private pairing URL.
  } finally {
    close();
  }
  return controls ? { resume: controls.resumes() } : null;
}

// What there is to touch, whenever it changes. Each text follows its length.
/** @param {WebTransport} transport @param {(text: string) => void} show */
async function read(transport, show) {
  const { value: stream } = await transport.incomingUnidirectionalStreams.getReader().read();
  const reader = stream.getReader();
  const decoder = new TextDecoder();
  let bytes = new Uint8Array(0);
  for (;;) {
    const { value, done } = await reader.read();
    if (done) return;
    const all = new Uint8Array(bytes.length + value.length);
    all.set(bytes);
    all.set(value, bytes.length);
    bytes = all;
    for (let size; bytes.length > 1 && bytes.length >= (size = 2 + bytes[0] + 256 * bytes[1]); bytes = bytes.slice(size))
      show(decoder.decode(bytes.subarray(2, size)));
  }
}

/**
 * @param {WritableStreamDefaultWriter<Uint8Array>} writer
 * @param {AbortSignal} signal
 * @param {() => void} close
 * @param {boolean} motion
 * @param {boolean} startRequested
 */
function controller(writer, signal, close, motion, startRequested) {
  const pedals = ["gas", "brake", "handbrake", "nitro"].map(id => ({
    button: /** @type {HTMLButtonElement} */ (element(id)),
    pointer: /** @type {number | null} */ (null),
    origin: 0,
  }));
  const [gas, brake, handbrake, nitro] = pedals;
  handbrake.button.hidden = !pairing?.canDrift;
  nitro.button.hidden = !pairing?.latest;
  const icons = [handbrake, nitro].map(({ button }) => button.children[0].innerHTML);
  let state = -1;
  // Bits of the newest games: a race is over, there is a next race or, on the way, no repair, a room, a friend to join, charge in the bottle and the next level.
  let more = 0;
  let view = wheel.className = "drive";
  let viewSince = 0;
  /** @type {(number | Entry)[]} */
  const taps = [];
  /** @type {Entry | undefined} */
  let touched;
  // How far the fingers went on the pad, in shares of its shorter side, and how often they doubled their distance.
  const pad = { x: 0, y: 0, zoom: 0, touching: false };
  let lookingBack = false;
  let resetting = false;
  let menu = parse("");
  let heldKey = NONE;
  let repeatAt = 0;
  let suspended = document.hidden;
  let sequence = 0;
  let command = NONE;
  // The game skips the number it saw last, also from before a reload.
  let commandId = crypto.getRandomValues(new Uint8Array(1))[0];
  let driving = false;
  let connectedAt = performance.now();
  let lastReply = connectedAt;
  let lastSequence = -1;
  let neutralUntil = 0;
  let focusTimer = 0;
  let lastTick = lastReply;
  let nextTick = lastTick;
  let timer = 0;
  let writing = false;
  let pending = false;

  let lastSample = -Infinity;
  let lastMotion = -Infinity;
  let lastBind = lastReply;
  let lastReading = -Infinity;
  let lastRate = -Infinity;
  let lastGravity = -Infinity;
  let retryMotion = true;
  let retrying = false;
  let orientationSide = 0;
  let motionSide = 0;
  let angle = 0;
  let uprightAt = connectedAt;
  const staleAfter = 450;
  const fadedAfter = 900;
  const retryAfter = 340;
  let tilt = 0;
  let steady = false;
  /** @type {{pointer: number, pedal: boolean, start: number, range: number, value: number} | null} */
  let drag = null;

  function updateControls() {
    const busy = command === DRIVE || command === PAUSE || command === DISCONNECT;
    // Keep the pedals in place while a pause or a start is on its way.
    if (!busy && !startRequested) {
      const next = more & 1 ? "after" : pairing?.latest && (state === PAUSED || state === MENU) ? pairing.menus ? "list" : "menu" : "drive";
      if (next !== view) {
        wheel.className = view = next;
        viewSince = performance.now();
        taps.length = 0;
        heldKey = NONE;
        if (menu.open) showMenu(menu, true);
      }
    }
    // After a race, joining takes the place of the restart, which a thumb may be about to touch.
    const offer = menu.open ? "" : menu.main?.label ?? (more & 8 ? "Join" : "");
    if (join.hidden === !!offer) {
      join.hidden = !offer;
      viewSince = performance.now();
    }
    if (offer) join.textContent = offer;
    again.textContent = !join.hidden ? "Join" : more & 4 ? "Restart for everyone" : "Restart";
    level.hidden = !(more >> 5);
    level.textContent = "Move up to " + levels[more >> 5];
    nextRace.hidden = !(more & 2);
    for (const { button } of pedals) button.disabled = !driving;
    // A repair must never interrupt a held pedal or block Pause.
    repair.disabled = !pairing?.canRepair || !driving || command !== NONE;
    const repairs = canRepair();
    repair.hidden = !!(more & 2);
    look.hidden = !viewEntry();
    look.disabled = !driving;
    repair.textContent = !pairing?.canRepair ? "Q on Mac to repair" : !repairs ? "Hold to reset" : command === REPAIR ? "Repairing…" : "Repair";
    action.disabled = busy || state === ELSEWHERE;
    action.classList.toggle("resume", !driving && !action.disabled && state !== MENU);
    action.textContent = state === ELSEWHERE ? "Use your Mac"
      : command === DRIVE ? "Starting…"
      : command === PAUSE ? "Pausing…"
      : driving ? "Pause" : state === MENU ? "Back" : state === PAIRED ? "Drive" : "Resume";
  }

  const viewEntry = () => menu.entries.find(e => e.label === "View");
  const canRepair = () => pairing?.menus ? menu.entries.some(e => e.label === "Repair") : pairing?.canRepair;

  // A key of a menu, a button after a race or anything the Mac described. Quick taps wait for their turn,
  // and of a slider only the newest place.
  /** @param {number | Entry} key */
  function press(key) {
    if (command === NONE) return request(key);
    const last = taps[taps.length - 1];
    if (typeof key === "object" && typeof last === "object" && key.place !== undefined &&
        last.action === key.action && last.index === key.index) taps.pop();
    taps.push(key);
  }

  const showMenu = panel((entry, repeated) => {
    if (performance.now() - viewSince >= 350 && !(repeated && command)) press(entry);
  }, (x, y, zoom, touching) => {
    pad.x += x;
    pad.y += y;
    pad.zoom += zoom;
    pad.touching = touching;
    send();
  }, signal);

  /** @param {string} text */
  function show(text) {
    const before = menu;
    menu = parse(text);
    // The other side of a Chase has another title, but Start is still Start.
    const { action: choice, index } = menu.main ?? {};
    const same = menu.main && choice === before.main?.action && index === before.main?.index;
    if (menu.open !== before.open || (menu.title !== before.title && !same)) {
      viewSince = performance.now();
      taps.length = 0;
    }
    if (menu.open) showMenu(menu, !before.open);
    else {
      const plane = menu.title === "Plane";
      nitro.button.hidden = !pairing?.latest || menu.title === "Everyday";
      if (nitro.button.hidden) hold(nitro, null);
      const words = names[menu.title] ?? ["Handbrake", "Nitro"];
      [handbrake, nitro].forEach(({ button }, i) => {
        const [icon, word] = button.children;
        icon.innerHTML = !plane ? icons[i] : i ? '<use href="#caret"/>' : '<use href="#caret" transform="rotate(180 128 128)"/>';
        word.textContent = words[i];
      });
      nitro.button.classList.toggle("plain", plane);
      brake.button.ariaLabel = plane ? "Brake" : "Brake, hold for reverse";
    }
    updateControls();
  }

  function neutral() {
    drag = null;
    lookingBack = resetting = false;
    for (const pedal of pedals) hold(pedal, null);
  }

  /** @param {typeof gas} pedal @param {number | null} pointer */
  function hold(pedal, pointer) {
    pedal.pointer = pointer;
    pedal.button.classList.toggle("held", pointer !== null);
  }

  /** @param {number | Entry} next */
  function request(next) {
    touched = typeof next === "number" ? undefined : next;
    command = typeof next === "number" ? next : TOUCH;
    if (command !== REPAIR && command !== JOIN && command !== TOUCH) {
      driving = false;
      neutral();
    }
    commandId = commandId % 255 + 1;
    updateControls();
    send();
  }

  function pause(automatic = false) {
    if (!driving && command !== DRIVE) return;
    startRequested = automatic;
    driving = false;
    neutral();
    command = NONE;
    send();
    request(PAUSE);
  }

  function send() {
    if (signal.aborted) return;
    const now = performance.now();
    if (driving && document.hidden) {
      pause(true);
      return;
    }
    const age = now - lastSample;
    const waitForTilt = motion && now - Math.max(connectedAt, lastSample) < 1600;
    if (waitForTilt !== slide.hidden) slide.hidden = waitForTilt;
    if (!waitForTilt && !retrying) {
      const label = now - lastReading < retryAfter ? "Hold upright" : motion ? "Retry tilt" : "Enable tilt";
      if (slide.textContent !== label) slide.textContent = label;
    }
    // An interrupted feed is not a request to steer straight. Bridge brief
    // gaps and let a held thumb take over immediately during a longer outage.
    const steer = drag ? drag.value : tilt * Math.max(0, Math.min(1, (fadedAfter - age) / (fadedAfter - staleAfter)));
    needle.style.left = (50 + 50 * steer) + "%";

    // Keep only the latest input if the browser stalls a write.
    if (writing) {
      pending = true;
      return;
    }
    const packet = new DataView(new ArrayBuffer(pairing?.menus ? 16 : 8));
    packet.setUint16(0, sequence++, true);
    // The Mac times out this direction itself. Late telemetry must not cut
    // the controls, and re-arming the pedals must not center the wheel.
    const transmitting = driving && now >= neutralUntil;
    if (driving) packet.setInt16(2, Math.round(steer * 32767), true);
    if (transmitting) {
      // Nitro alone is full gas as well. In a plane that button only lifts the nose.
      packet.setUint8(4, gas.pointer === null && (nitro.pointer === null || menu.title === "Plane") ? 0 : 255);
      packet.setUint8(5, brake.pointer === null ? 0 : 255);
    }
    // The high bits are held input. Repair and pause keep their own acknowledgement.
    const drift = transmitting && pairing?.canDrift && handbrake.pointer !== null;
    const boost = transmitting && pairing?.latest && nitro.pointer !== null;
    packet.setUint8(6, command | (drift ? 0x80 : 0) | (boost ? 0x40 : 0));
    packet.setUint8(7, commandId);
    if (touched) {
      packet.setUint8(8, touched.action);
      packet.setInt8(9, touched.index);
    }
    if (pairing?.menus) {
      const place = touched?.place;
      packet.setInt16(10, place === undefined ? Math.round(pad.x * 1000) : Math.round(place * 1000), true);
      packet.setInt16(12, Math.round(pad.y * 1000), true);
      packet.setInt8(14, Math.round(pad.zoom * 64));
      packet.setUint8(15, (pad.touching ? 0x80 : 0) | (transmitting && lookingBack ? 0x40 : 0) | (transmitting && resetting ? 0x20 : 0));
    }
    writing = true;
    writer.write(new Uint8Array(packet.buffer)).then(() => {
      writing = false;
      if (pending) {
        pending = false;
        send();
      }
    }, close);
  }

  function tick() {
    const now = performance.now();
    if (now - lastReply > 3000) return close();
    const elapsed = now - lastTick;
    // If the browser itself stopped scheduling input, re-arm older Mac
    // builds with a short neutral interval. A held thumb stays captured.
    if (driving && elapsed > 170) neutralUntil = now + 65;
    lastTick = now;
    if (motion && driving && !document.hidden && now - Math.max(lastSample, lastReading) > retryAfter &&
        now - lastBind > (now - Math.max(connectedAt, lastSample) < 1800 ? retryAfter : 1200)) {
      bindSensors(true);
    }
    if (heldKey && now > repeatAt && command === NONE) {
      repeatAt = now + 110;
      press(heldKey);
    }
    send();
    const period = driving || command || state === -1 ? 1000 / 60 : 50;
    nextTick = Math.max(nextTick + period, now + period / 2);
    timer = setTimeout(tick, nextTick - performance.now());
  }

  /** @param {DataView} reply */
  function receive(reply) {
    if (reply.byteLength > 5) {
      const sequence = reply.getUint16(reply.byteLength - 2, true);
      const step = (sequence - lastSequence) & 0xffff;
      if (lastSequence >= 0 && (!step || step >= 0x8000)) return;
      lastSequence = sequence;
    }
    const now = performance.now();
    const previous = state;
    state = reply.getUint8(0);
    // The Mac pauses when the phone falls silent. Nobody asked for that, so drive on.
    if (driving && state === PAUSED && now - lastReply > 1000) startRequested = true;
    lastReply = now;
    // Planes and boats have no gears, but a boat goes astern.
    gear.textContent = reply.getUint8(1) ? names[menu.title] ? "" : String(reply.getUint8(1)) : "R";
    mph.textContent = String(reply.getUint16(2, true));
    mph.classList.toggle("long", mph.textContent.length > 3);
    const before = more;
    const last = pairing?.latest ? reply.getUint8(5) : 0;
    if (pairing?.menus) nitro.button.style.setProperty("--charge", last / 2.55 + "%");
    else more = last;
    nitro.button.classList.toggle("empty", !(pairing?.menus ? last : last & 0x10));
    if (previous === -1) {
      welcome.hidden = true;
      wheel.hidden = false;
    }

    const acknowledged = command !== NONE && reply.getUint8(4) === commandId;
    if (acknowledged) {
      if (command === TOUCH) driving = state === DRIVING && !suspended;
      else if (command !== REPAIR && command !== JOIN) driving = command === DRIVE && state === DRIVING && !suspended;
      command = NONE;
    }
    // Whoever picks up the phone in a menu wants to use the menu.
    if (state === MENU) startRequested = false;
    // A Mac-side resume is authoritative. For brief interruptions, wait
    // for a fresh reply and the pause acknowledgement before resuming.
    if (state !== DRIVING || suspended || document.hidden) driving = false;
    else if (command === NONE && previous !== DRIVING) driving = true;
    if (!driving) neutral();
    if (startRequested && command === NONE && !suspended && !document.hidden && state !== ELSEWHERE) {
      startRequested = false;
      if (state !== DRIVING) return request(DRIVE);
      driving = true;
    }
    if (acknowledged || state !== previous || more !== before) {
      updateControls();
      if (command === NONE && taps.length) request(/** @type {number | Entry} */ (taps.shift()));
      else send();
    }
  }

  // Both event types use the phone's physical axes, including in portrait.
  // Some browsers report opposite gravity signs. Match each source once,
  // using the other stream when available, then keep the same landscape end.
  /** @param {number} x @param {number} y @param {number} now */
  function side(x, y, now) {
    if (now - lastSample < 500) return Math.sign(x * Math.cos(angle) + y * Math.sin(angle));
    return Math.abs(x) >= Math.abs(y) ? Math.sign(x) : 0;
  }

  /** @param {number} x @param {number} y @param {number} now */
  function steerFromGravity(x, y, now) {
    lastGravity = now;
    // Full lock is 45 degrees, so a wheel held upside down is the other
    // landscape end. Turn both streams over together.
    if (x > -.85 * Math.hypot(x, y)) uprightAt = now;
    else if (now - uprightAt > 700) {
      motionSide = -motionSide;
      orientationSide = -orientationSide;
      uprightAt = now;
      x = -x;
      y = -y;
    }
    applySteering(Math.atan2(y, x), now);
  }

  /** @param {number} radians @param {number} now */
  function applySteering(radians, now) {
    drag = null;
    const dt = now - lastSample;
    lastSample = now;
    angle = radians;
    const degrees = angle * 180 / Math.PI;
    const travel = Math.max(0, Math.abs(degrees) - 1.6) / (45 - 1.6);
    const target = Math.sign(degrees) * Math.min(1, travel * (.6 + .4 * travel));
    // Follow a deliberate turn at once and only calm the tremble of a still hand.
    const quickness = steady ? (1 + 50 * Math.abs(target - tilt)) / 22 : 1 / 34;
    if (dt > staleAfter) tilt = target;
    else tilt += (target - tilt) * (1 - Math.exp(-dt * quickness));
    heartbeat();
  }

  // Send each reading as it arrives. iOS can also delay timer tasks while
  // tracking a finger, so the timer only fills in when these events stop.
  function heartbeat() {
    if (driving && performance.now() - lastTick > 10) {
      clearTimeout(timer);
      tick();
    }
  }

  /** @param {DeviceMotionEvent} event */
  function onMotion(event) {
    if (document.hidden) return;
    const now = performance.now();
    const dt = Math.min(50, now - Math.max(lastRate, lastGravity));
    lastRate = now;
    const g = event.accelerationIncludingGravity;
    if (!g || g.x === null || g.y === null || !Number.isFinite(g.x) || !Number.isFinite(g.y) ||
        Math.hypot(g.x, g.y) < 1.4) {
      // Some events carry only a rotation rate. It is a change in angle,
      // so integrate only across short gaps with a known landscape reference.
      const rate = event.rotationRate?.gamma;
      if (g && Number.isFinite(g.x) && Number.isFinite(g.y)) lastReading = now;
      if (rate != null && Number.isFinite(rate) && now - lastGravity < 1800 && now - lastGravity > 25) {
        const delta = Math.abs(rate) > .75 ? rate * dt * Math.PI / 180000 : 0;
        applySteering(Math.max(-Math.PI, Math.min(Math.PI, angle - delta)), now);
      }
      return;
    }
    lastReading = now;
    // With a gyro the phone also reports the push of the hands. Take it out,
    // because it bends the reading by several degrees in a quick twist.
    const push = event.rotationRate?.gamma != null ? event.acceleration : null;
    steady = push?.x != null;
    const x = g.x - (push?.x ?? 0), y = g.y - (push?.y ?? 0);
    motionSide ||= side(x, y, now);
    if (!motionSide) return;
    lastMotion = now;
    steerFromGravity(x * motionSide, y * motionSide, now);
  }

  /** @param {DeviceOrientationEvent} event */
  function onOrientation(event) {
    if (document.hidden || event.beta === null || event.gamma === null ||
        !Number.isFinite(event.beta) || !Number.isFinite(event.gamma)) return;
    const now = performance.now();
    lastReading = now;
    const beta = event.beta * Math.PI / 180;
    const x = -Math.cos(beta) * Math.sin(event.gamma * Math.PI / 180);
    const y = Math.sin(beta);
    if (Math.hypot(x, y) < .14) return;
    orientationSide ||= side(x, y, now);
    if (!orientationSide || now - lastMotion <= 80) return;
    steady = true;
    steerFromGravity(x * orientationSide, y * orientationSide, now);
  }

  function bindSensors(restart = false) {
    lastBind = performance.now();
    // Renew one stream at a time. Never leave a gap in both subscriptions,
    // and never treat an empty sensor event as a successful steering update.
    if (!restart || retryMotion) {
      window.removeEventListener("devicemotion", onMotion);
      window.addEventListener("devicemotion", onMotion, { signal });
    }
    if (!restart || !retryMotion) {
      window.removeEventListener("deviceorientation", onOrientation);
      window.addEventListener("deviceorientation", onOrientation, { signal });
      window.removeEventListener("deviceorientationabsolute", onOrientation);
      window.addEventListener("deviceorientationabsolute", onOrientation, { signal });
    }
    if (restart) retryMotion = !retryMotion;
  }

  async function restoreTilt() {
    if (retrying || slide.hidden || signal.aborted) return;
    retrying = true;
    slide.textContent = "Checking…";
    const granted = await enableMotion(true);
    if (signal.aborted) return;
    motion = granted || motion;
    if (motion) bindSensors();
    retrying = false;
  }

  slide.addEventListener("pointerdown", event => event.stopPropagation(), { signal });
  slide.addEventListener("pointerup", () => { void restoreTilt(); }, { signal });
  slide.addEventListener("click", event => {
    if (!event.detail) void restoreTilt();
  }, { signal });

  // Match the current landscape face when a browser that cannot lock
  // rotates to portrait. Never reset the pedals or steering on resize.
  const portrait = matchMedia("(orientation: portrait)");
  let reverseLayout = false;
  function layout() {
    if (!portrait.matches) {
      const angle = screen.orientation?.angle ?? window.orientation;
      if (angle === 90 || angle === -90 || angle === 270) reverseLayout = angle !== 90;
    }
    document.documentElement.classList.toggle("reverse", reverseLayout);
    if (drag) drag = null;
  }
  layout();
  portrait.addEventListener("change", layout, { signal });
  /** @param {PointerEvent} event */
  function horizontal(event) {
    if (!portrait.matches) return event.clientX;
    return reverseLayout ? innerHeight - event.clientY : event.clientY;
  }

  // The left thumb slides between brake, handbrake and nitro without lifting.
  // Between two of them it keeps the one it came from, and while it steers as well.
  /** @param {PointerEvent} event @param {typeof gas} from */
  function slideFoot(event, from) {
    if (from === gas || drag?.pointer === event.pointerId) return from;
    const to = pedals.find(({ button, pointer }) => {
      const rect = button.getBoundingClientRect();
      return button !== gas.button && pointer === null && event.clientX > rect.left && event.clientX < rect.right &&
        event.clientY > rect.top && event.clientY < rect.bottom;
    });
    if (!to) return from;
    hold(from, null);
    hold(to, event.pointerId);
    to.origin = from.origin;
    send();
    return to;
  }

  /** @param {PointerEvent} event @param {number} [origin] */
  function beginDrag(event, origin) {
    const onPedal = origin !== undefined;
    const rect = steering.getBoundingClientRect();
    const width = portrait.matches ? rect.height : rect.width;
    const offset = !portrait.matches ? rect.left : reverseLayout ? innerHeight - rect.bottom : rect.top;
    const extent = portrait.matches ? innerHeight : innerWidth;
    drag = {
      pointer: event.pointerId, pedal: onPedal,
      start: origin ?? (offset + width / 2),
      range: onPedal ? Math.min(90, extent * .16) : width * .45,
      value: 0,
    };
    drag.value = clamp((horizontal(event) - drag.start) / drag.range);
  }

  /** @param {PointerEvent} event */
  function move(event) {
    // The thumb may already have been down for minutes when tilt stops.
    const held = pedals.find(p => p.pointer === event.pointerId);
    if (held) {
      const pedal = slideFoot(event, held);
      if (performance.now() - lastSample < fadedAfter) pedal.origin = horizontal(event);
      else if (!drag && Math.abs(horizontal(event) - pedal.origin) > 4) beginDrag(event, pedal.origin);
    }
    if (drag?.pointer !== event.pointerId) return;
    drag.value = clamp((horizontal(event) - drag.start) / drag.range);
    heartbeat();
  }

  /** @param {PointerEvent} event */
  function release(event) {
    const pedal = pedals.find(p => p.pointer === event.pointerId);
    const steeringTouch = drag?.pointer === event.pointerId;
    if (!pedal && !steeringTouch) return;
    if (steeringTouch) drag = null;
    if (pedal) hold(pedal, null);
    send();
  }

  for (const pedal of pedals) {
    pedal.button.addEventListener("pointerdown", event => {
      if (!driving || event.button !== 0 || pedal.pointer !== null) return;
      event.preventDefault();
      pedal.button.setPointerCapture(event.pointerId);
      hold(pedal, event.pointerId);
      if (motion && performance.now() - Math.max(lastSample, lastReading) > retryAfter && performance.now() - lastBind > retryAfter) bindSensors(true);
      pedal.origin = horizontal(event);
      send();
    }, { signal });
  }

  steering.addEventListener("pointerdown", event => {
    if (!driving || event.button !== 0 || (drag && !drag.pedal) ||
        performance.now() - lastSample < staleAfter) return;
    event.preventDefault();
    steering.setPointerCapture(event.pointerId);
    beginDrag(event);
    send();
  }, { signal });
  window.addEventListener("pointermove", move, { signal });
  window.addEventListener("pointerup", release, { signal });
  window.addEventListener("pointercancel", release, { signal });
  window.addEventListener("lostpointercapture", release, { signal });
  // iOS may hand a long press to native touch handling even when Pointer
  // Events are captured. Suppress the default gesture only on the pedals.
  for (const { button } of pedals) {
    button.addEventListener("touchstart", e => {
      if (e.cancelable) e.preventDefault();
    }, { passive: false, signal });
  }
  wheel.addEventListener("contextmenu", event => event.preventDefault(), { signal });
  if (motion) bindSensors();
  if (screen.orientation) screen.orientation.addEventListener("change", layout, { signal });
  else window.addEventListener("orientationchange", layout, { signal });
  function requestRepair() {
    if (canRepair() && driving && command === NONE && !document.hidden) request(REPAIR);
  }
  // Held a little longer, a button does what the longer key on the Mac does.
  /** @param {HTMLElement} button @param {(on: boolean) => void} hold @param {() => void} [tap] */
  function longer(button, hold, tap) {
    /** @type {number | null} */
    let pointer = null;
    let waiting = 0;
    let held = false;
    button.addEventListener("pointerdown", event => {
      if (event.button !== 0 || !pairing?.menus || !driving || pointer !== null) return;
      pointer = event.pointerId;
      held = false;
      waiting = setTimeout(() => {
        hold(held = true);
        send();
      }, 300);
    }, { signal });
    // The button itself may be disabled by then.
    for (const type of ["pointerup", "pointercancel"]) window.addEventListener(type, event => {
      if (/** @type {PointerEvent} */ (event).pointerId !== pointer) return;
      pointer = null;
      clearTimeout(waiting);
      hold(false);
      if (!held && type === "pointerup") tap?.();
      send();
    }, { signal });
  }
  longer(repair, on => { resetting = on; });
  longer(look, on => { lookingBack = on; }, () => {
    const entry = viewEntry();
    if (entry && driving) press(entry);
  });

  // Browsers can suppress the click from a second finger while the first
  // is holding the gas. Handle touch on contact and keep keyboard activation.
  repair.addEventListener("pointerdown", event => {
    if (event.button !== 0) return;
    event.preventDefault();
    requestRepair();
  }, { signal });
  repair.addEventListener("click", event => {
    if (!event.detail) requestRepair();
  }, { signal });
  const act = () => {
    resume();
    if (driving) pause();
    else if (state === MENU) press(BACK);
    else if (command === NONE && state !== ELSEWHERE && !document.hidden) request(DRIVE);
  };
  action.addEventListener("pointerup", event => {
    if (event.button === 0 && action.contains(document.elementFromPoint(event.clientX, event.clientY))) act();
  }, { signal });
  action.addEventListener("click", event => {
    if (!event.detail) act();
  }, { signal });
  for (const [id, key] of /** @type {[string, number][]} */ ([["up", UP], ["down", DOWN], ["left", LEFT], ["right", RIGHT],
      ["select", SELECT], ["again", AGAIN], ["level", LEVEL], ["next", NEXT], ["exit", EXIT], ["join", JOIN]])) {
    const button = element(id);
    const choose = () => press(key === JOIN && menu.main ? menu.main : key === AGAIN && !join.hidden ? JOIN : key);
    button.addEventListener("pointerdown", event => {
      // A thumb still busy with the pedals must not choose what appears under it.
      if (event.button !== 0 || performance.now() - viewSince < 350) return;
      event.preventDefault();
      choose();
      if (key > RIGHT) return;
      heldKey = key;
      repeatAt = performance.now() + 380;
    }, { signal });
    button.addEventListener("click", event => {
      if (!event.detail) choose();
    }, { signal });
    for (const type of ["pointerup", "pointercancel", "lostpointercapture"])
      button.addEventListener(type, () => { heldKey = NONE; }, { signal });
  }
  function suspend() {
    suspended = true;
    pause(true);
  }
  function resume() {
    if (document.hidden || !suspended) return;
    suspended = false;
    connectedAt = performance.now();
    lastSample = lastMotion = lastGravity = lastRate = lastReading = -Infinity;
    tilt = 0;
    if (motion) bindSensors(true);
    send();
  }
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) suspend();
    else resume();
  }, { signal });
  window.addEventListener("blur", () => {
    // Browser chrome can transfer focus momentarily during a long press.
    // Actual tab suspension is still handled immediately by visibilitychange.
    clearTimeout(focusTimer);
    focusTimer = setTimeout(() => {
      if (!document.hasFocus() && (document.hidden || pedals.every(p => p.pointer === null))) suspend();
    }, 250);
  }, { signal });
  window.addEventListener("focus", () => {
    clearTimeout(focusTimer);
    resume();
  }, { signal });
  window.addEventListener("pageshow", () => {
    resume();
    if (motion && !document.hidden) bindSensors(true);
  }, { signal });
  window.addEventListener("pagehide", event => {
    suspend();
    if (!event.persisted) request(DISCONNECT);
  }, { signal });
  signal.addEventListener("abort", () => {
    clearTimeout(timer);
    clearTimeout(focusTimer);
    neutral();
  });

  // Confirm the local link with neutral input before Drive.
  tick();
  return { receive, show, resumes: () => driving || startRequested || command === DRIVE };
}
