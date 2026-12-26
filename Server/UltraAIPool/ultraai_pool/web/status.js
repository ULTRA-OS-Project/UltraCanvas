import { api, count, el, svg, t, time, translatePage } from "/static/common.js";
import { WorldMap } from "/static/map.js";

translatePage();
const $ = (id) => document.getElementById(id);
$("address").textContent = location.origin;

const map = new WorldMap($("map"));
await map.build();
$("legend").append(
  el("span", {}, key(svg("circle", { cx: 7, cy: 7, r: 5.5, fill: "var(--offer)" })), t("offers")),
  el("span", {}, key(svg("path", { d: "M7 .5l6.5 6.5-6.5 6.5L.5 7z", fill: "var(--user)" })), t("users")));

function key(shape) {
  const box = svg("svg", { viewBox: "0 0 14 14", "aria-hidden": "true" });
  box.append(shape);
  return box;
}

function tile(value, label) {
  return el("div", { class: "tile" }, el("div", { class: "value" }, value), el("div", { class: "label" }, label));
}

function table(head, rows) {
  return el("table", {}, el("thead", {}, el("tr", {}, ...head.map((h) => el("th", { class: h.n ? "n" : "" }, h.n || h)))),
    el("tbody", {}, ...rows.map((r) => el("tr", {}, ...r.map((c, i) => el("td", { class: head[i].n ? "n" : "" }, c))))));
}

// One measure, one small chart: the two have different scales and never
// share an axis.
function chart(title, samples, figure) {
  const W = 420, H = 150, L = 40, B = 20, now = Date.now(), from = now - 86400000;
  const points = samples.map((s) => ({ at: Date.parse(s.at), value: s[figure] })).filter((p) => p.at >= from);
  const top = niceTop(Math.max(1, ...points.map((p) => p.value)));
  const x = (at) => L + ((at - from) / (now - from)) * (W - L - 8), y = (v) => 8 + (1 - v / top) * (H - B - 8);
  const drawing = svg("svg", { viewBox: `0 0 ${W} ${H}`, preserveAspectRatio: "none", role: "img", "aria-label": title });
  for (const v of [0, top / 2, top]) {
    drawing.append(svg("line", { class: "grid", x1: L, x2: W - 8, y1: y(v), y2: y(v), "vector-effect": "non-scaling-stroke" }));
  }
  // A quarter of an hour without a figure: the pool was down, the line breaks.
  let d = "", before = 0;
  for (const p of points) {
    d += `${!before || p.at - before > 1900000 ? "M" : "L"}${x(p.at).toFixed(1)} ${y(p.value).toFixed(1)}`;
    before = p.at;
  }
  if (d) drawing.append(svg("path", { class: "graph", d, "vector-effect": "non-scaling-stroke" }));
  const box = el("div", { class: "chart" }, el("h3", {}, title), drawing);
  const labels = svg("svg", { "aria-hidden": "true" });
  const overlay = el("div", { class: "tip", hidden: true });
  box.append(overlay);
  const hair = svg("line", { class: "hair", y1: 8, y2: H - B, visibility: "hidden", "vector-effect": "non-scaling-stroke" });
  drawing.append(hair);
  // The words are laid over the stretched drawing, so they keep their shape.
  labels.style.position = "absolute"; labels.style.inset = "auto 0 0 0"; labels.style.pointerEvents = "none";
  const dot = svg("circle", { class: "dot", r: 5, visibility: "hidden" });
  const place = () => {
    const k = drawing.clientWidth / W;
    labels.replaceChildren(dot);
    for (const v of [0, top / 2, top]) {
      const text = svg("text", { x: (L - 6) * k, y: y(v) + 4, "text-anchor": "end" });
      text.textContent = count(v);
      labels.append(text);
    }
    for (const [hours, anchor] of [[24, "start"], [12, "middle"], [0, "end"]]) {
      const text = svg("text", { x: x(now - hours * 3600000) * k, y: H - 3, "text-anchor": anchor });
      text.textContent = hours ? time(now - hours * 3600000) : t("now");
      labels.append(text);
    }
  };
  box.append(labels);
  new ResizeObserver(place).observe(drawing);
  drawing.addEventListener("pointermove", (e) => {
    if (!points.length) return;
    const k = drawing.clientWidth / W, at = from + (((e.offsetX / k) - L) / (W - L - 8)) * (now - from);
    const p = points.reduce((a, b) => (Math.abs(b.at - at) < Math.abs(a.at - at) ? b : a));
    hair.setAttribute("x1", x(p.at)); hair.setAttribute("x2", x(p.at)); hair.setAttribute("visibility", "visible");
    dot.setAttribute("cx", x(p.at) * k); dot.setAttribute("cy", y(p.value)); dot.setAttribute("visibility", "visible");
    overlay.replaceChildren(el("b", {}, count(p.value)), el("span", { class: "soft" }, time(p.at)));
    overlay.hidden = false;
    overlay.style.left = `${Math.min(Math.max(0, x(p.at) * k - overlay.offsetWidth / 2), drawing.clientWidth - overlay.offsetWidth)}px`;
    overlay.style.top = "-14px";
  });
  drawing.addEventListener("pointerleave", () => {
    overlay.hidden = true;
    hair.setAttribute("visibility", "hidden"); dot.setAttribute("visibility", "hidden");
  });
  return box;
}

