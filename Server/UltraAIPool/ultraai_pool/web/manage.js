// The management page: the administrator's lists, or one institution's own.
import { api as call, count, el } from "/static/common.js";

const $ = (id) => document.getElementById(id);
let token = "", role = "";
const api = (path, body, method = body === undefined ? "GET" : "POST") => call("/v1/manage/" + path, { method, token, body });

async function enter(typed) {
  token = typed;
  const who = await api("whoami");
  role = who.role;
  try { sessionStorage.setItem("uap-manage", typed); } catch { /* a private window */ }
  $("enter").hidden = true;
  $("leave").hidden = false;
  if (role === "admin") await everything(); else await institution(who.institution);
}
$("token-form").addEventListener("submit", (e) => {
  e.preventDefault();
  enter($("token").value.trim()).catch((error) => { $("token-error").textContent = error.message; });
});
$("leave").addEventListener("click", () => { try { sessionStorage.removeItem("uap-manage"); } catch { /* */ } location.reload(); });

function say(text, bad = false) { $("said").className = bad ? "bad" : "good"; $("said").textContent = text; }

// A button that does something and shows the page as it is afterwards.
function act(label, work, sure = "") {
  return el("button", { type: "button", onclick: async (e) => {
    if (sure && !confirm(sure)) return;
    e.target.disabled = true;
    try { say(""); await work(); } catch (error) { say(error.message, true); }
    e.target.disabled = false;
  } }, label);
}
function table(head, rows, none) {
  if (!rows.length) return el("p", { class: "soft" }, none);
  return el("div", { class: "scroll" }, el("table", {}, el("thead", {}, el("tr", {}, ...head.map((h) => el("th", {}, h)))),
    el("tbody", {}, ...rows.map((r) => el("tr", {}, ...r.map((c) => el("td", {}, c)))))));
}
function field(label, name, props = {}, wide = false) {
  return el("label", { class: wide ? "wide" : "" }, label, el(props.rows ? "textarea" : "input", { name, ...props }));
}
function form(button, work, ...fields) {
  return el("form", { onsubmit: async (e) => {
    e.preventDefault();
    e.submitter.disabled = true;
    try { say(""); await work(Object.fromEntries(new FormData(e.target)), e.target); } catch (error) { say(error.message, true); }
    e.submitter.disabled = false;
  } }, el("div", { class: "fields" }, ...fields), el("p", {}, el("button", { class: "main" }, button)));
}
const lines = (...parts) => el("div", {}, ...parts.filter(Boolean).map((p, i) => el("div", { class: i ? "soft small" : "" }, p)));
const spent = (i) => (i.daily_tokens ? `${count(i.today.tokens)} of ${count(i.daily_tokens)} tokens` : `${count(i.today.tokens)} tokens, no limit`);
const whole = (text) => (String(text ?? "").trim() === "" ? 0 : Number(text));
const degrees = (said) => {
  const places = [said.latitude, said.longitude].map((v) => String(v ?? "").trim().replace(",", "."));
  delete said.latitude; delete said.longitude;
  if (places.every((p) => p === "")) return { ...said, latitude: null, longitude: null };
  return { ...said, latitude: Number(places[0]), longitude: Number(places[1]) };
};
// Shown once: only its hash is kept.
function once(title, secret, note) {
  return el("section", {}, el("h2", {}, title), el("p", {}, el("strong", { class: "key" }, secret)), el("p", { class: "soft small" }, note));
}

