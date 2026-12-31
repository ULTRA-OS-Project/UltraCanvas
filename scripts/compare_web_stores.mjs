#!/usr/bin/env node
// scripts/compare_web_stores.mjs
// Two builds of the web store measured the same way, in Chromium: the
// portal's pages (Django) and the UltraSite store built from its catalog
// (`ultrastoreadmin web-site`). For each pair of pages, on a phone with a
// slow connection and on a desktop: the requests and bytes of a first and of
// a second visit, when the first content and the largest are there, how much
// moves about, and how long a click takes to show the next page. Then what
// each does without script, in a dark system, and in its answers' headers.
//
//   node scripts/compare_web_stores.mjs <portal address> <UltraSite address> [options]
//   node scripts/compare_web_stores.mjs https://store.ultraos.eu https://store.ultraos.eu/ultrasite
//
// Each figure is the median of the runs. The sites take turns, so that a slow
// moment on the line does not fall on one of them only. It loads pages the
// way a visitor does, one at a time: it is no load test.
//
//   --app <id>        the app whose page is measured (default: the first one the portal's page of all apps links to)
//   --category <id>   the category (default: the first one the portal's start page links to)
//   --runs <n>        3
//   --devices <list>  phone,desktop
//   --json <file>     every figure, beside the table on stdout
//   --map <host>=<address:port>   answer for a host locally, as `curl --connect-to` does: a copy of
//                     the store behind its own nginx, before anything is on the server
//   --cert <file>     that copy's own certificate (PEM), trusted for this run. It has to be: over a certificate
//                     that is merely let through, Chromium keeps nothing, and a second visit looks like a first
//
// Environment: CWS_CHROME, a Chrome / Chromium binary (default: Playwright's
// Chromium); CWS_PLAYWRIGHT, the playwright package when not resolvable from
// here; HTTPS_PROXY.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
import { createHash, X509Certificate } from 'node:crypto';
import fs from 'node:fs';
import { createRequire } from 'node:module';

const args = process.argv.slice(2);
const options = {};
const sites = [];
for (let i = 0; i < args.length; i++) {
    if (args[i].startsWith('--')) options[args[i].slice(2)] = args[++i];
    else sites.push(args[i].replace(/\/+$/, ''));
}
if (sites.length !== 2) {
    console.error('usage: node compare_web_stores.mjs <portal address> <UltraSite address> [--app id] [--category id] [--runs n] [--devices phone,desktop] [--json file] [--map host=address:port] [--cert file]');
    process.exit(2);
}
const runs = Math.max(1, Number(options.runs || 3));
const require = createRequire(import.meta.url);
const { chromium } = require(process.env.CWS_PLAYWRIGHT || 'playwright');

// The phone's line and processor are Lighthouse's "slow 4G" and its 4x.
const devices = {
    phone: { viewport: { width: 390, height: 844 }, scale: 2, mobile: true, latency: 150, down: 1.6e6, up: 0.75e6, cpu: 4 },
    desktop: { viewport: { width: 1280, height: 900 }, scale: 1, mobile: false, latency: 40, down: 10e6, up: 10e6, cpu: 1 },
};
const names = ['Django', 'UltraSite'];
const median = values => {
    const sorted = values.filter(v => v !== null && v !== undefined).sort((a, b) => a - b);
    return sorted.length ? sorted[Math.floor((sorted.length - 1) / 2)] : null;
};

const launch = { args: [] };
if (process.env.CWS_CHROME) launch.executablePath = process.env.CWS_CHROME;
// A mapped host is this machine's: past a proxy, which would ask the real one.
const [mappedHost, mappedTo] = (options.map || '').split('=');
if (options.map) launch.args.push(`--host-resolver-rules=MAP ${mappedHost}:443 ${mappedTo}`);
if (options.cert) {
    const key = new X509Certificate(fs.readFileSync(options.cert)).publicKey.export({ type: 'spki', format: 'der' });
    launch.args.push(`--ignore-certificate-errors-spki-list=${createHash('sha256').update(key).digest('base64')}`);
}
if (process.env.HTTPS_PROXY) launch.proxy = { server: process.env.HTTPS_PROXY, bypass: ['localhost', '127.0.0.1', mappedHost].filter(Boolean).join(',') };
const browser = await chromium.launch(launch);

