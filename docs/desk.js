"use strict";
(() => {
  const canvas = document.querySelector("#desk-drawing");
  const ctx = canvas.getContext("2d");
  const panel = canvas.closest(".desk");
  const reduced = matchMedia("(prefers-reduced-motion: reduce)");
  const pause = document.querySelector("#tour-pause");
  const scrub = document.querySelector("#tour-time");
  const title = document.querySelector("#stage-title");
  const copy = document.querySelector("#stage-copy");
  const keys = document.querySelector("#home-keys");

  const pages = {
    home: { name: "Home", ink: "#bfc7ec", light: "#393f57", dark: "#202534" },
    mixer: { name: "Mixer", ink: "#8ce3d1", light: "#315d58", dark: "#173a37" },
    timeline: { name: "Timeline", ink: "#f5cf8d", light: "#6b583a", dark: "#403323" },
    notes: { name: "Notes", ink: "#c7b9ff", light: "#554a7e", dark: "#322e50" },
    levels: { name: "Levels", ink: "#9ad9ff", light: "#345975", dark: "#1e3649" },
    palette: { name: "Palette", ink: "#ffb996", light: "#825543", dark: "#503329" },
  };
  const hosts = ["Left", "Center", "Right"];
  // Each leg starts on the exact frame the preceding one reaches its edge.
  // Coordinates are fractions of the current desktop. A virtual entry wraps
  // to the opposite edge; physical neighbors meet at the same desk height.
  const legs = [
    // end time, physical host, displayed page, from, to, Home shortcut
    [1.7, 0, "home", [0.58, 0.55], [0, 0.54]],
    [4.1, 0, "mixer", [1, 0.54], [0.51, 0.45]],
    [5.8, 0, "home", [0.51, 0.45], [0.49, 0], true],
    [7.9, 0, "timeline", [0.49, 1], [1, 0.53]],
    [10.4, 1, "home", [0, 0.53], [0.48, 0.45]],
    [11.9, 1, "home", [0.48, 0.45], [0.5, 0]],
    [14.4, 1, "notes", [0.5, 1], [0.52, 0.47]],
    [15.6, 1, "notes", [0.52, 0.47], [0.61, 0.39]],
    [17.4, 1, "home", [0.61, 0.39], [0.55, 0], true],
    [19.6, 1, "notes", [0.55, 1], [0.52, 0.47]],
    [21.3, 1, "notes", [0.52, 0.47], [0.55, 1]],
    [22.8, 1, "home", [0.55, 0], [0.48, 0.45]],
    [24.4, 1, "home", [0.48, 0.45], [1, 0.5]],
    [26.0, 2, "home", [0, 0.5], [0.52, 0]],
    [28.3, 2, "levels", [0.52, 1], [0.57, 0.39]],
    [30.0, 2, "home", [0.57, 0.39], [1, 0.47], true],
    [32.6, 2, "palette", [0, 0.47], [0.53, 0.5]],
    [34.4, 2, "home", [0.53, 0.5], [0, 0.5], true],
    [36.5, 1, "home", [1, 0.5], [0, 0.54]],
    [37.8, 0, "home", [1, 0.54], [0.58, 0.55]],
  ];
  const duration = legs.at(-1)[0];
  let start = 0,
    desktops = hosts.map(() => "home"),
    lastHome = -10;
  const track = legs.map(([end, host, page, from, to, home]) => {
    if (home) {
      desktops = hosts.map(() => "home");
      lastHome = start;
    }
    desktops[host] = page;
    const leg = { start, end, host, page, from, to, desktops: [...desktops], lastHome };
    start = end;
    return leg;
  });
  // Match speed on both sides of every seam. A monotone Hermite curve
  // rounds turns and cannot overshoot a destination or backtrack to it.
  const speed = (leg, axis) => (leg.to[axis] - leg.from[axis]) / (leg.end - leg.start);
  function joinSpeed(a, b) {
    return a * b > 0 ? (2 * a * b) / (a + b) : 0;
  }
  track.forEach((leg, i) => {
    const next = track[(i + 1) % track.length];
    leg.exit = [0, 1].map((axis) => joinSpeed(speed(leg, axis), speed(next, axis)));
    next.entry = leg.exit;
  });
  const chapters = [
    [0, 0.5, "Three physical monitors", "Follow the pointer through the left edge into Mixer."],
    [1.7, 2.8, "Mixer on the left", "The left monitor and its virtual page share one pointer."],
    [4.1, 4.6, "Return home", "The shortcut brings every physical monitor home."],
    [5.8, 7, "Timeline above the left", "The left monitor opens Timeline. Move across to the center."],
    [
      7.9,
      9,
      "Cross the shared border",
      "Timeline stays on the left as the pointer reaches the field note.",
    ],
    [10.4, 12.6, "Carry the note up", "Follow its title bar through the center monitor’s top edge."],
    [15.6, 16.1, "Return home", "The field note stays on the purple Notes page."],
    [17.4, 18.8, "Revisit Notes", "The same note is waiting where you left it."],
    [
      19.6,
      21.6,
      "Bring the note back",
      "Drag through the lower edge to return it to the center desktop.",
    ],
    [
      24.4,
      26.9,
      "Levels above the right",
      "Move through the portrait monitor’s top edge to open Levels.",
    ],
    [28.3, 28.8, "Return home", "The portrait monitor is back on its home desktop."],
    [30, 31.2, "Palette on the right", "The portrait monitor now shows the page beyond its right edge."],
    [32.6, 33.2, "Back across the desk", "Return home, then cross both shared borders."],
  ];
  scrub.max = String(duration - 0.01);
  function state(t) {
    const leg = track.find((segment) => t < segment.end) || track.at(-1);
    const u = (t - leg.start) / (leg.end - leg.start);
    const blend = u * u * (3 - 2 * u),
      span = leg.end - leg.start;
    const pointer = leg.from.map(
      (v, i) =>
        v +
        (leg.to[i] - v) * blend +
        span * (leg.entry[i] * u * (1 - u) * (1 - u) - leg.exit[i] * u * u * (1 - u)),
    );
    const held = (t >= 10.4 && t < 14.4) || (t >= 19.6 && t < 22.8);
    // Home occupies y=0..1. Notes occupies y=-1..0. Both screens clip
    // the same moving rectangle, so its leading edge arrives before its tail.
    let note = [0.3, 0.4];
    if (held) note = [pointer[0] - 0.18, pointer[1] - 0.05 - (leg.page === "notes" ? 1 : 0)];
    else if (t >= 14.4 && t < 19.6) note = [0.34, -0.58];
    return { ...leg, pointer, held, note, keys: t - leg.lastHome < 1.45 };
  }

  // All positions live in one desk map. The landscape monitors share a
  // baseline; the portrait panel shares their vertical midpoint.
  function layout(compact) {
    const W = compact ? 480 : 960,
      H = compact ? 304 : 408;
    const boxes = compact
      ? {
          physical: [
            [89, 175, 107, 64],
            [202, 175, 107, 64],
            [315, 156, 57, 102],
          ],
          mixer: [5, 184, 72, 45],
          timeline: [98, 70, 89, 54],
          notes: [211, 70, 89, 54],
          levels: [324, 49, 39, 75],
          palette: [390, 157, 60, 100],
        }
      : {
          physical: [
            [200, 202, 222, 125],
            [430, 202, 222, 125],
            [660, 167, 110, 195],
          ],
          mixer: [14, 218, 159, 91],
          timeline: [229, 44, 164, 92],
          notes: [459, 44, 164, 92],
          levels: [685, 27, 60, 109],
          palette: [809, 174, 100, 181],
        };
    return { W, H, boxes };
  }
  const textures = new Map();
  function artwork(page, portrait) {
    const id = page + (portrait ? "-p" : "");
    if (textures.has(id)) return textures.get(id);
    const art = document.createElement("canvas"),
      w = portrait ? 110 : 200,
      h = portrait ? 192 : 112;
    art.width = w * 2;
    art.height = h * 2;
    const g = art.getContext("2d");
    g.scale(2, 2);
    const p = pages[page],
      grad = g.createLinearGradient(0, 0, w, h);
    grad.addColorStop(0, p.light);
    grad.addColorStop(1, p.dark);
    g.fillStyle = grad;
    g.fillRect(0, 0, w, h);
    g.strokeStyle = p.ink;
    g.globalAlpha = 0.19;
    g.lineWidth = 0.7;
    for (let y = -22; y < h + 24; y += 5) {
      g.beginPath();
      for (let x = 0; x <= w; x += 2) {
        const wave = y + 9 * Math.sin(x / 31 + y / 29) + 4 * Math.sin(x / 17 - y / 27);
        if (x === 0) g.moveTo(x, wave);
        else g.lineTo(x, wave);
      }
      g.stroke();
    }
    g.globalAlpha = 1;
    if (page !== "home") {
      const x = w * 0.13,
        y = h * 0.19,
        cw = w * 0.74,
        ch = h * 0.62;
      g.fillStyle = p.dark;
      g.fillRect(x, y, cw, ch);
      g.strokeStyle = p.ink;
      g.strokeRect(x + 0.5, y + 0.5, cw - 1, ch - 1);
      g.save();
      g.translate(x + cw * 0.12, y + ch * 0.18);
      g.scale((cw * 0.76) / 100, (ch * 0.66) / 50);
      g.fillStyle = p.ink;
      if (page === "mixer") {
        for (let i = 0; i < 23; i++) {
          const bar = 8 + 35 * Math.abs(Math.sin(i * 0.48) * Math.cos(i * 0.16));
          g.fillRect(i * 4.4, 25 - bar / 2, 2.9, bar);
        }
      } else if (page === "timeline") {
        [
          [0, 42],
          [18, 52],
          [46, 47],
        ].forEach(([offset, width], i) => g.fillRect(offset, 6 + i * 15, width, 9));
        g.fillRect(61, 0, 1.6, 50);
      } else if (page === "notes") {
        [82, 66, 45].forEach((width, i) => {
          g.fillRect(0, 6 + i * 16, 5, 5);
          g.fillRect(13, 7 + i * 16, width, 2.5);
        });
      } else if (page === "levels") {
        [5, 8, 6, 4].forEach((count, i) => {
          for (let j = 0; j < count; j++) g.fillRect(i * 26, 46 - j * 6, 17, 4);
        });
      } else {
        ["#ffc29b", "#e79577", "#c6727a", "#a2728b", "#7f7398"].forEach((color, i) => {
          g.fillStyle = color;
          g.fillRect(0, i * 10, 100, 9);
        });
      }
      g.restore();
    }
    textures.set(id, art);
    return art;
  }
  function fill(x, y, w, h, color) {
    ctx.fillStyle = color;
    ctx.fillRect(x, y, w, h);
  }
  function label(text, x, y, color, size) {
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.fillStyle = color;
    ctx.font = "600 " + size + "px 'DM Sans', 'Segoe UI', sans-serif";
    ctx.fillText(text, x, y);
  }
  function outline(box, color, thickness, dashed) {
    const [x, y, w, h] = box;
    ctx.setLineDash(dashed ? [4, 4] : []);
    ctx.lineWidth = thickness;
    ctx.strokeStyle = color;
    ctx.strokeRect(x - 2, y - 2, w + 4, h + 4);
    ctx.setLineDash([]);
  }
  function desktop(box, page, s, withNote) {
    const [x, y, w, h] = box;
    ctx.save();
    ctx.beginPath();
    ctx.rect(x, y, w, h);
    ctx.clip();
    ctx.drawImage(artwork(page, h > w), x, y, w, h);
    if (withNote) {
      const nx = x + w * s.note[0],
        ny = y + h * (s.note[1] + (page === "notes" ? 1 : 0));
      const nw = w * 0.58,
        nh = h * 0.43;
      fill(nx + 1, ny + 2, nw, nh, "#11131b66");
      fill(nx, ny, nw, nh, "#f3eddf");
      fill(nx, ny, nw, nh * 0.27, "#d4c9b3");
      fill(nx + nw * 0.07, ny + nh * 0.1, nw * 0.25, nh * 0.045, "#796f5b");
      label("Field note", nx + nw * 0.41, ny + nh * 0.57, "#3b392f", Math.max(6, w * 0.062));
      fill(nx + nw * 0.08, ny + nh * 0.78, nw * 0.6, 1, "#b6ab93");
    }
    ctx.restore();
  }
  function drawPointer(box, s) {
    const [x, y, w, h] = box;
    ctx.save();
    ctx.translate(x + s.pointer[0] * w, y + s.pointer[1] * h);
    const scale = w < 115 ? 0.76 : 1;
    ctx.scale(scale, scale);
    if (s.held) {
      ctx.fillStyle = "#ffffff55";
      ctx.beginPath();
      ctx.arc(0, 0, 9, 0, 2 * Math.PI);
      ctx.fill();
    }
    ctx.beginPath();
    ctx.moveTo(0, 0);
    ctx.lineTo(1, 17);
    ctx.lineTo(5, 13);
    ctx.lineTo(9, 20);
    ctx.lineTo(12, 18);
    ctx.lineTo(8, 11);
    ctx.lineTo(15, 10);
    ctx.closePath();
    ctx.fillStyle = "#fff";
    ctx.fill();
    ctx.strokeStyle = "#141722";
    ctx.lineWidth = 1.45;
    ctx.stroke();
    ctx.restore();
  }
  function draw(s) {
    const width = canvas.clientWidth,
      compact = width < 640,
      ratio = Math.min(devicePixelRatio || 1, 2);
    const { W, H, boxes } = layout(compact),
      height = (width * H) / W;
    const px = Math.round(width * ratio),
      py = Math.round(height * ratio);
    if (canvas.width !== px || canvas.height !== py) {
      canvas.width = px;
      canvas.height = py;
    }
    ctx.setTransform(px / W, 0, 0, py / H, 0, 0);
    fill(0, 0, W, H, "#1a1c26");
    ctx.fillStyle = grid;
    ctx.fillRect(0, 0, W, H);
    const size = compact ? Math.max(14, (11 * W) / width) : 14;
    for (const [page, index, edge] of [
      ["mixer", 0, "left"],
      ["timeline", 0, "top"],
      ["notes", 1, "top"],
      ["levels", 2, "top"],
      ["palette", 2, "right"],
    ]) {
      const box = boxes[page],
        [x, y, w, h] = box,
        [hx, hy, hw, hh] = boxes.physical[index];
      const active = s.desktops[index] === page,
        accent = pages[page].ink;
      ctx.beginPath();
      if (edge === "top") {
        ctx.moveTo(x + w / 2, y + h + 3);
        ctx.lineTo(hx + hw / 2, hy - 3);
      } else if (edge === "left") {
        ctx.moveTo(x + w + 3, hy + hh / 2);
        ctx.lineTo(hx - 3, hy + hh / 2);
      } else {
        ctx.moveTo(hx + hw + 3, hy + hh / 2);
        ctx.lineTo(x - 3, hy + hh / 2);
      }
      ctx.strokeStyle = active ? accent : "#636679";
      ctx.lineWidth = active ? 1.8 : 1;
      ctx.setLineDash([3, 4]);
      ctx.stroke();
      ctx.setLineDash([]);
      outline(box, active ? accent : "#868896", active ? 2.6 : 1.2, true);
      desktop(box, page, s, page === "notes");
      label(pages[page].name, x + w / 2, y - (compact ? 13 : 12), accent, size);
    }
    boxes.physical.forEach((box, i) => {
      const [x, y, w, h] = box,
        page = s.desktops[i],
        active = i === s.host;
      fill(x + w * 0.46, y + h + 2, w * 0.08, 7, "#828695");
      fill(x + w * 0.31, y + h + 8, w * 0.38, 3, "#9da0b0");
      outline(
        box,
        active ? (page === "home" ? "#eff1ff" : pages[page].ink) : "#8b8d9d",
        active ? 3.2 : 1.6,
        false,
      );
      desktop(box, page, s, i === 1 && (page === "home" || page === "notes"));
      const name = page === "home" || compact ? hosts[i] : hosts[i] + " · " + pages[page].name;
      label(name, x + w / 2, y + h + 23, active ? "#ffffff" : "#b9bcc9", size);
    });
    if (s.page !== "home") drawPointer(boxes[s.page], s);
    drawPointer(boxes.physical[s.host], s);
  }

  const tile = document.createElement("canvas");
  tile.width = tile.height = 18;
  const dots = tile.getContext("2d");
  dots.fillStyle = "#30323d";
  dots.fillRect(12, 12, 1, 1);
  const grid = ctx.createPattern(tile, "repeat");
  let t = 0,
    playing = !reduced.matches,
    frame = 0,
    last = 0,
    inView = true;
  function paint() {
    const s = state(t),
      chapter = chapters.findLast((row) => row[0] <= t);
    if (title.textContent !== chapter[2] || copy.textContent !== chapter[3]) {
      title.textContent = chapter[2];
      copy.textContent = chapter[3];
    }
    draw(s);
    keys.hidden = !s.keys;
    panel.dataset.page = s.page;
    panel.dataset.host = hosts[s.host];
    panel.dataset.drag = s.held ? "held" : "released";
    canvas.setAttribute(
      "aria-label",
      hosts[s.host] + " monitor, " + pages[s.page].name + ". " + chapter[3],
    );
    scrub.value = String(t);
    scrub.setAttribute("aria-valuetext", chapter[2]);
    pause.textContent = playing ? "Pause" : "Play";
    pause.setAttribute("aria-label", playing ? "Pause desk animation" : "Play desk animation");
  }
  function tick(now) {
    if (last) t = (t + Math.min((now - last) / 1000, 0.12)) % duration;
    last = now;
    paint();
    frame = requestAnimationFrame(tick);
  }
  function schedule() {
    cancelAnimationFrame(frame);
    last = 0;
    paint();
    if (playing && inView && !document.hidden) frame = requestAnimationFrame(tick);
  }
  pause.onclick = () => {
    playing = !playing;
    schedule();
  };
  scrub.oninput = () => {
    t = Number(scrub.value);
    playing = false;
    schedule();
  };
  document.querySelector("#tour-next").onclick = () => {
    const next = (chapters.findLastIndex((row) => row[0] <= t) + 1) % chapters.length;
    t = chapters[next][1];
    playing = false;
    schedule();
  };
  reduced.addEventListener("change", () => {
    playing = !reduced.matches;
    schedule();
  });
  document.addEventListener("visibilitychange", schedule);
  new ResizeObserver(paint).observe(canvas.parentElement);
  new IntersectionObserver(([entry]) => {
    inView = entry.isIntersecting;
    schedule();
  }).observe(panel);
  schedule();
})();
