// Apps/UltraStoreAdmin/core/WebStoreHtml.cpp
// The web store as HTML + JavaScript (WebStoreHtml.h): the catalog's apps
// as UltraSite routes, in every language of the catalog's texts.
// Version: 0.5.0 - the portal's design: its widths, header, hero, cards, lists with a price and an order, an app's page with its facts beside the text,
//                  the invitations to publish and to advertise, the reviews; dates in the page's language; WebSiteOptions::market, dark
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
#include <cmath>
#include <cstdio>
#include <functional>
#include <filesystem>
#include <initializer_list>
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

// The store's look: the UltraStore portal's (Server/UltraStorePortal, its
// static/portal/portal.css on Bootstrap's grid), which follows
// Docs/UltraStore/design/README.md - the same widths, sizes and colours, so
// a page here and the portal's page of the same app look the same; change
// both together. The colours are also Apps/UltraStore/ui/StoreTheme.h's (the
// window's, which this headless core cannot include). The fonts are the
// design's where the visitor has them, else the system's: nothing is
// downloaded. The portal has no dark look; WebSiteOptions::dark says whether
// a store has this one.
const std::vector<std::pair<std::string, std::string>> kLightTokens = {
    {"bg", "#ffffff"}, {"fg", "#0f172a"}, {"muted", "#64748b"}, {"accent", "#2563eb"}, {"accent-fg", "#ffffff"},
    {"surface", "#f8fafc"}, {"border", "#e2e8f0"}, {"radius", "12px"}, {"width", "1280px"}, {"navbar-height", "70px"},
    {"font", "Inter, system-ui, -apple-system, \"Segoe UI\", Roboto, sans-serif"},
    {"font-heading", "Manrope, Inter, system-ui, -apple-system, \"Segoe UI\", Roboto, sans-serif"},
    {"body", "#334155"}, {"accent-pressed", "#1e40af"}, {"accent-soft", "#dbeafe"}, {"accent-line", "#bfdbfe"}, {"accent-ink", "#1d4ed8"},
    {"faint", "#eff6ff"}, {"ok", "#15803d"}, {"ok-soft", "#dcfce7"}, {"warn", "#92400e"}, {"warn-soft", "#fef3c7"}, {"bad", "#991b1b"}, {"bad-soft", "#fee2e2"},
    {"beta", "#5b21b6"}, {"beta-soft", "#ede9fe"}, {"soft", "#f1f5f9"}, {"star", "#f59e0b"}, {"star-off", "#cbd5e1"},
    {"strong", "#0f172a"}, {"strong-pressed", "#334155"}, {"strong-fg", "#ffffff"}, {"strong-soft", "#e2e8f0"},
};
const std::vector<std::pair<std::string, std::string>> kDarkTokens = {
    {"bg", "#0b1220"}, {"fg", "#e2e8f0"}, {"muted", "#94a3b8"}, {"accent", "#60a5fa"}, {"accent-fg", "#0b1220"},
    {"surface", "#111a2e"}, {"border", "#1e293b"}, {"body", "#cbd5e1"}, {"accent-pressed", "#93c5fd"}, {"accent-soft", "#1e3a8a"}, {"accent-line", "#2563eb"},
    {"accent-ink", "#bfdbfe"}, {"faint", "#0f1b33"}, {"ok", "#4ade80"}, {"ok-soft", "#14532d"}, {"warn", "#fcd34d"}, {"warn-soft", "#451a03"},
    {"bad", "#fca5a5"}, {"bad-soft", "#450a0a"}, {"beta", "#ddd6fe"}, {"beta-soft", "#4c1d95"}, {"soft", "#1e293b"}, {"star", "#fbbf24"}, {"star-off", "#475569"},
    {"strong", "#e2e8f0"}, {"strong-pressed", "#cbd5e1"}, {"strong-fg", "#0b1220"}, {"strong-soft", "#1e293b"},
};

const char* kStoreCss = R"CSS(
body { font-size: .9375rem; line-height: 1.55; color: var(--us-body); }
.us-main a, .us-footer a { text-decoration: none; }
.us-main a:hover, .us-footer a:hover { color: var(--us-accent-pressed); text-decoration: underline; }
.us-main h1, .us-main h2, .us-main h3 { margin: 0 0 .5rem; color: var(--us-fg); font-weight: 800; line-height: 1.2; letter-spacing: -.01em; }
.us-main h1 { font-size: 2.125rem; }
.us-main h2 { font-size: 1.375rem; }
.us-main h3 { font-size: 1rem; }
.us-main p { margin: 0 0 1rem; }
/* No box of its own: the <img> is laid out where its <picture> stands. */
.us-main picture { display: contents; }
.us-main picture > source { display: none; }

/* The widths: a step per screen, as Bootstrap's container has them. */
.us-navbar .us-container, .us-footer .us-container, .us-main { max-width: 100%; padding-inline: .75rem; }
.us-main { padding-block: 2rem 4.5rem; }
@media (min-width: 576px) { .us-navbar .us-container, .us-footer .us-container, .us-main { max-width: 540px; } }
@media (min-width: 768px) { .us-navbar .us-container, .us-footer .us-container, .us-main { max-width: 720px; } }
@media (min-width: 992px) { .us-navbar .us-container, .us-footer .us-container, .us-main { max-width: 960px; } }
@media (min-width: 1200px) { .us-navbar .us-container, .us-footer .us-container, .us-main { max-width: 1140px; } }
@media (min-width: 1400px) { .us-navbar .us-container, .us-footer .us-container, .us-main { max-width: 1280px; } }

/* The header: the brand, the search box, the links, Sign in. */
.us-navbar { background: var(--us-bg); -webkit-backdrop-filter: none; backdrop-filter: none; }
.us-navbar .us-container { flex-wrap: nowrap; gap: 0; }
.us-brand { gap: .625rem; margin-right: 1rem; padding: .3125rem 0; font: 800 1.25rem var(--us-font-heading); }
.us-brand::before { content: "U"; content: "U" / ""; display: grid; place-items: center; width: 36px; height: 36px; border-radius: 22%; background: var(--us-accent); color: var(--us-accent-fg); font-size: 1.125rem; }
.us-navbar .us-search { flex: 1 1 auto; max-width: 520px; margin: 0 1rem; }
.us-navbar .us-search input { width: 100%; height: 44px; padding: 0 1.125rem; font-size: 1rem; color: var(--us-body); background: var(--us-soft); }
.us-navbar .us-search input:focus { background: var(--us-bg); }
.us-nav { margin-left: auto; }
.us-nav ul { flex-wrap: nowrap; align-items: center; gap: .25rem; }
.us-nav a, .us-nav span { padding: .5rem .875rem; border-radius: 50rem; color: var(--us-body); font-weight: 600; white-space: nowrap; }
.us-nav a:hover, .us-nav a[aria-current="page"] { color: var(--us-accent-ink); }
.us-nav a:hover { background: var(--us-accent-soft); }
.us-nav li:has(> ul) > a::after { content: ""; display: inline-block; margin-left: .255em; vertical-align: .255em; border: solid transparent; border-width: .3em .3em 0; border-top-color: currentColor; }
.us-nav li ul { left: 0; min-width: 10rem; padding: .5rem 0; align-items: stretch; border-radius: .75rem; }
.us-nav li ul a { padding: .25rem 1rem; border-radius: 0; font-weight: 400; }
.us-nav a.us-nav-button { margin-left: .25rem; padding: calc(.4375rem + 1px) calc(1.125rem + 1px); font-size: .875rem; line-height: 1.5; }
.us-nav a.us-nav-button:hover { background: var(--us-accent-pressed); color: var(--us-accent-fg); filter: none; }
@media (max-width: 61.99rem) {
  .us-navbar .us-container { justify-content: space-between; }
  .us-navbar .us-menu:popover-open { top: 70px; max-height: calc(100vh - 70px); padding: .5rem max(.75rem, calc(50vw - 270px + .75rem)) .75rem; box-shadow: none; }
  .us-navbar .us-menu .us-search { max-width: 520px; margin: 0; padding-bottom: .5rem; }
  .us-navbar .us-menu .us-nav > ul { align-items: stretch; }
  .us-navbar .us-menu .us-nav a { padding: .5rem 0; }
  .us-navbar .us-menu .us-nav a:hover { background: none; }
  .us-navbar .us-menu .us-nav a.us-nav-button { display: inline-block; margin: .25rem 0; padding: calc(.4375rem + 1px) calc(1.125rem + 1px); }
}
@media (min-width: 768px) and (max-width: 61.99rem) { .us-navbar .us-menu:popover-open { padding-inline: calc(50vw - 360px + .75rem); } }