const newContext = (device, extra = {}) => browser.newContext({
    viewport: device.viewport, deviceScaleFactor: device.scale, isMobile: device.mobile, hasTouch: false,
    ...extra,
});

// A page that counts what comes over the line.
async function openPage(context, device) {
    const page = await context.newPage();
    const cdp = await context.newCDPSession(page);
    const traffic = { requests: 0, bytes: 0, types: {}, failed: [] };
    const types = new Map();
    await cdp.send('Network.enable');
    cdp.on('Network.responseReceived', e => {
        types.set(e.requestId, { type: e.type, cached: e.response.fromDiskCache || e.response.fromPrefetchCache });
        if (e.response.status >= 400) traffic.failed.push(`${e.response.status} ${e.response.url}`);
    });
    cdp.on('Network.requestServedFromCache', e => types.set(e.requestId, { type: 'Cached', cached: true }));
    cdp.on('Network.loadingFinished', e => {
        const known = types.get(e.requestId);
        if (!known || known.cached) return;
        traffic.requests++;
        traffic.bytes += e.encodedDataLength;
        traffic.types[known.type] = (traffic.types[known.type] || 0) + e.encodedDataLength;
    });
    await cdp.send('Network.emulateNetworkConditions', {
        offline: false, latency: device.latency, downloadThroughput: device.down / 8, uploadThroughput: device.up / 8,
    });
    if (device.cpu > 1) await cdp.send('Emulation.setCPUThrottlingRate', { rate: device.cpu });
    return { page, traffic };
}

// What the browser itself says about the page it shows.
const readTimings = () => new Promise(resolve => {
    const found = { lcp: null, cls: 0 };
    new PerformanceObserver(list => { for (const e of list.getEntries()) found.lcp = e.startTime; }).observe({ type: 'largest-contentful-paint', buffered: true });
    new PerformanceObserver(list => { for (const e of list.getEntries()) if (!e.hadRecentInput) found.cls += e.value; }).observe({ type: 'layout-shift', buffered: true });
    setTimeout(() => {
        const nav = performance.getEntriesByType('navigation')[0];
        const fcp = performance.getEntriesByName('first-contentful-paint')[0];
        resolve({
            ttfb: nav.responseStart, fcp: fcp ? fcp.startTime : null, lcp: found.lcp, cls: found.cls,
            broken: [...document.images].filter(i => i.complete && i.currentSrc && !i.naturalWidth).length,
            overflow: document.documentElement.scrollWidth > innerWidth,
        });
    }, 250);
});

async function visit(context, device, url) {
    const { page, traffic } = await openPage(context, device);
    const answer = await page.goto(url, { waitUntil: 'load', timeout: 60000 });
    if (!answer.ok()) { console.error(`${answer.status()} for ${url}: nothing to compare`); await browser.close(); process.exit(1); }
    const timings = await page.evaluate(readTimings);
    await page.close();
    return { ...timings, ...traffic };
}

// From the click to the next page's first content. The pointer rests on the
// link first, as a person's does: a site that prepares the page then may.
async function clickThrough(device, start, target) {
    const context = await newContext(device);
    const { page } = await openPage(context, device);
    await page.goto(start, { waitUntil: 'load', timeout: 60000 });
    const link = page.locator(`main a[href="${new URL(target).pathname}"], main a[href="${target}"]`).first();
    if (!await link.count()) { await context.close(); return null; }
    await link.scrollIntoViewIfNeeded();
    await link.hover();
    await page.waitForTimeout(400);
    await page.evaluate(() => addEventListener('click', () => sessionStorage.setItem('cws', String(performance.timeOrigin + performance.now())), { capture: true }));
    await Promise.all([page.waitForURL(target, { timeout: 60000 }), link.click()]);
    await page.waitForLoadState('load');
    const ms = await page.evaluate(() => new Promise(resolve => {
        const read = tries => {
            const fcp = performance.getEntriesByName('first-contentful-paint')[0];
            if (!fcp && tries > 0) { setTimeout(read, 50, tries - 1); return; }
            const nav = performance.getEntriesByType('navigation')[0];
            const shown = performance.timeOrigin + Math.max(fcp ? fcp.startTime : 0, nav.activationStart || 0);
            resolve(shown - Number(sessionStorage.getItem('cws')));
        };
        read(40);
    }));
    await context.close();
    return ms;
}

