// The menus of the game, drawn from what the Mac says there is to touch.

/** @typedef {{role: string, main: boolean, off: boolean, focus: boolean, action: number, index: number, label: string, value: string, place?: number}} Entry */
/** @typedef {{open: boolean, title: string, note: string, entries: Entry[], main?: Entry}} Menu */

/** @param {string} id */
const element = id => /** @type {HTMLElement} */ (document.getElementById(id));

/**
 * One line for the menu, then one for each button with a name.
 * @param {string} text @returns {Menu}
 */
export function parse(text) {
  const [head, ...lines] = text.split("\n");
  const [kind, title = "", note = ""] = head.split("\t");
  const entries = lines.map(line => {
    const [marks, action, index, label = "", value = ""] = line.split("\t");
    return {
      role: marks[0], main: marks.includes("!"), off: marks.includes("-"), focus: marks.includes("*"),
      action: Number(action), index: Number(index), label, value,
    };
  });
  return { open: kind === "menu", title, note, entries, main: entries.find(e => e.main) };
}

// The page may be turned for a phone that keeps an upright viewport.
const upright = matchMedia("(orientation: portrait)");
/** @param {number} x @param {number} y */
function turned(x, y) {
  if (!upright.matches) return { x, y };
  return document.documentElement.classList.contains("reverse") ? { x: -y, y: x } : { x: y, y: -x };
}

/**
 * Chrome never scrolls a list on a turned page, so there the finger moves it here and it rolls on when let go.
 * @param {HTMLElement} list @param {AbortSignal} signal
 */
function scrollTurned(list, signal) {
  /** @type {number | null} */
  let finger = null;
  let from = 0, start = 0, at = 0, time = 0, speed = 0, frame = 0;
  let moved = false; // Then letting go chooses nothing.
  /** @param {number} now */
  const roll = now => {
    const before = list.scrollTop;
    list.scrollTop = at += speed * (now - time);
    speed *= Math.exp((time - now) / 325);
    time = now;
    frame = Math.abs(speed) > .04 && (list.scrollTop !== before || Math.abs(at - before) < 1) ? requestAnimationFrame(roll) : 0;
  };
  list.addEventListener("pointerdown", event => {
    if (finger !== null || !upright.matches || /** @type {Element} */ (event.target).closest(".slider")) return;
    moved = frame !== 0 && Math.abs(speed) > .15; // The touch only stops a list that still rolls.
    cancelAnimationFrame(frame);
    frame = speed = 0;
    finger = event.pointerId;
    from = turned(event.clientX, event.clientY).y;
    start = at = list.scrollTop;
    time = event.timeStamp;
  }, { signal });
  list.addEventListener("pointermove", event => {
    if (event.pointerId !== finger) return;
    const way = from - turned(event.clientX, event.clientY).y;
    if (!moved && Math.abs(way) < 8) return;
    // The button below must not repeat any longer.
    if (!list.hasPointerCapture(finger)) list.setPointerCapture(finger);
    moved = true;
    const next = start + way, dt = event.timeStamp - time;
    if (dt > 0) speed += (1 - Math.exp(-dt / 30)) * ((next - at) / dt - speed);
    list.scrollTop = at = next;
    time = event.timeStamp;
  }, { signal });
  for (const type of ["pointerup", "pointercancel"]) list.addEventListener(type, event => {
    if (/** @type {PointerEvent} */ (event).pointerId !== finger) return;
    finger = null;
    if (!moved || event.timeStamp - time > 60) return;
    at = list.scrollTop;
    time = performance.now();
    frame = requestAnimationFrame(roll);
  }, { signal });
  list.addEventListener("click", event => {
    if (moved && event.detail) event.stopPropagation();
    moved = false;
  }, { capture: true, signal });
}

/**
 * @param {(entry: Entry, repeated?: boolean) => void} press
 * @param {(x: number, y: number, zoom: number, touching: boolean) => void} drag Over the pad, in shares of its shorter side, and doublings.
 * @param {AbortSignal} signal
 */
