#!/usr/bin/env node
// OS/WASM/runtime/test/runtime-test.mjs
// End-to-end test of the UltraCanvas runtime in Chromium
// (Docs/UltraCanvas/UltraCanvasWasmRuntime.md): the sample C++ app
// hello-app.wasm, a side module, on the sample site, three ways.
//
//   1. No extension, the site with the runtime (index.html): the runtime
//      comes from the site; the app's button, checkbox and its own element
//      answer real clicks.
//   2. No extension, the site without the runtime (extension-only.html):
//      the page says the extension is needed.
//   3. The extension installed: both pages take the runtime from it, the
//      app answers clicks, and the site sends only the page, the loader and
//      the app.
//   4. The applications on the runtime (UCR_APPS), where the site has them:
//      UltraPaint.html and ArtCreator.html load their side module and file
//      package on the runtime from the site, and present a frame with a
//      clean console. What each sent of its own is listed, apart from the
//      runtime a visitor with the extension already has. Each window
//      fills the browser window, and fills it again once that is resized.
//      UltraPaint saves a new picture: a PNG on the threaded runtime, which
//      libvips writes on its worker threads, after the PNG settings with
//      their preview (centred on the page, answered with Enter); its own
//      .ucd on the single-threaded one.
//
// A threaded build (the pages' data-runtime-threads="1", the runtime with
// libvips) is served with the cross-origin isolation headers it needs, and
// one page without them, which says so.
//
//   node runtime-test.mjs <build dir of UltraCanvas/OS/WASM/runtime>
//
// The app prints a line for each event ("[hello-app] clicked 1"), and its
// controls sit at fixed positions, so the test clicks there and waits for
// the line.
//
// Environment:
//   UCR_OUT         screenshots and logs (default: ucr-test-out)
//   UCR_CHROME      a Chrome / Chromium binary (default: Playwright's Chromium)
//   UCR_PLAYWRIGHT  the playwright package when not resolvable from here
//   UCR_TIMEOUT     ms to wait for the app to start (default 120000)
//
// Version: 0.5.0 - 4: UltraPaint's PNG settings, which open once the file has its name: centred on
//                  the page, and Enter saves
// Version: 0.4.0 - 4: the applications' windows fill the browser window and follow it; UltraPaint's
//                  new picture by Ctrl+N and its dialog's place from the window's centre
// Version: 0.3.0 - the threaded runtime: served isolated, and UltraPaint saves a PNG through libvips
// Version: 0.2.0 - 4: UltraPaint and ArtCreator on the runtime
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
import fs from 'node:fs';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';

const buildDir = process.argv[2];
if (!buildDir) {
    console.error('usage: node runtime-test.mjs <build dir>');
    process.exit(2);
}
const site = path.resolve(buildDir, 'site');
const extension = path.resolve(buildDir, 'ultracanvas-extension');
const out = process.env.UCR_OUT || 'ucr-test-out';
const startTimeout = Number(process.env.UCR_TIMEOUT || 120000);
fs.mkdirSync(out, { recursive: true });
const { chromium } = await import(process.env.UCR_PLAYWRIGHT || 'playwright');

// The pages say whether their apps are built for the threaded runtime.
const threaded = /data-runtime-threads="1"/.test(fs.readFileSync(path.join(site, 'index.html'), 'utf8'));
console.log(`     ${threaded ? 'the threaded runtime, with libvips: served cross-origin isolated'
                             : 'the single-threaded runtime'}`);

// ===== A static server that counts what it sends =====
// A threaded build's pages need cross-origin isolation, which these two
// headers give - except for a request with ?plain, a host without them.
const types = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm',
                '.data': 'application/octet-stream', '.json': 'application/json' };
const isolation = { 'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp' };
let served = [];
const server = http.createServer((req, res) => {
    const url = new URL(req.url, 'http://x');
    const file = path.join(site, decodeURIComponent(url.pathname));
    if (!file.startsWith(site) || !fs.existsSync(file) || fs.statSync(file).isDirectory()) {
        res.writeHead(404);
        res.end();
        return;
    }
    const body = fs.readFileSync(file);
    served.push({ path: path.relative(site, file), bytes: body.length });
    res.writeHead(200, { 'Content-Type': types[path.extname(file)] || 'application/octet-stream',
                         ...(threaded && !url.searchParams.has('plain') ? isolation : {}) });
    res.end(body);
});
await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
const base = `http://127.0.0.1:${server.address().port}/`;

