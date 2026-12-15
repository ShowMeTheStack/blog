#!/usr/bin/env node
// struxlink.mjs: deep links into Strux (https://strux.jyotiprakash.org), the owner's data-structures workbench. The
// formats are Strux's own (~/strux/src/app/app.js, read only):
//
//   topic    #topic=<id>?<input>=<encodeURIComponent(JSON)>&...   every input of the topic, in the topic's input order
//   course   #course=<id>   #course=<id>/<k> (step k, 0-based)     compare  #compare=<a>,<b> (no data)
//
// How the page reads a topic link (App.route and App.openTopic): it decodes the WHOLE hash once, splits on '?', then
// on '&' and '=', and runs JSON.parse(decodeURIComponent(value)) on each value. A value whose JSON holds & = ? % or #
// would be cut or mangled by that first decode, so such a value is encoded twice here; every other value once. Every
// link is read back with a copy of the page's parser before it is returned.
//
// A spec (verify/strux/<name>.json, or an object):
//   {"topic": "bubble-sort", "input": {"values": [5, 3, 8, 4, 2]}}
//   {"topic": "oa-delete", "preset": "Writing EMPTY loses 34"}
//   {"topic": "dijkstra", "preset": "Small city", "input": {"s": 2}}
//   {"topic": "bfs", "input": {"n": 5, "graph": "0-1 1-2 2-3 3-4", "pos": null, "s": 0}, "step": 12}
// plus optional "step" (the frame struxshot.mjs stops at), "label" and "expectFault".
//
// With Strux present (~/strux, or STRUX_ROOT) every link is RESOLVED: the preset's values are laid over the topic's
// defaults, then the given input; unknown input ids are an error; a graph whose edges or vertex count differ from the
// preset or default it started from must give "pos" (null for a circle, or exactly n [x, y] pairs); and Strux's own
// checkInput must accept the result. The page itself never calls checkInput on link data (13 values run where the
// limit is 12), so this is the only check. Without Strux the defaults are laid over from plan/strux-defaults.json
// (written by struxindex.mjs; vendored with the site as content/strux-defaults.json) without the input checks
// (resolved: 'defaults'); with neither, the given values are written as they stand (resolved: false).
//
// CLI
//   node kit/strux/struxlink.mjs SPEC.json [...]            prints the link of each spec
//   node kit/strux/struxlink.mjs --json SPEC.json           prints {url, hash, kind, id, input, ...}
//   node kit/strux/struxlink.mjs --decode URL               prints what a link carries, as the page reads it
//   node kit/strux/struxlink.mjs --verify SPEC.json [...]   opens each link in Strux's built page (file://, Playwright
//                                                           over a pipe; no server) at 1280 and 390 px and checks it
import fs from 'node:fs';
import path from 'node:path';

export const STRUX_URL = process.env.STRUX_BASE_URL || 'https://strux.jyotiprakash.org/';

