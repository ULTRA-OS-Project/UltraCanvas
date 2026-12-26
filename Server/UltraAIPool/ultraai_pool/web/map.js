// The world with the offers and the users on it. Equal Earth, as
// tools/make_world.py draws the land: the same formula, size and scale.
import { el, svg, t, count } from "/static/common.js";

const A = [1.340264, -0.081106, 0.000893, 0.003796];
const TOP = 1.306713, SCALE = 184.731568, WIDTH = 1000, HEIGHT = 437;
const rad = Math.PI / 180;

export function project(latitude, longitude) {
  const p = Math.asin((Math.sqrt(3) / 2) * Math.sin(latitude * rad));
  const x = (2 * Math.sqrt(3) * longitude * rad * Math.cos(p)) / (3 * (9 * A[3] * p ** 8 + 7 * A[2] * p ** 6 + 3 * A[1] * p ** 2 + A[0]));
  const y = A[3] * p ** 9 + A[2] * p ** 7 + A[1] * p ** 3 + A[0] * p;
  return [WIDTH / 2 + x * SCALE, (TOP - y) * SCALE];
}

export function unproject(px, py) {
  const y = TOP - py / SCALE;
  let p = y;
  for (let n = 0; n < 12; n++) {
    p -= (A[3] * p ** 9 + A[2] * p ** 7 + A[1] * p ** 3 + A[0] * p - y) / (9 * A[3] * p ** 8 + 7 * A[2] * p ** 6 + 3 * A[1] * p ** 2 + A[0]);
  }
  const latitude = Math.asin(Math.max(-1, Math.min(1, (2 / Math.sqrt(3)) * Math.sin(p)))) / rad;
  const x = (px - WIDTH / 2) / SCALE;
  const longitude = (x * 3 * (9 * A[3] * p ** 8 + 7 * A[2] * p ** 6 + 3 * A[1] * p ** 2 + A[0])) / (2 * Math.sqrt(3) * Math.cos(p)) / rad;
  return Math.abs(longitude) > 180 || Math.abs(latitude) > 85 ? null : [latitude, longitude];
}

export class WorldMap {
  constructor(box) {
    this.box = box;
    this.tip = el("div", { class: "tip", hidden: true });
    this.marks = svg("g");
    this.onpick = null;
  }

  async build() {
    const land = await (await fetch("/static/world.svg")).text();
    const shape = new DOMParser().parseFromString(land, "image/svg+xml").querySelector("path").getAttribute("d");
    this.svg = svg("svg", { viewBox: `0 0 ${WIDTH} ${HEIGHT}`, role: "group", "aria-label": t("map") });
    this.svg.append(svg("path", { class: "land", d: shape }), this.marks);
    this.svg.addEventListener("click", (e) => {
      if (!this.onpick) return;
      const at = new DOMPoint(e.clientX, e.clientY).matrixTransform(this.svg.getScreenCTM().inverse());
      const place = unproject(at.x, at.y);
      if (place) this.onpick(...place);
    });
    this.box.append(this.svg, this.tip);
    // The marks keep their size on a narrow screen, where the land shrinks.
    new ResizeObserver(() => { if (this.shown && Math.abs(this.unit() / this.drawn - 1) > .05) this.show(...this.shown); }).observe(this.box);
  }

  unit() { return Math.min(3, Math.max(1, WIDTH / (this.svg.clientWidth || WIDTH))); }

  show(offers, users) {
    this.shown = [offers, users];
    this.drawn = this.unit();
    this.tip.hidden = true;
    this.marks.replaceChildren();
    // The large marks first, so a small one near it stays in reach.
    const size = (n) => Math.min(20, 6 + 2.4 * Math.sqrt(Math.max(0, n - 1)));
    for (const o of [...offers].sort((a, b) => b.computers + b.apis - a.computers - a.apis)) {
      const n = o.computers + o.apis;
      const lines = [];
      if (o.computers) lines.push(t("n_computers", count(o.computers)));
      if (o.apis) lines.push(t("n_apis", count(o.apis)));
      lines.push(t("n_speed", count(o.tokens_per_second)));
      this.mark(o, size(n), "offer", o.country || t("offers"), lines);
    }
    for (const u of users) {
      this.mark(u, 6, "user", u.name, [[u.country, t(u.kind)].filter(Boolean).join(" · "), u.active_today ? t("asked_today") : t("quiet_today")]);
    }
  }

  mark(at, r, kind, title, lines) {
    const [x, y] = project(at.latitude, at.longitude), unit = this.drawn, d = 9 * unit;
    r *= unit;
    const g = svg("g", { class: "mark", tabindex: 0, role: "img", "aria-label": [title, ...lines].join(", ") });
    g.append(svg("circle", { class: "hit", cx: x, cy: y, r: Math.max(14 * unit, r + 4) }));
    // A circle offers, a diamond uses: the colour is not the only sign.
    g.append(kind === "offer" ? svg("circle", { class: "offer", cx: x, cy: y, r })
                              : svg("path", { class: "user", d: `M${x} ${y - d}l${d} ${d}-${d} ${d}-${d}-${d}z` }));
    const show = () => {
      this.tip.replaceChildren(el("b", {}, title), ...lines.map((l) => el("div", { class: "soft" }, l)));
      this.tip.hidden = false;
      const k = this.svg.clientWidth / WIDTH;
      const left = Math.min(Math.max(0, x * k - this.tip.offsetWidth / 2), this.svg.clientWidth - this.tip.offsetWidth);
      const above = (y - Math.max(12 * unit, r)) * k - this.tip.offsetHeight - 6;
      this.tip.style.left = `${left}px`;
      this.tip.style.top = `${above < 0 ? (y + Math.max(12 * unit, r)) * k + 6 : above}px`;
    };
    const hide = () => { this.tip.hidden = true; };
    g.addEventListener("pointerenter", show);
    g.addEventListener("pointerleave", hide);
    g.addEventListener("focus", show);
    g.addEventListener("blur", hide);
    this.marks.append(g);
  }

  pick(latitude, longitude) {
    this.picked?.remove();
    const [x, y] = project(latitude, longitude);
    this.picked = svg("circle", { class: "picked", cx: x, cy: y, r: 9 });
    this.svg.append(this.picked);
  }
}
