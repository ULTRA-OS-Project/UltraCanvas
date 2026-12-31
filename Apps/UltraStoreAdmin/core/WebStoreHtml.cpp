// Apps/UltraStoreAdmin/core/WebStoreHtml.cpp
// The web store as HTML + JavaScript (WebStoreHtml.h): the catalog's apps
// as UltraSite routes, in every language of the catalog's texts.
// Version: 0.4.0 - a catalog whose media have full addresses (the portal's) keeps them; a page per publisher, a row per category on Discover,
//                  other publishers' apps of the category on an app's page, its reviews and *Report a problem* at the marketplace, *Sign in*;
//                  a site of its own (ownFolder), noindex, direct downloads
// Version: 0.3.0 - an app's rating from the marketplace, on the card, on its page and in the structured data; the category under the name Google knows
// Version: 0.2.1 - the viewer's Previous / Next from the standard set; a regional language falls back to its parent (pt-BR to pt)
// Version: 0.2.0 - pictures: srcset in widths for the slot, WebP fallback, the zoom module (a screenshot's detail view)
// Version: 0.1.1 - web.navigation "swap": the swap navigation; the install module starts again on us:page
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "WebStoreHtml.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "HTMLReader/HTMLDocument.h"
#include "StoreQuery.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#if ULTRASTOREADMIN_HAS_ULTRASITE
#include "UltraSite/UltraSite.h"
#endif

#include <algorithm>
#include <functional>
#include <filesystem>
#include <map>
#include <set>