async function everything(shown = null) {
  const [donors, invites, institutions, reports] = await Promise.all(["donors", "invites", "institutions", "reports"].map((p) => api(p)));
  const names = Object.fromEntries([...donors.donors, ...institutions.institutions].map((x) => [x.id, x.name]));
  const again = async (work, box) => { const got = await work; await everything(box ? box(got) : null); return got; };
  const tokenBox = (got) => got.manager_token && once(`Management token of ${got.institution?.name ?? "the institution"}`, got.manager_token,
    `Send it to the institution with the address ${location.origin}/manage. It is shown only now.`);

  $("page").replaceChildren(...[shown,
    el("section", {}, el("h2", {}, "Reports about answers"),
      table(["When", "Model", "Donor", "Institution", "What was said", ""], reports.reports.map((r) => [r.at, r.model,
        names[r.donor_id] ?? "left the pool", names[r.institution_id] ?? "left the pool", r.note || "–",
        act("Close", () => again(api(`reports/${r.id}/close`, {})))]), "Nothing is reported.")),

    el("section", {}, el("h2", {}, "Donors"),
      table(["Name", "State", "Connected", "Given", ""], donors.donors.map((d) => [
        lines(d.name, d.contact, [d.place, d.country].filter(Boolean).join(", ")), d.status,
        d.connected.length ? lines(...d.connected.flatMap((c) => [[c.hardware.gpu || "processor only", c.hardware.npu].filter(Boolean).join(", "),
          ...c.offers.map((o) => `${o.model}: ${o.checked ? `${count(o.tokens_per_second)} tokens a second` : "not checked yet"}${o.kind === "api" ? " (AI service)" : ""}`)]))
          : (d.last_seen_at ? `last seen ${d.last_seen_at.slice(0, 10)}` : "never"),
        `${count(d.given.answers)} answers`,
        el("div", { class: "row" },
          d.status !== "approved" ? act("Approve", () => again(api(`donors/${d.id}/approve`, {}))) : act("Suspend", () => again(api(`donors/${d.id}/suspend`, {}))),
          act("Delete", () => again(api(`donors/${d.id}`, undefined, "DELETE")), `Delete ${d.name}? Their computers can no longer connect.`))]), "Nobody has joined yet.")),

    el("section", {}, el("h2", {}, "Invitations"),
      el("p", { class: "soft small" }, "A donor who joins with an invitation needs no approval."),
      table(["For", "Uses left", "Created", ""], invites.invites.map((i) => [i.note || "–", i.uses_left, i.created_at.slice(0, 10),
        act("Delete", () => again(api(`invites/${i.id}`, undefined, "DELETE")))]), "No invitation is open."),
      form("Create an invitation", (said) => again(api("invites", { note: said.note, uses: whole(said.uses) }),
        (got) => once("Invitation", got.code, "It is shown only now.")),
        field("For whom", "note", { maxlength: "120" }), field("How many may use it", "uses", { type: "number", min: "1", max: "1000", value: "1" }))),

    el("section", {}, el("h2", {}, "Universities and schools"),
      table(["Name", "State", "Today", "Access keys", ""], institutions.institutions.map((i) => [
        lines(i.name, i.contact, [i.place, i.country].filter(Boolean).join(", "), i.note), i.status,
        spent(i), i.keys,
        el("div", { class: "row" },
          i.status !== "approved" ? act("Approve", () => again(api(`institutions/${i.id}/approve`, {}), tokenBox)) : act("Open", () => institution(i.id)),
          i.status === "approved" ? act("Suspend", () => again(api(`institutions/${i.id}/suspend`, {}))) : null,
          act("New token", () => again(api(`institutions/${i.id}/manager-token`, {}), tokenBox), `The management token ${i.name} uses now stops working.`),
          act("Delete", () => again(api(`institutions/${i.id}`, undefined, "DELETE")), `Delete ${i.name} with all its access keys?`))]), "None yet."),
      el("h2", {}, "Add one"),
      form("Add", (said) => again(api("institutions", { ...degrees(said), daily_tokens: whole(said.daily_tokens) }), tokenBox),
        field("Name", "name", { required: true, maxlength: "120" }),
        el("label", {}, "Kind", el("select", { name: "kind" }, el("option", { value: "university" }, "University"), el("option", { value: "school" }, "School"))),
        field("Contact", "contact", { maxlength: "200" }), field("Country", "country", { maxlength: "80" }), field("Town", "place", { maxlength: "80" }),
        field("Latitude", "latitude", { inputmode: "decimal" }), field("Longitude", "longitude", { inputmode: "decimal" }),
        field("Tokens a day (0: unlimited)", "daily_tokens", { type: "number", min: "0", value: "2000000" }))),
  ].filter(Boolean));
}

