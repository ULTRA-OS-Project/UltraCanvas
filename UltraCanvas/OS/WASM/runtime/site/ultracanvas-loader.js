// OS/WASM/runtime/site/ultracanvas-loader.js
// Runs an UltraCanvas app - a WebAssembly side module built with
// ultracanvas_wasm_app() - in an ordinary browser page. A site serves this
// script and its app, and - unless it relies on the extension alone - the
// runtime:
//
//   <script src="ultracanvas-loader.js" data-app="hello-app.wasm" data-runtime="runtime/"
//           data-runtime-version="0.9.523"></script>
//
// data-app              the app, relative to the page
// data-files            the app's file package, when it has one
//                       (ultracanvas_wasm_app FILES): <name>.json lists the
//                       files and <name>.data holds them, as Emscripten's
//                       file_packager writes them with --separate-metadata.
//                       They are written into the virtual file system
//                       before the app starts
// data-runtime          where the site keeps ultracanvas-runtime.{js,wasm,data};
//                       left out, the page needs the UltraCanvas extension
// data-runtime-version  the runtime version the app was built against. An
//                       installed extension of another version is passed
//                       over for the site's copy (an app is bound to the
//                       runtime it was built with); without the attribute
//                       any installed version is taken
// data-runtime-threads  "1" for an app built for the threaded runtime, the
//                       one with libvips (ULTRACANVAS_WASM_THREADS): it runs
//                       on that runtime alone, an extension's included, and
//                       only in a cross-origin-isolated page - the site
//                       sends Cross-Origin-Opener-Policy: same-origin and
//                       Cross-Origin-Embedder-Policy: require-corp
// data-status           the id of an element that shows progress (default
//                       "ultracanvas-status")
//
// The runtime runs in this page, under its origin. The page's <html>
// element tells a test what happened: data-ultracanvas-runtime-source
// ("extension" or "site") and data-ultracanvas-state ("running" or "failed").
//
// Version: 0.3.0 - data-runtime-threads: an app for the threaded runtime (libvips)
// Version: 0.2.0 - data-files: the app's file package
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
(function () {
    "use strict";
    const script = document.currentScript;
    const root = document.documentElement;
    const statusId = script.dataset.status || "ultracanvas-status";
    const status = (text) => {
        const element = document.getElementById(statusId);
        if (element) element.textContent = text;
        console.log("[UltraCanvas loader] " + text);
    };
    const fail = (text) => {
        root.dataset.ultracanvasState = "failed";
        status(text);
    };

    if (!script.dataset.app) {
        fail("ultracanvas-loader.js needs a data-app attribute naming the app");
        return;
    }
    const app = new URL(script.dataset.app, document.baseURI).href;
    // Threads share the page's memory between workers, which a browser
    // allows a cross-origin-isolated page alone.
    const threads = script.dataset.runtimeThreads === "1";
    if (threads && !self.crossOriginIsolated) {
        fail("This app needs a cross-origin-isolated page: the site sends Cross-Origin-Opener-Policy: same-origin "
             + "and Cross-Origin-Embedder-Policy: require-corp.");
        return;
    }
    const kind = (threaded) => threaded ? "the threaded UltraCanvas runtime" : "the single-threaded UltraCanvas runtime";
    const wanted = script.dataset.runtimeVersion || "";
    const installedVersion = root.dataset.ultracanvasRuntimeVersion || "";
    const installedThreads = root.dataset.ultracanvasRuntimeThreads === "1";
    const installed = root.dataset.ultracanvasRuntime && (!wanted || wanted === installedVersion)
        && installedThreads === threads ? root.dataset.ultracanvasRuntime : "";
    const hosted = script.dataset.runtime ? new URL(script.dataset.runtime, document.baseURI).href : "";
    const base = installed || hosted;
    if (!base) {
        fail(!root.dataset.ultracanvasRuntime
            ? "This page runs an UltraCanvas app, which needs the UltraCanvas browser extension. Install it and reload the page."
            : installedThreads !== threads
            ? "This app needs " + kind(threads) + "; the extension has " + kind(installedThreads) + "."
            : "This app needs UltraCanvas " + wanted + "; the extension has " + installedVersion + ".");
        return;
    }
    root.dataset.ultracanvasRuntimeSource = installed ? "extension" : "site";
    status("Loading " + app + " with the UltraCanvas runtime from the " + root.dataset.ultracanvasRuntimeSource);

    // The app and its files download while the runtime starts.
    const download = (url, as) => fetch(url).then((response) => {
        if (!response.ok) throw new Error(url + " answered " + response.status);
        return as === "json" ? response.json() : response.arrayBuffer();
    });
    const appBytes = download(app);
    const files = script.dataset.files ? new URL(script.dataset.files, document.baseURI).href : "";
    const appFiles = files
        ? Promise.all([download(files + ".json", "json"), download(files + ".data")])
        : Promise.resolve(null);

    // The package's files where the app reads them: { files: [{ filename,
    // start, end }] } over the bytes of the .data.
    const writeFiles = ([list, data]) => {
        for (const file of list.files || []) {
            const cut = file.filename.lastIndexOf("/");
            if (cut > 0) Module.FS.mkdirTree(file.filename.slice(0, cut));
            Module.FS.writeFile(file.filename, new Uint8Array(data, file.start, file.end - file.start));
        }
        return (list.files || []).length;
    };

    window.Module = {
        locateFile: (path) => base + path,
        onUltraCanvasRuntimeReady: () => {
            Promise.all([appBytes, appFiles]).then(([buffer, packaged]) => {
                if (packaged) status("Wrote the app's " + writeFiles(packaged) + " files");
                try { Module.FS.mkdir("/app"); } catch (e) { /* there already */ }
                Module.FS.writeFile("/app/app.wasm", new Uint8Array(buffer));
                const path = Module.stringToNewUTF8("/app/app.wasm");
                try {
                    Module._uc_runtime_start_app(path);
                } catch (e) {
                    // The app's Run() started the browser's main loop: Emscripten
                    // leaves the call this way, and the app keeps running.
                    if (e !== "unwind") throw e;
                }
            }).catch((e) => fail("Cannot start the app: " + (e && e.message ? e.message : e)));
        },
        onUltraCanvasAppStarting: () => {
            root.dataset.ultracanvasState = "running";
            status("Running " + app);
        },
        onUltraCanvasAppFailed: (message) => fail(message),
    };

    const tag = document.createElement("script");
    tag.src = base + "ultracanvas-runtime.js";
    tag.onerror = () => fail("Cannot load the UltraCanvas runtime from " + base);
    document.head.appendChild(tag);
})();
