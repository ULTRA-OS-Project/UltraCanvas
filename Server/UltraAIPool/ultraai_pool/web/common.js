// Shared by the pages: building elements, the languages, asking the pool.
import { TEXTS } from "/static/texts.js";

// Text always goes in as text, never as markup.
export function el(tag, props = {}, ...children) {
  const node = document.createElement(tag);
  for (const [name, value] of Object.entries(props)) {
    if (name === "class") node.className = value;
    else if (name.startsWith("on")) node.addEventListener(name.slice(2), value);
    else if (name in node && typeof value !== "string") node[name] = value;
    else node.setAttribute(name, value);
  }
  node.append(...children.filter((c) => c !== null && c !== undefined));
  return node;
}

export function svg(tag, props = {}) {
  const node = document.createElementNS("http://www.w3.org/2000/svg", tag);
  for (const [name, value] of Object.entries(props)) node.setAttribute(name, value);
  return node;
}

const NAMES = { en: "English", fr: "Français", es: "Español", pt: "Português", ar: "العربية" };
function kept(name) { try { return localStorage.getItem(name); } catch { return null; } }
function keep(name, value) { try { localStorage.setItem(name, value); } catch { /* a private window */ } }

export let language = "en";
{
  const wanted = [kept("uap-language"), ...(navigator.languages || [])].filter(Boolean);
  language = wanted.map((w) => w.slice(0, 2).toLowerCase()).find((w) => w in NAMES) || "en";
}

export function t(key, ...values) {
  const text = TEXTS[key]?.[language] ?? TEXTS[key]?.en ?? key;
  return text.replace(/\{(\d)\}/g, (_, n) => values[+n]);
}

const whole = new Intl.NumberFormat(language);
export const count = (n) => whole.format(Math.round(n));
export const time = (iso) => new Intl.DateTimeFormat(language, { hour: "2-digit", minute: "2-digit" }).format(new Date(iso));

// Fills in every data-t text and the language menu.
export function translatePage() {
  document.documentElement.lang = language;
  document.documentElement.dir = language === "ar" ? "rtl" : "ltr";
  for (const node of document.querySelectorAll("[data-t]")) node.textContent = t(node.dataset.t);
  for (const node of document.querySelectorAll("[data-placeholder]")) node.placeholder = t(node.dataset.placeholder);
  const menu = document.getElementById("language");
  if (!menu) return;
  menu.replaceChildren(...Object.entries(NAMES).map(([id, name]) => el("option", { value: id, selected: id === language }, name)));
  menu.addEventListener("change", () => { keep("uap-language", menu.value); location.reload(); });
}

export async function api(path, { method = "GET", token = "", body } = {}) {
  const headers = {};
  if (token) headers.Authorization = `Bearer ${token}`;
  if (body !== undefined) headers["Content-Type"] = "application/json";
  const answer = await fetch(path, { method, headers, body: body === undefined ? undefined : JSON.stringify(body) });
  const said = answer.status === 204 ? {} : await answer.json().catch(() => ({}));
  if (!answer.ok) {
    const error = new Error(said.error_description || said.error?.message || `HTTP ${answer.status}`);
    error.status = answer.status;
    throw error;
  }
  return said;
}