.us-footer { padding: 1.75rem 0; background: var(--us-bg); font-size: .8125rem; }
.us-footer .us-container { display: flex; flex-wrap: wrap; gap: 1rem; }
.us-footer p { order: -1; }
.us-footer nav, .us-footer ul { display: contents; }
.us-footer a { display: block; color: var(--us-accent); }

/* Buttons are pills: a list's, and the page's main one. */
.store-button {
  display: inline-block; padding: .4375rem 1.125rem; border: 1px solid transparent; border-radius: 50rem;
  background: var(--us-accent-soft); color: var(--us-accent-ink); font-size: .875rem; font-weight: 600; line-height: 1.5; text-align: center; white-space: nowrap;
}
.us-main a.store-button:hover { background: var(--us-accent-line); color: var(--us-accent-ink); text-decoration: none; }
.store-button.middle { padding: .5625rem 1.375rem; font-size: .9375rem; }
.store-button.large { padding: .8125rem 1.875rem; font-size: 1rem; }
.store-button.main { background: var(--us-accent); color: var(--us-accent-fg); }
.us-main a.store-button.main:hover { background: var(--us-accent-pressed); color: var(--us-accent-fg); }
.store-button.plain { border-color: var(--us-border); background: var(--us-bg); color: var(--us-fg); }
.us-main a.store-button.plain:hover { background: var(--us-soft); color: var(--us-fg); }
.store-button.strong { background: var(--us-strong); color: var(--us-strong-fg); }
.us-main a.store-button.strong:hover { background: var(--us-strong-pressed); color: var(--us-strong-fg); }
.store-badges { display: flex; flex-wrap: wrap; align-items: center; gap: .5rem; margin: 0; padding: 0; list-style: none; }
.store-badge { display: inline-block; padding: .4375rem .625rem; border-radius: 50rem; background: var(--us-soft); color: var(--us-body); font-size: .75rem; font-weight: 600; line-height: 1; white-space: nowrap; }
.us-main a.store-badge:hover { color: var(--us-accent-ink); text-decoration: none; }
.store-badge.blue { background: var(--us-accent-soft); color: var(--us-accent-ink); }
.store-badge.ok { background: var(--us-ok-soft); color: var(--us-ok); }
.store-badge.warn { background: var(--us-warn-soft); color: var(--us-warn); }
.store-badge.bad { background: var(--us-bad-soft); color: var(--us-bad); }
.store-badge.beta { background: var(--us-beta-soft); color: var(--us-beta); }

/* Sections, a heading with the way to all of them, and the cards. */
.store-section + .store-section { margin-top: 3.25rem; }
.store-head { display: flex; align-items: baseline; gap: 1rem; margin-bottom: 1rem; }
.store-head a { margin-left: auto; font-weight: 600; white-space: nowrap; }
.us-navbar .us-theme-toggle { margin-left: .5rem; }
.store-grid { display: grid; grid-template-columns: minmax(0, 1fr); gap: 1rem; margin: 0; padding: 0; list-style: none; }
@media (min-width: 768px) { .store-grid { grid-template-columns: repeat(2, minmax(0, 1fr)); } }
@media (min-width: 1200px) { .store-grid { grid-template-columns: repeat(3, minmax(0, 1fr)); } }
@media (min-width: 1400px) { .store-grid { grid-template-columns: repeat(4, minmax(0, 1fr)); } }
.store-grid > li { display: flex; }
.store-grid > li[hidden] { display: none; }
.store-card { display: flex; flex: 1; gap: 1rem; min-width: 0; padding: 1.25rem; border: 1px solid var(--us-border); border-radius: 1.25rem; background: var(--us-bg); color: var(--us-body); transition: box-shadow .15s, border-color .15s; }
.us-main a.store-card:hover { border-color: var(--us-accent-line); box-shadow: 0 10px 30px rgb(37 99 235 / .1); color: var(--us-body); text-decoration: none; }
.store-card > span:last-child { min-width: 0; }
.store-name { display: block; color: var(--us-fg); font: 800 1.0625rem var(--us-font-heading); }
.store-line { display: -webkit-box; -webkit-line-clamp: 2; -webkit-box-orient: vertical; overflow: hidden; margin: .125rem 0 .5rem; color: var(--us-muted); font-size: .875rem; }
.store-by { display: flex; flex-wrap: wrap; align-items: center; gap: .5rem; color: var(--us-muted); font-size: .8203125rem; }
.store-price { color: var(--us-fg); font-weight: 700; }
.store-icon { display: inline-grid; flex: none; place-items: center; width: 64px; height: 64px; overflow: hidden; border-radius: 22%; background: var(--us-soft); color: var(--us-muted); font: 800 1.5rem var(--us-font-heading); object-fit: cover; }
.store-icon-large { width: 160px; height: 160px; font-size: 3.5rem; }
.store-muted { color: var(--us-muted); }
.store-small { color: var(--us-muted); font-size: .8203125rem; }
.store-reviews-title { padding-bottom: .5rem; }
.store-empty { padding: 3rem 1.5rem; border: 1px dashed var(--us-border); border-radius: 1.25rem; color: var(--us-muted); text-align: center; }
.store-chips { display: flex; flex-wrap: wrap; gap: .5rem; margin: 0; padding: 0; list-style: none; }
.store-chips a { display: block; padding: .625rem 1.125rem; border-radius: 50rem; background: var(--us-soft); color: var(--us-fg); font-weight: 600; }
.us-main .store-chips a:hover { background: var(--us-accent-soft); color: var(--us-accent-ink); text-decoration: none; }
.us-main .store-chips a[aria-current] { background: var(--us-fg); color: var(--us-bg); }

/* The start page's app. */
.store-hero { display: grid; gap: 1.5rem; align-items: center; padding: 2.75rem; border-radius: 1.75rem; background: linear-gradient(135deg, var(--us-faint), var(--us-accent-soft)); }
@media (min-width: 992px) { .store-hero:has(.store-shot) { grid-template-columns: repeat(2, minmax(0, 1fr)); } }
.store-hero h2 { margin: .875rem 0 .625rem; font-size: 2.75rem; }
.store-hero p { max-width: 46ch; font-size: 1.0625rem; }
.store-actions { display: flex; flex-wrap: wrap; align-items: center; gap: 1rem; margin-top: 1.5rem; }
.store-shot { display: block; width: 100%; height: auto; aspect-ratio: 16 / 10; border: 1px solid var(--us-border); border-radius: 1rem; background: var(--us-bg); box-shadow: 0 20px 50px rgb(15 23 42 / .16); object-fit: cover; }
.store-shot.icon { padding: 15%; object-fit: contain; }

/* The lists: the price and the order. */
.store-count { margin: .25rem 0 1rem; color: var(--us-muted); }
.us-main > .store-chips { margin: 1.5rem 0 1rem; }
.store-filter { display: flex; flex-wrap: wrap; gap: 1rem; margin: 0 0 1.5rem; }
.store-filter select {
  min-height: 44px; padding: .375rem 2.25rem .375rem .75rem; border: 1px solid var(--us-border); border-radius: .75rem; font: inherit; font-size: 1rem; line-height: 1.5; color: var(--us-body); -webkit-appearance: none; appearance: none;
  background: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'%3E%3Cpath fill='none' stroke='%2364748b' stroke-linecap='round' stroke-linejoin='round' stroke-width='2' d='m2 5 6 6 6-6'/%3E%3C/svg%3E") right .75rem center / 16px 12px no-repeat var(--us-bg);
}
@media (scripting: none) { .store-filter { display: none; } }

