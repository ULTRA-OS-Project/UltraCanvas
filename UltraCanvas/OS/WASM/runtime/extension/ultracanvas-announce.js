// OS/WASM/runtime/extension/ultracanvas-announce.js
// The extension's whole content script. It runs before the page's own
// scripts and only says where the installed UltraCanvas runtime is, with its
// version; the page's loader (ultracanvas-loader.js) loads it from there and
// starts its app. The extension never fetches or runs a site's code itself.
// Configured by runtime/CMakeLists.txt: @UCR_THREADS@ is 1 in the extension
// of the threaded runtime (with libvips), whose apps run on it alone.
document.documentElement.dataset.ultracanvasRuntime = chrome.runtime.getURL("runtime/");
document.documentElement.dataset.ultracanvasRuntimeVersion = chrome.runtime.getManifest().version;
document.documentElement.dataset.ultracanvasRuntimeThreads = "@UCR_THREADS@";