let failures = 0;
const check = (ok, what) => {
    console.log(`${ok ? 'ok  ' : 'FAIL'} ${what}`);
    if (!ok) ++failures;
};
const failing = /Uncaught|Aborted\(|RuntimeError|unreachable executed|memory access out of bounds|undefined symbol/;

function watch(page, name) {
    const lines = [];
    page.on('console', (m) => lines.push(m.text()));
    page.on('pageerror', (e) => lines.push(`[pageerror] ${e.message}`));
    return {
        lines,
        async waitFor(text, ms = 15000) {
            const until = Date.now() + ms;
            while (Date.now() < until) {
                if (lines.some((l) => l.includes(text))) return true;
                await page.waitForTimeout(100);
            }
            return false;
        },
        done() {
            fs.writeFileSync(path.join(out, name + '.log'), lines.join('\n') + '\n');
            const bad = lines.filter((l) => failing.test(l));
            check(bad.length === 0, `${name}: no errors in the console` + (bad.length ? ` (${bad[0]})` : ''));
        },
    };
}

async function waitState(page) {
    await page.waitForFunction(() => document.documentElement.dataset.ultracanvasState, null, { timeout: startTimeout });
    return page.evaluate(() => ({
        state: document.documentElement.dataset.ultracanvasState,
        source: document.documentElement.dataset.ultracanvasRuntimeSource,
        status: (document.getElementById('ultracanvas-status') || {}).textContent,
    }));
}

// A click at the app's own window coordinates.
async function clickAt(page, x, y) {
    const canvas = await page.evaluate(() => {
        const r = document.querySelector('canvas').getBoundingClientRect();
        return { x: r.left, y: r.top };
    });
    await page.mouse.click(canvas.x + x, canvas.y + y);
}

// The sample app's controls (examples/hello-app.cpp).
async function exercise(page, log, label) {
    check(await log.waitFor('[hello-app] started', startTimeout), `${label}: the app's main() ran`);
    check(log.lines.some((l) => l.includes('[hello-app] caught an exception thrown in the runtime')),
          `${label}: an exception thrown in the runtime was caught in the app`);
    await page.waitForTimeout(500);
    await clickAt(page, 120, 110);
    check(await log.waitFor('[hello-app] clicked 1'), `${label}: the button's onClick reached the app`);
    await clickAt(page, 30, 164);
    check(await log.waitFor('[hello-app] ticked 1'), `${label}: the checkbox's onStateChanged reached the app`);
    await clickAt(page, 60, 270);
    check(await log.waitFor('[hello-app] dot green'), `${label}: the app's own element drew and took the click`);
}

const kib = (bytes) => (bytes / 1024).toFixed(1) + ' KiB';
const total = (list) => list.reduce((sum, r) => sum + r.bytes, 0);
const launch = { headless: true };
if (process.env.UCR_CHROME) launch.executablePath = process.env.UCR_CHROME;

// ===== 1. No extension, the runtime from the site =====
{
    const browser = await chromium.launch(launch);
    const page = await browser.newPage({ viewport: { width: 900, height: 600 } });
    const log = watch(page, '1-site');
    served = [];
    await page.goto(base + 'index.html');
    const s = await waitState(page);
    check(s.state === 'running', `site: the app runs (${s.status})`);
    check(s.source === 'site', `site: the runtime came from the site (${s.source})`);
    await exercise(page, log, 'site');
    await page.screenshot({ path: path.join(out, '1-site.png') });
    log.done();
    await browser.close();
    console.log(`     the site sent ${kib(total(served))}:`);
    for (const r of served) console.log(`       ${r.path.padEnd(34)} ${kib(r.bytes)}`);
}

// ===== 1b. The threaded runtime, on a page that is not isolated =====
if (threaded) {
    const browser = await chromium.launch(launch);
    const page = await browser.newPage();
    const log = watch(page, '1b-not-isolated');
    await page.goto(base + 'index.html?plain');
    const s = await waitState(page);
    check(s.state === 'failed' && /cross-origin-isolated/.test(s.status),
          `threaded, a page without the isolation headers: it says what it needs (${s.status})`);
    log.done();
    await browser.close();
}

// ===== 2. No extension, no runtime on the site =====
{
    const browser = await chromium.launch(launch);
    const page = await browser.newPage();
    const log = watch(page, '2-no-extension');
    await page.goto(base + 'extension-only.html');
    const s = await waitState(page);
    check(s.state === 'failed' && /extension/.test(s.status), `no extension: the page asks for it (${s.status})`);
    log.done();
    await browser.close();
}

// ===== 3. The extension installed =====
{
    const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'ucr-profile-'));
    // The full Chromium, not Playwright's headless shell, which has no extensions.
    const context = await chromium.launchPersistentContext(profile, {
        ...launch,
        ...(launch.executablePath ? {} : { channel: 'chromium' }),
        viewport: { width: 900, height: 600 },
        args: [`--disable-extensions-except=${extension}`, `--load-extension=${extension}`],
    });
    for (const pageName of ['extension-only.html', 'index.html']) {
        const page = await context.newPage();
        const name = '3-extension-' + pageName.replace('.html', '');
        const log = watch(page, name);
        served = [];
        await page.goto(base + pageName);
        const s = await waitState(page);
        check(s.state === 'running', `extension, ${pageName}: the app runs (${s.status})`);
        check(s.source === 'extension', `extension, ${pageName}: the runtime came from the extension (${s.source})`);
        await exercise(page, log, `extension, ${pageName}`);
        const visit = served.slice();
        check(!visit.some((r) => r.path.startsWith('runtime')), `extension, ${pageName}: the site sent no runtime`);
        console.log(`     the site sent ${kib(total(visit))}: ${visit.map((r) => r.path).join(', ')}`);
        await page.screenshot({ path: path.join(out, name + '.png') });
        log.done();
        await page.close();
    }
    await context.close();
    fs.rmSync(profile, { recursive: true, force: true });
}

