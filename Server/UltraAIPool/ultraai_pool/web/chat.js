import { api, count, el, t, translatePage } from "/static/common.js";

translatePage();
const $ = (id) => document.getElementById(id);
const stores = () => [sessionStorage, localStorage];
let key = "", messages = [], running = null;

function remembered() { try { return stores().map((s) => s.getItem("uap-key")).find(Boolean) || ""; } catch { return ""; } }
function forget() { try { stores().forEach((s) => s.removeItem("uap-key")); } catch { /* a private window */ } }

async function enter(typed, stay) {
  const mine = await api("/v1/pool/key", { token: typed });
  key = typed;
  try { if (stay !== null) { forget(); (stay ? localStorage : sessionStorage).setItem("uap-key", typed); } } catch { /* a private window */ }
  $("who").textContent = `${mine.institution} · ${mine.label}`;
  $("enter").hidden = true;
  $("talk-page").hidden = $("new").hidden = $("leave").hidden = false;
  left(mine);
  if (!mine.models.length) $("state").textContent = t("nobody");
  $("question").focus();
}

function left(mine) { $("left").textContent = mine.left_today === null ? "" : t("left_today", count(mine.left_today)); }

$("key-form").addEventListener("submit", async (e) => {
  e.preventDefault();
  $("key-error").textContent = "";
  try { await enter($("key").value.trim(), $("stay").checked); } catch (error) {
    $("key-error").textContent = error.status === 401 ? t("key_wrong") : error.message;
  }
});
$("leave").addEventListener("click", () => { forget(); location.replace("/chat"); });
$("new").addEventListener("click", () => { running?.abort(); messages = []; $("talk").replaceChildren(); $("state").textContent = ""; $("question").focus(); });

// Paragraphs, code and bold: what models write most. Everything is put in
// as text, so an answer cannot bring markup of its own.
function render(box, text) {
  box.replaceChildren();
  text.split(/^```.*$/m).forEach((part, i) => {
    if (i % 2) { box.append(el("pre", {}, el("code", {}, part.replace(/^\n|\n$/g, "")))); return; }
    for (const paragraph of part.split(/\n{2,}/)) {
      if (!paragraph.trim()) continue;
      const p = el("p");
      paragraph.replace(/^\n+|\n+$/g, "").split(/(\*\*[^*\n]+\*\*|`[^`\n]+`)/).forEach((piece) => {
        if (/^\*\*.+\*\*$/.test(piece)) p.append(el("strong", {}, piece.slice(2, -2)));
        else if (/^`.+`$/.test(piece)) p.append(el("code", {}, piece.slice(1, -1)));
        else p.append(piece);
      });
      box.append(p);
    }
  });
}

$("question").addEventListener("keydown", (e) => {
  if (e.key === "Enter" && (e.ctrlKey || e.metaKey)) { e.preventDefault(); $("ask").requestSubmit(); }
});
$("stop").addEventListener("click", () => running?.abort());

$("ask").addEventListener("submit", async (e) => {
  e.preventDefault();
  const question = $("question").value.trim();
  if (!question || running) return;
  const mine = el("div", { class: "said mine", dir: "auto" }), answer = el("div", { class: "said", dir: "auto" });
  render(mine, question);
  $("talk").append(mine, answer);
  $("question").value = "";
  mine.scrollIntoView({ block: "start", behavior: "smooth" });
  running = new AbortController();
  $("send").disabled = true;
  $("stop").hidden = false;
  $("state").textContent = t("looking");
  let said = "", id = "", failed = "";
  try {
    const got = await fetch("/v1/chat/completions", {
      method: "POST", signal: running.signal, headers: { Authorization: `Bearer ${key}`, "Content-Type": "application/json" },
      body: JSON.stringify({ model: "auto", stream: true, messages: [...messages, { role: "user", content: question }] }) });
    if (!got.ok) throw new Error((await got.json()).error?.message || `HTTP ${got.status}`);
    const reader = got.body.pipeThrough(new TextDecoderStream()).getReader();
    let rest = "";
    for (;;) {
      const { done, value } = await reader.read();
      if (done) break;
      const lines = (rest + value).split("\n");
      rest = lines.pop();
      for (const line of lines) {
        if (line.startsWith(": waiting ")) $("state").textContent = t("waiting", count(+line.slice(10)));
        else if (line === ": started") { said = ""; $("state").textContent = t("thinking"); }
        else if (line.startsWith("data: {")) {
          const event = JSON.parse(line.slice(6));
          if (event.error) { failed = event.error.message; continue; }
          id = event.id;
          const words = event.choices?.[0]?.delta?.content;
          if (words) { said += words; $("state").textContent = t("answering"); render(answer, said); }
          if (event.choices?.[0]?.finish_reason === "length") failed = t("cut_short");
        }
      }
    }
  } catch (error) {
    if (error.name !== "AbortError") failed = error.message;
  }
  running = null;
  $("send").disabled = false;
  $("stop").hidden = true;
  $("state").textContent = "";
  if (said) messages.push({ role: "user", content: question }, { role: "assistant", content: said });
  else $("question").value = question;       // nothing came: the question is not lost
  if (failed) answer.append(el("p", { class: "bad small" }, failed));
  if (said && id) answer.append(reporter(id));
  api("/v1/pool/key", { token: key }).then(left).catch(() => {});
});

function reporter(id) {
  const box = el("p", { class: "small noprint" });
  const open = el("button", { type: "button", class: "link", onclick: () => {
    const note = el("input", { maxlength: "2000", "aria-label": t("report_why"), placeholder: t("report_why") });
    box.replaceChildren(el("span", { class: "row" }, note, el("button", { type: "button", onclick: async () => {
      try { await api("/v1/pool/reports", { method: "POST", token: key, body: { answer: id, note: note.value } }); box.replaceChildren(t("reported")); }
      catch (error) { box.replaceChildren(error.message); }
    } }, t("send"))));
    note.focus();
  } }, t("report"));
  box.append(open);
  return box;
}

// A link or a QR code may bring the key: /chat#key=UAP-... (a browser keeps
// what follows the # to itself, so the key is in no server's log).
const linked = new URLSearchParams(location.hash.slice(1)).get("key");
if (linked) history.replaceState(null, "", "/chat");
const known = linked || remembered();
if (known) enter(known, linked ? false : null).catch(() => { $("key").value = known; });