/* An app's page. */
.store-app-head { display: flex; flex-wrap: wrap; align-items: flex-start; gap: 1.5rem; }
.store-app-head > div { flex: 1 1 260px; min-width: 0; }
.store-app-head h1 { font-size: 2.5rem; }
.store-publisher { font-size: 1rem; font-weight: 600; }
.store-summary { font-size: 1.25rem; }
.us-main .store-summary { margin: .5rem 0 1rem; }
.us-main .store-get { margin: .5rem 0 1rem; }
.store-get[data-missing] { color: var(--us-fg); font-weight: 600; }
.store-rating { display: inline-flex; align-items: center; gap: .25rem; white-space: nowrap; }
.store-rating b { color: var(--us-fg); font-weight: 700; }
a.store-rating { min-height: 2.75rem; color: var(--us-muted); }
.store-stars, .store-rate span { --shape: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'%3E%3Cpath d='M12 1.8l3.1 6.5 7.1.9-5.2 4.9 1.3 7.1L12 17.8l-6.3 3.4L7 14.1 1.8 9.2l7.1-.9z'/%3E%3C/svg%3E"); forced-color-adjust: none; }
.store-stars { --star: 1.0625rem; display: inline-block; flex: none; width: calc(var(--star) * 5); height: var(--star); vertical-align: -.125em;
  background: linear-gradient(90deg, var(--us-star) calc(var(--rating) * 20%), var(--us-star-off) 0); -webkit-mask: var(--shape) left / var(--star) var(--star) repeat-x; mask: var(--shape) left / var(--star) var(--star) repeat-x; }
.store-stars.one { --star: .9375rem; width: var(--star); }
.store-shots { display: flex; gap: 1rem; overflow-x: auto; padding-bottom: .75rem; scroll-snap-type: x mandatory; }
.store-shots a { flex: none; scroll-snap-align: start; cursor: zoom-in; }
.store-shots img { display: block; width: auto; height: 340px; max-width: none; border: 1px solid var(--us-border); border-radius: 1rem; }
.store-columns { display: grid; gap: 1.5rem; }
@media (min-width: 992px) { .store-columns { grid-template-columns: minmax(0, calc(66.6667% - 1rem)) minmax(0, 1fr); gap: 3rem; } }
.store-text { display: grid; grid-template-columns: minmax(0, 1fr); gap: 1.5rem; align-content: start; }
.store-text h2 { margin-bottom: 1rem; }
.store-prose { max-width: 72ch; overflow-wrap: anywhere; }
.us-main .store-prose p { margin-bottom: .875rem; }
.store-tags { margin-top: .125rem; }
.store-panel { align-self: start; border: 1px solid var(--us-border); border-radius: 1.25rem; background: var(--us-bg); }
.store-info { padding: 1.25rem; }
.store-info h3 { margin-bottom: 1rem; }
.store-info dl { display: grid; grid-template-columns: auto 1fr; gap: .625rem 1.25rem; margin: 0; font-size: .875rem; }
.store-info dt { color: var(--us-muted); }
.store-info dd { margin: 0; color: var(--us-fg); font-weight: 500; overflow-wrap: anywhere; }
.store-info dd:has(code) { font-size: .75rem; }
.store-info dd code, .store-table code { padding: 0; border: 0; background: none; font-size: .75rem; }
.us-main .store-info > p { margin: 1rem 0 0; }
.store-table { overflow-x: auto; padding: .25rem .5rem; }
.store-table table { display: table; width: 100%; margin: 0; font-size: .8125rem; }
.store-table th, .store-table td { padding: .75rem; border: 0; border-bottom: 1px solid var(--us-border); vertical-align: middle; }
.store-table th { color: var(--us-muted); font-weight: 600; white-space: nowrap; }
.store-table td { color: var(--us-fg); }
.store-table .end { text-align: end; }
.store-table .store-sum td { padding-top: 0; color: var(--us-muted); overflow-wrap: anywhere; }
.store-table tbody tr:last-child td { border-bottom: 0; }
/* On a phone the way to the file stays in sight. */
@media (max-width: 575px) {
  .store-table th, .store-table td { padding-inline: .375rem; }
  .store-table .any-system :is(th, td):nth-child(3) { display: none; }
  .store-table td.end { white-space: nowrap; }
}

/* The reviews are the marketplace's: what they come to, and the way there. */
.store-reviews { display: flex; flex-wrap: wrap; align-items: center; gap: .5rem 1rem; }
.store-reviews > b { color: var(--us-fg); font: 800 3rem/1 var(--us-font-heading); }
.store-reviews .store-stars { --star: 1.5rem; }
.store-first { display: grid; justify-items: center; gap: .5rem; padding: 2.5rem 1.5rem; border-radius: 1.75rem; background: var(--us-warn-soft); text-align: center; }
:root:not([data-theme=dark]) .store-first { background: linear-gradient(135deg, #fffbeb, #fef3c7); }
.store-first h3 { margin: 0; font-size: 1.375rem; }
.us-main .store-first p { max-width: 46ch; margin: 0; }
.store-first .store-button { margin-top: .5rem; }
.store-rate { display: flex; margin: .5rem 0; }
.store-rate a { padding: .375rem; }
.store-rate span { display: block; width: 2.5rem; height: 2.5rem; background: #e7cf8f; -webkit-mask: var(--shape) center / contain no-repeat; mask: var(--shape) center / contain no-repeat; transition: background-color .12s; }
.store-rate:hover a > span, .store-rate a:focus-visible > span, .store-rate a:has(~ a:focus-visible) > span { background: var(--us-star); }
.store-rate a:hover ~ a > span { background: #e7cf8f; }

/* The invitations to publish and to advertise. */
.store-part { --take: var(--us-accent); display: flex; flex: 1; flex-direction: column; gap: .75rem; min-width: 0; padding: 1rem; border: 2px dashed var(--take); border-radius: 1.25rem; background: var(--us-bg); }
.us-main .store-part p { margin: 0; font-size: .875rem; }
.store-part-head { display: flex; align-items: center; gap: .875rem; }
.store-part-head b { color: var(--us-fg); font: 800 1.125rem/1.25 var(--us-font-heading); }
.store-part-head h2 { margin: 0; }
.store-part-icon { display: grid; flex: none; place-items: center; width: 52px; height: 52px; border-radius: .875rem; background: var(--take); color: var(--us-accent-fg); }
.store-part-icon svg { width: 26px; height: 26px; fill: none; stroke: currentColor; stroke-width: 2; stroke-linecap: round; stroke-linejoin: round; }
.store-part > .store-button { align-self: flex-start; margin-top: auto; }
.store-parts { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(100%, 420px), 1fr)); gap: 1.25rem; }
.store-parts .store-part { gap: 1rem; padding: 2rem; border-radius: 1.75rem; }
.us-main .store-parts p { font-size: inherit; }
.store-parts .store-part-icon { width: 56px; height: 56px; border-radius: 1rem; }
.store-parts ul { display: grid; gap: .375rem; margin: 0; padding: 0; list-style: none; }
.store-parts li { position: relative; padding-left: 1.625rem; }
.store-parts li::before { content: ""; position: absolute; top: .4em; left: .125rem; width: .875rem; height: .4375rem; border: solid var(--take); border-width: 0 0 2.5px 2.5px; transform: rotate(-45deg); }
.store-part.strong { --take: var(--us-strong); border: 0; background: var(--us-strong-soft); }
.store-part.strong .store-part-icon { color: var(--us-strong-fg); }
.store-ads { padding: 1.5rem; border-radius: 1.75rem; background: var(--us-soft); }
.store-part-head b small { display: block; margin-top: .125rem; color: var(--us-body); font: 400 .8203125rem/1.55 var(--us-font); }
.store-strip { flex-flow: row wrap; align-items: center; gap: .875rem 1.125rem; margin-top: 1.5rem; padding: .875rem 1.125rem; font-size: .875rem; }
.store-strip .store-part-icon { width: 44px; height: 44px; border-radius: .75rem; }
.store-strip .store-part-icon svg { width: 22px; height: 22px; }
.store-strip div { flex: 1 1 280px; min-width: 0; }
.store-strip b { display: block; color: var(--us-fg); font: 800 1rem/1.25 var(--us-font-heading); }
.store-strip.store-part > .store-button { align-self: center; margin-top: 0; }
.store-do { display: flex; flex-wrap: wrap; align-items: center; gap: .75rem 1.25rem; margin-top: auto; padding-top: .25rem; }
.store-do > a:last-child { font-weight: 600; }
.store-part.strong .store-do > a:last-child { color: var(--us-fg); text-decoration: underline; }

@media (max-width: 800px) {
  .us-main h1 { font-size: 1.75rem; }
  .store-app-head h1 { font-size: 1.875rem; }
  .store-hero { padding: 1.5rem; }
  .store-hero h2 { font-size: 2rem; }
  .store-shots img { height: 220px; }
  .store-info dl { grid-template-columns: 1fr; gap: .125rem 0; }
  .store-info dd { margin-bottom: .625rem; }
  .store-parts .store-part { padding: 1.25rem; }
  .store-part-head { gap: .625rem; }
  .store-ads { margin-inline: -.75rem; padding: 1.125rem .75rem; border-radius: 0; }
  .store-strip div { flex-basis: 200px; }
  .store-grid .store-part-icon { width: 44px; height: 44px; border-radius: .75rem; }
}

/* A screenshot's detail view (the zoom module). */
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
@media (prefers-reduced-motion: reduce) { .store-card, .store-rate span { transition: none; } }
)CSS";

// The drawings of the two invitations: a shop, a megaphone.
constexpr const char* kShopIcon = "<span class=\"store-part-icon\" aria-hidden=\"true\"><svg viewBox=\"0 0 24 24\"><path d=\"M3 9l1.5-5h15L21 9\"/>"
                                  "<path d=\"M3 9a3 3 0 0 0 6 0 3 3 0 0 0 6 0 3 3 0 0 0 6 0\"/><path d=\"M5 11v9h14v-9\"/><path d=\"M10 20v-5h4v5\"/></svg></span>";
constexpr const char* kAdIcon = "<span class=\"store-part-icon\" aria-hidden=\"true\"><svg viewBox=\"0 0 24 24\"><path d=\"M4 10v4h3l9 4.5v-13L7 10z\"/>"
                                "<path d=\"M19.5 9.5a4 4 0 0 1 0 5\"/><path d=\"M8 14.5l1.2 5h2.6\"/></svg></span>";

// The `list` module: the price and the order above a list of apps. A price
// with an address of its own (data-href, the list of every app) is that
// page; elsewhere the cards that do not fit are hidden and counted again.
const char* kListJs = R"JS(// UltraStore list module: the price and the order of a list of apps.
function start() {
  for (const form of document.querySelectorAll('form[data-us~="list"]')) {
    if (form.usList) continue;
    form.usList = true;
    const grid = document.getElementById(form.dataset.grid);
    const count = document.getElementById(form.dataset.count);
    const [price, sort] = form.querySelectorAll('select');
    form.addEventListener('change', (event) => {
      const page = event.target === price && price.selectedOptions[0].dataset.href;
      if (page) {
        location.href = page;
        return;
      }
      const cards = [...grid.children].filter((item) => item.dataset.name);
      const by = sort.value;
      const names = new Intl.Collator(document.documentElement.lang);
      cards.sort((a, b) => (by === 'name' ? 0 : by === 'rating' ? b.dataset.rating - a.dataset.rating : b.dataset[by].localeCompare(a.dataset[by])) ||
        names.compare(a.dataset.name, b.dataset.name));
      let shown = 0;
      for (const card of cards) {
        card.hidden = price.value !== '' && !price.selectedOptions[0].dataset.href && card.dataset.price !== price.value;
        if (!card.hidden) shown += 1;
      }
      grid.prepend(...cards);
      const rule = new Intl.PluralRules(document.documentElement.lang).select(shown);
      count.textContent = (count.dataset[rule] || count.dataset.other).replace('{n}', shown);
    });
  }
}

start();
document.addEventListener('us:page', start);
)JS";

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

// The screenshot strip's height on an app's page, and on a screen up to
// 800 px wide (kStoreCss): the slots a screenshot's files are picked for.
constexpr int kStripHeight = 340, kStripHeightSmall = 220;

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

// The store's words in one language: the store's catalogue - its window says
// most of them too - and this program's own, for the words only these pages
// say, over the standard set; English where none has the text. The words of
// this program's catalogue are written Tr, TrF and TrN, which is how
// scripts/extract_ui_strings.py finds them.
class Words {
public:
    // A regional variant over its parent language, as the runtime's
    // fallback walk does: pt-BR's words where it has them, pt's for the rest.
    Words(const std::string& folder, const std::string& languageTag) : language(languageTag) {
        if (folder.empty() || language == "en") return;
        std::vector<std::string> tags;
        if (const size_t dash = language.find('-'); dash != std::string::npos && dash > 0) tags.push_back(language.substr(0, dash));
        tags.push_back(language);
        for (const std::string& tag : tags) {
            for (const char* set : {"Standard", "UltraStoreAdmin", "UltraStore"}) {
                UltraCanvas::LocalisationCatalogue catalogue;
                std::string error;
                const std::string path = folder + "/" + tag + "/" + set + ".json";
                if (UltraCanvas::UltraLocalisation::ReadCatalogue(path, catalogue, error)) {
                    for (const auto& [key, value] : catalogue.entries) {
                        if (!value.empty()) entries[key] = value;
                    }
                    for (const auto& [key, forms] : catalogue.plurals) {
                        if (!forms.empty()) plurals[key] = forms;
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
    std::string Fill(const std::string& text, const std::string& value) const { return Filled((*this)(text), value); }
    // The forms of a counted text, by plural category ("one", "few", "other"), {n} still in them.
    std::map<std::string, std::string> Forms(const std::string& one, const std::string& many) const {
        auto found = plurals.find(one);
        return found == plurals.end() ? std::map<std::string, std::string>{{"one", one}, {"other", many}} : found->second;
    }
    std::string Count(const std::string& one, const std::string& many, long long n) const {
        const std::map<std::string, std::string> forms = Forms(one, many);
        const bool own = plurals.count(one) != 0;
        auto form = forms.find(UltraCanvas::UltraLocalisation::PluralCategory(own ? language : "en", n));
        if (form == forms.end()) form = forms.find("other");
        return Filled(form == forms.end() ? many : form->second, std::to_string(n));
    }
    std::string Tr(const std::string& text) const { return (*this)(text); }
    std::string TrF(const std::string& text, const std::string& value) const { return Fill(text, value); }
    std::string TrN(const std::string& one, const std::string& many, long long n) const { return Count(one, many, n); }
    // A catalog's day, "2026-12-22", as the language writes it: "22 Dec 2026",
    // or `whole` "22 December 2026"; the text as it is when it is no day.
    std::string Date(const std::string& day, bool whole) const {
        int year = 0, month = 0, date = 0;
        if (std::sscanf(day.c_str(), "%4d-%2d-%2d", &year, &month, &date) != 3 || month < 1 || month > 12) return day;
        static const char* const names[] = {"January", "February", "March", "April", "May", "June", "July",
                                            "August", "September", "October", "November", "December"};
        const std::string full = names[month - 1], brief = full.substr(0, 3);
        const auto formats = UltraCanvas::UltraLocalisation::LanguageFormats(language == "en" ? "en-GB" : language);
        const std::string& pattern = whole ? formats.longDate : formats.mediumDate;
        std::string out;
        for (size_t i = 0; i < pattern.size();) {
            const char c = pattern[i];
            if (c == '\'') {   // a text in quotes, '' a quote
                const size_t end = pattern.find('\'', i + 1);
                if (end == std::string::npos) break;
                out += end == i + 1 ? "'" : pattern.substr(i + 1, end - i - 1);
                i = end + 1;
                continue;
            }
            size_t run = 1;
            while (i + run < pattern.size() && pattern[i + run] == c) ++run;
            const auto number = [&](int value) { return (run == 2 && value < 10 ? "0" : "") + std::to_string(value); };
            if (c == 'd') out += number(date);
            else if (c == 'y') out += std::to_string(year);
            else if (c == 'M' && run <= 2) out += number(month);
            else if (c == 'M' && run == 3) out += In("month-short", brief);
            else if (c == 'M') out += entries.count("month-of|" + full) ? In("month-of", full) : In("month", full);
            else out += pattern.substr(i, run);
            i += run;
        }
        return out;
    }

private:
    static std::string Filled(std::string out, const std::string& value) {
        for (const char* mark : {"{0}", "{n}"}) {
            const size_t at = out.find(mark);
            if (at != std::string::npos) out.replace(at, 3, value);
        }
        return out;
    }
    std::string language;
    std::map<std::string, std::string> entries;
    std::map<std::string, std::map<std::string, std::string>> plurals;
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

// The first release a catalog names: when the app came to the store.
const UltraStore::Release* FirstOf(const Component& app) {
    const UltraStore::Release* first = nullptr;
    for (const UltraStore::Release& r : app.releases) if (!first || r.date < first->date) first = &r;
    return first;
}

// When a release was published: the moment, or the day of a catalog that says no more.
std::string Moment(const UltraStore::Release* release) {
    if (!release) return std::string();
    return release->published.empty() ? release->date : release->published;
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

    // A screenshot in the strip of an app's page: as high as the strip, as
    // wide as its shape makes it. The first two are in sight at once.
    std::string StripShot(const std::string& original, const std::vector<MediaVariant>& variants, const std::string& alt, bool inSight) const {
        const MediaShape shape = ShapeOf(variants);
        if (!shape.width || !shape.height) return Picture(original, variants, "560px", 560, 0, 0, alt, "", inSight);
        const double aspect = static_cast<double>(shape.width) / shape.height;
        const int wide = static_cast<int>(std::lround(kStripHeight * aspect));
        const std::string sizes = "(max-width: 800px) " + std::to_string(std::lround(kStripHeightSmall * aspect)) + "px, " + std::to_string(wide) + "px";
        return Picture(original, variants, sizes, wide, wide, kStripHeight, alt, "", inSight);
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

    // An app's icon, or the first letter of its name.
    std::string AppIcon(const Component& app, int px, const std::string& cssClass, bool first) const {
        if (!app.icon.empty()) return Icon(app, px, cssClass, first);
        size_t length = app.name.empty() ? 0 : 1;
        while (length < app.name.size() && (static_cast<unsigned char>(app.name[length]) & 0xC0) == 0x80) ++length;
        return "<span class=\"" + cssClass + "\" aria-hidden=\"true\">" + Esc(app.name.substr(0, length)) + "</span>";
    }

    // Five stars, filled to the average.
    std::string Stars(const std::string& average) const {
        return "<span class=\"store-stars\" role=\"img\" aria-label=\"" + Esc(average) + " / 5\" style=\"--rating:" + Esc(average) + "\"></span>";
    }
    // The stars an app has under its name, leading to its reviews; nothing
    // while nobody has given any.
    std::string Rating(const Component& app) const {
        if (app.rating.Empty()) return std::string();
        const std::string text = Stars(app.rating.average) + "<b>" + Esc(app.rating.average) + "</b><span>" +
                                 Esc(words.TrN("{n} rating", "{n} ratings", app.rating.count)) + "</span>";
        return "<div><a class=\"store-rating\" href=\"#reviews\">" + text + "</a></div>";
    }

    // What the main button does: "Install", "Try 30 days", "Buy 29.90 EUR".
    std::string Action(const Component& app) const {
        if (Free(app)) return words("Install");
        if (app.pricing.trialDays > 0) return words.TrN("Try {n} day", "Try {n} days", app.pricing.trialDays);
        return words.Fill("Buy {0}", Price(app));
    }
    // Install / Try / Buy, the store's download beside it, and what the
    // first one does - which the `install` module points out when no store
    // took the link.
    std::string Actions(const Component& app) const {
        std::string html = "<div class=\"store-actions\"><a class=\"store-button large main\" href=\"ultrastore://app/" + Esc(app.id) + "\" data-us=\"install\">" +
                           Esc(Action(app)) + "</a>";
        if (!Free(app)) html += "<span class=\"store-price\">" + Esc(Price(app)) + "</span>";
        if (!options.storeDownloadUrl.empty()) {
            html += "<a class=\"store-button large\" href=\"" + Esc(options.storeDownloadUrl) + "\">" + Esc(words.Tr("Get the UltraStore app")) + "</a>";
        }
        const std::string note = Free(app) ? words.Tr("Install opens the UltraStore app, which picks the right build for your machine and keeps it up to date.")
                                           : words.Tr("The first button opens the UltraStore app, which picks the right build for your machine, installs the licence and keeps it up to date.");
        return html + "</div><p class=\"store-get store-small\">" + Esc(note) + "</p>";
    }

    // An app's card, the whole of it the link to its page. In a list a
    // visitor may sort (`sortable`), what the `list` module sorts by.
    std::string Card(const Component& app, bool sortable = false) const {
        std::string html = "<li";
        if (sortable) {
            html += " data-name=\"" + Esc(app.name) + "\" data-price=\"" + (Free(app) ? "free" : "paid") + "\" data-updated=\"" + Esc(Moment(NewestOf(app))) +
                    "\" data-new=\"" + Esc(Moment(FirstOf(app))) + "\" data-rating=\"" + (app.rating.Empty() ? "0" : Esc(app.rating.average)) + "\"";
        }
        html += "><a class=\"store-card\" href=\"" + Esc(Page("/app/" + app.id + "/")) + "\">" + AppIcon(app, 64, "store-icon", false) + "<span><span class=\"store-name\">" +
                Esc(app.name) + "</span><span class=\"store-line\">" + Esc(Text(app.summary, app)) + "</span><span class=\"store-by\"><span>" + Esc(Publisher(app)) +
                "</span><span class=\"store-price\">" + Esc(Price(app)) + "</span>";
        if (!app.rating.Empty()) {
            html += "<span class=\"store-rating\"><span class=\"store-stars one\" aria-hidden=\"true\" style=\"--rating:5\"></span><b>" + Esc(app.rating.average) +
                    "</b> (" + std::to_string(app.rating.count) + ")</span>";
        }
        return html + "</span></span></a></li>\n";
    }

    // The last card of a list: publish yours here.
    std::string PublishCard() const {
        const std::string console = Market("/console/apps/new/");
        if (console.empty()) return console;
        return "<li><div class=\"store-part\"><div class=\"store-part-head\">" + std::string(kShopIcon) + "<b>" + Esc(words.Tr("Publish your app")) + "</b></div><p>" +
               Esc(words.Tr("For Linux, Windows and macOS. Every release is reviewed before it goes live.")) + "</p><a class=\"store-button middle main\" href=\"" +
               Esc(console) + "\" rel=\"noopener\">" + Esc(words.Tr("Publish an app")) + "</a></div></li>\n";
    }
    // Both invitations at the foot of the start page.
    std::string TakePart() const {
        if (Market("/").empty()) return std::string();
        const auto facts = [](std::initializer_list<std::string> lines) {
            std::string html = "<ul>";
            for (const std::string& line : lines) html += "<li>" + Esc(line) + "</li>";
            return html + "</ul>";
        };
        std::string html = "<section class=\"store-section store-parts\" aria-label=\"" + Esc(words.Tr("Take part")) + "\"><div class=\"store-part\"><div class=\"store-part-head\">" +
            std::string(kShopIcon) + "<h2>" + Esc(words.Tr("Publish your app")) + "</h2></div><p>" +
            Esc(words.Tr("Your app in the store, with its own page, updates and payments.")) + "</p>" +
            facts({words.Tr("Opening a publisher account is free"), words.Tr("Every release is reviewed before it goes live"), words.Tr("Free or paid, at the price you set")}) +
            "<div class=\"store-do\"><a class=\"store-button large main\" href=\"" + Esc(Market("/console/apps/new/")) + "\" rel=\"noopener\">" + Esc(words.Tr("Publish an app")) +
            "</a><a href=\"" + Esc(Market("/terms/")) + "\" rel=\"noopener\">" + Esc(words.Tr("Publisher terms")) + "</a></div></div>\n";
        if (options.market.count("ads")) {
            html += "<div class=\"store-part strong\"><div class=\"store-part-head\">" + std::string(kAdIcon) + "<h2>" + Esc(words.Tr("Only want to advertise?")) + "</h2></div><p>" +
                Esc(words.Tr("Place an ad with UltraAds in the app store, or in any other ULTRA OS shop. You do not have to sell anything here.")) + "</p>" +
                facts({words.Tr("Your own picture, text and link"), words.Tr("We confirm it, then it appears by itself"), words.Tr("You pay per click and set the budget for a day")}) +
                "<div class=\"store-do\"><a class=\"store-button large strong\" href=\"" + Esc(Market("/promote/advertise/?shop=store")) + "\" rel=\"noopener\">" +
                Esc(words.Tr("Advertise with UltraAds")) + "</a><a href=\"" + Esc(Market("/promote/places/")) + "\" rel=\"noopener\">" + Esc(words.Tr("Places and prices")) + "</a></div></div>\n";
        }
        return html + "</section>\n";
    }

    // The invitations to advertise, where the marketplace has its places
    // for advertisements: the band on the start page, the strip under a
    // list. Which advertisement is shown is decided per visit, on its
    // server, so none is here.
    std::string AdvertiseBand() const {
        if (!options.market.count("ads") || Market("/").empty()) return std::string();
        return "<section class=\"store-section store-ads\"><div class=\"store-head\"><h2>" + Esc(words.Tr("Sponsored")) + "</h2><span class=\"store-muted\">" +
               Esc(words.Tr("paid, and marked as such")) + "</span></div>\n<ul class=\"store-grid\"><li><div class=\"store-part strong\"><div class=\"store-part-head\">" + std::string(kAdIcon) +
               "<b>" + Esc(words.Tr("Your ad here")) + "<small>UltraAds</small></b></div><p>" + Esc(words.Tr("You pay per click and set the budget for a day")) + "</p>" + AdvertiseButton() +
               "</div></li></ul></section>\n";
    }
    std::string AdvertiseStrip(const std::string& name, const std::string& list) const {
        if (!options.market.count("ads") || Market("/").empty()) return std::string();
        return "<aside class=\"store-part strong store-strip\" aria-label=\"" + Esc(words.Tr("Advertise here")) + "\">" + std::string(kAdIcon) + "<div><b>" +
               Esc(words.TrF("Be seen in {0}", name)) + "</b>" + Esc(words.Tr("UltraAds: you pay per click. You need no shop to advertise.")) + "</div>" + AdvertiseButton(list) + "</aside>\n";
    }
    std::string AdvertiseButton(const std::string& list = "") const {
        return "<a class=\"store-button middle strong\" href=\"" + Esc(Market("/promote/advertise/?shop=store" + (list.empty() ? "" : "&list=" + list))) + "\" rel=\"noopener\">" + Esc(words.Tr("Advertise here")) + "</a>";
    }

    // The cards; with `publish`, the invitation after the last.
    std::string Grid(const std::vector<const Component*>& apps, bool publish = false, bool sortable = false) const {
        const std::string last = publish ? PublishCard() : std::string();
        std::string html;
        if (apps.empty()) html = "<div class=\"store-empty\">" + Esc(words.Tr("Nothing here yet.")) + "</div>\n";
        if (apps.empty() && last.empty()) return html;
        html += "<ul class=\"store-grid\"" + std::string(sortable ? " id=\"list\"" : "") + ">\n";
        for (const Component* app : apps) html += Card(*app, sortable);
        return html + last + "</ul>\n";
    }

    // A section of cards under its heading, with the way to all of them.
    std::string Row(const std::string& title, const std::vector<const Component*>& apps, const std::string& all, bool publish = false) const {
        std::string html = "<section class=\"store-section\"><div class=\"store-head\"><h2>" + Esc(title) + "</h2>";
        if (!all.empty()) html += "<a href=\"" + Esc(Page(all)) + "\">" + Esc(words("See all")) + "</a>";
        return html + "</div>\n" + Grid(apps, publish) + "</section>\n";
    }

    // The packages of a free app's release, for a machine without the store.
    std::string Downloads(const UltraStore::Release& release) const {
        std::string rows;
        bool needs = false;
        for (const UltraStore::Package& package : release.packages) {
            const std::string system = SystemName(package.target.os);
            if (system.empty() || !IsFullAddress(package.url)) continue;
            needs = needs || !package.minOs.empty();
            rows += "<tr><td>" + Esc(system) + "</td><td>" + Esc(UltraStore::ArchName(package.target.arch)) + "</td><td>" +
                    Esc(package.minOs.empty() ? "" : system + " " + package.minOs + "+") + "</td><td class=\"end\">" +
                    (package.size ? Esc(UltraStore::FormatBytes(package.size)) : std::string()) + "</td><td class=\"end\"><a class=\"store-button\" href=\"" + Esc(package.url) +
                    "\" rel=\"nofollow\" download>" + Esc(words("Download")) + " ." + Esc(package.format) + "</a></td></tr>\n<tr class=\"store-sum\"><td colspan=\"5\"><code>sha256 " +
                    Esc(package.sha256) + "</code></td></tr>\n";
        }
        if (rows.empty()) return rows;
        return "<div><h2>" + Esc(words.Tr("Direct downloads")) + "</h2>\n<p class=\"store-small\">" +
               Esc(words.Tr("For a machine without the UltraStore app. Check the SHA-256 after the download.")) +
               "</p><div class=\"store-panel\"><div class=\"store-table\"><table" + std::string(needs ? "" : " class=\"any-system\"") + "><thead><tr><th scope=\"col\">" + Esc(words("System")) + "</th><th scope=\"col\">" +
               Esc(words.In("hardware", "Processor")) + "</th><th scope=\"col\">" + Esc(words.Tr("Needs")) + "</th><th scope=\"col\" class=\"end\">" + Esc(words("Size")) +
               "</th><th scope=\"col\"><span class=\"us-visually-hidden\">" + Esc(words("Download")) + "</span></th></tr></thead><tbody>\n" + rows + "</tbody></table></div></div></div>\n";
    }

    // What people say about the app is the marketplace's, read and written
    // there: here, what it comes to and the way to it, or the invitation to
    // be the first where the marketplace takes reviews ("reviews" in
    // WebSiteOptions::market).
    std::string Reviews(const Component& app) const {
        const std::string page = Market("/apps/" + app.id + "/");
        if (page.empty()) return page;
        const bool writes = options.market.count("reviews") != 0;
        std::string html = "<section class=\"store-section\" id=\"reviews\"><h2 class=\"store-reviews-title\">" + Esc(words.Tr("Ratings and reviews")) + "</h2>\n";
        if (!app.rating.Empty()) {
            return html + "<div class=\"store-reviews\"><b>" + Esc(app.rating.average) + "</b><span>" + Stars(app.rating.average) + "<br>" +
                   Esc(words.TrN("{n} rating", "{n} ratings", app.rating.count)) + "</span><a class=\"store-button plain\" href=\"" + Esc(page + "reviews/") + "\" rel=\"noopener\">" +
                   Esc(words.Tr("See all reviews")) + "</a></div></section>\n";
        }
        if (!writes) return std::string();
        html += "<div class=\"store-first\"><h3>" + Esc(words.TrF("How do you like {0}?", app.name)) + "</h3><p>" +
                Esc(words.Tr("Nobody has rated it yet. Choose your stars, a few words are welcome and not required.")) + "</p><div class=\"store-rate\">";
        for (int stars = 1; stars <= 5; ++stars) {
            html += "<a href=\"" + Esc(page) + "review/?rating=" + std::to_string(stars) + "\" rel=\"nofollow noopener\" aria-label=\"" + std::to_string(stars) + " / 5\"><span></span></a>";
        }
        return html + "</div><a class=\"store-button middle main\" href=\"" + Esc(page) + "review/\" rel=\"nofollow noopener\">" + Esc(words.Tr("Write the first review")) + "</a></div></section>\n";
    }
};

// The listed apps by their name, and - for every row but a publisher's - the
// one updated last first; of two of one day in a catalog that says no more
// than the day, the one the catalog names first.
std::vector<const Component*> ListedApps(const Catalog& catalog) {
    std::vector<const Component*> out;
    for (const Component& app : catalog.apps) if (Listed(app)) out.push_back(&app);
    std::sort(out.begin(), out.end(), [](const Component* a, const Component* b) { return a->name < b->name; });
    return out;
}

std::vector<const Component*> NewestFirst(const Catalog& catalog) {
    std::vector<const Component*> out;
    for (const Component& app : catalog.apps) if (Listed(app)) out.push_back(&app);
    std::stable_sort(out.begin(), out.end(), [](const Component* a, const Component* b) { return Moment(NewestOf(*a)) > Moment(NewestOf(*b)); });
    return out;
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
    if (options.dark) config.tokens.dark = kDarkTokens;
    config.extraCss = kStoreCss;
    config.generator = "UltraStore";
    config.search = true;
    config.navbarMenu = true;
    config.noindex = options.noindex;
    if (options.navigation == "swap") config.navigation = UltraSite::Navigation::Swap;
    // The catalog's own files are never prerendered.
    config.noPrefetch = {"/media/", "/packages/", "/restricted/", "/catalog.json"};
    const std::vector<const Component*> listed = ListedApps(catalog);
    const std::vector<const Component*> newest = NewestFirst(catalog);
    std::set<std::string> usedCategories;
    std::set<std::string> usedPublishers;
    for (const Component* app : listed) for (const std::string& c : CategoriesOf(*app)) usedCategories.insert(c);
    // Every app that has a page, the unlisted among them: its publisher's name is a link.
    for (const Component& app : catalog.apps) {
        if (app.visibility != UltraStore::Visibility::Hidden && !app.publisher.empty()) usedPublishers.insert(app.publisher);
    }

    // Each language's frame: the navbar into its own pages, its words.
    for (const std::string& language : report.languages) {
        const std::string name = UltraCanvas::UltraLocalisation::NativeName(language);
        if (!name.empty() && name != language) config.languageNames[language] = name;
        const Words words(localeDir, language);
        const std::string prefix = language == "en" ? std::string() : "/" + language;
        UltraSite::Frame frame;
        // What needs an account or the server is the marketplace's: its
        // games shop - a store with games of its own has their category -
        // and its other shops, the basket, the console, signing in.
        std::string market = catalog.marketUrl;
        while (!market.empty() && market.back() == '/') market.pop_back();
        frame.navbar.push_back({words.Tr("Apps"), prefix + "/categories/", {}});
        if (usedCategories.count("games") || !market.empty()) {
            frame.navbar.push_back({words.In("app category", "Games"), usedCategories.count("games") ? prefix + "/category/games/" : market + "/games/", {}});
        }
        if (!market.empty()) {
            frame.navbar.push_back({words.Tr("Shops"), market + "/market/", {{words.Tr("Marketplace"), market + "/market/", {}},
                                                                              {words.Tr("B2B trade"), market + "/trade/", {}},
                                                                              {words.In("app category", "Video"), market + "/video/", {}},
                                                                              {words.Tr("Music and podcasts"), market + "/music/", {}},
                                                                              {words.Tr("Books and audiobooks"), market + "/books/", {}}}});
            frame.navbar.push_back({words.Tr("Basket"), market + "/basket/", {}});
            frame.navbar.push_back({words.Tr("Publish an app"), market + "/console/", {}});
            frame.navbar.push_back({words("Sign in"), market + "/account/signin/", {}, true});
            frame.footer.push_back({words.Tr("ULTRA OS News"), market + "/news/", {}});
            frame.footer.push_back({words.Tr("Publisher terms"), market + "/terms/", {}});
            frame.footer.push_back({words.Tr("Developer console"), market + "/console/", {}});
            if (options.market.count("affiliates")) frame.footer.push_back({words.Tr("Affiliates"), market + "/affiliate/", {}});
        }
        // A store beside its catalog names its own; one that stands alone, the marketplace's.
        if (!options.ownFolder) frame.footer.push_back({"catalog.json", base + "/catalog.json", {}});
        else if (!market.empty()) frame.footer.push_back({"catalog.json", market + "/v1/catalog.json", {}});
        if (!market.empty() && options.market.count("ads")) frame.footer.push_back({words.Tr("Advertisements in the store"), market + "/promote/library/", {}});
        if (!options.storeDownloadUrl.empty()) frame.footer.push_back({words.Tr("Get the UltraStore app"), options.storeDownloadUrl, {}});
        if (!options.contactUrl.empty()) {
            std::string href = options.contactUrl;
            if (href.find("://") == std::string::npos && href.find('@') != std::string::npos) href = "mailto:" + href;
            frame.footer.push_back({words("Contact"), href, {}});
        }
        frame.footerText = options.storeName + " - ULTRA OS Project";
        frame.labels.search = words("Search apps");
        frame.labels.searchNothing = words("Nothing found for");
        frame.labels.copy = words("Copy");
        frame.labels.copied = words("Copied");
        frame.labels.close = words("Close");
        frame.labels.languages = words("Language");
        frame.labels.menu = words.Tr("Menu");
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
    builder.AddScript("list", kListJs, true);
    auto url = [&builder](const std::string& path) { return builder.Url(path); };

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

        // The start page.
        {
            UltraSite::Route route;
            route.title = options.storeName;
            route.documentTitle = words("UltraStore - the ULTRA OS app store");
            route.description = words("Fresh releases from the signed catalog, newest first.");
            std::string body = "<h1 class=\"us-visually-hidden\">" + Esc(options.storeName) + "</h1>\n";
            const Component* hero = nullptr;
            for (const Component* app : newest) if (app->featured) { hero = app; break; }
            const bool picked = hero != nullptr;
            if (!hero && !newest.empty()) hero = newest.front();
            if (hero) {
                body += "<section class=\"store-section store-hero\"><div><span class=\"store-badge blue\">" + Esc(picked ? words.Tr("Editor's pick") : words.Tr("New in the store")) +
                        "</span><h2>" + Esc(hero->name) + "</h2><p>" + Esc(view.Text(hero->summary, *hero)) +
                        "</p><div class=\"store-actions\"><a class=\"store-button large main\" href=\"" + Esc(view.Page("/app/" + hero->id + "/")) + "\">" +
                        Esc(Free(*hero) ? words.Tr("Get it free") : view.Price(*hero)) + "</a><span class=\"store-muted\">" +
                        Esc(words.TrF("by {0}", view.Publisher(*hero))) + "</span></div></div>";
                const char* sizes = "(min-width: 1400px) 572px, (min-width: 992px) 45vw, calc(100vw - 4.5rem)";
                if (!hero->screenshots.empty()) {
                    const std::vector<MediaVariant> none;
                    const std::vector<MediaVariant>& variants = hero->screenshotVariants.empty() ? none : hero->screenshotVariants.front();
                    const MediaShape shape = ShapeOf(variants);
                    body += view.Picture(hero->screenshots.front(), variants, sizes, 572, shape.width, shape.height, hero->name, "store-shot", true);
                } else if (!hero->icon.empty()) {
                    body += view.Picture(hero->icon, hero->iconVariants, sizes, 572, 160, 100, hero->name, "store-shot icon", true);
                }
                body += "</section>\n";
            } else {
                body += "<section class=\"store-section store-empty\">" + Esc(words.Tr("Nothing here yet.")) + "</section>\n";
            }
            if (!usedCategories.empty()) {
                body += "<section class=\"store-section\"><div class=\"store-head\"><h2>" + Esc(words("Browse by category")) + "</h2><a href=\"" + Esc(view.Page("/categories/")) + "\">" +
                        Esc(words("All apps")) + "</a></div>\n<nav class=\"store-chips\" aria-label=\"" + Esc(words("Categories")) + "\">";
                for (const std::string& id : UltraStore::StoreCategories()) {
                    if (usedCategories.count(id)) body += "<a href=\"" + Esc(view.Page("/category/" + id + "/")) + "\">" + Esc(view.Category(id)) + "</a>";
                }
                body += "</nav></section>\n";
            }
            body += view.AdvertiseBand();
            std::vector<const Component*> picks, free;
            for (const Component* app : newest) {
                if (app->featured && picks.size() < 8) picks.push_back(app);
                if (Free(*app) && free.size() < 8) free.push_back(app);
            }
            if (!picks.empty()) body += view.Row(words("Editor's picks"), picks, "");
            // Seven, and the invitation to publish as the eighth card.
            const size_t most = view.PublishCard().empty() ? 8 : 7;
            const std::vector<const Component*> fresh(newest.begin(), newest.begin() + static_cast<std::ptrdiff_t>(std::min(most, newest.size())));
            if (!fresh.empty()) body += view.Row(words("New and updated"), fresh, "/categories/", true);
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
            route.bodyHtml = body + view.TakePart();
            add("/", std::move(route));
        }

        // The lists: every app, the free ones, the paid ones, and one page
        // per category. Each is a page, so none needs a script; the order,
        // and the price within a category, are the `list` module's.
        auto listing = [&](const std::string& path, const std::string& selected, const std::string& price) {
            UltraSite::Route route;
            const std::string title = selected.empty() ? words("All apps") : view.Category(selected);
            route.title = title;
            route.description = words("Every app in the signed catalog, by category. Pick a category and a price to narrow the list.");
            std::vector<const Component*> apps;
            bool rated = false;
            for (const Component* app : newest) {
                const std::vector<std::string> c = CategoriesOf(*app);
                if (!selected.empty() && std::find(c.begin(), c.end(), selected) == c.end()) continue;
                if (price == "free" && !Free(*app)) continue;
                if (price == "paid" && Free(*app)) continue;
                apps.push_back(app);
                rated = rated || !app->rating.Empty();
            }
            // A category nobody published in yet is there to be found empty, not to be searched for.
            if (apps.empty()) {
                route.noindex = true;
                route.searchable = false;
            }
            const long long count = static_cast<long long>(apps.size());
            std::string body = "<h1>" + Esc(title) + "</h1>\n<p class=\"store-count\" id=\"count\"";
            for (const auto& [rule, text] : words.Forms("{n} app", "{n} apps")) body += " data-" + rule + "=\"" + Esc(text) + "\"";
            body += ">" + Esc(words.Count("{n} app", "{n} apps", count)) + "</p>\n<nav class=\"store-chips\" aria-label=\"" + Esc(words("Categories")) + "\">";
            auto chip = [&](const std::string& href, const std::string& label, bool current) {
                body += "<a href=\"" + Esc(view.Page(href)) + "\"" + (current ? " aria-current=\"page\"" : "") + ">" + Esc(label) + "</a>";
            };
            chip("/categories/", words("All"), selected.empty());
            for (const std::string& id : UltraStore::StoreCategories()) chip("/category/" + id + "/", view.Category(id), id == selected);
            body += "</nav>\n";
            if (!apps.empty() || !price.empty()) {
                body += "<form class=\"store-filter\" data-us=\"list\" data-grid=\"list\" data-count=\"count\" autocomplete=\"off\"><select aria-label=\"" + Esc(words("Price")) + "\">";
                auto option = [&](const std::string& value, const std::string& label, const std::string& page) {
                    body += "<option value=\"" + value + "\"" + (selected.empty() ? " data-href=\"" + Esc(view.Page(page)) + "\"" : std::string()) +
                            (value == price ? " selected" : "") + ">" + Esc(label) + "</option>";
                };
                option("", words.Tr("Any price"), "/categories/");
                option("free", words("Free"), "/categories/free/");
                option("paid", words("Paid"), "/categories/paid/");
                body += "</select><select aria-label=\"" + Esc(words("Sort")) + "\"><option value=\"updated\" selected>" + Esc(words.Tr("Recently updated")) + "</option><option value=\"new\">" +
                        Esc(words.Tr("Newest")) + "</option>";
                if (rated) body += "<option value=\"rating\">" + Esc(words.Tr("Best rated")) + "</option>";
                body += "<option value=\"name\">" + Esc(words("Name")) + "</option></select></form>\n";
            }
            route.bodyHtml = body + view.Grid(apps, true, true) + view.AdvertiseStrip(selected.empty() ? options.storeName : view.Category(selected), selected);
            add(path, std::move(route));
        };
        listing("/categories/", "", "");
        listing("/categories/free/", "", "free");
        listing("/categories/paid/", "", "paid");
        for (const std::string& id : UltraStore::StoreCategories()) listing("/category/" + id + "/", id, "");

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
                route.bodyHtml += "<p><a href=\"" + Esc(publisher->url) + "\" rel=\"nofollow noopener\">" + Esc(publisher->url) + "</a></p>\n";
            }
            route.bodyHtml += "<section class=\"store-section\"><div class=\"store-head\"><h2>" + Esc(words.Tr("Apps")) + "</h2></div>\n" + view.Grid(apps) + "</section>\n";
            add("/publisher/" + id + "/", std::move(route));
        }

        // Each app; an unlisted one gets its page too (a link handed out),
        // a hidden one none.
        for (const Component& app : catalog.apps) {
            if (app.visibility == UltraStore::Visibility::Hidden) continue;
            const UltraStore::Release* release = NewestOf(app);
            const std::string summary = view.Text(app.summary, app);
            const std::vector<std::string> categories = CategoriesOf(app);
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

            // The head: the icon, who made it, what it is, the way to get it.
            std::string body = "<section class=\"store-section store-app-head\">" + view.AppIcon(app, 160, "store-icon store-icon-large", true) + "<div><h1>" + Esc(app.name) + "</h1>";
            if (!app.publisher.empty()) body += "<a class=\"store-publisher\" href=\"" + Esc(view.Page("/publisher/" + app.publisher + "/")) + "\">" + Esc(view.Publisher(app)) + "</a>";
            body += view.Rating(app);
            if (!summary.empty()) body += "<p class=\"store-summary\">" + Esc(summary) + "</p>";
            body += "<ul class=\"store-badges\">";
            auto badge = [&](const char* kind, const std::string& text) { body += "<li class=\"store-badge" + std::string(*kind ? " " : "") + kind + "\">" + Esc(text) + "</li>"; };
            if (!categories.empty()) {
                body += "<li><a class=\"store-badge blue\" href=\"" + Esc(view.Page("/category/" + categories.front() + "/")) + "\">" + Esc(view.Category(categories.front())) + "</a></li>";
            }
            if (!app.ageRating.empty()) badge("", words.Fill("PEGI {0}", app.ageRating));
            if (app.openSource) badge("ok", words("Open source"));
            if (app.requiresAccount) badge("", words("Needs an account"));
            if (release && release->channel == "beta") badge("beta", words("Beta"));
            if (app.lifecycle == UltraStore::Lifecycle::Deprecated) badge("warn", words("Deprecated"));
            if (app.lifecycle == UltraStore::Lifecycle::Withdrawn) badge("bad", words("Withdrawn"));
            std::vector<std::string> systems;
            if (release) {
                for (const UltraStore::OS os : {UltraStore::OS::Linux, UltraStore::OS::Windows, UltraStore::OS::MacOS}) {
                    for (const UltraStore::Package& package : release->packages) if (package.target.os == os) { systems.push_back(SystemName(os)); break; }
                }
            }
            for (const std::string& system : systems) badge("", system);
            body += "</ul>" + view.Actions(app) + "</div></section>\n";

            if (!app.screenshots.empty()) {
                // Each a link to its detail view (the zoom module); the
                // viewer's words on the strip.
                body += "<section class=\"store-section\" aria-label=\"" + Esc(words("Screenshots")) + "\"><div class=\"store-shots\" data-us=\"zoom\" data-close=\"" +
                        Esc(words("Close")) + "\" data-previous=\"" + Esc(words("Previous")) + "\" data-next=\"" + Esc(words("Next")) + "\">";
                for (size_t i = 0; i < app.screenshots.size(); ++i) {
                    const std::vector<MediaVariant> none;
                    const std::vector<MediaVariant>& variants = i < app.screenshotVariants.size() ? app.screenshotVariants[i] : none;
                    const std::string alt = app.name + " " + std::to_string(i + 1);
                    body += view.ZoomLink(app.screenshots[i], variants, alt) + view.StripShot(app.screenshots[i], variants, alt, i < 2) + "</a>";
                }
                body += "</div></section>\n";
            }

            // What it is, what is new, its packages; beside them the facts.
            body += "<section class=\"store-section store-columns\"><div class=\"store-text\">";
            const auto prose = [](const std::string& text) {
                std::string html = "<div class=\"store-prose\">";
                size_t at = 0;
                while (at < text.size()) {
                    size_t end = text.find("\n\n", at);
                    if (end == std::string::npos) end = text.size();
                    std::string lines = Esc(text.substr(at, end - at));
                    for (size_t line = lines.find('\n'); line != std::string::npos; line = lines.find('\n', line + 5)) lines.replace(line, 1, "<br>\n");
                    if (lines.find_first_not_of(" \n") != std::string::npos) html += "<p>" + lines + "</p>";
                    at = end + 2;
                }
                return html + "</div>";
            };
            const auto lines = [](std::string text) {   // a text typed on Windows
                text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
                return text;
            };
            if (const std::string about = lines(view.Text(app.description, app)); !about.empty() || !app.tags.empty()) {
                body += "<div><h2>" + Esc(words("About this app")) + "</h2>";
                if (view.Machine(app) && !app.sourceLanguage.empty()) {
                    body += "<p class=\"store-small\">" + Esc(words.Fill("Translated automatically from {0}",
                                                                         UltraCanvas::UltraLocalisation::NativeName(app.sourceLanguage))) + "</p>";
                }
                body += prose(about);
                if (!app.tags.empty()) {
                    body += "<ul class=\"store-badges store-tags\">";
                    for (const std::string& tag : app.tags) badge("", tag);
                    body += "</ul>";
                }
                body += "</div>\n";
            }
            if (release) {
                const std::string notes = lines(view.Text(release->notes, app));
                body += "<div><h2>" + Esc(words.Tr("What's new")) + "</h2><p class=\"store-small\">" + Esc(words.Fill("Version {0}", release->version)) +
                        (release->date.empty() ? std::string() : " - " + Esc(words.Date(release->date, true))) + "</p>" + prose(notes.empty() ? words.Tr("No notes for this version.") : notes) + "</div>\n";
                if (options.directDownloads && Free(app)) body += view.Downloads(*release);
            }
            body += "</div><aside class=\"store-panel store-info\"><h3>" + Esc(words("Information")) + "</h3><dl>";
            auto fact = [&](const std::string& name, const std::string& html) { body += "<dt>" + Esc(name) + "</dt><dd>" + html + "</dd>"; };
            if (!app.publisher.empty()) fact(words("Publisher"), view.PublisherLink(app));
            if (release) {
                fact(words("Version"), Esc(release->version));
                if (!release->date.empty()) fact(words.Tr("Updated"), Esc(words.Date(release->date, false)));
            }
            fact(words("Price"), Esc(view.Price(app)));
            if (!Free(app) && app.updates.period == UltraStore::UpdatePeriod::Until && !app.updates.until.empty()) {
                fact(words("Updates"), Esc(words.Fill("Free updates until {0}", words.Date(app.updates.until, false))));
            }
            if (!app.license.empty()) fact(words("Licence"), Esc(app.license));
            fact(words.Tr("Age"), Esc(app.ageRating.empty() ? words.Tr("Everyone") : words.Fill("PEGI {0}", app.ageRating)));
            if (release && !release->depends.empty()) {
                std::string with;
                for (const UltraStore::Dependency& needed : release->depends) with += (with.empty() ? "" : "<br>") + Esc(needed.id + " " + needed.version);
                fact(words.Tr("Installs with"), with);
            }
            fact(words.Tr("Id"), "<code>" + Esc(app.id) + "</code>");
            auto link = [&](const std::string& label, const std::string& href, const std::string& text) {
                if (!href.empty()) fact(label, "<a href=\"" + Esc(href) + "\" rel=\"nofollow noopener\">" + Esc(text) + "</a>");
            };
            link(words("Homepage"), app.homepage, app.homepage);
            link(words("Support"), app.supportUrl, app.supportUrl);
            link(words.Tr("Privacy"), app.privacyUrl, words("Privacy policy"));
            link(words("Source code"), app.sourceUrl, app.sourceUrl);
            body += "</dl>";
            if (const std::string report = view.Market("/apps/" + app.id + "/report/"); !report.empty()) {
                body += "<p class=\"store-small\"><a href=\"" + Esc(report) + "\" rel=\"nofollow noopener\">" + Esc(words("Report a problem")) + "</a></p>";
            }
            body += "</aside></section>\n" + view.Reviews(app);
            // More from the publisher.
            std::vector<const Component*> more;
            for (const Component* other : listed) if (other->publisher == app.publisher && other->id != app.id && more.size() < 4) more.push_back(other);
            if (!more.empty()) body += view.Row(words.Fill("More from {0}", view.Publisher(app)), more, "/publisher/" + app.publisher + "/");
            // The category's other apps, those of other publishers.
            if (!categories.empty()) {
                std::vector<const Component*> similar;
                for (const Component* other : listed) {
                    if (other->id == app.id || other->publisher == app.publisher || similar.size() >= 4) continue;
                    const std::vector<std::string> c = CategoriesOf(*other);
                    if (std::find(c.begin(), c.end(), categories.front()) != c.end()) similar.push_back(other);
                }
                if (!similar.empty()) body += view.Row(words.Tr("Similar apps"), similar, "");
            }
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