// Where the window over the app's own is on the page, once there is one and
// it has the size it keeps: it is fitted to its content as it opens.
async function dialogBox(page) {
    const measure = () => page.evaluate(() => {
        const shown = [...document.querySelectorAll('canvas')].filter((c) => c.offsetWidth > 0);
        if (shown.length < 2) return null;
        const r = shown[shown.length - 1].getBoundingClientRect();
        return { x: r.left, y: r.top, width: r.width, height: r.height };
    });
    let last = null;
    for (const until = Date.now() + 15000; Date.now() < until;) {
        await page.waitForTimeout(500);
        const now = await measure();
        if (now && last && JSON.stringify(now) === JSON.stringify(last)) return now;
        last = now;
    }
    return last;
}

// UltraPaint: a new picture, a stroke on it, and Save, which asks the name
// (the browser's prompt) and downloads the file. The runtime decides the
// type proposed: PNG where libvips writes it (the threaded runtime), the
// picture's own .ucd where nothing else is written. A PNG has settings: their
// window opens once the name is given, and the file is written on its OK.
async function savePicture(page, name) {
    // The window fills the page, so where its start page puts a button
    // depends on the page's size; New by its shortcut does not, and the
    // size dialog is centred on the window, its Create at a fixed place
    // from the middle.
    const view = page.viewportSize();
    await page.mouse.click(view.width / 2, view.height - 10);   // the status bar: the window has the keys
    await page.keyboard.press('Control+n');
    await page.waitForTimeout(1500);
    await page.mouse.click(view.width / 2 + 122, view.height / 2 + 40);   // the new image's size: Create
    await page.waitForTimeout(1500);
    await page.mouse.move(400, 300);
    await page.mouse.down();
    await page.mouse.move(600, 450, { steps: 10 });
    await page.mouse.up();
    let proposed = '';
    page.once('dialog', async (d) => { proposed = d.defaultValue(); await d.accept(d.defaultValue()); });
    const download = page.waitForEvent('download', { timeout: 30000 }).catch(() => null);
    await page.keyboard.press('Control+s');
    if (threaded) {
        const settings = await dialogBox(page);
        await page.screenshot({ path: path.join(out, name + '-settings.png') });
        check(settings, 'UltraPaint: the PNG settings open once the file has its name');
        check(settings && Math.abs(settings.x + settings.width / 2 - view.width / 2) <= 2
                  && Math.abs(settings.y + settings.height / 2 - view.height / 2) <= 2,
              'UltraPaint: they are centred on the page'
              + ` (${settings ? `${settings.x},${settings.y} ${settings.width}x${settings.height}` : 'no window'}`
              + ` in ${view.width}x${view.height})`);
        await page.keyboard.press('Enter');
    }
    const file = await download;
    const bytes = file ? fs.readFileSync(await file.path()) : Buffer.alloc(0);
    const wanted = threaded ? { name: 'untitled.png', magic: '89504e47' } : { name: 'untitled.ucd' };
    check(proposed === wanted.name, `UltraPaint: Save proposes ${wanted.name} (${proposed || 'no prompt'})`);
    check(file && file.suggestedFilename() === wanted.name && bytes.length > 0
              && (!wanted.magic || bytes.subarray(0, 4).toString('hex') === wanted.magic),
          `UltraPaint: the picture downloads as ${wanted.name}` + (threaded ? ', a PNG libvips wrote' : '')
          + ` (${file ? `${file.suggestedFilename()}, ${bytes.length} bytes` : 'no download'})`);
    await page.screenshot({ path: path.join(out, name + '-saved.png') });
}

