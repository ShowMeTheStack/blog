#!/usr/bin/env node
// arklink.mjs: deep links into Arkitek (https://arkitek.jyotiprakash.org), the owner's computer-organization
// workbench. The formats are Arkitek's own (~/arkitek/src/app):
//
//   topic   #topic=<id>?<input>=<encodeURIComponent(JSON)>&...   TopicPlayer.share() in topic-player.js: every input
//                                                                 of the topic, in the topic's input order
//   lab     #labs/<id>?s=P1.z<base64url(deflate-raw(JSON))>        LabViews.link() in lab-views.js and Share.pack() in
//                                                                 share.js: {v: 1, d: {lab, setup, seed}}, the setup
//                                                                 being every field of the lab (LabSetup.merge)
//   lesson  #lesson=<id>      exercise  #exercise=<id>      part  #part=<id>      labs list  #labs
//
// A spec (verify/arkitek/<name>.json, or an object) is one of
//   {"topic": "fp-add", "input": {...}}                    {"topic": "hz-loaduse", "preset": "label"}
//   {"lab": "pipeline", "setup": {...}, "seed": 1}         {"lab": "cache", "preset": "Columns conflict"}
//   {"lesson": "haz14-..."}   {"exercise": "..."}
//   {"recipe": "pipeline" | "instruction" | "encode" | "adder" | "booth" | "multiplier" | "float" | "cache" |
//              "pagewalk" | "perfmix" | "perf", ...friendly fields}    (fromRecipe() below says what each takes)
// plus optional "step" (the frame arkshot.mjs and arkrun.mjs stop at) and "label".
//
// With Arkitek present (~/arkitek, or ARKITEK_ROOT) every link is RESOLVED: the input or setup is laid over the
// topic's or lab's defaults exactly as Arkitek does when it opens the link, checked with Arkitek's own input checks
// (Arkitek silently falls back to its defaults on a bad input, so a bad input is an error here), and written in full,
// which is what Arkitek's Share button produces for that state. Without Arkitek the given values are packed as they
// stand (Arkitek fills in the defaults when it opens the link) and the result says resolved: false. In between, with
// plan/arkitek-defaults.json (written by arkindex.mjs; vendored with the site), the defaults are laid over from that
// file, giving the same link as with Arkitek but without its input checks (resolved: 'defaults').
//
// CLI
//   node kit/arkitek/arklink.mjs SPEC.json [...]            prints the link of each spec
//   node kit/arkitek/arklink.mjs --json SPEC.json           prints {url, hash, kind, id, ...}
//   node kit/arkitek/arklink.mjs --decode URL               prints what a link carries
//   node kit/arkitek/arklink.mjs --verify SPEC.json [...]   opens each link in Arkitek's built page (file://, Playwright)
//                                                           and checks the page holds exactly the resolved setup
import fs from 'node:fs';
import path from 'node:path';

export const ARK_URL = process.env.ARKITEK_BASE_URL || 'https://arkitek.jyotiprakash.org/';
export const PREFIX = 'P1.';

// ---- Share.pack / Share.unpack (share.js), byte for byte -----------------------------------------------------------
const b64url = (bytes) => Buffer.from(bytes).toString('base64').replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
const unb64url = (s) => new Uint8Array(Buffer.from(s.replace(/-/g, '+').replace(/_/g, '/'), 'base64'));
async function pipe(bytes, stream) { return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(stream)).arrayBuffer()); }

/** Any JSON-able value to a share code, as Arkitek's Share.pack does (compressed form). */
export async function pack(obj) {
  const raw = new TextEncoder().encode(JSON.stringify({ v: 1, d: obj }));
  return PREFIX + 'z' + b64url(await pipe(raw, new CompressionStream('deflate-raw')));
}
/** A code, or a whole link holding one, back to the value (Share.unpack). */
export async function unpack(str) {
  const m = /(P1\.[zr][A-Za-z0-9_-]+)/.exec(String(str || ''));
  if (!m) throw new Error('not an Arkitek share code');
  const body = m[1].slice(PREFIX.length);
  let raw = unb64url(body.slice(1));
  if (body[0] === 'z') raw = await pipe(raw, new DecompressionStream('deflate-raw'));
  const obj = JSON.parse(new TextDecoder().decode(raw));
  if (!obj || obj.v !== 1) throw new Error('unsupported share code');
  return obj.d;
}