async function institution(id, shown = null) {
  const path = `institutions/${id}`;
  const [i, keys, usage] = await Promise.all([api(path), api(path + "/keys"), api(path + "/usage")]);
  const check = (label, name, on) => el("label", { class: "wide" }, el("input", { type: "checkbox", name, checked: on }), label);
  $("page").replaceChildren(...[
    role === "admin" ? el("p", {}, act("Back to all", () => everything())) : null, shown,
    el("section", {}, el("h2", {}, i.name),
      el("p", { class: "soft" }, `${i.status === "approved" ? "" : `State: ${i.status}. `}Today ${count(i.today.answers)} answers, ${spent(i)}.`),
      form("Save", async (said, f) => {
        const body = { ...degrees(said), on_map: f.on_map.checked, allow_api: f.allow_api.checked };
        if (role === "admin") body.daily_tokens = whole(said.daily_tokens);
        await api(path, body, "PATCH");
        await institution(id);
        say("Saved.");
      },
        field("Contact", "contact", { value: i.contact, maxlength: "200" }), field("Country", "country", { value: i.country, maxlength: "80" }), field("Town", "place", { value: i.place, maxlength: "80" }),
        field("Latitude", "latitude", { value: String(i.latitude ?? ""), inputmode: "decimal" }), field("Longitude", "longitude", { value: String(i.longitude ?? ""), inputmode: "decimal" }),
        role === "admin" ? field("Tokens a day (0: unlimited)", "daily_tokens", { type: "number", min: "0", value: String(i.daily_tokens) }) : null,
        prompt(i.system_prompt),
        check("Show us on the public map, with our name", "on_map", i.on_map),
        check("Donated AI services may answer too (the question then also reaches that service's provider)", "allow_api", i.allow_api))),
    el("section", {}, el("h2", {}, "Access keys"),
      el("p", { class: "soft small" }, `Whoever has a key asks at ${location.origin}/chat. The same key works in any program made for OpenAI's API, with the address ${location.origin}/v1.`),
      form("Create", async (said) => {
        const got = await api(path + "/keys", { label: said.label, count: whole(said.count), daily_tokens: whole(said.daily_tokens) });
        await institution(id, el("section", {}, el("h2", {}, "New access keys"),
          el("p", { class: "soft small" }, "They are shown only now. Print this page, or copy the table."),
          table(["For", "Access key"], got.keys.map((k) => [k.label, el("span", { class: "key" }, k.key)]), ""),
          el("p", { class: "noprint" }, el("button", { type: "button", onclick: () => print() }, "Print"))));
      },
        field("For whom or what", "label", { required: true, maxlength: "80" }), field("How many", "count", { type: "number", min: "1", max: "500", value: "1" }),
        field("Tokens a day for each (0: unlimited)", "daily_tokens", { type: "number", min: "0", value: "50000" })),
      table(["For", "Today", "A day", "Last used", ""], keys.keys.map((k) => [k.label, count(k.tokens_today), k.daily_tokens ? count(k.daily_tokens) : "unlimited",
        k.last_used_at.slice(0, 10) || "never", act("Delete", async () => { await api(`${path}/keys/${k.id}`, undefined, "DELETE"); await institution(id); }, `Delete the key of ${k.label}? It stops working at once.`)]), "No key yet.")),
    el("section", {}, el("h2", {}, "The last 30 days"),
      table(["Day", "Answers", "Tokens"], [...usage.days].reverse().map((d) => [d.day, count(d.answers), count(d.tokens)]), "No question yet.")),
  ].filter(Boolean));
}

function prompt(text) {
  const area = el("textarea", { name: "system_prompt", maxlength: "2000", rows: "3" });
  area.value = text;
  return el("label", { class: "wide" }, "Told to the AI before every question (the subject, the language, what it should not do)", area);
}

try { const known = sessionStorage.getItem("uap-manage"); if (known) enter(known).catch(() => {}); } catch { /* a private window */ }
