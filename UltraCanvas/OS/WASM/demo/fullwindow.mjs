#!/usr/bin/env node
// The demo fills the browser window, end to end: UltraCanvasDemo.html in a
// headless Chromium (OS/WASM/UltraCanvasWASMWindow.h).
//
//   1. The demo's window covers the whole page, with no scrollbars.
//   2. The browser window gets smaller: the demo's window fills it again.
//   3. The documentation button opens a window over the demo's: it has a
//      title bar, fits in the browser window, and leaves the page's title
//      alone.
//   4. The close button on that title bar closes the window.
//
//   node fullwindow.mjs <dir>        (the build directory holding the page)
//
// Environment: SMOKE_CHROME, SMOKE_CHANNEL, SMOKE_PLAYWRIGHT, SMOKE_PORT and
// SMOKE_OUT as for smoke.mjs (screenshots and the console log go to
// SMOKE_OUT/fullwindow*).
//
// Version: 1.0.0
// Last Modified: 2026-12-17
// Author: UltraCanvas Framework
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const dir = process.argv[2];
if (!dir) {
    console.error('usage: node fullwindow.mjs <dir>');
    process.exit(2);
}
const out = process.env.SMOKE_OUT || 'smoke-out';
const port = Number(process.env.SMOKE_PORT || 8767);
fs.mkdirSync(out, { recursive: true });

const { chromium } = await import(process.env.SMOKE_PLAYWRIGHT || 'playwright');

const here = path.dirname(fileURLToPath(import.meta.url));
const server = spawn('python3', [path.join(here, 'serve.py'), String(port)],
    { cwd: dir, stdio: 'ignore' });
const base = `http://127.0.0.1:${port}/`;
for (let i = 0; ; ++i) {
    try { await fetch(base); break; } catch (e) {
        if (i === 50) { console.error('serve.py did not come up on port ' + port); server.kill(); process.exit(2); }
        await new Promise(r => setTimeout(r, 100));
    }
}

const launch = {};
if (process.env.SMOKE_CHROME) launch.executablePath = process.env.SMOKE_CHROME;
else if (process.env.SMOKE_CHANNEL) launch.channel = process.env.SMOKE_CHANNEL;
const browser = await chromium.launch(launch);
const ctx = await browser.newContext({ viewport: { width: 1400, height: 900 } });
const page = await ctx.newPage();