function niceTop(value) {
  const unit = 10 ** Math.floor(Math.log10(value));
  const step = [1, 2, 4, 5, 10].find((s) => s * unit >= value) * unit;
  return Math.max(2, step);
}

async function refresh() {
  let s;
  try { s = await api("/v1/pool/status"); } catch { $("asof").textContent = t("unreachable"); return; }
  const c = s.capacity;
  $("asof").textContent = t("as_of", time(s.at));
  $("tiles").replaceChildren(
    tile(count(c.computers), t("computers")), tile(count(c.apis), t("apis")),
    tile(count(c.tokens_per_second), t("speed")), tile(count(s.given.today.answers), t("answers_today")),
    tile(count(s.institutions), t("institutions")));
  if (!$("charts").matches(":hover")) {
    $("charts").replaceChildren(chart(t("chart_computers"), s.last_day, "computers"), chart(t("chart_speed"), s.last_day, "tokens_per_second"));
  }
  document.querySelector("#graph-table div").replaceChildren(table([t("when"), { n: t("computers") }, { n: t("apis") }, { n: t("speed") }],
    [...s.last_day].reverse().map((p) => [time(p.at), count(p.computers), count(p.apis), count(p.tokens_per_second)])));
  if (!$("map").contains(document.activeElement)) map.show(s.offers, s.users);
  document.querySelector("#map-table div").replaceChildren(table([t("what"), t("f_country"), { n: t("connected_now") }], [
    ...s.offers.map((o) => [t("offers"), o.country || "–", count(o.computers + o.apis)]),
    ...s.users.map((u) => [u.name, u.country || "–", u.active_today ? t("asked_today") : t("quiet_today")])]));
  $("models").replaceChildren(c.models.length
    ? table([t("model"), { n: t("offered_by") }, { n: t("fastest") }], c.models.map((m) => [m.model, count(m.offers), count(m.tokens_per_second)]))
    : el("p", { class: "soft" }, t("no_models")));
  $("application").hidden = !s.open_applications;
}
await refresh();
setInterval(refresh, 15000);

// ----- applying -----
let at = null;
$("pick").addEventListener("click", () => {
  $("map").classList.add("picking");
  $("map").scrollIntoView({ block: "center" });
  $("picked").textContent = t("pick_now");
  map.onpick = (latitude, longitude) => {
    at = { latitude, longitude };
    map.pick(latitude, longitude);
    map.onpick = null;
    $("map").classList.remove("picking");
    $("picked").textContent = `${latitude.toFixed(1)}°, ${longitude.toFixed(1)}°`;
    $("pick").scrollIntoView({ block: "center" });
  };
});
$("application").addEventListener("submit", async (e) => {
  e.preventDefault();
  const button = e.submitter, said = $("sent");
  button.disabled = true;
  try {
    await api("/v1/pool/institutions", { method: "POST", body: { ...Object.fromEntries(new FormData(e.target)), ...at } });
    e.target.reset();
    said.className = "good";
    said.textContent = t("applied");
  } catch (error) {
    said.className = "bad";
    said.textContent = error.message;
  }
  button.disabled = false;
});
