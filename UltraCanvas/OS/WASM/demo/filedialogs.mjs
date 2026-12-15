#!/usr/bin/env node
// The file dialogs in a browser, end to end: wasm-filedialogs.html in a
// headless Chromium, driven through UltraCanvasFileLoader's Open and Save
// (OS/WASM/UltraCanvasWASMFileLoader.h).
//
//   1. Save: the browser's prompt suggests "notes.txt"; the answer "test"
//      must come back as a download named test.txt holding what the page
//      wrote.
//   2. Save, then Cancel at the prompt: no download, "cancelled Save".
//   3. Open: the file chooser gets that download back; the page reads the
//      copy and writes it again with a line added, which must come back as
//      a second download of test.txt holding both lines.
//
//   node filedialogs.mjs <dir>        (the build directory holding the page)
//
// Environment: SMOKE_CHROME, SMOKE_CHANNEL, SMOKE_PLAYWRIGHT, SMOKE_PORT and
// SMOKE_OUT as for smoke.mjs (screenshots and the console log go to
// SMOKE_OUT/filedialogs.*).
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const dir = process.argv[2];
if (!dir) {
    console.error('usage: node filedialogs.mjs <dir>');
    process.exit(2);
}
const out = process.env.SMOKE_OUT || 'smoke-out';
const port = Number(process.env.SMOKE_PORT || 8766);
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
const ctx = await browser.newContext({ viewport: { width: 800, height: 500 }, acceptDownloads: true });
const page = await ctx.newPage();

const lines = [];
const failing = /Uncaught|Aborted\(|RuntimeError|unreachable executed|memory access out of bounds|exception thrown and not caught/;
const waiters = [];
page.on('console', m => {
    const text = m.text();
    lines.push(`[${m.type()}] ${text}`);
    for (const w of waiters.slice()) {
        if (w.re.test(text)) { waiters.splice(waiters.indexOf(w), 1); w.resolve(text); }
    }
});
page.on('pageerror', e => lines.push(`[pageerror] ${e.message}`));

function consoleLine(re, ms = 20000) {
    return new Promise((resolve, reject) => {
        const w = { re, resolve };
        waiters.push(w);
        setTimeout(() => {
            const i = waiters.indexOf(w);
            if (i >= 0) { waiters.splice(i, 1); reject(new Error(`no console line ${re} within ${ms} ms`)); }
        }, ms);
    });
}

async function downloadText(download) {
    const file = await download.path();
    return { name: download.suggestedFilename(), text: fs.readFileSync(file, 'utf8') };
}

const problems = [];
function expect(what, ok, detail) {
    console.log(`${ok ? 'ok  ' : 'FAIL'} ${what}${detail ? '  ' + detail : ''}`);
    if (!ok) problems.push(what);
}

// The page's window canvas; the buttons sit at fixed places in it.
const canvas = page.locator('canvas[id^="ultracanvas-window-"]').first();
const SAVE = { x: 100, y: 50 };
const OPEN = { x: 100, y: 130 };

try {
    const framed = consoleLine(/first frame presented/, 120000);
    framed.catch(() => {});
    await page.goto(base + 'wasm-filedialogs.html', { waitUntil: 'load', timeout: 120000 });
    await framed;
    await page.waitForTimeout(500);

    // 1. Save under a typed name.
    let prompt = null;
    page.once('dialog', async d => { prompt = d.defaultValue(); await d.accept('test'); });
    // Every wait is armed before the click: the prompt answers inside it,
    // and the page's line can come before the click returns.
    const saved = page.waitForEvent('download', { timeout: 20000 });
    const savedWait = consoleLine(/filedialogs: (saved|cancelled|could not)/);
    await canvas.click({ position: SAVE });
    const savedLine = await savedWait;
    expect('Save: the prompt suggests notes.txt', prompt === 'notes.txt', `suggested "${prompt}"`);
    expect('Save: the dialog answers a path', /saved \/tmp\/downloads\/\d+\/test\.txt$/.test(savedLine), savedLine);
    const first = await downloadText(await saved);
    expect('Save: downloaded as test.txt', first.name === 'test.txt', first.name);
    expect('Save: the download holds what was written',
        first.text === 'Written by the file dialogs page.\n', JSON.stringify(first.text));

    // 2. Cancel at the prompt: nothing downloads.
    page.once('dialog', d => d.dismiss());
    let stray = null;
    const onStray = d => { stray = d.suggestedFilename(); };
    page.on('download', onStray);
    const cancelWait = consoleLine(/filedialogs: (cancelled|saved)/);
    await canvas.click({ position: SAVE });
    const cancelLine = await cancelWait;
    expect('Save, Cancel: the dialog answers Cancel', /cancelled Save/.test(cancelLine), cancelLine);
    await page.waitForTimeout(1500);   // three looks of the watch
    page.off('download', onStray);
    expect('Save, Cancel: no download', stray === null, stray ? `downloaded ${stray}` : '');

    // 3. Open the download, and the page's write back to it downloads again.
    const local = path.join(out, 'filedialogs-test.txt');
    fs.writeFileSync(local, first.text);
    const chooser = page.waitForEvent('filechooser', { timeout: 20000 });
    await canvas.click({ position: OPEN });
    const fc = await chooser;
    expect('Open: the picker offers .txt', (await fc.element().getAttribute('accept')) === '.txt',
        await fc.element().getAttribute('accept'));
    const again = page.waitForEvent('download', { timeout: 20000 });
    const openedWait = consoleLine(/filedialogs: (opened|cancelled Open)/);
    await fc.setFiles({ name: 'test.txt', mimeType: 'text/plain', buffer: Buffer.from(first.text) });
    const openedLine = await openedWait;
    expect('Open: the picked copy is read', /opened \/tmp\/picked\/\d+\/test\.txt 34 bytes$/.test(openedLine), openedLine);
    const second = await downloadText(await again);
    expect('Open, write back: downloaded again as test.txt', second.name === 'test.txt', second.name);
    expect('Open, write back: the download holds the new contents',
        second.text === 'Written by the file dialogs page.\nOpened and saved again.\n', JSON.stringify(second.text));
} catch (e) {
    problems.push(e.message.split('\n')[0]);
    console.log(`FAIL ${e.message.split('\n')[0]}`);
}

await page.screenshot({ path: path.join(out, 'filedialogs.png') }).catch(() => {});
fs.writeFileSync(path.join(out, 'filedialogs.log'), lines.join('\n') + '\n');
const bad = lines.filter(l => failing.test(l));
for (const l of bad.slice(0, 10)) { problems.push(l); console.log(`FAIL console: ${l.slice(0, 300)}`); }

await browser.close();
server.kill();
if (problems.length) {
    console.log(`filedialogs: ${problems.length} problem(s); the console is in ${out}/filedialogs.log`);
    for (const l of lines.slice(-20)) console.log(`       ${l.slice(0, 300)}`);
    process.exit(1);
}
console.log('filedialogs: Open and Save work in the browser');