const lines = [];
const failing = /Uncaught|Aborted\(|RuntimeError|unreachable executed|memory access out of bounds|exception thrown and not caught/;
page.on('console', m => lines.push(`[${m.type()}] ${m.text()}`));
page.on('pageerror', e => lines.push(`[pageerror] ${e.message}`));

let failures = 0;
function check(ok, what, detail) {
    if (ok) {
        console.log(`ok   ${what}`);
    } else {
        failures++;
        console.log(`FAIL ${what}${detail ? `\n     ${detail}` : ''}`);
    }
}

// Waits for `probe` (run in the page) to return something truthy.
async function until(probe, arg, ms = 20000) {
    const end = Date.now() + ms;
    for (;;) {
        const value = await page.evaluate(probe, arg);
        if (value || Date.now() > end) return value;
        await page.waitForTimeout(200);
    }
}

// The windows on the page: each canvas with its title bar, if it has one.
const windows = () => page.evaluate(() => [...document.querySelectorAll('canvas[id^="ultracanvas-window-"]')]
    .filter(c => c.style.display !== 'none')
    .map(c => {
        const r = c.getBoundingClientRect();
        const bar = document.getElementById(c.id + '-titlebar');
        const b = bar && bar.style.display !== 'none' ? bar.getBoundingClientRect() : null;
        return { id: c.id, x: r.left, y: r.top, w: r.width, h: r.height,
                 bar: b ? { x: b.left, y: b.top, w: b.width, h: b.height } : null };
    }));
const viewport = () => page.evaluate(() => ({
    w: innerWidth, h: innerHeight,
    scrolls: document.documentElement.scrollWidth > innerWidth || document.documentElement.scrollHeight > innerHeight,
    title: document.title }));
const describe = (ws, vp) => ws.map(w => `${w.id} ${w.x},${w.y} ${w.w}x${w.h}${w.bar ? ' +bar' : ''}`)
    .join(' | ') + ` in ${vp.w}x${vp.h}`;

// The demo's own window: the one without a title bar, covering the page.
async function fillsPage(label) {
    // A resize reaches the window on its next frame.
    await until(() => {
        const c = document.getElementById('ultracanvas-window-1');
        return c && Math.round(parseFloat(c.style.width)) === innerWidth &&
               Math.round(parseFloat(c.style.height)) === innerHeight;
    }, null, 10000);
    const ws = await windows();
    const vp = await viewport();
    const own = ws.find(w => !w.bar);
    check(own && own.x === 0 && own.y === 0 && own.w === vp.w && own.h === vp.h && !vp.scrolls,
          label, describe(ws, vp) + (vp.scrolls ? ', the page scrolls' : ''));
    return vp;
}

try {
    await page.goto(base + 'UltraCanvasDemo.html?about=0', { waitUntil: 'load', timeout: 120000 });
    const started = await until(() => !!document.getElementById('ultracanvas-window-1') &&
        document.getElementById('ultracanvas-window-1').style.display !== 'none', null, 120000);
    check(started, 'the demo starts');
    await page.waitForTimeout(3000);
    const first = await fillsPage('the demo\'s window fills the browser window');
    await page.screenshot({ path: path.join(out, 'fullwindow-1400.png') });

    await page.setViewportSize({ width: 1000, height: 650 });
    await fillsPage('and fills it again once it is made smaller');
    await page.screenshot({ path: path.join(out, 'fullwindow-1000.png') });

    // The documentation button: the first of the icons at the right end of
    // the demo's header.
    await page.mouse.click(1000 - 52, 18);
    const opened = await until(() => [...document.querySelectorAll('[id$="-titlebar"]')]
        .find(b => b.style.display !== 'none' && b.querySelector('.uc-titlebar-close')), null, 20000);
    await page.waitForTimeout(1500);
    const ws = await windows();
    const vp = await viewport();
    const docs = ws.find(w => w.bar);
    check(opened && docs, 'the documentation opens in a window with a title bar', describe(ws, vp));
    if (docs) {
        check(docs.bar.y >= 0 && docs.x >= 0 && docs.x + docs.w <= vp.w && docs.y + docs.h <= vp.h,
              'that window fits in the browser window', describe(ws, vp));
        check(vp.title === first.title, 'and leaves the page\'s title alone',
              `"${vp.title}", was "${first.title}"`);
        await page.screenshot({ path: path.join(out, 'fullwindow-docs.png') });

        const close = await page.evaluate(id => {
            const r = document.getElementById(id + '-titlebar').querySelector('.uc-titlebar-close').getBoundingClientRect();
            return { x: r.left + r.width / 2, y: r.top + r.height / 2 };
        }, docs.id);
        await page.mouse.click(close.x, close.y);
        const closed = await until(id => {
            const c = document.getElementById(id);
            return !c || c.style.display === 'none';
        }, docs.id, 10000);
        check(closed, 'its close button closes it', describe(await windows(), await viewport()));
        await page.screenshot({ path: path.join(out, 'fullwindow-closed.png') });
    }
} catch (e) {
    check(false, 'the page runs', e.message.split('\n')[0]);
}

fs.writeFileSync(path.join(out, 'fullwindow.log'), lines.join('\n') + '\n');
const bad = lines.filter(l => failing.test(l));
check(bad.length === 0, 'the console stays clean', bad.slice(0, 5).join('\n     '));

await browser.close();
server.kill();
if (failures) {
    console.log(`fullwindow: ${failures} check(s) failed; screenshots and the console in ${out}/`);
    process.exit(1);
}
console.log('fullwindow: all checks passed');
