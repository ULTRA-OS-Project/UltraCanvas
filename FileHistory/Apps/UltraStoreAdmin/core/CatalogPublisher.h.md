# Apps/UltraStoreAdmin/core/CatalogPublisher.h

- **0.6.0** the pictures published as WebP and AVIF alone: `icon` and `screenshots` name the largest WebP variant, the original is not copied; variants from before (no heights) written again (RefreshMediaVariants)
- **0.5.0** web.output: the web store as HTML + JavaScript (WebStoreHtml.h) or WebAssembly
- **0.4.0** the web store's site (WebSite.h) when web.site_dir is set: the pages, the module, the runtime under its hash
- **0.3.2** a join page per partner, join/<affiliate>/index.html, behind the join QR code; a closed or no-longer-valid page replaces the page of a partner or code switched off or removed (the database remembers every page ever published), since the uploader never deletes
- **0.3.1** a code's landing page is go/<CODE>/index.html, so the QR link <base>/go/<CODE> serves it as it is
- **0.3.0** the codes in the catalog, their landing pages under go/
- **0.2.0** trusted_keys from the active keys
- **0.1.0**