// Whether the app's window fills the browser window: its canvas at the
// page's corner, as large as the viewport.
async function fillsPage(page) {
    return page.evaluate(() => {
        const c = document.querySelector('canvas');
        if (!c) return 'no canvas';
        const r = c.getBoundingClientRect();
        const box = `${r.left},${r.top} ${r.width}x${r.height} in ${innerWidth}x${innerHeight}`;
        return r.left === 0 && r.top === 0 && r.width === innerWidth && r.height === innerHeight ? '' : box;
    });
}

// ===== 4. The applications on the runtime =====
for (const app of ['UltraPaint', 'ArtCreator']) {
    if (!fs.existsSync(path.join(site, app + '.html'))) {
        console.log(`     (no ${app}.html on the site: built without UCR_APPS)`);
        continue;
    }
    const browser = await chromium.launch(launch);
    const page = await browser.newPage({ viewport: { width: 1400, height: 900 } });
    const name = '4-' + app;
    const log = watch(page, name);
    served = [];
    await page.goto(base + app + '.html');
    const s = await waitState(page);
    check(s.state === 'running', `${app}: the app runs (${s.status})`);
    check(await log.waitFor('first frame presented', startTimeout), `${app}: the window presented a frame`);
    await page.waitForTimeout(3000);   // the panels' icons, the status bar
    await page.screenshot({ path: path.join(out, name + '.png') });
    let off = await fillsPage(page);
    check(!off, `${app}: the window fills the browser window` + (off ? ` (${off})` : ''));
    if (app === 'UltraPaint') await savePicture(page, name);
    await page.setViewportSize({ width: 1100, height: 700 });
    await page.waitForTimeout(2000);
    off = await fillsPage(page);
    check(!off, `${app}: and fills it again once it is resized` + (off ? ` (${off})` : ''));
    await page.screenshot({ path: path.join(out, name + '-resized.png') });
    log.done();
    await browser.close();
    const own = served.filter((r) => !r.path.startsWith('runtime'));
    console.log(`     ${app} sent ${kib(total(own))} of its own (the runtime is ${kib(total(served) - total(own))} more without the extension):`);
    for (const r of own) console.log(`       ${r.path.padEnd(34)} ${kib(r.bytes)}`);
}

server.close();
console.log(failures ? `${failures} check(s) failed` : 'all checks passed');
process.exit(failures ? 1 : 0);