// ---- topic links (TopicPlayer.share and the topics page's parser) ----------------------------------------------------
/** '#topic=...' without the '#': entries in the order given (pass the topic's input order). */
export function topicHash(id, input) {
  const q = Object.entries(input || {}).map(([k, v]) => k + '=' + encodeURIComponent(JSON.stringify(v))).join('&');
  return 'topic=' + id + (q ? '?' + q : '');
}
/** What Arkitek reads from a topic hash: App.route() decodes the whole hash, then openTopic() splits and parses. */
export function parseTopicHash(hash) {
  let h = String(hash).replace(/^.*?#/, '').replace(/^\/?/, '');
  try { h = decodeURIComponent(h); } catch (e) { /* App.route keeps the raw hash */ }
  if (!/^topic[=/]/.test(h)) return null;
  const [id, q] = h.slice(6).split('?');
  const given = {};
  if (q) for (const part of q.split('&')) { const i = part.indexOf('='); if (i < 0) continue; try { given[part.slice(0, i)] = JSON.parse(decodeURIComponent(part.slice(i + 1))); } catch (e) { /* ignored, as Arkitek does */ } }
  return { id, input: given };
}
export async function labHash(id, setup, seed = 1) { return 'labs/' + id + '?s=' + (await pack({ lab: id, setup, seed })); }

// ---- recipes: friendly inputs for the common worked examples --------------------------------------------------------
const RM = { rne: 0, rtz: 1, rdn: 2, rup: 3, rmm: 4 };
const pick = (o, keys) => Object.fromEntries(keys.filter((k) => o[k] !== undefined).map((k) => [k, o[k]]));
const RAW = (o) => (o.setup && typeof o.setup === 'object' ? o.setup : {});
/**
 * A recipe to a lab setup. Each takes the fields shown, and "setup" for any other field of the lab.
 *   pipeline     {program, forwarding: true|false|'ex'|'mem', hazard, branch, branchIn, btb, mulLat, divLat, memory}
 *   instruction  {program}            encode  {program} (the Instruction lab; arkrun returns each word and its fields)
 *   adder        {a, b, width, kind: ripple|cla|select|skip|condsum|ks|bk|sk|hc, op: add|sub, group, cin}
 *   booth        {a, b, width, radix: 2|4|8, signed}   multiplier {a, b, width, algo, signed}
 *   float        {a, b, c, op, format: half|bfloat16|single|double, rounding: rne|rtz|rdn|rup|rmm or 0-4}
 *   cache        {size, block, ways, repl, write, allocate, trace: ['r1000', 'w1040', ...] (hex), hit, memLat}
 *   pagewalk     {accesses: ['l:0x10008040', ...] | va, scheme: sv39|sv48|toy, tlbEntries, map}
 *   perfmix      {ic, clockMHz | clockGHz, mix: [{name, share (percent), cpi}]}
 *   perf         {ic, cpi, clockMHz | clockGHz, solve}
 */
export function fromRecipe(r) {
  const s = RAW(r);
  switch (r.recipe) {
    case 'pipeline': {
      const f = r.forwarding === undefined ? true : r.forwarding;
      return { lab: 'pipeline', setup: Object.assign({ code: r.program, fwdEx: f === true || f === 'ex', fwdMem: f === true || f === 'mem' },
        r.hazard !== undefined ? { hazard: r.hazard } : {}, pick(r, ['branch', 'branchIn', 'btb', 'entries', 'mulLat', 'mulII', 'divLat', 'divII', 'mem']), r.memory ? { mem: r.memory } : {}, s) };
    }
    case 'instruction': case 'encode':
      return { lab: 'instruction', setup: Object.assign({ code: r.program }, s) };
    case 'adder':
      return { lab: 'adder', setup: Object.assign({ unit: 'adder', a: String(r.a), b: String(r.b) }, pick(r, ['width', 'kind', 'op', 'group', 'block', 'cin', 'mode']), s) };
    case 'booth':
      return { lab: 'multiplier', setup: Object.assign({ algo: 'booth' + (r.radix || 2), a: String(r.a), b: String(r.b), signed: r.signed !== false }, pick(r, ['width']), s) };
    case 'multiplier':
      return { lab: 'multiplier', setup: Object.assign({ a: String(r.a), b: String(r.b) }, pick(r, ['algo', 'width', 'signed']), s) };
    case 'float': {
      const mode = r.rounding === undefined ? 0 : typeof r.rounding === 'number' ? r.rounding : RM[String(r.rounding).toLowerCase()];
      if (mode === undefined) throw new Error('float: rounding must be one of rne, rtz, rdn, rup, rmm or 0-4');
      return { lab: 'float', setup: Object.assign({ fmt: r.format || 'single', op: r.op || 'add', mode, a: String(r.a) }, r.b !== undefined ? { b: String(r.b) } : {}, r.c !== undefined ? { c: String(r.c) } : {}, s) };
    }
    case 'cache':
      return { lab: 'cache', setup: Object.assign({ source: 'trace', levels: r.levels || 1, trace: r.trace },
        r.size !== undefined ? { l1size: r.size } : {}, r.block !== undefined ? { l1block: r.block } : {}, r.ways !== undefined ? { l1ways: r.ways } : {},
        r.repl ? { l1repl: r.repl } : {}, r.write ? { l1write: r.write } : {}, r.allocate !== undefined ? { l1alloc: r.allocate } : {},
        r.hit !== undefined ? { l1hit: r.hit } : {}, r.memLat !== undefined ? { memLat: r.memLat } : {}, s) };
    case 'pagewalk':
      return { lab: 'vm', setup: Object.assign({ accesses: r.accesses || ['l:' + r.va] }, pick(r, ['scheme', 'tlbEntries', 'tlbWays', 'map', 'priv']), s) };
    case 'perfmix': {
      const fMHz = r.clockMHz !== undefined ? r.clockMHz : r.clockGHz !== undefined ? r.clockGHz * 1000 : undefined;
      return { lab: 'performance', setup: Object.assign({ mode: 'equation', solve: 'time', useMix: true, ic: r.ic, mix: r.mix }, fMHz !== undefined ? { fMHz } : {}, s) };
    }
    case 'perf': {
      const fMHz = r.clockMHz !== undefined ? r.clockMHz : r.clockGHz !== undefined ? r.clockGHz * 1000 : undefined;
      return { lab: 'performance', setup: Object.assign({ mode: 'equation', solve: r.solve || 'time', useMix: false }, pick(r, ['ic', 'cpi', 'time']), fMHz !== undefined ? { fMHz } : {}, s) };
    }
    default: throw new Error('unknown recipe ' + JSON.stringify(r.recipe));
  }
}

// ---- Arkitek, when present -------------------------------------------------------------------------------------------
let arkPromise = null;
async function ark() {
  if (arkPromise) return arkPromise;
  arkPromise = (async () => {
    try {
      const c = await import('./arkcommon.mjs');
      if (!fs.existsSync(path.join(c.ARK_ROOT, 'src', 'manifest.json'))) return null;
      return c.loadArkitek();
    } catch (e) { return null; }
  })();
  return arkPromise;
}

let defaultsCache;
/** plan/arkitek-defaults.json (or $ARKITEK_DEFAULTS, or the vendored content/arkitek-defaults.json): used without Arkitek */
export function arkDefaults() {
  if (defaultsCache !== undefined) return defaultsCache;
  const here = path.dirname(new URL(import.meta.url).pathname);
  const c = [process.env.ARKITEK_DEFAULTS, path.resolve(here, '../../plan/arkitek-defaults.json'), path.resolve(here, '../arkitek-defaults.json'),
    path.resolve(process.cwd(), 'content/arkitek-defaults.json'), path.resolve(process.cwd(), '../plan/arkitek-defaults.json')].filter(Boolean).find((f) => fs.existsSync(f));
  defaultsCache = c ? JSON.parse(fs.readFileSync(c, 'utf8')) : null;
  return defaultsCache;
}
const findPreset = (list, want) => (list || []).find((x) => x[0] === want) || (typeof want === 'number' ? (list || [])[want] : null);

/** A spec (object, or path of a JSON file) to its normal form {kind, id, input|setup, seed, step, label}. */
export function normalSpec(spec) {
  if (typeof spec === 'string') spec = JSON.parse(fs.readFileSync(spec, 'utf8'));
  const base = { step: spec.step, label: spec.label };
  if (spec.recipe) { const r = fromRecipe(spec); return Object.assign(base, { kind: 'lab', id: r.lab, setup: r.setup, seed: spec.seed || 1, recipe: spec.recipe }); }
  if (spec.topic) return Object.assign(base, { kind: 'topic', id: spec.topic, input: spec.input || null, preset: spec.preset });
  if (spec.lab) return Object.assign(base, { kind: 'lab', id: spec.lab, setup: spec.setup || null, preset: spec.preset, seed: spec.seed || 1 });
  for (const k of ['lesson', 'exercise', 'part', 'course', 'challenge']) if (spec[k]) return Object.assign(base, { kind: k, id: spec[k] });
  throw new Error('a spec needs topic, lab, recipe, lesson, exercise, part, course or challenge');
}

/**
 * The deep link of a spec. Returns {url, hash, kind, id, input | setup, seed, resolved, warnings}.
 * Throws when Arkitek is present and the id, the preset or the input is not one Arkitek accepts.
 */
export async function link(spec, { base = ARK_URL, resolve = true } = {}) {
  const n = normalSpec(spec);
  const S = resolve ? await ark() : null;
  const D = resolve && !S ? arkDefaults() : null;
  const out = { kind: n.kind, id: n.id, resolved: S ? 'arkitek' : D ? 'defaults' : false, warnings: [] };
  if (!S && D) out.warnings.push('Arkitek is not available: defaults from arkitek-defaults.json (' + D.generated + '), inputs not checked');
  if (n.kind === 'topic') {
    let input = n.input || {};
    if (S) {
      const t = S.byId(n.id);
      if (!t) throw new Error('Arkitek has no topic ' + JSON.stringify(n.id));
      if (n.preset !== undefined) {
        const p = (t.presets || []).find((x) => x.label === n.preset) || (typeof n.preset === 'number' ? t.presets[n.preset] : null);
        if (!p) throw new Error('topic ' + n.id + ' has no preset ' + JSON.stringify(n.preset) + ' (presets: ' + (t.presets || []).map((x) => x.label).join('; ') + ')');
        input = Object.assign({}, p.values, n.input || {});
      }
      const unknown = Object.keys(input).filter((k) => !(t.inputs || []).some((i) => i.id === k));
      if (unknown.length) throw new Error('topic ' + n.id + ' has no input ' + unknown.join(', ') + ' (inputs: ' + (t.inputs || []).map((i) => i.id).join(', ') + ')');
      const full = JSON.parse(JSON.stringify(S.inputOf(t, input)));
      const err = S.checkInput(t, full);
      if (err) throw new Error('topic ' + n.id + ': Arkitek refuses this input (' + err + ') and would open its defaults instead');
      input = full;
      const back = parseTopicHash('#' + topicHash(n.id, input));
      if (JSON.stringify(back.input) !== JSON.stringify(input)) throw new Error('topic ' + n.id + ': this input does not survive Arkitek\'s link parser (a value holds "&", "?" or "%"?)');
    } else if (D) {
      const t = D.topics[n.id];
      if (!t) throw new Error('Arkitek has no topic ' + JSON.stringify(n.id) + ' (arkitek-defaults.json)');
      if (n.preset !== undefined) { const p = findPreset(t.presets, n.preset); if (!p) throw new Error('topic ' + n.id + ' has no preset ' + JSON.stringify(n.preset)); input = Object.assign({}, p[1], n.input || {}); }
      input = Object.fromEntries(t.inputs.map(([k, d]) => [k, input[k] !== undefined ? input[k] : d]));
    }
    out.input = input;
    out.hash = topicHash(n.id, input);
  } else if (n.kind === 'lab') {
    let setup = n.setup || {};
    if (S) {
      const lab = S.Labs.get(n.id);
      if (!lab || !lab.setup) throw new Error('Arkitek has no lab ' + JSON.stringify(n.id) + ' with a setup');
      if (n.preset !== undefined) {
        const p = (lab.setup.presets || []).find((x) => x.label === n.preset) || (typeof n.preset === 'number' ? lab.setup.presets[n.preset] : null);
        if (!p) throw new Error('lab ' + n.id + ' has no preset ' + JSON.stringify(n.preset) + ' (presets: ' + (lab.setup.presets || []).map((x) => x.label).join('; ') + ')');
        setup = Object.assign({}, JSON.parse(JSON.stringify(p.values)), n.setup || {});
      }
      const fields = (lab.setup.fields || []).map((f) => f.id);
      const unknown = Object.keys(setup).filter((k) => !fields.includes(k));
      if (unknown.length) throw new Error('lab ' + n.id + ' has no field ' + unknown.join(', ') + ' (fields: ' + fields.join(', ') + ')');
      const full = JSON.parse(JSON.stringify(S.LabSetup.merge(lab, setup)));
      const err = S.LabSetup.check(lab, full);
      if (err) throw new Error('lab ' + n.id + ': Arkitek refuses this setup: ' + err);
      setup = full;
    } else if (D) {
      const l = D.labs[n.id];
      if (!l) throw new Error('Arkitek has no lab ' + JSON.stringify(n.id) + ' (arkitek-defaults.json)');
      if (n.preset !== undefined) { const p = findPreset(l.presets, n.preset); if (!p) throw new Error('lab ' + n.id + ' has no preset ' + JSON.stringify(n.preset)); setup = Object.assign({}, p[1], n.setup || {}); }
      setup = Object.fromEntries(l.fields.map(([k, d]) => [k, JSON.parse(JSON.stringify(setup[k] !== undefined ? setup[k] : d))]));
    }
    out.setup = setup;
    out.seed = n.seed || 1;
    out.hash = await labHash(n.id, setup, out.seed);
  } else {
    if (S) {
      const C = S.Content;
      const ok = n.kind === 'lesson' ? C.lessons.has(n.id) : n.kind === 'exercise' ? C.exercises.has(n.id) : n.kind === 'course' ? C.courses.has(n.id)
        : n.kind === 'challenge' ? C.challenges.has(n.id) : n.kind === 'part' ? S.parts.some((p) => p.id === n.id) : false;
      if (!ok) throw new Error('Arkitek has no ' + n.kind + ' ' + JSON.stringify(n.id));
    } else if (D && D.ids[n.kind] && !D.ids[n.kind].includes(n.id)) throw new Error('Arkitek has no ' + n.kind + ' ' + JSON.stringify(n.id) + ' (arkitek-defaults.json)');
    out.hash = n.kind + '=' + n.id;
  }
  if (n.step !== undefined) out.step = n.step;
  if (n.label) out.label = n.label;
  out.url = base.replace(/#.*$/, '') + '#' + out.hash;
  if (out.url.length > 6000) out.warnings.push('the link is ' + out.url.length + ' characters long; Arkitek warns that some apps cut links over 6000');
  return out;
}

/** What a link carries: {kind, id, input | setup, seed}. */
export async function decode(url) {
  const h = String(url).replace(/^[^#]*#/, '');
  if (/^topic[=/]/.test(h) || /^topic[=/]/.test(decodeURIComponent(h))) { const t = parseTopicHash('#' + h); return { kind: 'topic', id: t.id, input: t.input }; }
  const m = /^labs?[=/]([a-z0-9-]+)(?:[/?](.*))?$/.exec(h);
  if (m) { const s = /(?:^|[?&])s=([A-Za-z0-9._-]+)/.exec(m[2] || ''); const d = s ? await unpack(s[1]) : null; return { kind: 'lab', id: m[1], setup: d ? d.setup : null, seed: d ? d.seed : null }; }
  if (h.startsWith('share=')) return { kind: 'share', data: await unpack(h.slice(6)) };
  const k = /^([a-z]+)[=/](.*)$/.exec(h);
  return k ? { kind: k[1], id: k[2] } : { kind: 'home' };
}

// ---- verification in Arkitek's own page --------------------------------------------------------------------------
/**
 * Open each spec's link in a built copy of Arkitek (file://, Playwright) and read back what the page holds.
 * Returns [{name, url, ok, problems: [...], page: {...}}]. Also checks that Arkitek's in-page Share.pack makes the
 * same code as this file for a lab setup.
 */
export async function verifyInBrowser(specs, { log = () => {} } = {}) {
  const C = await import('./arkcommon.mjs');
  const html = C.builtArkitek();
  const base = C.fileUrl(html);
  const { chromium } = await C.playwright();
  const browser = await chromium.launch();
  const ctx = await browser.newContext({ viewport: { width: 1280, height: 900 } });
  const out = [];
  try {
    for (const [name, spec] of specs) {
      const r = { name, ok: true, problems: [] };
      const bad = (m) => { r.ok = false; r.problems.push(m); };
      let L;
      try { L = await link(spec, { base }); } catch (e) { bad(String(e.message || e)); out.push(r); continue; }
      r.url = L.url.replace(base, ARK_URL);
      const page = await ctx.newPage();
      const errors = [];
      page.on('pageerror', (e) => errors.push(String(e.message || e)));
      await page.goto('about:blank');
      await page.goto(L.url);
      try { await page.waitForFunction('window.__arkitekReady === true', null, { timeout: 30000 }); } catch (e) { bad('Arkitek did not become ready'); }
      await page.waitForTimeout(150);
      const got = await page.evaluate(async ({ kind, id }) => {
        const A = window.Arkitek, pg = A.app && A.app.page;
        const toast = [...document.querySelectorAll('.toast')].map((t) => t.textContent).join(' | ');
        if (kind === 'topic') { const p = pg && pg.player; return { hash: location.hash, toast, id: p && p.t && p.t.id, input: p && JSON.parse(JSON.stringify(p.input)), frames: p && p.frames ? p.frames.length : null }; }
        if (kind === 'lab') { const l = pg && pg.lab; return { hash: location.hash, toast, id: l && l.lab && l.lab.id, values: l && JSON.parse(JSON.stringify(l.values)), seed: l && l.seed, frames: l && l.frames ? l.frames.length : null, error: l && l.res && l.res.error ? String(l.res.error.msg || l.res.error) : null }; }
        return { hash: location.hash, toast, title: document.title, text: (document.querySelector('#main h1') || {}).textContent || '' };
      }, { kind: L.kind, id: L.id });
      r.page = { hash: got.hash, toast: got.toast, frames: got.frames };
      if (errors.length) bad('page errors: ' + errors.slice(0, 3).join('; '));
      if (/could not|no topic called|no lab called|no page called|damaged|does not look like|There is no/i.test(got.toast + ' ' + (got.text || ''))) bad('Arkitek says: ' + (got.toast || got.text));
      if (L.kind === 'topic') {
        if (got.id !== L.id) bad('opened topic ' + got.id + ', wanted ' + L.id);
        else if (JSON.stringify(got.input) !== JSON.stringify(L.input)) bad('the topic opened with input ' + JSON.stringify(got.input).slice(0, 300) + ', the link carries ' + JSON.stringify(L.input).slice(0, 300));
      } else if (L.kind === 'lab') {
        if (got.id !== L.id) bad('opened lab ' + got.id + ', wanted ' + L.id);
        else if (JSON.stringify(got.values) !== JSON.stringify(L.setup)) bad('the lab opened with a different setup: ' + JSON.stringify(got.values).slice(0, 300));
        if (got.seed !== L.seed) bad('seed ' + got.seed + ', link has ' + L.seed);
        if (got.error) bad('the lab reports: ' + got.error);
        if (!got.frames) bad('the lab drew no frames');
        // the page's own encoder makes the same code
        const code = await page.evaluate(async (o) => window.Arkitek.Share.pack(o), { lab: L.id, setup: L.setup, seed: L.seed });
        r.samePack = code === /s=(P1\.[A-Za-z0-9_-]+)/.exec(L.hash)[1];
        if (!r.samePack) {
          // Chromium's deflate and node's make different (equally valid) bytes; the payloads must be identical
          const back = await page.evaluate(async (c) => window.Arkitek.Share.unpack(c), code);
          r.samePayload = JSON.stringify(back) === JSON.stringify({ lab: L.id, setup: L.setup, seed: L.seed });
          if (!r.samePayload) bad('the page packs this setup into a different payload');
        }
      } else if (!new RegExp('^#' + L.kind + '=').test(got.hash)) bad('landed on ' + got.hash);
      log((r.ok ? 'ok   ' : 'FAIL ') + name + ' ' + (r.problems.join('; ') || '') + (r.samePack === false ? ' (same payload, browser deflate bytes differ)' : ''));
      await page.close();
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
    if (!args.length) { console.error('usage: arklink.mjs [--json|--verify] SPEC.json ... | --decode URL'); process.exit(2); }
    if (dec) { console.log(JSON.stringify(await decode(args[0]), null, 1)); return; }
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
  })().catch((e) => { console.error('arklink: ' + (e.message || e)); process.exit(1); });
}