export function panel(press, drag, signal) {
  const back = element("back"), main = element("main"), list = element("rows");
  /** @type {Entry | undefined} */
  let backEntry;
  /** @type {Entry | undefined} */
  let mainEntry;
  let focused = "";
  let title = "";

  /**
   * In a list the thumb may still want to scroll, so only letting go counts there.
   * @param {HTMLElement} button @param {() => Entry | undefined} entry @param {boolean} [scrolls] @param {boolean} [repeats]
   */
  function touch(button, entry, scrolls, repeats) {
    let timer = 0;
    let used = false;
    /** @param {boolean} [repeated] */
    const go = repeated => {
      const now = entry();
      if (now && !now.off) press(now, repeated);
    };
    const again = () => {
      used = true;
      go(true);
      timer = setTimeout(again, 110);
    };
    button.addEventListener("pointerdown", event => {
      if (event.button !== 0) return;
      used = !scrolls;
      if (used) {
        event.preventDefault();
        go();
      }
      clearTimeout(timer);
      if (repeats) timer = setTimeout(again, 380);
    }, { signal });
    button.addEventListener("click", event => {
      if (!used || !event.detail) go();
      used = false;
    }, { signal });
    for (const type of ["pointerup", "pointercancel", "lostpointercapture"])
      button.addEventListener(type, () => clearTimeout(timer), { signal });
    signal.addEventListener("abort", () => clearTimeout(timer));
  }

  /** @param {HTMLElement} parent @param {string} tag @param {string} name */
  function add(parent, tag, name) {
    const node = document.createElement(tag);
    node.className = name;
    parent.append(node);
    return node;
  }

  /** @param {HTMLElement} parent @param {string} name */
  function arrow(parent, name) {
    const button = add(parent, "button", name);
    button.append(/** @type {Node} */ (back.firstElementChild).cloneNode(true));
    return button;
  }

  // Elements stay for as long as the connection. A thumb that rests on one must not lose it to the next value.
  /**
   * @template T
   * @param {HTMLElement} parent @param {() => {root: HTMLElement, show: (item: T) => void}} create
   */
  function pool(parent, create) {
    /** @type {{root: HTMLElement, show: (item: T) => void}[]} */
    const nodes = [];
    parent.replaceChildren();
    /** @param {T[]} items */
    return items => {
      while (nodes.length < items.length) {
        nodes.push(create());
        parent.append(nodes[nodes.length - 1].root);
      }
      nodes.forEach(({ root, show }, i) => {
        root.hidden = i >= items.length;
        if (!root.hidden) show(items[i]);
      });
    };
  }

  /** @param {boolean} scrolls */
  const plain = scrolls => () => {
    /** @type {Entry} */
    let entry;
    const root = document.createElement("button");
    touch(root, () => entry, scrolls);
    return {
      root,
      /** @param {Entry} next */
      show(next) {
        entry = next;
        root.textContent = next.label;
        root.classList.toggle("off", next.off);
      },
    };
  };

  const swatch = () => {
    /** @type {Entry} */
    let entry;
    const root = document.createElement("button");
    root.className = "swatch";
    touch(root, () => entry, true);
    return {
      root,
      /** @param {Entry} next */
      show(next) {
        entry = next;
        root.ariaLabel = `${next.label} ${next.index + 1}`;
        root.ariaPressed = String(next.focus);
        root.style.setProperty("--paint", "#" + Number(next.value).toString(16).padStart(6, "0"));
      },
    };
  };

  // One finger moves, two bring closer, a tap takes what is near.
  const surface = element("pad");
  /** @type {Entry | undefined} */
  let padEntry;
  /** @type {Map<number, {x: number, y: number}>} */
  const fingers = new Map();
  let still = false;
  let since = 0;
  const apart = () => {
    const [a, b] = [...fingers.values()];
    return b ? Math.hypot(a.x - b.x, a.y - b.y) : 0;
  };
  surface.addEventListener("pointerdown", event => {
    event.preventDefault();
    surface.setPointerCapture(event.pointerId);
    still = !fingers.size;
    since = event.timeStamp;
    fingers.set(event.pointerId, { x: event.clientX, y: event.clientY });
    drag(0, 0, 0, true);
  }, { signal });
  surface.addEventListener("pointermove", event => {
    const finger = fingers.get(event.pointerId);
    if (!finger) return;
    const before = apart(), way = turned(event.clientX - finger.x, event.clientY - finger.y);
    if (still && Math.hypot(way.x, way.y) < 8) return;
    still = false;
    finger.x = event.clientX;
    finger.y = event.clientY;
    const now = apart(), side = Math.min(surface.offsetWidth, surface.offsetHeight) * fingers.size;
    drag(way.x / side, way.y / side, before && now ? Math.log2(now / before) : 0, true);
  }, { signal });
  for (const type of ["pointerup", "pointercancel"]) surface.addEventListener(type, event => {
    if (!fingers.delete(/** @type {PointerEvent} */ (event).pointerId)) return;
    drag(0, 0, 0, fingers.size > 0);
    if (still && type === "pointerup" && event.timeStamp - since < 400 && padEntry) press(padEntry);
    still = false;
  }, { signal });

  /** @typedef {{pick?: Entry, less?: Entry, more?: Entry, slide?: Entry, paints: Entry[]}} Row */
  const row = () => {
    /** @type {Row} */
    let now;
    const root = document.createElement("div");
    root.className = "row";
    const pick = add(root, "button", "pick"), label = add(pick, "span", "label"), plainValue = add(pick, "span", "value");
    const change = add(root, "div", "change");
    const less = arrow(change, "less"), value = add(change, "span", "value"), slider = add(change, "div", "slider"), more = arrow(change, "more");
    const track = add(slider, "div", "track");
    let sliding = false;
    /** @param {number} place */
    const put = place => track.style.setProperty("--place", 100 * place + "%");
    /** @param {PointerEvent} event */
    const slide = event => {
      if (!sliding || !now.slide) return;
      const box = track.getBoundingClientRect();
      const way = turned(event.clientX - (box.left + box.right) / 2, event.clientY - (box.top + box.bottom) / 2);
      const place = Math.max(0, Math.min(1, .5 + way.x / Math.max(box.width, box.height)));
      put(place);
      press({ ...now.slide, place });
    };
    slider.addEventListener("pointerdown", event => {
      if (event.button !== 0) return;
      event.preventDefault();
      slider.setPointerCapture(event.pointerId);
      sliding = true;
      slide(event);
    }, { signal });
    slider.addEventListener("pointermove", slide, { signal });
    for (const type of ["pointerup", "pointercancel"]) slider.addEventListener(type, () => { sliding = false; }, { signal });
    const colors = add(root, "div", "colors"), paints = pool(colors, swatch);
    touch(pick, () => now.pick, true);
    touch(less, () => now.less, true, true);
    touch(more, () => now.more, true, true);
    return {
      root,
      /** @param {Row} next */
      show(next) {
        now = next;
        const entry = /** @type {Entry} */ (next.pick ?? next.less ?? next.more);
        const painted = next.paints.length > 0, changes = !!(next.less && next.more) && !painted;
        root.classList.toggle("focus", [next.pick, next.less].some(e => e?.focus));
        root.classList.toggle("fixed", !next.pick);
        label.textContent = entry.label;
        plainValue.textContent = changes && !next.slide ? "" : entry.value;
        value.textContent = next.slide ? "" : entry.value;
        slider.hidden = !next.slide;
        if (next.slide && !sliding) put(Number(next.slide.value));
        change.hidden = !changes;
        colors.hidden = !painted;
        paints(next.paints);
        for (const [button, end, what] of /** @type {[HTMLElement, Entry | undefined, string][]} */ ([
          [less, next.less, "previous"], [more, next.more, "next"]])) {
          button.classList.toggle("off", !!end?.off);
          button.ariaLabel = `${entry.label}, ${what}`;
        }
      },
    };
  };

  const showRows = pool(list, row);
  const showKeys = pool(element("keys"), plain(false));
  const showPaints = pool(element("paints"), swatch);
  const showChoices = pool(element("choices"), plain(true));
  // A friend sends the code to the phone, not to the Mac.
  /** @type {Entry[]} */
  let keyEntries = [];
  let typed = 0;
  const paste = element("paste");
  paste.addEventListener("click", async () => {
    const text = (await navigator.clipboard.readText().catch(() => "")).toUpperCase().match(/\b[A-Z0-9]{6}\b/g) ?? [];
    const letters = text.map(code => [...code].map(c => keyEntries.find(e => e.label === c))).find(code => code.every(Boolean));
    const erase = keyEntries[keyEntries.length - 1];
    if (!letters) return;
    for (let i = 0; i < typed; ++i) press(erase);
    for (const letter of letters) press(/** @type {Entry} */ (letter));
  }, { signal });
  for (const scroller of [list, element("choices")]) scrollTurned(scroller, signal);
  touch(back, () => backEntry);
  touch(main, () => mainEntry);

  /** @param {Menu} menu @param {boolean} [opened] It was not on the screen before. */
  return (menu, opened) => {
    /** @type {Row[]} */
    const rows = [];
    /** @type {Map<number, Row>} */
    const known = new Map();
    /** @type {Entry[]} */
    const keys = [];
    /** @type {Entry[]} */
    const paints = [];
    /** @type {Entry[]} */
    const choices = [];
    backEntry = padEntry = undefined;
    /** @type {Row | undefined} */
    let last;
    for (const entry of menu.entries) {
      if (entry.role === "b") backEntry = entry;
      else if (entry.role === "k") keys.push(entry);
      else if (entry.role === "a" && !entry.value) padEntry = entry;
      else if (entry.role === "p") (last?.less ? last.paints : paints).push(entry);
      else if (entry.role === "c" && !entry.main) choices.push(entry);
      else if (!entry.main) {
        // Friends to ask share a line on the Mac. Here each has their own.
        const place = entry.role === "s" && entry.index < 0 ? -entry.action : entry.index;
        last = known.get(place);
        if (!last) {
          known.set(place, last = { paints: [] });
          rows.push(last);
        }
        last[entry.role === "l" ? "less" : entry.role === "r" ? "more" : entry.role === "a" ? "slide" : "pick"] = entry;
      }
    }
    mainEntry = menu.main;
    surface.hidden = !padEntry;
    // Beside the pad there is only room for what goes with it.
    if (padEntry) choices.unshift(...rows.splice(0).flatMap(r => r.pick ?? []));
    element("title").textContent = menu.title;
    element("note").textContent = menu.note;
    back.hidden = !backEntry;
    main.hidden = !mainEntry;
    main.textContent = mainEntry?.label ?? "";
    main.classList.toggle("off", !!mainEntry?.off);
    showRows(rows);
    showKeys(keys);
    keyEntries = keys;
    typed = menu.note.replace(/_/g, "").length;
    paste.hidden = !keys.length || !navigator.clipboard?.readText;
    showPaints(paints);
    showChoices(choices);

    // Follow the choice made on the Mac, but leave the list alone while a thumb moves it.
    if (opened || title !== menu.title) {
      list.scrollTop = 0;
      focused = "";
    }
    title = menu.title;
    const chosen = rows.findIndex(r => [r.pick, r.less].some(e => e?.focus)), place = [title, rows.length, chosen].join();
    if (chosen >= 0 && place !== focused) {
      const node = /** @type {HTMLElement} */ (list.children[chosen]);
      const top = node.offsetTop - list.offsetTop, spare = node.offsetHeight * .6;
      list.scrollTop = Math.max(top + node.offsetHeight + spare - list.clientHeight, Math.min(list.scrollTop, top - spare));
    }
    focused = place;
  };
}
