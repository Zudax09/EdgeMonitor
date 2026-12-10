/* The preview is an illustrative desk. The recording below it comes from Windows. */
"use strict";
const canvas = document.getElementById("desk-drawing");
const context = canvas.getContext("2d");
const controls = {
  push: document.getElementById("push"),
  home: document.getElementById("home"),
  cross: document.getElementById("cross"),
};
const reducedMotion = window.matchMedia("(prefers-reduced-motion: reduce)");
const initial = { page: false, visited: false, portrait: false, event: "home" };
let desk = history.state?.desk ?? { ...initial };
let frameRequest = 0;
let pointer = null;
const ink = "#191c25";

function stroke(points, color, width = 1, dash = []) {
  context.beginPath();
  for (let i = 0; i < points.length; i++) {
    const [x, y] = points[i];
    if (i === 0) context.moveTo(x, y);
    else context.lineTo(x, y);
  }
  context.strokeStyle = color;
  context.lineWidth = width;
  context.setLineDash(dash);
  context.stroke();
  context.setLineDash([]);
}
function shape(points, color, outline, weight = 1) {
  context.beginPath();
  points.forEach(([x, y], i) =>
    i ? context.lineTo(x, y) : context.moveTo(x, y),
  );
  context.closePath();
  context.fillStyle = color;
  context.fill();
  if (outline) {
    context.strokeStyle = outline;
    context.lineWidth = weight;
    context.stroke();
  }
}
function label(text, x, y, color, size, align = "left") {
  context.font = "500 " + size + "px Consolas, monospace";
  context.textAlign = align;
  context.fillStyle = color;
  context.fillText(text, x, y);
}
function areaTransform(panel) {
  context.transform(
    panel.w / 200,
    panel.rise / 200,
    0,
    panel.h / 112,
    panel.x,
    panel.y,
  );
}
function panelQuad(p, dx = 0, dy = 0) {
  return [
    [p.x + dx, p.y + dy],
    [p.x + p.w + dx, p.y + p.rise + dy],
    [p.x + p.w + dx, p.y + p.rise + p.h + dy],
    [p.x + dx, p.y + p.h + dy],
  ];
}
const panels = {
  left: { x: 57, y: 206, w: 198, h: 115, rise: 20 },
  center: { x: 275, y: 222, w: 239, h: 130, rise: -21 },
  right: { x: 540, y: 147, w: 103, h: 190, rise: -25 },
  page: { x: 275, y: 45, w: 239, h: 126, rise: -21 },
};
function wallpaper(p, variant, bright) {
  context.save();
  areaTransform(p);
  context.beginPath();
  context.rect(0, 0, 200, 112);
  context.clip();
  const colors = bright
    ? ["#525db2", "#353d7d", "#24284c"]
    : ["#353a50", "#282d3b", "#242735"];
  const bg = context.createLinearGradient(0, 0, 190, 110);
  bg.addColorStop(0, colors[0]);
  bg.addColorStop(0.55, colors[1]);
  bg.addColorStop(1, colors[2]);
  context.fillStyle = bg;
  context.fillRect(0, 0, 200, 112);
  // Closely spaced contour lines read as one continuous artwork across the three displays.
  for (let i = -33; i < 50; i++) {
    const pts = [];
    for (let x = -5; x <= 205; x += 3) {
      const t = (x + variant * 154) / 74;
      const y =
        45 +
        i * 3.2 +
        Math.sin(t + i * 0.031) * 24 +
        Math.cos(t * 0.62 - i * 0.034) * 19;
      pts.push([x, y]);
    }
    stroke(
      pts,
      bright ? "rgba(183,196,255,.81)" : "rgba(151,159,186,.53)",
      0.76,
    );
  }
  context.restore();
}
function screen(p, name, variant, bright, stand = true) {
  if (stand) {
    const x = p.x + p.w * 0.48,
      y = p.y + p.rise * 0.48 + p.h;
    shape(
      [
        [x - 5, y],
        [x + 10, y - 2],
        [x + 10, y + 19],
        [x - 5, y + 21],
      ],
      "#292d38",
      "#666a79",
    );
    shape(
      [
        [x - 22, y + 24],
        [x + 11, y + 17],
        [x + 38, y + 20],
        [x + 5, y + 28],
      ],
      "#323644",
      "#606472",
    );
  }
  shape(panelQuad(p, 4, 4), "#101118", "#515461", 1.3);
  shape(panelQuad(p), ink, bright ? "#bdc7ff" : "#888c9d", 1.65);
  const display = {
    x: p.x + 5,
    y: p.y + 5,
    w: p.w - 10,
    h: p.h - 10,
    rise: p.rise,
  };
  wallpaper(display, variant, bright);
  if (name === "page" || (name === "center" && desk.page)) {
    context.save();
    areaTransform(display);
    context.shadowBlur = 4;
    context.shadowColor = "#292c4e";
    context.fillStyle = desk.visited ? "#eef0fa" : "#c9d0fa";
    context.fillRect(29, 20, 110, 67);
    context.shadowBlur = 0;
    context.fillStyle = "#363d68";
    context.fillRect(29, 20, 110, 15);
    context.fillStyle = "#b4bcf6";
    context.fillRect(35, 25, 4, 4);
    context.fillRect(42, 25, 4, 4);
    if (desk.visited) {
      context.font = "600 9px Arial, sans-serif";
      context.textAlign = "left";
      context.fillStyle = "#353b57";
      context.fillText("Workspace note", 36, 49);
      context.fillStyle = "#a5acc4";
      context.fillRect(36, 57, 75, 2);
      context.fillRect(36, 64, 61, 2);
      context.fillRect(36, 71, 71, 2);
    } else {
      context.fillStyle = "#727da9";
      context.fillRect(38, 42, 62, 3);
      context.fillRect(38, 51, 83, 2);
      context.fillRect(38, 59, 69, 2);
      context.fillRect(38, 67, 77, 2);
    }
    context.restore();
  }
}
function arrow(x, y, color) {
  shape(
    [
      [x, y],
      [x + 3, y + 27],
      [x + 10, y + 18],
      [x + 16, y + 30],
      [x + 23, y + 26],
      [x + 16, y + 15],
      [x + 28, y + 13],
    ],
    color,
    "#141620",
    1.7,
  );
}
function goal() {
  if (desk.portrait) return [585, 235];
  if (desk.page) return [383, 270];
  return [412, 216];
}
function draw(position = goal()) {
  if (!context) return;
  const ratio = Math.min(window.devicePixelRatio || 1, 2);
  const bounds = canvas.getBoundingClientRect();
  const w = Math.max(1, Math.round(bounds.width * ratio)),
    h = Math.max(1, Math.round((w * 440) / 760));
  if (canvas.width !== w || canvas.height !== h) {
    canvas.width = w;
    canvas.height = h;
  }
  context.setTransform(w / 760, 0, 0, h / 440, 0, 0);
  context.clearRect(0, 0, 760, 440);
  context.fillStyle = "#1a1c26";
  context.fillRect(0, 0, 760, 440);
  const grid = "#292b37";
  for (let x = -350; x < 1100; x += 33)
    stroke(
      [
        [x, 440],
        [x + 230, 298],
      ],
      grid,
      0.7,
    );
  for (let y = 298; y < 600; y += 17)
    stroke(
      [
        [0, y],
        [760, y - 65],
      ],
      grid,
      0.7,
    );
  // The open edge remains tied to one display even while the cursor crosses the shared border.
  const center = panels.center,
    page = panels.page;
  stroke(
    [
      [page.x, page.y + page.h],
      [center.x, center.y],
    ],
    "#707aa8",
    1,
    [3, 5],
  );
  stroke(
    [
      [page.x + page.w, page.y + page.rise + page.h],
      [center.x + center.w, center.y + center.rise],
    ],
    "#707aa8",
    1,
    [3, 5],
  );
  screen(page, "page", 1, true, false);
  stroke(
    [
      [514, 56],
      [544, 52],
      [555, 42],
      [588, 42],
    ],
    "#929aba",
    1,
  );
  label("Virtual page", 595, 47, "#d5dafa", 15);
  screen(panels.left, "left", 0, false);
  screen(panels.center, "center", 1, desk.page);
  screen(panels.right, "right", 2, desk.portrait);
  stroke(
    [
      [center.x, center.y - 2],
      [center.x + center.w, center.y + center.rise - 2],
    ],
    "#b8c4ff",
    3,
  );
  const fresh = desk.event === "push" || desk.event === "revisit";
  stroke(
    [
      [400, 205],
      [400, 171],
    ],
    fresh ? "#d4deff" : "#9aa6dc",
    1.7,
    [3, 4],
  );
  stroke(
    [
      [395, 178],
      [400, 171],
      [405, 178],
    ],
    "#abb8ff",
    2,
  );
  if (desk.portrait) {
    stroke(
      [
        [508, 263],
        [548, 254],
      ],
      "#d1daff",
      2,
      [4, 3],
    );
    stroke(
      [
        [537, 249],
        [548, 254],
        [541, 263],
      ],
      "#d1daff",
      2,
    );
  }
  label("Left", 150, 384, "#b9bdcd", 15, "center");
  label(
    desk.page ? "Center · page" : "Center · home",
    390,
    404,
    "#d2d7f4",
    15,
    "center",
  );
  label("Portrait", 595, 369, "#b9bdcd", 15, "center");
  arrow(...position, "#f2f3ff");
}
function refresh(animate = false) {
  const previous = pointer ?? goal(),
    target = goal();
  pointer = target;
  cancelAnimationFrame(frameRequest);
  const messages = {
    home: ["At home", "Push through the top edge of the center panel."],
    push: [
      "Page open",
      "The center panel now shows a virtual workspace with a note.",
    ],
    back: [
      "Back home",
      "The note stays on the virtual display. Revisit to see it.",
    ],
    revisit: [
      "Same workspace",
      "The note is still here. Both neighboring panels stayed home.",
    ],
    cross: [
      "On the portrait panel",
      "The shared border carries the pointer onto the neighboring screen.",
    ],
    center: [
      "Back on center",
      desk.page
        ? "The center panel still shows the virtual page."
        : "The center panel is on its home desktop.",
    ],
  };
  const [heading, body] = messages[desk.event] ?? messages.home;
  document.getElementById("stage-title").textContent = heading;
  document.getElementById("stage-copy").textContent = body;
  canvas.setAttribute("aria-label", heading + ". " + body);
  document.getElementById("push-label").textContent = desk.visited
    ? "Revisit page"
    : "Push up";
  controls.push.disabled = desk.page || desk.portrait;
  controls.home.disabled = !desk.page && !desk.portrait;
  controls.cross.innerHTML = desk.portrait
    ? '<span aria-hidden="true">←</span> Back to center'
    : '<span aria-hidden="true">→</span> Cross border';
  if (!animate || reducedMotion.matches) {
    draw();
    return;
  }
  const start = performance.now();
  function tick(now) {
    const t = Math.min((now - start) / 340, 1),
      eased = 1 - (1 - t) ** 3;
    draw([
      previous[0] + (target[0] - previous[0]) * eased,
      previous[1] + (target[1] - previous[1]) * eased,
    ]);
    if (t < 1) frameRequest = requestAnimationFrame(tick);
  }
  frameRequest = requestAnimationFrame(tick);
}
function update(next) {
  desk = { ...desk, ...next };
  history.pushState({ ...history.state, desk }, "");
  refresh(true);
}
controls.push.addEventListener("click", () =>
  update({
    page: true,
    visited: true,
    event: desk.visited ? "revisit" : "push",
  }),
);
controls.home.addEventListener("click", () =>
  update({
    portrait: false,
    page: false,
    event: desk.visited ? "back" : "home",
  }),
);
controls.cross.addEventListener("click", () =>
  update({
    portrait: !desk.portrait,
    event: desk.portrait ? "center" : "cross",
  }),
);
window.addEventListener("popstate", (event) => {
  desk = event.state?.desk ?? { ...initial };
  refresh();
});
window.addEventListener("resize", () => draw());
reducedMotion.addEventListener("change", () => refresh());
refresh();
const media = document.getElementById("demo-media"),
  play = document.getElementById("play");
play.addEventListener("click", () => {
  const on = play.getAttribute("aria-pressed") === "false";
  media.src = on ? "assets/demo.webp" : "assets/demo-poster.png";
  media.alt = on
    ? "Recording of the native EdgeMonitor tour switching pages and running the color test."
    : "EdgeMonitor’s native showcase window on Windows.";
  play.setAttribute("aria-pressed", String(on));
  document.getElementById("play-label").textContent = on
    ? "Stop recording"
    : "Play recording";
});
media.addEventListener("error", () => {
  if (play.getAttribute("aria-pressed") === "true") {
    media.src = "assets/demo-poster.png";
    play.setAttribute("aria-pressed", "false");
    document.getElementById("play-label").textContent = "Retry recording";
  }
});