// Without script; in a dark system; the answers' headers.
async function character(site, app) {
    const out = {};
    const plain = await newContext(devices.phone, { javaScriptEnabled: false });
    const page = await plain.newPage();
    const answer = await page.goto(site + '/', { waitUntil: 'load', timeout: 60000 });
    const headers = answer.headers();
    // Laid out and not hidden: what a person without script can reach.
    const seen = async selector => {
        let n = 0;
        for (const e of await page.locator(selector).all()) if (await e.isVisible()) n++;
        return n;
    };
    out['Links in the header without script (phone)'] = await seen('header a, nav a');
    out['Search box without script (phone)'] = await seen('input[type=search], input[name=q]') > 0 ? 'yes' : 'no';
    out['Skip link'] = await page.locator('body a[href^="#"]').evaluateAll(as => as.some(a => /skip/i.test(a.className + a.textContent))) ? 'yes' : 'no';
    out['Content security policy'] = headers['content-security-policy']?.includes('script-src') || headers['content-security-policy']?.includes('default-src') ||
        await page.locator('meta[http-equiv="Content-Security-Policy" i]').count() ? 'yes' : 'no';
    await plain.close();

    const dark = await newContext(devices.desktop, { colorScheme: 'dark' });
    const night = await dark.newPage();
    const files = [];
    night.on('response', r => { if (['stylesheet', 'script'].includes(r.request().resourceType())) files.push(r); });
    await night.goto(app, { waitUntil: 'load', timeout: 60000 });
    out['Dark look in a dark system'] = await night.evaluate(() => {
        const colour = getComputedStyle(document.body).backgroundColor.match(/[\d.]+/g).map(Number);
        return colour.length < 4 || colour[3] > 0 ? (colour[0] + colour[1] + colour[2]) / 3 < 100 : false;
    }) ? 'yes' : 'no';
    const compressed = [], kept = [];
    for (const r of files) {
        const h = await r.allHeaders();
        compressed.push(!!h['content-encoding']);
        kept.push(Number((h['cache-control'] || '').match(/max-age=(\d+)/)?.[1] || 0));
    }
    out['Stylesheets and scripts compressed'] = compressed.length ? `${compressed.filter(Boolean).length} of ${compressed.length}` : '-';
    out['Stylesheets and scripts kept for'] = kept.length ? `${Math.round(Math.min(...kept) / 86400)} days` : '-';
    await dark.close();
    return out;
}

// Which app and category: the first the portal shows.
const context = await newContext(devices.desktop);
const first = await context.newPage();
const firstLink = async (path, pattern) => {
    await first.goto(sites[0] + path, { waitUntil: 'domcontentloaded', timeout: 60000 });
    const hrefs = await first.locator('main a[href]').evaluateAll(as => as.map(a => a.pathname));
    return hrefs.map(h => h.match(pattern)?.[1]).find(Boolean);
};
const app = options.app || await firstLink('/apps/', /^\/apps\/([a-z][\w-]*(?:\.[\w-]+)+)\/$/i);
const category = options.category || await firstLink('/', /^\/category\/([\w-]+)\/$/);
await context.close();
if (!app) { console.error('no app found on the portal\'s page of all apps; name one with --app'); await browser.close(); process.exit(1); }
const pages = [
    ['Start page', '/', '/'],
    ['All apps', '/apps/', '/categories/'],
    ...(category ? [['A category', `/category/${category}/`, `/category/${category}/`]] : []),
    ['An app', `/apps/${app}/`, `/app/${app}/`],
];

