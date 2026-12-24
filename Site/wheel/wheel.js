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
const message = element("message");
const mph = element("mph");
const gear = element("gear");
const steering = element("steering");
const needle = element("needle");
const slide = element("slide");

function pairingFromFragment() {
  const fragment = location.hash;
  if (fragment) history.replaceState(null, "", location.pathname);
  if (location.origin !== "https://racing-project-gamma.vercel.app" || !/^\/wheel\/?$/.test(location.pathname)) return null;
  const match = /^#(\d{1,3}(?:\.\d{1,3}){3}):([1-9]\d{0,4})\/([\w-]{21}[AQgw])\/([\w-]{42}[AEIMQUYcgkosw048])(?:\/([23]))?$/.exec(fragment);
  if (!match) return null;

  const [, address, port, token, pin, version] = match;
  const octets = address.split(".").map(Number);
  if (octets.join(".") !== address || octets.some(n => n > 255) || Number(port) > 65535) return null;
  const [a, b] = octets;
  if (!(a === 10 || (a === 172 && b >= 16 && b <= 31) ||
        (a === 192 && b === 168) || (a === 169 && b === 254))) return null;

  const bytes = atob(pin.replace(/-/g, "+").replace(/_/g, "/") + "=");
  const value = Uint8Array.from(bytes, c => c.charCodeAt(0));
  return { url: `https://${address}:${port}/drive/${token}`, value, canRepair: !!version, canDrift: version === "3" };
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

const NONE = 0, DRIVE = 1, PAUSE = 2, DISCONNECT = 3, REPAIR = 4;
const PAIRED = 0, DRIVING = 1, MENU = 3;
/** @param {number} value */
const clamp = value => Math.max(-1, Math.min(1, value));

async function enableMotion() {
  if (!window.DeviceMotionEvent) return false;
  try {
    if ("requestPermission" in DeviceMotionEvent && typeof DeviceMotionEvent.requestPermission === "function" &&
        await DeviceMotionEvent.requestPermission() !== "granted") return false;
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

  const events = new AbortController();
  const { signal } = events;
  /** @type {WebTransport | undefined} */
  let transport;
  let timeout = 0;
  let paired = false;
  /** @type {WakeLockSentinel | undefined} */
  let wakeLock;

  function close() {
    if (signal.aborted) return;
    events.abort();
    clearTimeout(timeout);
    wakeLock?.release().catch(() => {});
    transport?.close();
    if (paired) showStart("Disconnected. " + scanAgain, false);
    else showStart("Join your Mac’s Wi-Fi and allow local network access in Settings. You can still drive on your Mac.", true);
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

  try {
    transport = new WebTransport(pairing.url, {
      allowPooling: false,
      requireUnreliable: true,
      serverCertificateHashes: [{ algorithm: "sha-256", value: pairing.value }],
    });
    transport.closed.then(close, close);
    timeout = setTimeout(close, 10000);
    await transport.ready;
    if (signal.aborted || document.hidden) return close();
    clearTimeout(timeout);
    paired = true;
    /** @type {WebTransportDatagramDuplexStream & {createWritable?: () => WritableStream<Uint8Array>}} */
    const datagrams = transport.datagrams;
    datagrams.incomingMaxAge = 160;
    datagrams.outgoingMaxAge = 80;
    const reader = datagrams.readable.getReader();
    const writer = (datagrams.createWritable?.() ?? datagrams.writable).getWriter();
    const controls = controller(writer, signal, close, motion);

    document.addEventListener("visibilitychange", () => {
      if (!document.hidden) keepAwake();
    }, { signal });
    keepAwake();

    while (!signal.aborted) {
      const { value, done } = await reader.read();
      if (done) break;
      if (!signal.aborted && (value.byteLength === 7 || value.byteLength === 5) && value[0] <= MENU && value[1] <= 9) {
        controls.receive(new DataView(value.buffer, value.byteOffset, value.byteLength));
      }
    }
  } catch {
    // Browser errors may contain the private pairing URL.
  } finally {
    close();
  }
}

/**
 * @param {WritableStreamDefaultWriter<Uint8Array>} writer
 * @param {AbortSignal} signal
 * @param {() => void} close
 * @param {boolean} motion
 */
function controller(writer, signal, close, motion) {
  const pedals = ["gas", "brake", "handbrake"].map(id => ({
    button: /** @type {HTMLButtonElement} */ (element(id)),
    pointer: /** @type {number | null} */ (null),
    pressure: 0,
    /** @param {number} value */
    setPressure(value) {
      if (this.pressure === value) return;
      this.pressure = value;
      this.button.style.setProperty("--pressure", String(value));
      this.button.classList.toggle("held", value > 0);
    },
  }));
  const [gas, brake, handbrake] = pedals;
  handbrake.button.hidden = !pairing?.canDrift;
  let state = -1;
  let startRequested = true;
  let suspended = document.hidden;
  let sequence = 0;
  let command = NONE;
  let commandId = 0;
  let driving = false;
  let lastReply = performance.now();
  let lastSequence = -1;
  let lastTick = lastReply;
  let nextTick = lastTick;
  let timer = 0;
  let writing = false;
  let pending = false;

  let landscapeSide = 0;
  let lastSample = -Infinity;
  let tilt = 0;
  /** @type {{pointer: number, pedal: boolean, start: number, range: number, value: number} | null} */
  let drag = null;

  function updateControls() {
    for (const { button } of pedals) button.disabled = !driving;
    // A repair must never interrupt a held pedal or block Pause.
    repair.disabled = !pairing?.canRepair || !driving || command !== NONE;
    repair.textContent = !pairing?.canRepair ? "Q on Mac to repair" : command === REPAIR ? "Repairing…" : "Repair";
    action.disabled = (command !== NONE && command !== REPAIR) || state === MENU;
    action.classList.toggle("resume", !driving && !action.disabled);
    action.textContent = state === MENU ? "Use your Mac"
      : command === DRIVE ? "Starting…"
      : command === PAUSE ? "Pausing…"
      : driving ? "Pause" : state === PAIRED ? "Drive" : "Resume";
  }

  function neutral() {
    drag = null;
    for (const pedal of pedals) {
      pedal.pointer = null;
      pedal.setPressure(0);
    }
  }

  /** @param {number} next */
  function request(next) {
    if (next !== REPAIR) {
      driving = false;
      neutral();
    }
    command = next;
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
    if (driving && (document.hidden || now - lastReply > 180 || now - lastTick > 180)) {
      pause(true);
      return;
    }
    const hasTilt = now - lastSample < 250;
    if (hasTilt !== slide.hidden) slide.hidden = hasTilt;
    const steer = drag ? drag.value : hasTilt ? tilt : 0;
    needle.style.left = (50 + 50 * steer) + "%";

    // Keep only the latest input if the browser stalls a write.
    if (writing) {
      pending = true;
      return;
    }
    const packet = new DataView(new ArrayBuffer(8));
    packet.setUint16(0, sequence++, true);
    if (driving) {
      packet.setInt16(2, Math.round(steer * 32767), true);
      packet.setUint8(4, Math.round(gas.pressure * 255));
      packet.setUint8(5, Math.round(brake.pressure * 255));
    }
    // The high bit is held input. Repair and pause keep their own acknowledgement.
    const drift = driving && pairing?.canDrift && handbrake.pressure > 0;
    packet.setUint8(6, command | (drift ? 0x80 : 0));
    packet.setUint8(7, commandId);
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
    if (state !== -1 && (elapsed > 180 || now - lastReply > 180)) pause(true);
    lastTick = now;
    for (const pedal of pedals) {
      if (pedal.pointer !== null) {
        const ramp = pedal === gas ? 115 : 72;
        pedal.setPressure(Math.min(1, pedal.pressure + elapsed / ramp));
      }
    }
    send();
    const period = driving || command || state === -1 ? 1000 / 60 : 50;
    nextTick = Math.max(nextTick + period, now + period / 2);
    timer = setTimeout(tick, nextTick - performance.now());
  }

  /** @param {DataView} reply */
  function receive(reply) {
    if (reply.byteLength === 7) {
      const sequence = reply.getUint16(5, true);
      const step = (sequence - lastSequence) & 0xffff;
      if (lastSequence >= 0 && (!step || step >= 0x8000)) return;
      lastSequence = sequence;
    }
    const now = performance.now();
    if (state !== -1 && (now - lastReply > 180 || now - lastTick > 180)) pause(true);
    lastReply = now;
    const previous = state;
    state = reply.getUint8(0);
    gear.textContent = String(reply.getUint8(1) || "R");
    mph.textContent = String(reply.getUint16(2, true));
    if (previous === -1) {
      welcome.hidden = true;
      wheel.hidden = false;
    }

    const acknowledged = command !== NONE && reply.getUint8(4) === commandId;
    if (acknowledged) {
      if (command !== REPAIR) driving = command === DRIVE && state === DRIVING && !suspended;
      command = NONE;
    }
    // A Mac-side resume is authoritative. For brief interruptions, wait
    // for a fresh reply and the pause acknowledgement before resuming.
    if (state !== DRIVING || suspended || document.hidden) driving = false;
    else if (command === NONE && previous !== DRIVING) driving = true;
    if (!driving) neutral();
    if (startRequested && command === NONE && !suspended && !document.hidden && state !== MENU) {
      startRequested = false;
      if (state !== DRIVING) return request(DRIVE);
      driving = true;
    }
    if (acknowledged || state !== previous) {
      updateControls();
      send();
    }
  }

  /** @param {DeviceMotionEvent} event */
  function onMotion(event) {
    const g = event.accelerationIncludingGravity;
    if (!g || g.x === null || g.y === null || !Number.isFinite(g.x) || !Number.isFinite(g.y) || document.hidden) return;
    // A nearly flat phone has no reliable in-plane gravity direction.
    if (Math.hypot(g.x, g.y) < 2.4) return;
    const now = performance.now();
    if (now - event.timeStamp > 180) return;
    // Gravity is in device coordinates, independent of browser layout.
    // Choose the end held on the left once. Keep an exact landscape zero
    // even after crossing portrait, pausing or losing sensor samples.
    if (!landscapeSide) {
      if (Math.abs(g.x) < Math.abs(g.y)) return;
      landscapeSide = Math.sign(g.x);
    }
    if (drag?.pedal) drag = null;
    const dt = now - lastSample;
    lastSample = now;
    const degrees = Math.atan2(landscapeSide * g.y, landscapeSide * g.x) * 180 / Math.PI;
    const travel = Math.max(0, Math.abs(degrees) - 1.6) / (32 - 1.6);
    const target = Math.sign(degrees) * Math.min(1, travel * (.68 + .32 * travel));
    if (dt > 250) tilt = target;
    else tilt += (target - tilt) * (1 - Math.exp(-dt / 34));
  }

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

  /** @param {PointerEvent} event @param {boolean} onPedal */
  function beginDrag(event, onPedal) {
    if (drag) return;
    const rect = steering.getBoundingClientRect();
    const width = portrait.matches ? rect.height : rect.width;
    const offset = !portrait.matches ? rect.left : reverseLayout ? innerHeight - rect.bottom : rect.top;
    const extent = portrait.matches ? innerHeight : innerWidth;
    drag = {
      pointer: event.pointerId, pedal: onPedal,
      start: onPedal ? horizontal(event) : offset + width / 2,
      range: onPedal ? Math.min(90, extent * .16) : width * .45,
      value: 0,
    };
    move(event);
  }

  /** @param {PointerEvent} event */
  function move(event) {
    if (drag?.pointer !== event.pointerId) return;
    drag.value = clamp((horizontal(event) - drag.start) / drag.range);
  }

  /** @param {PointerEvent} event */
  function release(event) {
    const pedal = pedals.find(p => p.pointer === event.pointerId);
    const steeringTouch = drag?.pointer === event.pointerId;
    if (!pedal && !steeringTouch) return;
    if (steeringTouch) drag = null;
    if (pedal) {
      pedal.pointer = null;
      pedal.setPressure(0);
    }
    send();
  }

  for (const pedal of pedals) {
    pedal.button.addEventListener("pointerdown", event => {
      if (!driving || event.button !== 0 || pedal.pointer !== null) return;
      event.preventDefault();
      pedal.button.setPointerCapture(event.pointerId);
      pedal.pointer = event.pointerId;
      pedal.setPressure(pedal === handbrake ? 1 : .16);
      if (!slide.hidden) beginDrag(event, true);
      send();
    }, { signal });
  }

  steering.addEventListener("pointerdown", event => {
    if (!driving || event.button !== 0 || drag) return;
    event.preventDefault();
    steering.setPointerCapture(event.pointerId);
    beginDrag(event, false);
    send();
  }, { signal });
  window.addEventListener("pointermove", move, { signal });
  window.addEventListener("pointerup", release, { signal });
  window.addEventListener("pointercancel", release, { signal });
  window.addEventListener("lostpointercapture", release, { signal });
  if (motion) window.addEventListener("devicemotion", onMotion, { signal });
  if (screen.orientation) screen.orientation.addEventListener("change", layout, { signal });
  else window.addEventListener("orientationchange", layout, { signal });
  function requestRepair() {
    if (pairing?.canRepair && driving && command === NONE && !document.hidden) request(REPAIR);
  }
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
  action.addEventListener("click", () => {
    if (driving) pause();
    else if (command === NONE && state !== MENU && !document.hidden) request(DRIVE);
  }, { signal });
  function suspend() {
    suspended = true;
    pause(true);
  }
  function resume() {
    if (document.hidden || !suspended) return;
    suspended = false;
    lastSample = -Infinity;
    tilt = 0;
    send();
  }
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) suspend();
    else resume();
  }, { signal });
  window.addEventListener("blur", suspend, { signal });
  window.addEventListener("focus", resume, { signal });
  window.addEventListener("pagehide", event => {
    suspend();
    if (!event.persisted) request(DISCONNECT);
  }, { signal });
  signal.addEventListener("abort", () => {
    clearTimeout(timer);
    neutral();
    try { screen.orientation?.unlock?.(); } catch {}
    if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
  });

  // Confirm the local link with neutral input and command ID zero before Drive.
  tick();
  return { receive };
}