// ---- encoding, and the page's own parser --------------------------------------------------------------------------
/** One value as it goes into a topic link: encodeURIComponent(JSON), twice when the JSON holds & = ? % or #. */
export function encodeValue(v) {
  const j = JSON.stringify(v === undefined ? null : v);
  const once = encodeURIComponent(j);
  return /[&=?%#]/.test(j) ? encodeURIComponent(once) : once;
}
/** 'topic=<id>?k=v&...' (no '#'): entries in the order given (pass the topic's input order). */
export function topicHash(id, input) {
  const q = Object.entries(input || {}).map(([k, v]) => k + '=' + encodeValue(v)).join('&');
  return 'topic=' + id + (q ? '?' + q : '');
}
/** What Strux's page reads from a topic link: App.route() then App.openTopic(), step for step. */
export function parseTopicHash(hash) {
  let h = String(hash).replace(/^[^#]*#/, '');
  h = decodeURIComponent(h);                              // route(): the whole hash, once (a bad % throws, as in the page)
  if (!h.startsWith('topic=')) return null;
  const [id, q] = h.slice(6).split('?');
  const given = {};
  if (q) for (const part of q.split('&')) { const [k, v] = part.split('='); try { given[k] = JSON.parse(decodeURIComponent(v)); } catch (e) { /* ignored, as the page does */ } }
  return { id, input: given };
}

// ---- Strux, when present -------------------------------------------------------------------------------------------
let sxPromise = null;
async function strux() {
  if (sxPromise) return sxPromise;
  sxPromise = (async () => {
    try {
      const c = await import('./struxcommon.mjs');
      if (!fs.existsSync(path.join(c.STRUX_ROOT, 'src', 'manifest.json'))) return null;
      return c.loadStrux();
    } catch (e) { return null; }
  })();
  return sxPromise;
}

let defaultsCache;
/** plan/strux-defaults.json (or $STRUX_DEFAULTS, or the vendored content/strux-defaults.json): used without Strux */
export function struxDefaults() {
  if (defaultsCache !== undefined) return defaultsCache;
  const here = path.dirname(new URL(import.meta.url).pathname);
  const c = [process.env.STRUX_DEFAULTS, path.resolve(here, '../../plan/strux-defaults.json'), path.resolve(here, '../strux-defaults.json'),
    path.resolve(process.cwd(), 'content/strux-defaults.json'), path.resolve(process.cwd(), '../plan/strux-defaults.json')].filter(Boolean).find((f) => fs.existsSync(f));
  defaultsCache = c ? JSON.parse(fs.readFileSync(c, 'utf8')) : null;
  return defaultsCache;
}

/** A spec (object, or path of a JSON file) to its normal form {kind: 'topic', id, input, preset, step, label, expectFault}. */
export function normalSpec(spec) {
  if (typeof spec === 'string') spec = JSON.parse(fs.readFileSync(spec, 'utf8'));
  if (!spec || typeof spec !== 'object' || Array.isArray(spec)) throw new Error('a spec is a JSON object');
  if (typeof spec.topic !== 'string' || !spec.topic) throw new Error('a spec needs "topic" (a Strux topic id)');
  const known = ['topic', 'input', 'preset', 'step', 'label', 'expectFault', 'note'];
  const extra = Object.keys(spec).filter((k) => !known.includes(k));
  if (extra.length) throw new Error('unknown spec field ' + extra.join(', ') + ' (a spec has ' + known.join(', ') + ')');
  if (spec.input !== undefined && (spec.input === null || typeof spec.input !== 'object' || Array.isArray(spec.input))) throw new Error('"input" must be an object {input id: value}');
  return { kind: 'topic', id: spec.topic, input: spec.input || null, preset: spec.preset, step: spec.step, label: spec.label, expectFault: !!spec.expectFault };
}

const clone = (v) => (v === undefined ? undefined : JSON.parse(JSON.stringify(v)));
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);

/** The graph rule: a new graph or vertex count needs its own positions (else the old layout is reused). */
function checkPos(id, hiddenPos, base, given, full) {
  if (!hiddenPos) return;
  const changed = ('graph' in given && !same(given.graph, base.graph)) || ('n' in given && !same(given.n, base.n));
  if (changed && !('pos' in given)) throw new Error('topic ' + id + ': the graph differs from the one the spec starts from, so give "pos": null (Strux lays the vertices on a circle) or exactly n [x, y] positions; otherwise the old layout is reused');
  const p = full.pos;
  if (p === null || p === undefined) return;
  if (!Array.isArray(p) || !p.every((xy) => Array.isArray(xy) && xy.length === 2 && xy.every((c) => typeof c === 'number' && Number.isFinite(c)))) throw new Error('topic ' + id + ': "pos" must be null or a list of [x, y] number pairs');
  if (typeof full.n === 'number' && p.length !== full.n) throw new Error('topic ' + id + ': "pos" has ' + p.length + ' positions for n = ' + full.n + ' vertices');
}

/**
 * Resolve a spec against Strux (or the defaults file): {id, input (every input, in order), resolved, warnings}.
 * Throws when the topic, the preset or an input id does not exist, the graph rule is broken, or Strux refuses the input.
 */
export async function resolve(spec, { useStrux = true } = {}) {
  const n = normalSpec(spec);
  const X = useStrux ? await strux() : null;
  const D = useStrux && !X ? struxDefaults() : null;
  const out = { kind: 'topic', id: n.id, resolved: X ? 'strux' : D ? 'defaults' : false, warnings: [] };
  const given = clone(n.input || {});
  if (X) {
    const t = X.byId(n.id);
    if (!t) throw new Error('Strux has no topic ' + JSON.stringify(n.id));
    const ids = (t.inputs || []).map((i) => i.id);
    let base = clone(X.inputOf(t, {}));
    if (n.preset !== undefined) {
      const p = (t.presets || []).find((x) => x.label === n.preset);
      if (!p) throw new Error('topic ' + n.id + ' has no preset ' + JSON.stringify(n.preset) + ' (presets: ' + (t.presets || []).map((x) => x.label).join('; ') + ')');
      base = Object.assign(base, clone(p.values));
    }
    const unknown = Object.keys(given).filter((k) => !ids.includes(k));
    if (unknown.length) throw new Error('topic ' + n.id + ' has no input ' + unknown.join(', ') + ' (inputs: ' + ids.join(', ') + ')');
    const full = clone(X.inputOf(t, Object.assign({}, base, given)));
    checkPos(n.id, (t.inputs || []).some((i) => i.id === 'pos' && i.kind === 'hidden'), base, given, full);
    const err = X.checkInput(t, full);
    if (err) throw new Error('topic ' + n.id + ': Strux refuses this input (' + err + '); its page does not check link data and would run it anyway');
    out.input = full;
  } else if (D) {
    const t = D.topics[n.id];
    if (!t) throw new Error('Strux has no topic ' + JSON.stringify(n.id) + ' (strux-defaults.json)');
    let base = Object.fromEntries(t.inputs.map(([k, d]) => [k, clone(d)]));
    if (n.preset !== undefined) {
      const p = (t.presets || []).find((x) => x[0] === n.preset);
      if (!p) throw new Error('topic ' + n.id + ' has no preset ' + JSON.stringify(n.preset) + ' (strux-defaults.json)');
      base = Object.assign(base, clone(p[1]));
    }
    const unknown = Object.keys(given).filter((k) => !(k in base));
    if (unknown.length) throw new Error('topic ' + n.id + ' has no input ' + unknown.join(', '));
    const full = Object.fromEntries(t.inputs.map(([k]) => [k, given[k] !== undefined ? given[k] : base[k]]));
    checkPos(n.id, (t.hidden || []).includes('pos'), base, given, full);
    out.input = full;
    out.warnings.push('Strux is not available: defaults from strux-defaults.json (' + D.generated + '), input not checked');
  } else {
    out.input = given;
  }
  return out;
}

/**
 * The deep link of a spec: {url, hash, kind: 'topic', id, input, resolved, warnings, step, label}.
 * Throws when Strux (or the defaults file) is present and the spec is not one Strux accepts.
 */
export async function link(spec, { base = STRUX_URL, useStrux = true } = {}) {
  const n = normalSpec(spec);
  const out = await resolve(spec, { useStrux });
  out.hash = topicHash(n.id, out.input);
  const back = parseTopicHash('#' + out.hash);
  if (!back || back.id !== n.id || !same(back.input, out.input)) throw new Error('topic ' + n.id + ': the link does not read back as the same input in Strux\'s link parser');
  if (n.step !== undefined) out.step = n.step;
  if (n.label) out.label = n.label;
  if (n.expectFault) out.expectFault = true;
  out.url = base.replace(/#.*$/, '') + '#' + out.hash;
  if (out.url.length > 6000) out.warnings.push('the link is ' + out.url.length + ' characters long; some apps cut links over 6000');
  return out;
}

/** strux:topic/<id>, strux:course/<id>[/<k>], strux:compare/<a>,<b> -> the page hash (no '#'), or null */
export function refHash(href) {
  const m = /^strux:(topic|course|compare)\/(.+)$/.exec(String(href));
  if (!m) return null;
  return m[1] + '=' + m[2];
}

/** What a link carries, as the page reads it: {kind, id, input} | {kind: 'course', id, step} | {kind: 'compare', ids}. */
export function decode(url) {
  const raw = String(url).replace(/^[^#]*#?/, '');
  const h = decodeURIComponent(raw);
  if (h.startsWith('topic=')) { const t = parseTopicHash('#' + raw); return { kind: 'topic', id: t.id, input: t.input }; }
  if (h.startsWith('course=')) { const [id, k] = h.slice(7).split('/'); return { kind: 'course', id, step: k === undefined ? null : Number(k) }; }
  if (h.startsWith('compare')) return { kind: 'compare', ids: h.slice(8).split(',').filter(Boolean) };
  return { kind: h ? h : 'home' };
}

// ---- verification in Strux's own page ------------------------------------------------------------------------------
/**
 * Open each spec's link in a built copy of Strux (file://, Playwright; Chromium talks to Playwright over a pipe, so
 * nothing listens on a port) at 1280 and 390 px, and compare what the page holds with the headless run.
 * Returns [{name, url, ok, problems: [...], page: {...}}].
 */
export async function verifyInBrowser(specs, { log = () => {}, widths = [1280, 390] } = {}) {
  const C = await import('./struxcommon.mjs');
  const X = C.loadStrux();
  const html = C.builtStrux();
  const base = C.fileUrl(html);
  const { chromium } = await C.playwright();
  const browser = await chromium.launch();
  const out = [];
  try {
    const ctxs = [];
    for (const w of widths) {
      const ctx = await browser.newContext({ viewport: { width: w, height: w < 600 ? 844 : 900 }, isMobile: w < 600, hasTouch: w < 600 });
      await ctx.addInitScript(() => { try { localStorage.setItem('strux.settings', JSON.stringify({ theme: 'light', predict: false, sound: false, projector: false, speed: 2 })); } catch (e) { /* none */ } });
      ctxs.push([w, ctx]);
    }
    for (const [name, spec] of specs) {
      const r = { name, ok: true, problems: [] };
      const bad = (m) => { r.ok = false; if (!r.problems.includes(m)) r.problems.push(m); };
      let L;
      try { L = await link(spec, { base }); } catch (e) { bad(String(e.message || e)); out.push(r); continue; }
      r.url = L.url.replace(base, STRUX_URL);
      const t = X.byId(L.id);
      const res = X.run(t, clone(L.input));
      const want = res.ok ? { frames: res.frames.length, last: res.frames[res.frames.length - 1].say } : null;
      if (!want) bad('the headless run does not build');
      r.page = {};
      for (const [w, ctx] of ctxs) {
        const page = await ctx.newPage();
        const errors = [];
        page.on('pageerror', (e) => errors.push(String(e.message || e)));
        try {
          await page.goto(L.url);
          await page.waitForFunction('window.__struxReady === true', null, { timeout: 30000 });
          await page.waitForFunction(() => window.SEE && SEE.Strux.app && SEE.Strux.app.player && SEE.Strux.app.player.frames && SEE.Strux.app.player.frames.length > 0, null, { timeout: 30000 });
          const got = await page.evaluate(() => {
            const p = SEE.Strux.app.player;
            const err = document.querySelector('#inputErr');
            return { id: p.t && p.t.id, input: JSON.parse(JSON.stringify(p.input)), frames: p.frames.length, last: p.frames[p.frames.length - 1].say, inputErr: err ? err.textContent.trim() : '' };
          });
          r.page[w] = { frames: got.frames, inputErr: got.inputErr };
          if (got.id !== L.id) bad('@' + w + 'px opened topic ' + got.id + ', wanted ' + L.id);
          else if (!same(got.input, L.input)) bad('@' + w + 'px the topic opened with input ' + JSON.stringify(got.input).slice(0, 300) + ', the link carries ' + JSON.stringify(L.input).slice(0, 300));
          if (got.inputErr) bad('@' + w + 'px Strux shows an input error: ' + got.inputErr);
          if (want && got.frames !== want.frames) bad('@' + w + 'px the page has ' + got.frames + ' steps, the headless run ' + want.frames);
          if (want && got.last !== want.last) bad('@' + w + 'px the last sentence differs: ' + JSON.stringify(got.last).slice(0, 200));
        } catch (e) { bad('@' + w + 'px Strux did not open the link: ' + String(e.message || e).split('\n')[0]); }
        if (errors.length) bad('@' + w + 'px page errors: ' + errors.slice(0, 3).join('; '));
        await page.close();
      }
      log((r.ok ? 'ok   ' : 'FAIL ') + name + ' ' + (r.problems.join('; ') || ''));
      out.push(r);
    }
  } finally { await browser.close(); }
  return out;
}

// ---- CLI ---------------------------------------------------------------------------------------------------------
const isMain = process.argv[1] && path.resolve(process.argv[1]) === path.resolve(new URL(import.meta.url).pathname);
if (isMain) {
  const args = process.argv.slice(2);
  const flag = (f) => { const i = args.indexOf(f); if (i < 0) return false; args.splice(i, 1); return true; };
  const asJson = flag('--json'), verify = flag('--verify'), dec = flag('--decode');
  (async () => {
    if (!args.length) { console.error('usage: struxlink.mjs [--json|--verify] SPEC.json ... | --decode URL'); process.exit(2); }
    if (dec) { console.log(JSON.stringify(decode(args[0]), null, 1)); return; }
    if (verify) {
      const res = await verifyInBrowser(args.map((a) => [a, a]), { log: (s) => console.error(s) });
      console.log(JSON.stringify(res, null, 1));
      process.exit(res.every((r) => r.ok) ? 0 : 1);
    }
    for (const a of args) {
      const L = await link(a);
      for (const w of L.warnings) console.error('warning: ' + a + ': ' + w);
      console.log(asJson ? JSON.stringify(L, null, 1) : L.url);
    }
  })().catch((e) => { console.error('struxlink: ' + (e.message || e)); process.exit(1); });
}