namespace UltraStoreAdmin {

namespace fs = std::filesystem;
using UltraCanvas::HTML::EscapeText;
using UltraStore::Catalog;
using UltraStore::Component;
using UltraStore::ErrorCode;
using UltraStore::MediaVariant;
using UltraStore::Result;

namespace {

// The store's look, after Docs/UltraStore/design/README.md: the values of
// Apps/UltraStore/ui/StoreTheme.h (the window's, which this headless core
// cannot include), change both together. The fonts are the design's where
// the visitor has them, else the system's: nothing is downloaded.
const std::vector<std::pair<std::string, std::string>> kLightTokens = {
    {"bg", "#ffffff"}, {"fg", "#0f172a"}, {"muted", "#64748b"}, {"accent", "#2563eb"}, {"accent-fg", "#ffffff"},
    {"surface", "#f8fafc"}, {"border", "#e2e8f0"}, {"radius", "12px"}, {"width", "80rem"},
    {"font", "Inter, system-ui, -apple-system, \"Segoe UI\", Roboto, Ubuntu, sans-serif"},
    {"font-heading", "Manrope, Inter, system-ui, -apple-system, \"Segoe UI\", Roboto, sans-serif"},
    {"body", "#334155"}, {"accent-soft", "#dbeafe"}, {"accent-ink", "#1d4ed8"}, {"faint", "#eff6ff"},
    {"ok", "#15803d"}, {"ok-soft", "#dcfce7"}, {"soft", "#f1f5f9"},
};
const std::vector<std::pair<std::string, std::string>> kDarkTokens = {
    {"bg", "#0b1220"}, {"fg", "#e2e8f0"}, {"muted", "#94a3b8"}, {"accent", "#60a5fa"}, {"accent-fg", "#0b1220"},
    {"surface", "#111a2e"}, {"border", "#1e293b"}, {"body", "#cbd5e1"}, {"accent-soft", "#1e3a8a"},
    {"accent-ink", "#bfdbfe"}, {"faint", "#0f1b33"}, {"ok", "#4ade80"}, {"ok-soft", "#14532d"}, {"soft", "#1e293b"},
};

const char* kStoreCss = R"CSS(
.us-main h1, .us-main h2 { letter-spacing: -.01em; }
.us-brand::before { content: "U"; content: "U" / ""; display: grid; place-items: center; width: 2.1rem; height: 2.1rem; border-radius: .55rem; background: var(--us-accent); color: var(--us-accent-fg); font: 800 1.15rem/1 var(--us-font-heading); }
.store-sub { color: var(--us-muted); margin: -.25rem 0 1.25rem; }
.store-section { margin: 0 0 3rem; }
.store-section > h2 { margin: 0 0 .25rem; font-size: 1.6rem; }
.store-row { display: flex; align-items: baseline; justify-content: space-between; gap: 1rem; margin: 0 0 1rem; }
.store-row h2 { margin: 0; font-size: 1.6rem; }
.store-row a { flex: none; padding: .6rem 0; font-weight: 600; text-decoration: none; }
.store-row a:hover { text-decoration: underline; }
.store-table { overflow-x: auto; margin: 0 0 2.5rem; }
.store-table table { display: table; width: 100%; margin: 0; }
.store-table th { text-align: start; color: var(--us-muted); font-size: .85rem; font-weight: 600; }
.store-table th, .store-table td { padding: .6rem .75rem .6rem 0; border: 0; }
.store-table tbody tr:not(.store-sum) td { border-top: 1px solid var(--us-border); }
.store-table td:last-child { text-align: end; }
.store-table td .store-button { white-space: nowrap; }
.store-table .store-button span { opacity: .75; margin-inline-start: .3rem; }
.store-table .store-sum td { padding-top: 0; text-align: start; color: var(--us-muted); font-size: .8rem; overflow-wrap: anywhere; }
.store-hero {
  display: grid; gap: 2rem; align-items: center; margin: 0 0 2.5rem; padding: clamp(1.5rem, 4vw, 2.5rem);
  background: var(--us-faint); border: 1px solid var(--us-accent-soft); border-radius: 20px;
}
@media (min-width: 60rem) { .store-hero:has(.store-shot) { grid-template-columns: minmax(0, 1fr) minmax(0, 1.1fr); } }
.store-eyebrow { font-size: .75rem; font-weight: 700; letter-spacing: .08em; text-transform: uppercase; color: var(--us-accent-ink); margin: 0; }
/* A catalog that does not say a picture's height: a frame of a window's
   shape, so that nothing below it moves when the picture is there. */
.store-shot img:not([width]) { display: block; width: 100%; aspect-ratio: 16 / 10; object-fit: contain; }
.store-hero h2 { display: flex; align-items: center; gap: .75rem; font-size: clamp(1.75rem, 1.3rem + 1.6vw, 2.4rem); margin: .4rem 0; }
.store-hero h2 a { color: var(--us-fg); text-decoration: none; }
.store-hero p { color: var(--us-body); }
.store-meta { color: var(--us-muted); font-size: .9rem; }
.store-rating { display: inline-flex; align-items: center; gap: .3rem; color: var(--us-body); font-size: .9rem; font-weight: 700; text-decoration: none; }
a.store-rating { min-height: 2.75rem; }
a.store-rating:hover { text-decoration: underline; }
.store-rating span { color: #d97706; }
.store-chips { display: flex; flex-wrap: wrap; gap: .6rem; list-style: none; padding: 0; margin: 0 0 2rem; }
.store-chips a { display: inline-flex; align-items: center; gap: .4rem; min-height: 2.75rem; padding: 0 1rem; border: 1px solid var(--us-border); border-radius: 999px; color: var(--us-fg); text-decoration: none; }
.store-chips a:hover { border-color: var(--us-accent); }
.store-chips a[aria-current] { background: var(--us-accent); border-color: var(--us-accent); color: var(--us-accent-fg); }
.store-chips small { color: inherit; opacity: .7; }
.store-grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(17rem, 1fr)); gap: 1.25rem; list-style: none; padding: 0; margin: 0; }
.store-card { display: flex; flex-direction: column; gap: .75rem; height: 100%; padding: 1.25rem; background: var(--us-bg); border: 1px solid var(--us-border); border-radius: 20px; transition: box-shadow .2s, transform .2s; }
.store-card:hover { box-shadow: 0 12px 32px rgb(15 23 42 / .08); transform: translateY(-2px); }
.store-card-head { display: flex; gap: .9rem; align-items: flex-start; }
.store-card-head picture { flex: none; }
.store-card-head a { font: 800 1.05rem/1.3 var(--us-font-heading); color: var(--us-fg); text-decoration: none; }
.store-card-head a:hover { color: var(--us-accent); }
.store-card p { margin: 0; color: var(--us-body); font-size: .95rem; }
.store-card-foot { display: flex; justify-content: space-between; align-items: center; margin-top: auto; }
.store-icon { display: block; flex: none; width: 64px; height: 64px; border-radius: 22%; background: var(--us-soft); object-fit: cover; }
.store-icon-large { width: 112px; height: 112px; }
.store-icon-hero { width: 72px; height: 72px; }
.store-price { font-weight: 700; }
.store-price.free { color: var(--us-ok); }
.store-button {
  display: inline-flex; align-items: center; justify-content: center; min-height: 2.5rem; padding: 0 1.1rem;
  border-radius: 999px; background: var(--us-accent-soft); color: var(--us-accent-ink); font-weight: 700; text-decoration: none;
}
.store-button.main { min-height: 3.25rem; padding: 0 1.6rem; background: var(--us-accent); color: var(--us-accent-fg); font-size: 1.05rem; }
.store-button:hover { filter: brightness(.95); }
.store-actions { display: flex; flex-wrap: wrap; gap: .75rem; align-items: center; margin: 1rem 0 .5rem; }
.store-get { color: var(--us-muted); font-size: .9rem; }
.store-get[data-missing] { color: var(--us-fg); font-weight: 600; }
.store-app-head { display: flex; flex-wrap: wrap; gap: 1.5rem; align-items: flex-start; }
.store-app-head h1 { margin: 0; font-size: clamp(1.9rem, 1.4rem + 1.6vw, 2.6rem); }
.store-summary { font-size: 1.15rem; color: var(--us-body); margin: .3rem 0; }
.store-badges { display: flex; flex-wrap: wrap; gap: .5rem; list-style: none; padding: 0; margin: .75rem 0; }
.store-badges li { padding: .3rem .75rem; border-radius: 999px; background: var(--us-soft); color: var(--us-body); font-size: .8rem; font-weight: 700; }
.store-badges .trial { background: var(--us-accent-soft); color: var(--us-accent-ink); }
.store-badges .ok { background: var(--us-ok-soft); color: var(--us-ok); }
.store-facts { display: flex; flex-wrap: wrap; gap: 1.75rem; margin: 1.5rem 0 2rem; padding: 1rem 0; border-block: 1px solid var(--us-border); }
.store-facts div { font-weight: 700; }
.store-facts small { display: block; font-weight: 400; color: var(--us-muted); font-size: .8rem; }
.store-shots { display: flex; gap: 1rem; overflow-x: auto; scroll-snap-type: x mandatory; padding-bottom: .5rem; margin: 0 0 2.5rem; }
.store-shots a { flex: none; scroll-snap-align: start; }
.store-shots img { display: block; width: auto; height: min(22rem, 56vw); max-width: none; border-radius: 14px; background: var(--us-soft); }
.store-shots a { cursor: zoom-in; }
.store-zoom { width: 100vw; height: 100vh; max-width: none; max-height: none; margin: 0; padding: 0; border: 0; background: transparent; color: #fff; overflow: hidden; }
.store-zoom[open] { display: grid; place-items: center; }
.store-zoom::backdrop { background: rgb(10 14 24 / .92); }
.store-zoom figure { margin: 0; display: grid; justify-items: center; gap: .5rem; }
.store-zoom img { display: block; width: auto; height: auto; max-width: 92vw; max-height: 86vh; border-radius: 12px; background: #fff; box-shadow: 0 20px 60px rgb(0 0 0 / .45); }
.store-zoom figcaption { font-size: .875rem; opacity: .8; min-height: 1.25rem; }
.store-zoom button { position: absolute; display: grid; place-items: center; width: 3rem; height: 3rem; border: 0; border-radius: 50%; background: rgb(255 255 255 / .14); color: #fff; font-size: 2rem; line-height: 1; cursor: pointer; }
.store-zoom button:hover, .store-zoom button:focus-visible { background: rgb(255 255 255 / .28); }
.store-zoom button[hidden] { display: none; }
.store-zoom-close { top: 1rem; right: 1rem; }
.store-zoom-step { left: 1rem; top: calc(50% - 1.5rem); }
.store-zoom-next { left: auto; right: 1rem; }
.store-columns { display: grid; gap: 2.5rem; }
@media (min-width: 60rem) { .store-columns { grid-template-columns: minmax(0, 2fr) minmax(0, 1fr); } }
.store-columns h2 { margin: 2rem 0 .75rem; font-size: 1.6rem; }
.store-columns > div > h2:first-child { margin-top: 0; }
.store-columns p { color: var(--us-body); }
.store-info { align-self: start; padding: 1.25rem; background: var(--us-surface); border: 1px solid var(--us-border); border-radius: 20px; }
.store-info h2 { font-size: 1.15rem; margin: 0 0 .5rem; }
.store-info dl { margin: 0; }
.store-info dt { margin-top: .6rem; color: var(--us-muted); font-size: .85rem; }
.store-info dd { margin: 0; font-weight: 600; overflow-wrap: anywhere; }
.store-translated { color: var(--us-muted); font-size: .85rem; font-style: italic; }
)CSS";

// The `install` module: when a click on ultrastore:// leaves the page where
// it was - no store took the link - the store's download next to it says so.
const char* kInstallJs = R"JS(// UltraStore install module: a link to ultrastore:// that no store answers
// leaves the page in focus; the download beside it is then pointed out.
// Without it the download link simply stands there. It starts again on
// every page the swap navigation brings in (the us:page event).
function start() {
  for (const link of document.querySelectorAll('a[data-us~="install"]')) {
    link.addEventListener('click', () => {
      const note = link.closest('.store-actions') && link.closest('.store-actions').nextElementSibling;
      let left = false;
      const away = () => { left = true; };
      window.addEventListener('blur', away, { once: true });
      document.addEventListener('visibilitychange', away, { once: true });
      setTimeout(() => {
        if (!left && note && note.classList.contains('store-get')) note.setAttribute('data-missing', '');
      }, 1500);
    });
  }
}

start();
document.addEventListener('us:page', start);
)JS";

// The detail view (`zoom`): a screenshot's link opens the picture at the
// window's size in a <dialog>, the browser picking among its files; the
// arrow keys, a swipe and the buttons step through the strip's pictures,
// Escape, the close button or a click beside the picture close it. Without
// the module the link opens the largest WebP. The words are the strip's
// (data-close, data-previous, data-next).
const char* kZoomJs = R"JS(// UltraStore zoom module: a screenshot's detail view.
function viewer() {
  let dialog = document.getElementById('us-zoom');
  if (dialog) return dialog;
  dialog = document.createElement('dialog');
  dialog.id = 'us-zoom';
  dialog.className = 'store-zoom';
  dialog.innerHTML = '<button type="button" class="store-zoom-close" data-step="0">&times;</button>' +
    '<button type="button" class="store-zoom-step" data-step="-1">&#8249;</button>' +
    '<figure><picture><source type="image/avif"><source type="image/webp"><img alt=""></picture><figcaption></figcaption></figure>' +
    '<button type="button" class="store-zoom-step store-zoom-next" data-step="1">&#8250;</button>';
  document.body.appendChild(dialog);
  dialog.addEventListener('click', (event) => {
    const button = event.target.closest('button[data-step]');
    const step = button ? Number(button.dataset.step) : 0;
    if (step) show(dialog, dialog.usIndex + step);
    else if (button || !event.target.closest('img')) dialog.close();
  });
  dialog.addEventListener('keydown', (event) => {
    if (event.key === 'ArrowRight' || event.key === 'ArrowLeft') {
      show(dialog, dialog.usIndex + (event.key === 'ArrowRight' ? 1 : -1));
      event.preventDefault();
    }
  });
  let startX = null;
  dialog.addEventListener('touchstart', (event) => { startX = event.touches.length === 1 ? event.touches[0].clientX : null; }, { passive: true });
  dialog.addEventListener('touchend', (event) => {
    if (startX === null || !event.changedTouches.length) return;
    const dx = event.changedTouches[0].clientX - startX;
    if (Math.abs(dx) > 50) show(dialog, dialog.usIndex + (dx < 0 ? 1 : -1));
    startX = null;
  });
  dialog.addEventListener('close', () => {
    const link = dialog.usLinks && dialog.usLinks[dialog.usIndex];
    if (link) link.focus();
  });
  return dialog;
}

function show(dialog, index) {
  const links = dialog.usLinks;
  dialog.usIndex = (index + links.length) % links.length;
  const link = links[dialog.usIndex];
  const [avif, webp] = dialog.querySelectorAll('source');
  const img = dialog.querySelector('img');
  const width = Number(link.dataset.zoomWidth) || 0;
  const height = Number(link.dataset.zoomHeight) || 0;
  // The width the picture takes in the window: what the browser picks the file for.
  let shown = Math.round(window.innerWidth * 0.92);
  if (width && height) shown = Math.min(shown, Math.round(window.innerHeight * 0.86 * width / height), width);
  const sizes = shown + 'px';
  avif.srcset = link.dataset.zoomAvif || '';
  webp.srcset = link.dataset.zoomWebp || '';
  avif.sizes = webp.sizes = img.sizes = sizes;
  img.src = link.href;
  if (width && height) { img.width = width; img.height = height; }
  const inner = link.querySelector('img');
  img.alt = inner ? inner.alt : '';
  dialog.querySelector('figcaption').textContent = links.length > 1 ? (dialog.usIndex + 1) + ' / ' + links.length : '';
  for (const step of dialog.querySelectorAll('.store-zoom-step')) step.hidden = links.length < 2;
}

function start() {
  if (typeof HTMLDialogElement === 'undefined') return;
  for (const strip of document.querySelectorAll('[data-us~="zoom"]')) {
    if (strip.usZoom) continue;
    strip.usZoom = true;
    strip.addEventListener('click', (event) => {
      const link = event.target.closest('a[data-zoom]');
      if (!link || event.button !== 0 || event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;
      event.preventDefault();
      const dialog = viewer();
      const [close, previous, next] = dialog.querySelectorAll('button');
      close.setAttribute('aria-label', strip.dataset.close || 'Close');
      previous.setAttribute('aria-label', strip.dataset.previous || 'Previous');
      next.setAttribute('aria-label', strip.dataset.next || 'Next');
      dialog.usLinks = Array.from(strip.querySelectorAll('a[data-zoom]'));
      show(dialog, dialog.usLinks.indexOf(link));
      if (!dialog.open) dialog.showModal();
    });
  }
}

start();
document.addEventListener('us:page', start);
)JS";

// The screenshot strip's height on an app's page at its largest (22rem,
// kStoreCss): the slot a screenshot's files are picked for.
constexpr int kStripHeight = 352;

// A picture's size as its variants say it: the widest with a height; 0 x 0
// for a catalog whose variants name no height.
struct MediaShape {
    int width = 0, height = 0;
};
MediaShape ShapeOf(const std::vector<MediaVariant>& variants) {
    MediaShape shape;
    for (const MediaVariant& v : variants) {
        if (v.height > 0 && v.width > shape.width) shape = {v.width, v.height};
    }
    return shape;
}

// The store's words in one language: its own catalogue over the standard
// set, English where neither has the text.
class Words {
public:
    // A regional variant over its parent language, as the runtime's
    // fallback walk does: pt-BR's words where it has them, pt's for the rest.
    Words(const std::string& folder, const std::string& language) {
        if (folder.empty() || language == "en") return;
        std::vector<std::string> tags;
        if (const size_t dash = language.find('-'); dash != std::string::npos && dash > 0) tags.push_back(language.substr(0, dash));
        tags.push_back(language);
        for (const std::string& tag : tags) {
            for (const char* set : {"Standard", "UltraStore"}) {
                UltraCanvas::LocalisationCatalogue catalogue;
                std::string error;
                const std::string path = folder + "/" + tag + "/" + set + ".json";
                if (UltraCanvas::UltraLocalisation::ReadCatalogue(path, catalogue, error)) {
                    for (const auto& [key, value] : catalogue.entries) {
                        if (!value.empty()) entries[key] = value;
                    }
                }
            }
        }
    }
    std::string operator()(const std::string& text) const {
        auto found = entries.find(text);
        return found == entries.end() ? text : found->second;
    }
    std::string In(const std::string& context, const std::string& text) const {
        auto found = entries.find(context + "|" + text);
        return found == entries.end() ? (*this)(text) : found->second;
    }
    std::string Fill(const std::string& text, const std::string& value) const {
        std::string out = (*this)(text);
        for (const char* mark : {"{0}", "{n}"}) {
            const size_t at = out.find(mark);
            if (at != std::string::npos) out.replace(at, 3, value);
        }
        return out;
    }

private:
    std::map<std::string, std::string> entries;
};

std::string Esc(const std::string& text) { return EscapeText(text); }

const char* CategoryEnglish(const std::string& id) {
    static const std::map<std::string, const char*> names = {
        {"audio", "Music and audio"}, {"video", "Video"}, {"graphics", "Graphics and photos"}, {"office", "Office"},
        {"communication", "Communication"}, {"internet", "Internet"}, {"development", "Developer tools"},
        {"education", "Education"}, {"science", "Science"}, {"finance", "Finance"}, {"security", "Security"},
        {"games", "Games"}, {"system", "System"}, {"utilities", "Utilities"},
    };
    auto found = names.find(id);
    return found == names.end() ? "" : found->second;
}

bool Listed(const Component& app) {
    return app.visibility == UltraStore::Visibility::Listed && app.lifecycle != UltraStore::Lifecycle::Withdrawn;
}

// The categories Google lists for an app's structured data (Software app
// markup): an app under any other name is no app to it.
const char* SchemaCategory(const std::string& id) {
    if (id == "audio" || id == "video") return "MultimediaApplication";
    if (id == "graphics") return "DesignApplication";
    if (id == "office") return "BusinessApplication";
    if (id == "communication") return "CommunicationApplication";
    if (id == "internet") return "BrowserApplication";
    if (id == "development") return "DeveloperApplication";
    if (id == "education" || id == "science") return "EducationalApplication";
    if (id == "finance") return "FinanceApplication";
    if (id == "security") return "SecurityApplication";
    if (id == "games") return "GameApplication";
    return "UtilitiesApplication";
}

bool IsFullAddress(const std::string& address) { return address.rfind("https://", 0) == 0 || address.rfind("http://", 0) == 0; }

const char* SystemName(UltraStore::OS os) {
    switch (os) {
        case UltraStore::OS::Linux:   return "Linux";
        case UltraStore::OS::Windows: return "Windows";
        case UltraStore::OS::MacOS:   return "macOS";
        default:                      return "";
    }
}

bool Free(const Component& app) { return app.pricing.model == UltraStore::PricingModel::Free; }

std::vector<std::string> CategoriesOf(const Component& app) {
    std::vector<std::string> out;
    for (const std::string& c : app.categories) {
        const std::string id = UltraStore::CategoryId(c);
        if (UltraStore::IsStoreCategory(id) && std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
    }
    return out;
}

const UltraStore::Release* NewestOf(const Component& app) {
    if (const UltraStore::Release* r = app.Newest("stable")) return r;
    return app.releases.empty() ? nullptr : &app.releases.front();
}

// One language's view of the catalog.
struct View {
    const Catalog& catalog;
    const Words& words;
    std::string language;          // "en"
    std::string prefix;            // "" at the root, "/de" for another language
    const WebSiteOptions& options;
    std::function<std::string(const std::string&)> url;   // a site path as the pages write it

    std::string Page(const std::string& path) const { return url(prefix + path); }
    // A media file: beside the catalog, or wherever its full address says
    // (the portal's catalog names every file so).
    std::string Media(const std::string& address) const { return IsFullAddress(address) ? address : url("/" + address); }

    std::string Text(const UltraStore::LocalizedText& text, const Component& app) const {
        std::string out = text.Text(language);
        if (out.empty() && !app.sourceLanguage.empty()) out = text.Text(app.sourceLanguage);
        if (out.empty()) out = text.Text("en");
        if (out.empty() && !text.byLanguage.empty()) out = text.byLanguage.begin()->second;
        return out;
    }
    // Whether the app's texts in this language were translated by machine.
    bool Machine(const Component& app) const {
        return std::find(app.machineTranslated.begin(), app.machineTranslated.end(), language) != app.machineTranslated.end();
    }
    std::string Category(const std::string& id) const {
        const char* english = CategoryEnglish(id);
        return *english ? words.In("app category", english) : id;
    }
    std::string Price(const Component& app) const {
        if (Free(app)) return words("Free");
        const std::string amount = app.pricing.price + (app.pricing.currency.empty() ? "" : " " + app.pricing.currency);
        if (app.pricing.model == UltraStore::PricingModel::Monthly) return words.Fill("{0} / month", amount);
        if (app.pricing.model == UltraStore::PricingModel::Yearly) return words.Fill("{0} / year", amount);
        return amount;
    }
    std::string Publisher(const Component& app) const {
        for (const UltraStore::Publisher& p : catalog.publishers) if (p.id == app.publisher) return p.name;
        return app.publisher;
    }
    // The publisher's name, leading to its page.
    std::string PublisherLink(const Component& app) const {
        return "<a href=\"" + Esc(Page("/publisher/" + app.publisher + "/")) + "\">" + Esc(Publisher(app)) + "</a>";
    }
    // An address of the marketplace - what needs an account or the server:
    // signing in, the reviews, a report. Empty without one.
    std::string Market(const std::string& path) const {
        std::string base = catalog.marketUrl;
        while (!base.empty() && base.back() == '/') base.pop_back();
        return base.empty() ? base : base + path;
    }
    std::string Action(const Component& app) const {
        if (Free(app)) return words("Install");
        return app.pricing.trialDays > 0 ? words("Try") : words("Buy");
    }

    // Every file of a format as a srcset in widths: "a-64.webp 64w, ...".
    std::string Srcset(const std::vector<MediaVariant>& variants, const char* format) const {
        std::vector<const MediaVariant*> of;
        for (const MediaVariant& v : variants) if (v.format == format) of.push_back(&v);
        std::sort(of.begin(), of.end(), [](const MediaVariant* a, const MediaVariant* b) { return a->width < b->width; });
        std::string out;
        for (const MediaVariant* v : of) out += (out.empty() ? "" : ", ") + Media(v->url) + " " + std::to_string(v->width) + "w";
        return out;
    }

    // A picture as <picture>: the AVIF and the WebP the catalog names, every
    // width of each, the browser picking for `sizes` - the slot the layout
    // gives the picture - at the screen's density; the <img> the WebP
    // closest above `slot` px, the file imported only for a catalog without
    // variants. `width` x `height`, the box the page reserves.
    std::string Picture(const std::string& original, const std::vector<MediaVariant>& variants, const std::string& sizes, int slot,
                        int width, int height, const std::string& alt, const std::string& cssClass, bool first) const {
        if (original.empty()) return "<span class=\"" + cssClass + "\"></span>";
        std::string html = "<picture>";
        for (const char* format : {"avif", "webp"}) {
            const std::string srcset = Srcset(variants, format);
            if (srcset.empty()) continue;
            html += "<source type=\"image/" + std::string(format) + "\" srcset=\"" + Esc(srcset) + "\" sizes=\"" + Esc(sizes) + "\">";
        }
        const MediaVariant* fallback = VariantFor(variants, "webp", slot);
        html += "<img class=\"" + cssClass + "\" src=\"" + Esc(Media(fallback ? fallback->url : original)) + "\" alt=\"" + Esc(alt) + "\"";
        if (width > 0 && height > 0) html += " width=\"" + std::to_string(width) + "\" height=\"" + std::to_string(height) + "\"";
        html += first ? " fetchpriority=\"high\" decoding=\"async\"" : " loading=\"lazy\" decoding=\"async\"";
        return html + "></picture>";
    }

    // An icon in a square slot of `px` CSS pixels.
    std::string Icon(const Component& app, int px, const std::string& cssClass, bool first) const {
        return Picture(app.icon, app.iconVariants, std::to_string(px) + "px", px, px, px, "", cssClass, first);
    }

    // A screenshot in the strip of an app's page: as high as the strip
    // (min(22rem, 56vw), kStoreCss), as wide as its shape makes it.
    std::string StripShot(const std::string& original, const std::vector<MediaVariant>& variants, const std::string& alt) const {
        const MediaShape shape = ShapeOf(variants);
        if (!shape.width || !shape.height) {
            return Picture(original, variants, "560px", 560, 0, 0, alt, "store-shot-img", false);
        }
        const double aspect = static_cast<double>(shape.width) / shape.height;
        const int wide = static_cast<int>(std::lround(kStripHeight * aspect));
        // 56vw is below 22rem (352 px) under 628 px: the width follows the window there.
        const int tenths = static_cast<int>(std::lround(560.0 * aspect));   // 56vw x aspect, in tenths of a vw
        const std::string narrow = std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + "vw";
        const std::string sizes = "(max-width: 628px) " + narrow + ", " + std::to_string(wide) + "px";
        return Picture(original, variants, sizes, wide, wide, kStripHeight, alt, "store-shot-img", false);
    }

    // A link that opens the picture in the detail view (the `zoom` module):
    // the largest WebP as the address - what a browser without the script
    // opens - and every file for the viewer to pick from at the window's size.
    std::string ZoomLink(const std::string& original, const std::vector<MediaVariant>& variants, const std::string& label) const {
        const MediaVariant* largest = nullptr;
        for (const MediaVariant& v : variants) if (v.format == "webp" && (!largest || v.width > largest->width)) largest = &v;
        std::string html = "<a href=\"" + Esc(Media(largest ? largest->url : original)) + "\" data-zoom";
        for (const char* format : {"avif", "webp"}) {
            const std::string srcset = Srcset(variants, format);
            if (!srcset.empty()) html += " data-zoom-" + std::string(format) + "=\"" + Esc(srcset) + "\"";
        }
        const MediaShape shape = ShapeOf(variants);
        if (shape.width && shape.height) html += " data-zoom-width=\"" + std::to_string(shape.width) + "\" data-zoom-height=\"" + std::to_string(shape.height) + "\"";
        return html + " title=\"" + Esc(label) + "\">";
    }

    // The stars an app has, for a card, or for its page with how many gave
    // them and the way to what they wrote; nothing while nobody has.
    std::string Rating(const Component& app, bool whole) const {
        if (app.rating.Empty()) return std::string();
        const std::string star = "<span aria-hidden=\"true\">\xE2\x98\x85</span>";
        if (!whole) return "<div class=\"store-rating\">" + star + Esc(app.rating.average) + "</div>";
        const std::string text = star + Esc(app.rating.average) + " / 5 (" + std::to_string(app.rating.count) + ")";
        if (catalog.marketUrl.empty()) return "<p class=\"store-rating\">" + text + "</p>";
        return "<a class=\"store-rating\" href=\"" + Esc(Market("/apps/" + app.id + "/reviews/")) + "\" rel=\"noopener\">" + text + "</a>";
    }

    // Install / Try / Buy - the page's main action when `main` - and, with
    // `note`, the store's download beside them.
    std::string Actions(const Component& app, bool main, bool note) const {
        std::string html = "<div class=\"store-actions\"><a class=\"store-button" + std::string(main ? " main" : "") +
                           "\" href=\"ultrastore://app/" + Esc(app.id) + "\" data-us=\"install\">" + Esc(Action(app)) + "</a>";
        if (main && !Free(app)) html += "<span class=\"store-price\">" + Esc(Price(app)) + "</span>";
        html += "</div>";
        if (note && !options.storeDownloadUrl.empty()) {
            html += "<p class=\"store-get\">" + Esc(words("Installing, trying and buying happen in the UltraStore app, which verifies every package. Not installed yet? Get UltraStore above.")) +
                    " <a href=\"" + Esc(options.storeDownloadUrl) + "\">" + Esc(words("Get UltraStore")) + "</a></p>";
        }
        return html;
    }

    std::string Card(const Component& app) const {
        std::string meta = Publisher(app);
        const std::vector<std::string> categories = CategoriesOf(app);
        if (!categories.empty()) meta += " \xC2\xB7 " + Category(categories.front());
        return "<li class=\"store-card\"><div class=\"store-card-head\">" +
               Icon(app, 64, "store-icon", false) + "<div><a href=\"" + Esc(Page("/app/" + app.id + "/")) +
               "\">" + Esc(app.name) + "</a><div class=\"store-meta\">" + Esc(meta) + "</div>" + Rating(app, false) + "</div></div><p>" +
               Esc(Text(app.summary, app)) + "</p><div class=\"store-card-foot\"><span class=\"store-price" +
               std::string(Free(app) ? " free" : "") + "\">" + Esc(Price(app)) + "</span><a class=\"store-button\" href=\"ultrastore://app/" +
               Esc(app.id) + "\" data-us=\"install\">" + Esc(Action(app)) + "</a></div></li>\n";
    }

    std::string Grid(const std::vector<const Component*>& apps) const {
        std::string html = "<ul class=\"store-grid\">\n";
        for (const Component* app : apps) html += Card(*app);
        return html + "</ul>\n";
    }

    // A section of cards under its heading, with the way to all of them.
    std::string Row(const std::string& title, const std::vector<const Component*>& apps, const std::string& all) const {
        std::string html = "<section class=\"store-section\"><div class=\"store-row\"><h2>" + Esc(title) + "</h2>";
        if (!all.empty()) html += "<a href=\"" + Esc(Page(all)) + "\">" + Esc(words("See all")) + "</a>";
        return html + "</div>\n" + Grid(apps) + "</section>\n";
    }

    // The packages of a free app's release, for a machine without the store.
    std::string Downloads(const UltraStore::Release& release) const {
        std::string rows;
        for (const UltraStore::Package& package : release.packages) {
            const std::string system = SystemName(package.target.os);
            if (system.empty() || !IsFullAddress(package.url)) continue;
            rows += "<tr><td>" + Esc(system + (package.minOs.empty() ? "" : " " + package.minOs + "+")) + "</td><td>" +
                    Esc(UltraStore::ArchName(package.target.arch)) + "</td><td>" + (package.size ? Esc(UltraStore::FormatBytes(package.size)) : std::string()) +
                    "</td><td><a class=\"store-button\" href=\"" + Esc(package.url) + "\" rel=\"nofollow\" download>" + Esc(words("Download")) +
                    " <span>." + Esc(package.format) + "</span></a></td></tr>\n<tr class=\"store-sum\"><td colspan=\"4\">SHA-256 <code>" + Esc(package.sha256) +
                    "</code></td></tr>\n";
        }
        if (rows.empty()) return rows;
        return "<h2>" + Esc(words("Downloads")) + "</h2>\n<div class=\"store-table\"><table><thead><tr><th scope=\"col\">" + Esc(words("System")) +
               "</th><th scope=\"col\">" + Esc(words.In("hardware", "Processor")) + "</th><th scope=\"col\">" + Esc(words("Size")) +
               "</th><th scope=\"col\"><span class=\"us-visually-hidden\">" + Esc(words("Download")) + "</span></th></tr></thead><tbody>\n" + rows +
               "</tbody></table></div>\n";
    }
};

std::vector<const Component*> ListedApps(const Catalog& catalog) {
    std::vector<const Component*> out;
    for (const Component& app : catalog.apps) if (Listed(app)) out.push_back(&app);
    std::sort(out.begin(), out.end(), [](const Component* a, const Component* b) { return a->name < b->name; });
    return out;
}

std::vector<const Component*> NewestFirst(std::vector<const Component*> apps) {
    std::stable_sort(apps.begin(), apps.end(), [](const Component* a, const Component* b) {
        const UltraStore::Release* ra = NewestOf(*a);
        const UltraStore::Release* rb = NewestOf(*b);
        return (ra ? ra->date : std::string()) > (rb ? rb->date : std::string());
    });
    return apps;
}

// The languages the pages are written in: English at the root, then every
// language the listed apps' summaries are in.
std::vector<std::string> Languages(const Catalog& catalog) {
    std::set<std::string> found;
    for (const Component& app : catalog.apps) {
        if (!Listed(app)) continue;
        for (const auto& [language, text] : app.summary.byLanguage) {
            if (!text.empty() && language != "en" && !language.empty()) found.insert(language);
        }
    }
    std::vector<std::string> out = {"en"};
    out.insert(out.end(), found.begin(), found.end());
    return out;
}

} // namespace

bool HasHtmlWebStore() {
#if ULTRASTOREADMIN_HAS_ULTRASITE
    return true;
#else
    return false;
#endif
}

Result<WebSiteReport> WriteHtmlWebSite(const Catalog& catalog, const std::string& outDirUtf8, const WebSiteOptions& options) {
    using R = Result<WebSiteReport>;
#if ULTRASTOREADMIN_HAS_ULTRASITE
    WebSiteReport report;
    std::string base = options.catalogBaseUrl;
    while (!base.empty() && base.back() == '/') base.pop_back();
    if (base.find("://") == std::string::npos) {
        report.warnings.push_back("no catalog.base_url: the pages' canonical links name https://store.invalid");
        base = "https://store.invalid";
    }
    const std::string localeDir = options.localeDirUtf8.empty() ? UltraCanvas::UltraLocalisation::ShippedFolder() : options.localeDirUtf8;
    report.languages = Languages(catalog);

    // A site of its own is swept: only a new or empty folder, or one this
    // wrote before - never somebody's other files.
    if (options.ownFolder) {
        std::error_code ec;
        const fs::path folder = UltraCanvas::PathFromUtf8(outDirUtf8);
        if (fs::exists(folder, ec) && !(fs::is_directory(folder, ec) && (fs::is_empty(folder, ec) || fs::is_regular_file(folder / kWebSiteMark, ec)))) {
            return R::Failure(ErrorCode::InvalidArgument, "The folder holds other files, which a build of the site would delete", outDirUtf8);
        }
    }

    UltraSite::SiteConfig config;
    config.url = base;
    config.name = options.storeName;
    config.language = "en";
    config.tokens.light = kLightTokens;
    config.tokens.dark = kDarkTokens;
    config.extraCss = kStoreCss;
    config.generator = "UltraStore";
    config.search = true;
    config.noindex = options.noindex;
    if (options.navigation == "swap") config.navigation = UltraSite::Navigation::Swap;
    // The catalog's own files are never prerendered.
    config.noPrefetch = {"/media/", "/packages/", "/restricted/", "/catalog.json"};
    // Each language's frame: the navbar into its own pages, its words.
    for (const std::string& language : report.languages) {
        const std::string name = UltraCanvas::UltraLocalisation::NativeName(language);
        if (!name.empty() && name != language) config.languageNames[language] = name;
        const Words words(localeDir, language);
        const std::string prefix = language == "en" ? std::string() : "/" + language;
        UltraSite::Frame frame;
        frame.navbar = {{words("Discover"), prefix + "/", {}}, {words("Categories"), prefix + "/categories/", {}}};
        if (!options.storeDownloadUrl.empty()) {
            frame.navbar.push_back({words("Get UltraStore"), options.storeDownloadUrl, {}});
            frame.footer.push_back({words("Get UltraStore"), options.storeDownloadUrl, {}});
        }
        // Signing in is the marketplace's: nothing here has a server behind it.
        if (!catalog.marketUrl.empty()) {
            std::string market = catalog.marketUrl;
            while (!market.empty() && market.back() == '/') market.pop_back();
            frame.navbar.push_back({words("Sign in"), market + "/account/signin/", {}});
        }
        if (!options.contactUrl.empty()) {
            std::string href = options.contactUrl;
            if (href.find("://") == std::string::npos && href.find('@') != std::string::npos) href = "mailto:" + href;
            frame.footer.push_back({words("Contact"), href, {}});
        }
        frame.footerText = options.storeName + " \xC2\xB7 " + words("Signed catalog") + " " + std::to_string(catalog.sequence);
        frame.labels.search = words("Search apps");
        frame.labels.searchNothing = words("Nothing found for");
        frame.labels.copy = words("Copy");
        frame.labels.copied = words("Copied");
        frame.labels.close = words("Close");
        frame.labels.languages = words("Language");
        if (language == "en") {
            config.navbar = frame.navbar;
            config.footer = frame.footer;
            config.footerText = frame.footerText;
            config.labels = frame.labels;
        } else {
            config.frames[language] = frame;
        }
    }
    UltraSite::Builder builder(config);
    builder.AddScript("install", kInstallJs, true);
    builder.AddScript("zoom", kZoomJs, true);
    auto url = [&builder](const std::string& path) { return builder.Url(path); };

    const std::vector<const Component*> listed = ListedApps(catalog);
    const std::vector<const Component*> newest = NewestFirst(listed);
    std::set<std::string> usedCategories;
    std::set<std::string> usedPublishers;
    for (const Component* app : listed) for (const std::string& c : CategoriesOf(*app)) usedCategories.insert(c);
    // Every app that has a page, the unlisted among them: its publisher's name is a link.
    for (const Component& app : catalog.apps) {
        if (app.visibility != UltraStore::Visibility::Hidden && !app.publisher.empty()) usedPublishers.insert(app.publisher);
    }

    // Every page in every language: a site path -> the language -> the
    // path of that page in it, for the alternates.
    std::vector<UltraSite::Route> routes;
    std::map<std::string, std::map<std::string, std::string>> alternates;
    for (const std::string& language : report.languages) {
        const Words words(localeDir, language);
        const std::string prefix = language == "en" ? std::string() : "/" + language;
        View view{catalog, words, language, prefix, options, url};
        auto add = [&](const std::string& path, UltraSite::Route route) {
            route.path = prefix + path;
            route.language = language == "en" ? std::string() : language;
            alternates[path][language] = route.path;
            routes.push_back(std::move(route));
        };

        // Discover.
        {
            UltraSite::Route route;
            route.title = options.storeName;
            route.documentTitle = words("UltraStore - the ULTRA OS app store");
            route.description = words("Fresh releases from the signed catalog, newest first.");
            std::string body = "<h1 class=\"us-visually-hidden\">" + Esc(options.storeName) + "</h1>\n";
            const Component* hero = nullptr;
            for (const Component* app : newest) if (app->featured) { hero = app; break; }
            if (!hero && !newest.empty()) hero = newest.front();
            if (hero) {
                const UltraStore::Release* release = NewestOf(*hero);
                body += "<section class=\"store-hero\"><div><p class=\"store-eyebrow\">" + Esc(words("Featured app")) + "</p><h2>" +
                        view.Icon(*hero, 72, "store-icon store-icon-hero", true) + "<a href=\"" +
                        Esc(view.Page("/app/" + hero->id + "/")) + "\">" + Esc(hero->name) + "</a></h2><p class=\"store-meta\">" +
                        Esc(view.Publisher(*hero)) + (release ? " \xC2\xB7 " + Esc(release->version) : std::string()) + "</p><p>" +
                        Esc(view.Text(hero->summary, *hero)) + "</p>" + view.Actions(*hero, true, false) + "</div>";
                if (!hero->screenshots.empty()) {
                    const std::vector<MediaVariant> none;
                    const std::vector<MediaVariant>& variants = hero->screenshotVariants.empty() ? none : hero->screenshotVariants.front();
                    const MediaShape shape = ShapeOf(variants);
                    const int height = shape.width ? static_cast<int>(std::lround(560.0 * shape.height / shape.width)) : 0;
                    body += "<div class=\"store-shot\">" +
                            view.Picture(hero->screenshots.front(), variants, "(min-width: 60rem) 560px, calc(100vw - 5rem)", 560, height ? 560 : 0,
                                         height, hero->name, "store-shot-img", false) + "</div>";
                }
                body += "</section>\n";
            }
            body += "<ul class=\"store-chips\">";
            for (const std::string& id : UltraStore::StoreCategories()) {
                if (usedCategories.count(id)) body += "<li><a href=\"" + Esc(view.Page("/category/" + id + "/")) + "\">" + Esc(view.Category(id)) + "</a></li>";
            }
            body += "</ul>\n";
            std::vector<const Component*> picks;
            for (const Component* app : newest) if (app->featured && picks.size() < 4) picks.push_back(app);
            if (picks.size() > 1) {
                body += "<section class=\"store-section\"><h2>" + Esc(words("Editor's picks")) + "</h2>\n" + view.Grid(picks) + "</section>\n";
            }
            std::vector<const Component*> fresh(newest.begin(), newest.begin() + static_cast<std::ptrdiff_t>(std::min<size_t>(8, newest.size())));
            body += "<section class=\"store-section\"><h2>" + Esc(words("New and updated")) + "</h2><p class=\"store-sub\">" +
                    Esc(words("Fresh releases from the signed catalog, newest first.")) + "</p>\n" + view.Grid(fresh) + "</section>\n";
            std::vector<const Component*> free;
            for (const Component* app : listed) if (Free(*app) && free.size() < 8) free.push_back(app);
            if (!free.empty()) body += view.Row(words("Free essentials"), free, "/categories/free/");
            for (const std::string& id : UltraStore::StoreCategories()) {
                if (!usedCategories.count(id)) continue;
                std::vector<const Component*> row;
                for (const Component* app : newest) {
                    const std::vector<std::string> c = CategoriesOf(*app);
                    if (std::find(c.begin(), c.end(), id) != c.end() && row.size() < 8) row.push_back(app);
                }
                body += view.Row(view.Category(id), row, "/category/" + id + "/");
            }
            route.bodyHtml = body;
            add("/", std::move(route));
        }

        // The categories: every app, the free ones, the paid ones, and one
        // page per category - the filters are pages, so no script is needed.
        auto listing = [&](const std::string& path, const std::string& selected, const std::string& price) {
            UltraSite::Route route;
            const std::string title = selected.empty() ? words("Browse apps") : view.Category(selected);
            route.title = title;
            route.description = words("Every app in the signed catalog, by category. Pick a category and a price to narrow the list.");
            std::string body = "<h1>" + Esc(title) + "</h1>\n<p class=\"store-sub\">" + Esc(route.description) + "</p>\n<ul class=\"store-chips\">";
            auto chip = [&](const std::string& href, const std::string& label, bool current, size_t count) {
                body += "<li><a href=\"" + Esc(view.Page(href)) + "\"" + (current ? " aria-current=\"page\"" : "") + ">" + Esc(label) +
                        (count ? " <small>" + std::to_string(count) + "</small>" : std::string()) + "</a></li>";
            };
            if (selected.empty()) {
                chip("/categories/", words("All"), price.empty(), 0);
                chip("/categories/free/", words("Free"), price == "free", 0);
                chip("/categories/paid/", words("Paid"), price == "paid", 0);
            }
            for (const std::string& id : UltraStore::StoreCategories()) {
                size_t count = 0;
                for (const Component* app : listed) {
                    const std::vector<std::string> c = CategoriesOf(*app);
                    if (std::find(c.begin(), c.end(), id) != c.end()) ++count;
                }
                if (count) chip("/category/" + id + "/", view.Category(id), id == selected, count);
            }
            body += "</ul>\n";
            std::vector<const Component*> apps;
            for (const Component* app : listed) {
                const std::vector<std::string> c = CategoriesOf(*app);
                if (!selected.empty() && std::find(c.begin(), c.end(), selected) == c.end()) continue;
                if (price == "free" && !Free(*app)) continue;
                if (price == "paid" && Free(*app)) continue;
                apps.push_back(app);
            }
            body += view.Grid(apps);
            route.bodyHtml = body;
            add(path, std::move(route));
        };
        listing("/categories/", "", "");
        listing("/categories/free/", "", "free");
        listing("/categories/paid/", "", "paid");
        for (const std::string& id : usedCategories) listing("/category/" + id + "/", id, "");

        // Each publisher with a page to show: its website and its apps.
        for (const std::string& id : usedPublishers) {
            const UltraStore::Publisher* publisher = nullptr;
            for (const UltraStore::Publisher& p : catalog.publishers) if (p.id == id) publisher = &p;
            const std::string name = publisher && !publisher->name.empty() ? publisher->name : id;
            std::vector<const Component*> apps;
            for (const Component* app : listed) if (app->publisher == id) apps.push_back(app);
            UltraSite::Route route;
            route.title = name;
            route.description = words.Fill("More from {0}", name);
            route.bodyHtml = "<h1>" + Esc(name) + "</h1>\n";
            if (publisher && IsFullAddress(publisher->url)) {
                route.bodyHtml += "<p class=\"store-sub\"><a href=\"" + Esc(publisher->url) + "\" rel=\"noopener\">" + Esc(publisher->url) + "</a></p>\n";
            }
            route.bodyHtml += view.Grid(apps);
            add("/publisher/" + id + "/", std::move(route));
        }

        // Each app; an unlisted one gets its page too (a link handed out),
        // a hidden one none.
        for (const Component& app : catalog.apps) {
            if (app.visibility == UltraStore::Visibility::Hidden) continue;
            const UltraStore::Release* release = NewestOf(app);
            const std::string summary = view.Text(app.summary, app);
            UltraSite::Route route;
            route.title = app.name;
            route.description = summary;
            route.kind = "website";
            route.searchable = Listed(app);
            route.noindex = !Listed(app);
            const MediaVariant* preview = VariantFor(app.iconVariants, "webp", 256);   // a link's preview picture: WebP too
            const std::string picture = preview ? preview->url : app.icon;
            route.image = IsFullAddress(picture) ? picture : base + "/" + picture;
            if (app.icon.empty() && !preview) route.image.clear();
            std::string body = "<article class=\"store-app\"><div class=\"store-app-head\">" +
                               view.Icon(app, 112, "store-icon store-icon-large", true) + "<div>";
            body += "<h1>" + Esc(app.name) + "</h1>";
            if (!summary.empty()) body += "<p class=\"store-summary\">" + Esc(summary) + "</p>";
            body += "<p class=\"store-meta\">" + (app.publisher.empty() ? std::string() : view.PublisherLink(app)) + "</p>" + view.Rating(app, true) + "<ul class=\"store-badges\">";
            if (!Free(app) && app.pricing.trialDays > 0) {
                body += "<li class=\"trial\">" + Esc(words.Fill("{n}-day free trial", std::to_string(app.pricing.trialDays))) + "</li>";
            }
            if (app.openSource) body += "<li class=\"ok\">" + Esc(words("Open source")) + (app.license.empty() ? "" : " \xC2\xB7 " + Esc(app.license)) + "</li>";
            else if (!app.license.empty()) body += "<li>" + Esc(app.license) + "</li>";
            if (!app.ageRating.empty()) body += "<li>" + Esc(words.Fill("PEGI {0}", app.ageRating)) + "</li>";
            body += "<li>" + Esc(app.requiresAccount ? words("Needs an account") : words("No account needed")) + "</li>";
            if (app.updates.period == UltraStore::UpdatePeriod::Until && !app.updates.until.empty()) {
                body += "<li>" + Esc(words.Fill("Free updates until {0}", app.updates.until)) + "</li>";
            }
            body += "</ul>" + view.Actions(app, true, true) + "</div></div>\n<div class=\"store-facts\">";
            if (release) {
                body += "<div>" + Esc(release->version) + "<small>" + Esc(words("Version")) + "</small></div>";
                if (!release->date.empty()) body += "<div>" + Esc(release->date) + "<small>" + Esc(words("Released")) + "</small></div>";
                body += "<div>" + Esc(release->channel == "beta" ? words("Beta") : words("Stable")) + "<small>" + Esc(words("Channel")) + "</small></div>";
            }
            const std::vector<std::string> categories = CategoriesOf(app);
            if (!categories.empty()) {
                body += "<div><a href=\"" + Esc(view.Page("/category/" + categories.front() + "/")) + "\">" + Esc(view.Category(categories.front())) +
                        "</a><small>" + Esc(words("Category")) + "</small></div>";
            }
            // What people wrote is the marketplace's, on its page of the app: read and written there, the first one too.
            if (const std::string reviews = view.Market("/apps/" + app.id + "/#reviews"); !reviews.empty()) {
                body += "<div><a href=\"" + Esc(reviews) + "\" rel=\"noopener\">" + std::to_string(app.rating.Empty() ? 0 : app.rating.count) + "</a><small>" +
                        Esc(words("Reviews")) + "</small></div>";
            }
            body += "</div>\n";
            if (!app.screenshots.empty()) {
                // Each a link to its detail view (the zoom module); the
                // viewer's words on the strip.
                body += "<h2 class=\"us-visually-hidden\">" + Esc(words("Screenshots")) + "</h2><div class=\"store-shots\" data-us=\"zoom\" data-close=\"" +
                        Esc(words("Close")) + "\" data-previous=\"" + Esc(words("Previous")) + "\" data-next=\"" + Esc(words("Next")) + "\">";
                for (size_t i = 0; i < app.screenshots.size(); ++i) {
                    const std::vector<MediaVariant> none;
                    const std::vector<MediaVariant>& variants = i < app.screenshotVariants.size() ? app.screenshotVariants[i] : none;
                    const std::string alt = app.name + " " + std::to_string(i + 1);
                    body += view.ZoomLink(app.screenshots[i], variants, alt) + view.StripShot(app.screenshots[i], variants, alt) + "</a>";
                }
                body += "</div>\n";
            }
            body += "<div class=\"store-columns\"><div>";
            if (const std::string about = view.Text(app.description, app); !about.empty()) {
                body += "<h2>" + Esc(words("About this app")) + "</h2>";
                if (view.Machine(app) && !app.sourceLanguage.empty()) {
                    body += "<p class=\"store-translated\">" + Esc(words.Fill("Translated automatically from {0}",
                                                                               UltraCanvas::UltraLocalisation::NativeName(app.sourceLanguage))) + "</p>";
                }
                size_t at = 0;
                while (at <= about.size()) {
                    size_t end = about.find("\n\n", at);
                    if (end == std::string::npos) end = about.size();
                    if (end > at) body += "<p>" + Esc(about.substr(at, end - at)) + "</p>";
                    at = end + 2;
                }
            }
            if (release && !release->notes.Empty()) {
                body += "<h2>" + Esc(words("Updates")) + " \xC2\xB7 " + Esc(release->version) + "</h2><p>" + Esc(view.Text(release->notes, app)) + "</p>";
            }
            if (options.directDownloads && release && Free(app)) body += view.Downloads(*release);
            body += "</div><aside class=\"store-info\"><h2>" + Esc(words("Information")) + "</h2><dl><dt>" + Esc(words("Publisher")) + "</dt><dd>" +
                    (app.publisher.empty() ? std::string() : view.PublisherLink(app)) + "</dd>";
            if (!app.license.empty()) body += "<dt>" + Esc(words("Licence")) + "</dt><dd>" + Esc(app.license) + "</dd>";
            body += "<dt>" + Esc(words("Price")) + "</dt><dd>" + Esc(view.Price(app)) + "</dd>";
            auto link = [&](const char* label, const std::string& href) {
                if (!href.empty()) body += "<dt>" + Esc(words(label)) + "</dt><dd><a href=\"" + Esc(href) + "\" rel=\"noopener\">" + Esc(href) + "</a></dd>";
            };
            link("Homepage", app.homepage);
            link("Support", app.supportUrl);
            link("Source code", app.sourceUrl);
            link("Privacy policy", app.privacyUrl);
            body += "<dt>" + Esc(words("App id")) + "</dt><dd>" + Esc(app.id) + "</dd></dl>";
            if (const std::string report = view.Market("/apps/" + app.id + "/report/"); !report.empty()) {
                body += "<p><a href=\"" + Esc(report) + "\" rel=\"nofollow noopener\">" + Esc(words("Report a problem")) + "</a></p>";
            }
            body += "</aside></div>\n";
            // More from the publisher.
            std::vector<const Component*> more;
            for (const Component* other : listed) if (other->publisher == app.publisher && other->id != app.id && more.size() < 4) more.push_back(other);
            if (!more.empty()) {
                body += view.Row(words.Fill("More from {0}", view.Publisher(app)), more, "/publisher/" + app.publisher + "/");
            }
            // The category's other apps, those of other publishers.
            if (!categories.empty()) {
                std::vector<const Component*> similar;
                for (const Component* other : listed) {
                    if (other->id == app.id || other->publisher == app.publisher || similar.size() >= 4) continue;
                    const std::vector<std::string> c = CategoriesOf(*other);
                    if (std::find(c.begin(), c.end(), categories.front()) != c.end()) similar.push_back(other);
                }
                if (!similar.empty()) body += view.Row(view.Category(categories.front()), similar, "/category/" + categories.front() + "/");
            }
            body += "</article>\n";
            route.bodyHtml = body;
            // Structured data: the app, its offer, and the rating when the
            // page shows one - Google shows no stars without it, and none
            // may be claimed that nobody gave.
            std::string data = "{\"@context\":\"https://schema.org\",\"@type\":\"SoftwareApplication\",\"name\":" + UltraCanvas::JSON::EscapeString(app.name) +
                               ",\"description\":" + UltraCanvas::JSON::EscapeString(summary) +
                               ",\"url\":" + UltraCanvas::JSON::EscapeString(base + view.prefix + "/app/" + app.id + "/") +
                               ",\"offers\":{\"@type\":\"Offer\",\"price\":" + UltraCanvas::JSON::EscapeString(Free(app) ? "0" : app.pricing.price) +
                               (app.pricing.currency.empty() ? std::string() : ",\"priceCurrency\":" + UltraCanvas::JSON::EscapeString(app.pricing.currency)) + "}";
            if (!categories.empty()) data += ",\"applicationCategory\":" + UltraCanvas::JSON::EscapeString(SchemaCategory(categories.front()));
            if (release) data += ",\"softwareVersion\":" + UltraCanvas::JSON::EscapeString(release->version);
            if (!app.rating.Empty()) {
                data += ",\"aggregateRating\":{\"@type\":\"AggregateRating\",\"ratingValue\":" + UltraCanvas::JSON::EscapeString(app.rating.average) +
                        ",\"ratingCount\":" + std::to_string(app.rating.count) + ",\"bestRating\":5,\"worstRating\":1}";
            }
            route.jsonLd.push_back(data + "}");
            add("/app/" + app.id + "/", std::move(route));
        }
    }

    for (UltraSite::Route& route : routes) {
        std::string sitePath = route.path;
        if (!route.language.empty()) sitePath = sitePath.substr(route.language.size() + 1);
        auto other = alternates.find(sitePath);
        if (other != alternates.end() && other->second.size() > 1) route.alternates = other->second;
        builder.AddRoute(std::move(route));
    }

    if (options.ownFolder) builder.AddFile(kWebSiteMark, options.mark.empty() ? "catalog " + std::to_string(catalog.sequence) + "\n" : options.mark);
    UltraSite::BuildOptions build;
    build.removeStale = options.ownFolder;   // else the folder holds the catalog, its media and packages, the partner pages
    build.precompress = options.ownFolder;
    build.brokenLinksWarn = true;       // a missing picture is reported, the catalog published
    build.enforceBudgets = false;
    const UltraSite::BuildResult built = builder.Build(outDirUtf8, build);
    for (const std::string& error : built.errors) report.warnings.push_back(error);
    for (const std::string& warning : built.warnings) report.warnings.push_back(warning);
    for (const std::string& file : built.files) {
        if (file.size() > 10 && file.compare(file.size() - 10, 10, "index.html") == 0) ++report.pages;
    }
    report.sizeReport = built.SizeReport();
    report.removed = built.removed.size();
    if (!built.ok && built.files.empty()) return R::Failure(ErrorCode::IoError, "The web store's pages could not be written", built.errors.empty() ? "" : built.errors.front());
    return R::Succeed(std::move(report));
#else
    (void)catalog;
    (void)outDirUtf8;
    (void)options;
    return R::Failure(ErrorCode::InvalidArgument, "This build has no UltraSite: set web.output to wasm");
#endif
}

} // namespace UltraStoreAdmin
