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
    origin: 0,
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
      pedal.button.classList.remove("held");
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
    const packet = new DataView(new ArrayBuffer(8));
    packet.setUint16(0, sequence++, true);
    // The Mac times out this direction itself. Late telemetry must not cut
    // the controls, and re-arming the pedals must not center the wheel.
    const transmitting = driving && now >= neutralUntil;
    if (driving) packet.setInt16(2, Math.round(steer * 32767), true);
    if (transmitting) {
      packet.setUint8(4, gas.pointer === null ? 0 : 255);
      packet.setUint8(5, brake.pointer === null ? 0 : 255);
    }
    // The high bit is held input. Repair and pause keep their own acknowledgement.
    const drift = transmitting && pairing?.canDrift && handbrake.pointer !== null;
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
    // If the browser itself stopped scheduling input, re-arm older Mac
    // builds with a short neutral interval. A held thumb stays captured.
    if (driving && elapsed > 170) neutralUntil = now + 65;
    lastTick = now;
    if (motion && driving && !document.hidden && now - Math.max(lastSample, lastReading) > retryAfter &&
        now - lastBind > (now - Math.max(connectedAt, lastSample) < 1800 ? retryAfter : 1200)) {
      bindSensors(true);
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
    // Full lock is 30 degrees, so a wheel held upside down is the other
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
    // Calm around the middle, fully turned at 30 degrees.
    const reach = Math.min(1, Math.max(0, Math.abs(degrees) - 1.6) / (30 - 1.6));
    const travel = reach * (.65 + .35 * reach * reach);
    const target = Math.sign(degrees) * travel * (.6 + .4 * travel);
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
    const pedal = pedals.find(p => p.pointer === event.pointerId);
    if (pedal) {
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
    if (pedal) {
      pedal.pointer = null;
      pedal.button.classList.remove("held");
    }
    send();
  }

  for (const pedal of pedals) {
    pedal.button.addEventListener("pointerdown", event => {
      if (!driving || event.button !== 0 || pedal.pointer !== null) return;
      event.preventDefault();
      pedal.button.setPointerCapture(event.pointerId);
      pedal.pointer = event.pointerId;
      pedal.button.classList.add("held");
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
    resume();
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
    try { screen.orientation?.unlock?.(); } catch {}
    if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
  });

  // Confirm the local link with neutral input and command ID zero before Drive.
  tick();
  return { receive };
}
