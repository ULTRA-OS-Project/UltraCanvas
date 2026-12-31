# UltraSite/include/UltraSite/UltraSite.h

- **0.5.0** (2026-11-17) SiteConfig::navigation: the swap navigation (resources/swap.js); AddScript's swapReady; the library's modules start again on the us:page event
- **0.4.0** BuildOptions::precompress (.gz, and .br with Brotli), GzipBytes, BrotliBytes; the preview server (UltraSiteServer.h); Picture (responsive variants); versioned docs
- **0.3.0** a site under a path (its url's): Url(), BasePath(); every address the builder writes carries the path, the link check reads it back; files already in the folder count when nothing is swept (BuildOptions::removeStale off)
- **0.2.0** Phase B: the doc layout (sidebar, table of contents, breadcrumbs, previous/next), AddDocs (a Markdown folder, translations), search, the toc / tabs / copy / search modules, the language switcher, Labels
- **0.1.0** Phase A: routes, page and post layouts, tokens, hashed assets, the core script, behaviour modules, link check, budgets