const results = [];
const problems = new Set();
for (const deviceName of (options.devices || 'phone,desktop').split(',')) {
    const device = devices[deviceName];
    for (const [label, ...paths] of pages) {
        const cold = [[], []], warm = [[], []];
        for (let run = 0; run < runs; run++) {
            for (const s of run % 2 ? [1, 0] : [0, 1]) {
                const visitor = await newContext(device);
                cold[s].push(await visit(visitor, device, sites[s] + paths[s]));
                warm[s].push(await visit(visitor, device, sites[s] + paths[s]));
                await visitor.close();
            }
        }
        for (const s of [0, 1]) {
            const pick = (list, key) => median(list.map(v => v[key]));
            const middle = cold[s][0];
            for (const f of cold[s].flatMap(v => v.failed)) problems.add(`${names[s]}, ${label}: ${f}`);
            if (middle.broken) problems.add(`${names[s]}, ${label}: ${middle.broken} broken picture(s)`);
            if (middle.overflow) problems.add(`${names[s]}, ${label} (${deviceName}): wider than the screen`);
            results.push({
                device: deviceName, page: label, site: names[s], path: paths[s],
                requests: pick(cold[s], 'requests'), bytes: pick(cold[s], 'bytes'), types: middle.types,
                ttfb: pick(cold[s], 'ttfb'), fcp: pick(cold[s], 'fcp'), lcp: pick(cold[s], 'lcp'), cls: pick(cold[s], 'cls'),
                againRequests: pick(warm[s], 'requests'), againBytes: pick(warm[s], 'bytes'), againLcp: pick(warm[s], 'lcp'),
            });
        }
    }
}
const clicks = [];
for (const deviceName of (options.devices || 'phone,desktop').split(',')) {
    const times = [[], []];
    for (let run = 0; run < runs; run++) {
        for (const s of run % 2 ? [1, 0] : [0, 1]) times[s].push(await clickThrough(devices[deviceName], sites[s] + pages[1][s + 1], sites[s] + pages.at(-1)[s + 1]));
    }
    clicks.push({ device: deviceName, ms: times.map(median) });
}
const traits = [await character(sites[0], sites[0] + pages.at(-1)[1]), await character(sites[1], sites[1] + pages.at(-1)[2])];
const version = browser.version();
await browser.close();

const kb = bytes => `${(bytes / 1024).toFixed(bytes < 102400 ? 1 : 0)} KB`;
const ms = value => value === null ? '-' : value < 1000 ? `${Math.round(value)} ms` : `${(value / 1000).toFixed(2)} s`;
const lines = [`Django: ${sites[0]}`, `UltraSite: ${sites[1]}`, `App ${app}, category ${category || '-'}, median of ${runs} run(s), Chromium ${version}`, ''];
const rows = [
    ['Requests', r => r.requests], ['Transferred', r => kb(r.bytes)],
    ['… page', r => kb(r.types.Document || 0)], ['… stylesheets', r => kb(r.types.Stylesheet || 0)], ['… scripts', r => kb(r.types.Script || 0)],
    ['… fonts', r => kb(r.types.Font || 0)], ['… pictures', r => kb(r.types.Image || 0)],
    ['Server answers after', r => ms(r.ttfb)], ['First content', r => ms(r.fcp)], ['Largest content', r => ms(r.lcp)], ['Layout shift', r => r.cls.toFixed(3)],
    ['Second visit: requests', r => r.againRequests], ['Second visit: transferred', r => kb(r.againBytes)], ['Second visit: largest content', r => ms(r.againLcp)],
];
for (const deviceName of (options.devices || 'phone,desktop').split(',')) {
    const heads = pages.flatMap(([label]) => names.map(n => `${label}, ${n}`));
    lines.push(`### ${deviceName[0].toUpperCase()}${deviceName.slice(1)}`, '', `| | ${heads.join(' | ')} |`, `|---|${heads.map(() => '--:').join('|')}|`);
    for (const [title, value] of rows) {
        const cells = pages.flatMap(([label]) => names.map(n => value(results.find(r => r.device === deviceName && r.page === label && r.site === n))));
        lines.push(`| ${title} | ${cells.join(' | ')} |`);
    }
    lines.push('');
}
lines.push('### Behaviour', '', `| | ${names.join(' | ')} |`, '|---|--:|--:|');
for (const c of clicks) lines.push(`| From a click on an app to its page, ${c.device} | ${c.ms.map(ms).join(' | ')} |`);
for (const key of Object.keys(traits[0])) lines.push(`| ${key} | ${traits[0][key]} | ${traits[1][key]} |`);
lines.push('', problems.size ? 'Problems:' : 'No request failed, no picture is broken, no page is wider than its screen.', ...[...problems].map(p => `- ${p}`));
console.log(lines.join('\n'));
if (options.json) fs.writeFileSync(options.json, JSON.stringify({ sites, app, category, runs, version, results, clicks, traits, problems: [...problems] }, null, 2) + '\n');
