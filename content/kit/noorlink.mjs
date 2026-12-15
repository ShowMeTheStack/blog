#!/usr/bin/env node
// noorlink.mjs: deep links into Nooral (https://nooral.jyotiprakash.org), the owner's machine-learning workbench. The
// formats are Nooral's own (~/nooral/src/app):
//
//   topic       #topic=<id>?<input>=<encodeURIComponent(JSON)>&...   TopicPlayer.share() in topic-player.js: every
//                                                                     input of the topic, in the topic's input order
//   workflow    #share=N1.z<base64url(deflate-raw(JSON))>            Shell.share('canvas', doc) and Share.pack() in
//   playground  (the same, kind 'playground', setup cleaned by PG.clean)   share.js: {v: 1, d: {kind, data}}
//   text lab    (the same, kind 'textlab', {tab, bpe, gpt, sample})
//   lesson #lesson=<id>   exercise #exercise=<id>   challenge, course, tour, part   page: #canvas, #playground, ...
//
// Nooral bug worked around here (reported to the owner; ~/nooral untouched): App.route() decodes the WHOLE hash with
// decodeURIComponent before openTopic() splits it on '?' and '&' and decodes each value again, so a value whose JSON
// holds ? & % (Nooral's own Share button writes it encoded once) loses its input and the page silently opens the
// defaults. A JSON value that contains any of ? & % # = + is therefore encoded TWICE; every other value keeps the
// single encoding the Share button writes, so ordinary links are byte for byte what Nooral itself makes. link()
// checks the round trip through a copy of Nooral's parsing either way.
//
// A spec (verify/nooral/<name>.json, or an object) is one of
//   {"topic": "p09-backprop", "input": {...}}       partial input: the rest from the topic's defaults
//   {"topic": "gd-closed", "preset": "<label>"}     the preset's values over the defaults (plus "input" on top)
//   {"workflow": "first-pipeline", "set": {"logistic1.C": 0.1}}          a sample, with parameters changed
//   {"workflow": {"blocks": [...], "wires": [...]}}                       a whole document
//   {"recipe": "pipeline", "data": {...}, "split": {...} | "cv": {...}, "prepare": [{"type": "scale"}],
//    "model": {"type": "logistic", "C": 1}, "train": {...}, "evaluate": true}                  built block by block
//   {"recipe": "cluster", "data": {...}, "prepare": [...], "model": {"type": "kmeans", "k": 3}}
//   {"playground": {"data": "spirals", "layers": [8, 8], ...}}            {"textlab": {"tab": "bpe", ...}}
// plus optional "step" (the frame noorrun.mjs reports as "step") and "note".
//
// With Nooral present (~/nooral, or NOORAL_ROOT) every link is RESOLVED with Nooral's own code (S.inputOf,
// S.checkInput, WF.add/WF.connect/WF.problems, PG.clean, S.Share.pack). Without it (the site build on a machine with no
// ~/nooral) the same links are made from nooral-defaults.json (written by `noorlink.mjs --defaults OUT`, vendored
// with the site); inputs are then not checked (resolved: 'defaults').
//
// CLI
//   node kit/nooral/noorlink.mjs SPEC.json [...]            prints the link of each spec
//   node kit/nooral/noorlink.mjs --json SPEC.json           prints {url, hash, kind, id, input | doc | setup, ...}
//   node kit/nooral/noorlink.mjs --decode LINK              prints what a link carries
//   node kit/nooral/noorlink.mjs --verify SPEC.json [...]   opens each link in Nooral's built page (Playwright over a
//                                                           pipe, page served by page.route; no server, no port)
//   node kit/nooral/noorlink.mjs --defaults OUT.json        writes the defaults file the site uses without ~/nooral
import fs from 'node:fs';
import path from 'node:path';

export const NOORAL_URL = 'https://nooral.jyotiprakash.org/';
export const PREFIX = 'N1.';
const RESERVED = /[?&%#=+]/;

// ---- Share.pack / Share.unpack (share.js), the same algorithm, for use without Nooral ------------------------------
const b64url = (bytes) => Buffer.from(bytes).toString('base64').replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
const unb64url = (s) => new Uint8Array(Buffer.from(s.replace(/-/g, '+').replace(/_/g, '/'), 'base64'));
async function pipe(bytes, stream) { return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(stream)).arrayBuffer()); }
/** Any JSON-able value to a share code: Nooral's own S.Share.pack when Nooral is loaded, else the same algorithm. */
export async function pack(obj) {
  const S = await noor();
  if (S && S.Share && S.Share.pack) return S.Share.pack(obj);
  const raw = new TextEncoder().encode(JSON.stringify({ v: 1, d: obj }));
  return PREFIX + 'z' + b64url(await pipe(raw, new CompressionStream('deflate-raw')));
}
/** The same algorithm as Share.pack, never Nooral's own (to test that both agree). */
export async function packOwn(obj) {
  const raw = new TextEncoder().encode(JSON.stringify({ v: 1, d: obj }));
  return PREFIX + 'z' + b64url(await pipe(raw, new CompressionStream('deflate-raw')));
}
/** A code, or a whole link holding one, back to the value (Share.unpack). */
export async function unpack(str) {
  const m = /(N1\.[zr][A-Za-z0-9_-]+)/.exec(String(str || ''));
  if (!m) throw new Error('not a Nooral share code');
  const body = m[1].slice(PREFIX.length);
  let raw = unb64url(body.slice(1));
  if (body[0] === 'z') raw = await pipe(raw, new DecompressionStream('deflate-raw'));
  const obj = JSON.parse(new TextDecoder().decode(raw));
  if (!obj || obj.v !== 1) throw new Error('unsupported share code');
  return obj.d;
}

// ---- topic links ---------------------------------------------------------------------------------------------------
const encValue = (v) => { const js = JSON.stringify(v); const e = encodeURIComponent(js); return RESERVED.test(js) ? encodeURIComponent(e) : e; };
/** 'topic=...' without the '#': entries in the order given (pass the topic's input order). */
export function topicHash(id, input) {
  const q = Object.entries(input || {}).map(([k, v]) => k + '=' + encValue(v)).join('&');
  return 'topic=' + id + (q ? '?' + q : '');
}
/** What Nooral reads from a topic link: App.route() decodes the whole hash, then openTopic() splits and parses. */
export function parseTopicHash(hash) {
  let h = String(hash).replace(/^[^#]*#/, '');
  try { h = decodeURIComponent(h.replace(/^\/?/, '')); } catch (e) { h = h.replace(/^\/?/, ''); }
  if (!/^topic[=/]/.test(h)) return null;
  const [id, q] = h.slice(6).split('?');
  const given = {};
  if (q) for (const part of q.split('&')) { const i = part.indexOf('='); if (i < 0) continue; try { given[part.slice(0, i)] = JSON.parse(decodeURIComponent(part.slice(i + 1))); } catch (e) { /* ignored, as Nooral does */ } }
  return { id, input: given };
}

// ---- Nooral, when present; else the defaults file ------------------------------------------------------------------
let noorPromise = null;
export async function noor() {
  if (noorPromise) return noorPromise;
  noorPromise = (async () => {
    if (process.env.NOORAL_LINK_NO_NOORAL) return null;
    try {
      const c = await import('./noorcommon.mjs');
      if (!c.haveNooral()) return null;
      return c.loadNooral();
    } catch (e) { return null; }
  })();
  return noorPromise;
}

let defaultsCache;
/** plan/nooral-defaults.json (or $NOORAL_DEFAULTS, or the vendored content/nooral-defaults.json) */
export function noorDefaults() {
  if (defaultsCache !== undefined) return defaultsCache;
  const here = path.dirname(new URL(import.meta.url).pathname);
  const c = [process.env.NOORAL_DEFAULTS, path.resolve(here, '../../plan/nooral-defaults.json'), path.resolve(here, '../nooral-defaults.json'),
    path.resolve(process.cwd(), 'content/nooral-defaults.json'), path.resolve(process.cwd(), '../plan/nooral-defaults.json')].filter(Boolean).find((f) => fs.existsSync(f));
  defaultsCache = c ? JSON.parse(fs.readFileSync(c, 'utf8')) : null;
  return defaultsCache;
}

const clone = (o) => JSON.parse(JSON.stringify(o));
const val = (v) => (typeof v === 'function' ? v() : v);

/** The defaults file: what the encoder needs to make the same links without Nooral. */
export function makeDefaults(S) {
  const WF = S.WF, C = S.Content;
  const ids = (m) => [...m.keys()].sort();
  return {
    generated: new Date().toISOString().slice(0, 10),
    note: 'Written by kit/nooral/noorlink.mjs --defaults from ~/nooral (read only). Used by the site build where ~/nooral is absent.',
    topics: Object.fromEntries(S.topics.map((t) => [t.id, { inputs: (t.inputs || []).map((i) => [i.id, clone(val(i.def) === undefined ? null : val(i.def))]), presets: (t.presets || []).map((p) => [p.label, clone(p.values)]) }])),
    samples: Object.fromEntries([...WF.samples.keys()].map((id) => [id, clone(WF.sample(id))])),
    blocks: Object.fromEntries(WF.list().map((b) => [b.type, clone(WF.defaults(b.type))])),
    playground: clone(S.PG.defaults()),
    textlab: { tabs: ['bpe', 'gpt', 'sample'] },
    ids: { lesson: ids(C.lessons), exercise: ids(C.exercises), challenge: ids(C.challenges), course: ids(C.courses), tour: ids(C.tours), part: S.parts.map((p) => p.id).concat(S.parts.map((p) => String(p.n))) },
  };
}

/** The defaults-file version of Nooral's WF.fromJSON + WF.adopt (blocks get every parameter, wires their ids). */
function adoptFromDefaults(D, obj) {
  if (!obj || !Array.isArray(obj.blocks) || !Array.isArray(obj.wires)) throw new Error('This is not a Nooral workflow.');
  const defs = (type, given) => { const o = {}; for (const [k, d] of Object.entries(D.blocks[type] || {})) o[k] = given && given[k] !== undefined ? given[k] : clone(d); if (given) for (const k of Object.keys(given)) if (!(k in o)) o[k] = given[k]; return o; };
  const doc = Object.assign({ v: 1, name: 'Untitled workflow', seed: 1, blocks: [], wires: [] }, obj, { v: 1 });
  doc.blocks = obj.blocks.filter((b) => b && b.id && b.type).map((b) => ({ id: String(b.id), type: String(b.type), params: defs(b.type, b.params || {}), x: +b.x || 0, y: +b.y || 0, label: b.label }));
  const has = (id) => doc.blocks.some((b) => b.id === id);
  doc.wires = obj.wires.filter((w) => w && w.from && w.to && has(w.from[0]) && has(w.to[0])).map((w) => Object.assign({ id: w.id || 'w' + w.from.join('.') + '-' + w.to.join('.'), from: [String(w.from[0]), String(w.from[1])], to: [String(w.to[0]), String(w.to[1])] }, Array.isArray(w.via) ? { via: w.via.map((p) => [+p[0], +p[1]]) } : {}));
  // WF.adopt keeps the lanes ({x, y} points) the tidy-up left on the sample's wires
  const via = new Map(obj.wires.filter((w) => w && w.via).map((w) => [w.from.join('.') + '>' + w.to.join('.'), w.via]));
  for (const w of doc.wires) { const v = via.get(w.from.join('.') + '>' + w.to.join('.')); if (v) w.via = clone(v); }
  return clone(doc);
}

// ---- recipes: a workflow built block by block ----------------------------------------------------------------------
const COL = 284, ROW = 120;
/**
 * A recipe to the list of block additions and wires (independent of Nooral, so both modes build the same document).
 *   pipeline  {data: {set, n, noise, seed, size}, split: {test, stratify, seed} | cv: {k, stratify, shuffle, seed},
 *              prepare: [{type, ...params}], model: {type, ...params}, train: {...params}, evaluate: true|false}
 *   cluster   {data, prepare, model: {type: kmeans|dbscan|hierarchical|gmm, ...params}}
 */
export function recipePlan(r) {
  const adds = [], wires = [];
  const count = {};
  const add = (type, params, col, row) => { const base = String(type).replace(/[^a-z0-9]/gi, '').toLowerCase() || 'b'; count[base] = (count[base] || 0) + 1; const id = base + count[base]; adds.push({ id, type, params: params || {}, x: col * COL, y: row * ROW }); return id; };
  const typed = (o, what) => { if (!o || typeof o !== 'object' || !o.type) throw new Error('recipe ' + r.recipe + ': "' + what + '" needs {"type": ...}'); const { type, ...p } = o; return [type, p]; };
  if (!r.data || typeof r.data !== 'object' || !r.data.set) throw new Error('recipe ' + r.recipe + ': "data" needs {"set": ...}');
  const data = add('data', r.data, 0, 1);
  if (r.recipe === 'pipeline') {
    const [mt, mp] = typed(r.model, 'model');
    if (r.cv) {
      let src = [data, 'out'], col = 1;
      for (const p of r.prepare || []) { const [t, pp] = typed(p, 'prepare'); const id = add(t, pp, col++, 1); wires.push([src, [id, 'in']]); src = [id, 'out']; }
      const m = add(mt, mp, col, 0);
      const cv = add('cv', r.cv === true ? {} : r.cv, col + 1, 1);
      wires.push([[m, 'model'], [cv, 'model']], [src, [cv, 'data']]);
      return { adds, wires };
    }
    const split = add('split', r.split === true || !r.split ? {} : r.split, 1, 1);
    wires.push([[data, 'out'], [split, 'in']]);
    let tr = [split, 'train'], te = [split, 'test'], col = 2;
    for (const p of r.prepare || []) { const [t, pp] = typed(p, 'prepare'); const id = add(t, pp, col++, 1); wires.push([tr, [id, 'in']], [te, [id, 'test']]); tr = [id, 'out']; te = [id, 'test']; }
    const m = add(mt, mp, col, 0);
    const train = add('train', r.train || {}, col + 1, 1);
    wires.push([[m, 'model'], [train, 'model']], [tr, [train, 'data']]);
    if (r.evaluate !== false) { const ev = add('evaluate', r.evaluate && typeof r.evaluate === 'object' ? r.evaluate : {}, col + 2, 1); wires.push([[train, 'model'], [ev, 'model']], [te, [ev, 'data']]); }
    return { adds, wires };
  }
  if (r.recipe === 'cluster') {
    let src = [data, 'out'], col = 1;
    for (const p of r.prepare || []) { const [t, pp] = typed(p, 'prepare'); const id = add(t, pp, col++, 1); wires.push([src, [id, 'in']]); src = [id, 'out']; }
    const [mt, mp] = typed(r.model, 'model');
    const m = add(mt, mp, col, 1);
    wires.push([src, [m, 'in']]);
    return { adds, wires };
  }
  throw new Error('unknown recipe ' + JSON.stringify(r.recipe) + ' (pipeline, cluster)');
}
const wireId = (from, to) => 'w' + from[0] + '.' + from[1] + '-' + to[0] + '.' + to[1];

/** A spec (object, or path of a JSON file) to its normal form {kind, id, ...}. */
export function normalSpec(spec) {
  if (typeof spec === 'string') spec = JSON.parse(fs.readFileSync(spec, 'utf8'));
  if (!spec || typeof spec !== 'object' || Array.isArray(spec)) throw new Error('a spec is a JSON object');
  const base = { step: spec.step, note: spec.note };
  if (spec.topic) return Object.assign(base, { kind: 'topic', id: spec.topic, input: spec.input || null, preset: spec.preset });
  if (spec.recipe) return Object.assign(base, { kind: 'workflow', form: 'recipe', id: null, recipe: spec });
  if (typeof spec.workflow === 'string') return Object.assign(base, { kind: 'workflow', form: 'sample', id: spec.workflow, set: spec.set || null });
  if (spec.workflow && typeof spec.workflow === 'object') return Object.assign(base, { kind: 'workflow', form: 'doc', id: null, doc: spec.workflow, set: spec.set || null });
  if (spec.playground !== undefined) return Object.assign(base, { kind: 'playground', id: null, setup: spec.playground || {} });
  if (spec.textlab !== undefined) return Object.assign(base, { kind: 'textlab', id: null, setup: spec.textlab || {} });
  throw new Error('a spec needs "topic", "workflow", "recipe", "playground" or "textlab"');
}

function applySet(doc, set, has) {
  for (const [k, v] of Object.entries(set || {})) {
    const i = k.indexOf('.');
    if (i < 0) { if (k === 'seed' || k === 'name') { doc[k] = v; continue; } throw new Error('"set" keys are "<block>.<parameter>" (or "seed", "name"): ' + k); }
    const b = doc.blocks.find((x) => x.id === k.slice(0, i));
    if (!b) throw new Error('the workflow has no block ' + JSON.stringify(k.slice(0, i)) + ' (blocks: ' + doc.blocks.map((x) => x.id).join(', ') + ')');
    const p = k.slice(i + 1);
    if (!has(b.type, p)) throw new Error('block ' + b.id + ' (' + b.type + ') has no parameter ' + JSON.stringify(p));
    b.params = Object.assign({}, b.params, { [p]: v });
  }
  return doc;
}

/**
 * The deep link of a spec. Returns {url, hash, kind, id, input | doc | setup, resolved, warnings}.
 * Throws when Nooral is present and the topic, preset, sample, block or input is not one Nooral accepts.
 */
export async function link(spec, { base = NOORAL_URL } = {}) {
  const n = normalSpec(spec);
  const S = await noor();
  const D = S ? null : noorDefaults();
  const out = { kind: n.kind, id: n.id, resolved: S ? 'nooral' : D ? 'defaults' : false, warnings: [] };
  if (!S && D) out.warnings.push('Nooral is not available: defaults from nooral-defaults.json (' + D.generated + '), inputs not checked');
  if (!S && !D) throw new Error('neither Nooral (~/nooral) nor nooral-defaults.json is available');
  if (n.kind === 'topic') {
    let input = n.input || {};
    if (S) {
      const t = S.byId(n.id);
      if (!t) throw new Error('Nooral has no topic ' + JSON.stringify(n.id));
      if (n.preset !== undefined) {
        const p = (t.presets || []).find((x) => x.label === n.preset) || (typeof n.preset === 'number' ? (t.presets || [])[n.preset] : null);
        if (!p) throw new Error('topic ' + n.id + ' has no preset ' + JSON.stringify(n.preset) + ' (presets: ' + (t.presets || []).map((x) => x.label).join('; ') + ')');
        input = Object.assign({}, clone(p.values), n.input || {});
      }
      const unknown = Object.keys(input).filter((k) => !(t.inputs || []).some((i) => i.id === k));
      if (unknown.length) throw new Error('topic ' + n.id + ' has no input ' + unknown.join(', ') + ' (inputs: ' + (t.inputs || []).map((i) => i.id).join(', ') + ')');
      const full = clone(S.inputOf(t, input));
      const err = S.checkInput(t, full);
      if (err) throw new Error('topic ' + n.id + ': Nooral refuses this input (' + err + ') and would open its defaults instead');
      input = full;
    } else {
      const t = D.topics[n.id];
      if (!t) throw new Error('Nooral has no topic ' + JSON.stringify(n.id) + ' (nooral-defaults.json)');
      if (n.preset !== undefined) {
        const p = (t.presets || []).find((x) => x[0] === n.preset) || (typeof n.preset === 'number' ? (t.presets || [])[n.preset] : null);
        if (!p) throw new Error('topic ' + n.id + ' has no preset ' + JSON.stringify(n.preset));
        input = Object.assign({}, clone(p[1]), n.input || {});
      }
      input = Object.fromEntries(t.inputs.map(([k, d]) => [k, input[k] !== undefined ? input[k] : d]));
    }
    out.input = input;
    out.hash = topicHash(n.id, input);
    const back = parseTopicHash('#' + out.hash);
    if (!back || back.id !== n.id || JSON.stringify(back.input) !== JSON.stringify(input)) throw new Error('topic ' + n.id + ': this input does not survive Nooral\'s link parser');
  } else if (n.kind === 'workflow') {
    let doc;
    if (S) {
      const WF = S.WF;
      const has = (type, p) => (WF.def(type) && (WF.def(type).params || []).some((x) => x.id === p));
      if (n.form === 'sample') {
        if (!WF.samples.has(n.id)) throw new Error('Nooral has no sample workflow ' + JSON.stringify(n.id));
        doc = WF.sample(n.id);
      } else if (n.form === 'recipe') {
        const plan = recipePlan(n.recipe);
        doc = WF.newDoc(n.recipe.name || 'A worked example');
        if (n.recipe.seed !== undefined) doc.seed = n.recipe.seed;
        for (const a of plan.adds) {
          if (!WF.def(a.type)) throw new Error('Nooral has no block ' + JSON.stringify(a.type));
          const bad = Object.keys(a.params).filter((p) => !has(a.type, p));
          if (bad.length) throw new Error('block ' + a.type + ' has no parameter ' + bad.join(', ') + ' (parameters: ' + (WF.def(a.type).params || []).map((x) => x.id).join(', ') + ')');
          const b = WF.add(doc, a.type, clone(a.params), a.x, a.y);
          if (b.id !== a.id) throw new Error('internal: block id ' + b.id + ' is not ' + a.id);
        }
        for (const [f, t] of plan.wires) WF.connect(doc, f, t);
      } else doc = n.doc;
      doc = applySet(clone(doc), n.set, has);
      doc = clone(S.WF.adopt(doc));
      const probs = WF.problems(doc);
      if (probs.length) throw new Error('Nooral reports problems in this workflow: ' + probs.map((p) => p.block + ': ' + p.msg).join('; '));
    } else {
      const has = (type, p) => D.blocks[type] && p in D.blocks[type];
      if (n.form === 'sample') {
        if (!D.samples[n.id]) throw new Error('Nooral has no sample workflow ' + JSON.stringify(n.id) + ' (nooral-defaults.json)');
        doc = clone(D.samples[n.id]);
      } else if (n.form === 'recipe') {
        const plan = recipePlan(n.recipe);
        doc = { v: 1, name: n.recipe.name || 'A worked example', seed: n.recipe.seed !== undefined ? n.recipe.seed : 1, blocks: [], wires: [] };
        for (const a of plan.adds) {
          if (!D.blocks[a.type]) throw new Error('Nooral has no block ' + JSON.stringify(a.type) + ' (nooral-defaults.json)');
          doc.blocks.push({ id: a.id, type: a.type, params: Object.assign(clone(D.blocks[a.type]), clone(a.params)), x: a.x, y: a.y });
        }
        for (const [f, t] of plan.wires) { doc.wires = doc.wires.filter((w) => !(w.to[0] === t[0] && w.to[1] === t[1])); doc.wires.push({ id: wireId(f, t), from: f.slice(), to: t.slice() }); }
      } else doc = n.doc;
      doc = adoptFromDefaults(D, applySet(clone(doc), n.set, has));
    }
    out.doc = doc;
    out.hash = 'share=' + (await pack({ kind: 'canvas', data: doc }));
  } else if (n.kind === 'playground') {
    let setup = clone(n.setup || {});
    if (S) {
      // PG.clean is meant to repair a bad setup, but it lays the setup over its defaults object in place
      // (Object.assign(d, c)), so an unknown dataset or activation survives it; check those here
      const PG = S.PG, keys = Object.keys(PG.defaults());
      const unknown = Object.keys(setup).filter((k) => !keys.includes(k));
      if (unknown.length) throw new Error('the playground setup has no field ' + unknown.join(', ') + ' (fields: ' + keys.join(', ') + ')');
      if (setup.data !== undefined && !PG.DATASETS.some(([id]) => id === setup.data)) throw new Error('the playground does not accept data = ' + JSON.stringify(setup.data) + ' (datasets: ' + PG.DATASETS.map(([id]) => id).join(', ') + ')');
      if (setup.act !== undefined && !PG.ACTS[setup.act]) throw new Error('the playground does not accept act = ' + JSON.stringify(setup.act) + ' (activations: ' + Object.keys(PG.ACTS).join(', ') + ')');
      if (setup.features !== undefined && (!Array.isArray(setup.features) || setup.features.some((f) => !PG.FEATURES.some((x) => x.id === f)))) throw new Error('the playground does not accept features = ' + JSON.stringify(setup.features) + ' (features: ' + PG.FEATURES.map((x) => x.id).join(', ') + ')');
      const full = clone(S.PG.clean(setup));
      const changed = Object.keys(setup).filter((k) => JSON.stringify(full[k]) !== JSON.stringify(setup[k]));
      if (changed.length) throw new Error('the playground does not accept ' + changed.map((k) => k + ' = ' + JSON.stringify(setup[k]) + ' (it opens with ' + JSON.stringify(full[k]) + ')').join(', '));
      setup = full;
    } else setup = Object.assign(clone(D.playground), setup);
    out.setup = setup;
    out.hash = 'share=' + (await pack({ kind: 'playground', data: setup }));
  } else if (n.kind === 'textlab') {
    const tabs = S ? ['bpe', 'gpt', 'sample'] : D.textlab.tabs;
    const s = n.setup || {};
    if (!tabs.includes(s.tab)) throw new Error('the text lab has no tab ' + JSON.stringify(s.tab) + ' (tabs: ' + tabs.join(', ') + ')');
    const bad = Object.keys(s).filter((k) => !['tab', 'bpe', 'gpt', 'sample'].includes(k));
    if (bad.length) throw new Error('the text lab setup has no field ' + bad.join(', ') + ' (fields: tab, bpe, gpt, sample)');
    const setup = { tab: s.tab, bpe: s.bpe || {}, gpt: s.gpt || {}, sample: s.sample || {} };
    out.setup = setup;
    out.hash = 'share=' + (await pack({ kind: 'textlab', data: setup }));
  }
  if (out.hash.startsWith('share=')) {
    const back = await unpack(out.hash.slice(6));
    const want = { kind: n.kind === 'workflow' ? 'canvas' : n.kind, data: n.kind === 'workflow' ? out.doc : out.setup };
    if (JSON.stringify(back) !== JSON.stringify(want)) throw new Error('the share code does not unpack to the same document');
  }
  if (n.step !== undefined) out.step = n.step;
  out.url = base.replace(/#.*$/, '') + '#' + out.hash;
  if (out.url.length > 6000) out.warnings.push('the link is ' + out.url.length + ' characters long; Nooral warns that some apps cut links over 6000');
  return out;
}

/** What a link carries: {kind, id, input} for a topic, {kind: 'share', data: {kind, data}} for a share code. */
export async function decode(url) {
  const raw = String(url).replace(/^[^#]*#/, '');
  const t = parseTopicHash('#' + raw);
  if (t) return { kind: 'topic', id: t.id, input: t.input };
  let h = raw;
  try { h = decodeURIComponent(raw); } catch (e) { /* as Nooral */ }
  if (h.startsWith('share=')) return { kind: 'share', data: await unpack(h.slice(6)) };
  const k = /^([a-z]+)[=/](.*)$/.exec(h);
  return k ? { kind: k[1], id: k[2] } : h ? { kind: 'page', id: h } : { kind: 'home' };
}

// ---- verification in Nooral's own page ------------------------------------------------------------------------------
/**
 * Open each spec's link in a built copy of Nooral (Playwright over a pipe; the page served by page.route on the real
 * origin, no server) and read back what the page holds. For a workflow, wait until the canvas is idle and compare
 * every Evaluate block's scores and counts with the headless run. Returns [{name, url, ok, problems: [...]}].
 */
export async function verifyInBrowser(specs, { log = () => {} } = {}) {
  const C = await import('./noorcommon.mjs');
  const R = await import('./noorrun.mjs');
  const { browser, ctx, base } = await C.routedBrowser();
  const out = [];
  try {
    for (const [name, spec] of specs) {
      const r = { name, ok: true, problems: [] };
      const bad = (m) => { r.ok = false; r.problems.push(m); };
      let L;
      try { L = await link(spec, { base }); } catch (e) { bad(String(e.message || e)); out.push(r); continue; }
      r.url = L.url;
      const page = await ctx.newPage();
      const errors = [];
      page.on('pageerror', (e) => errors.push(String(e.message || e)));
      try {
        await page.goto(L.url, { waitUntil: 'load' });
        await page.waitForFunction("window.__nooralReady === true && !/^#share=/.test(location.hash)", null, { timeout: 30000 });
      } catch (e) { bad('Nooral did not become ready: ' + String(e.message || e).split('\n')[0]); }
      await page.waitForTimeout(150);
      let got = {};
      try {
        if (L.kind === 'workflow') await page.evaluate(() => window.Nooral.app.page && window.Nooral.app.page.whenIdle && window.Nooral.app.page.whenIdle());
        got = await page.evaluate(({ kind }) => {
          const N = window.Nooral, pg = N.app && N.app.page;
          const toast = [...document.querySelectorAll('.toast')].map((t) => t.textContent).join(' | ');
          const o = { hash: location.hash, toast };
          if (kind === 'topic') { const p = pg && pg.player; Object.assign(o, { id: p && p.t && p.t.id, input: p && JSON.parse(JSON.stringify(p.input)) }); }
          if (kind === 'workflow' && pg && pg.doc) {
            o.doc = JSON.parse(JSON.stringify(pg.doc));
            const rm = pg.remote || {};
            o.states = Object.fromEntries(Object.entries(rm.states || {}).map(([id, s]) => [id, s.state]));
            o.evaluate = Object.fromEntries(o.doc.blocks.filter((b) => b.type === 'evaluate').map((b) => { const v = (rm.views || {})[b.id] || {}; return [b.id, { scores: v.scores || null, counts: v.counts || null }]; }));
          }
          if (kind === 'playground' && pg) o.setup = JSON.parse(JSON.stringify(pg.cfg));
          if (kind === 'textlab' && pg) o.setup = JSON.parse(JSON.stringify(pg.state)), o.tab = pg.tab;
          return o;
        }, { kind: L.kind });
      } catch (e) { bad('could not read the page: ' + String(e.message || e).split('\n')[0]); }
      r.page = { hash: got.hash, toast: got.toast };
      if (errors.length) bad('page errors: ' + errors.slice(0, 3).join('; '));
      if (/could not|There is no|damaged|does not look like|newer version|this version does not have/i.test(got.toast || '')) bad('Nooral says: ' + got.toast);
      if (L.kind === 'topic') {
        if (got.id !== L.id) bad('opened topic ' + got.id + ', wanted ' + L.id);
        else if (JSON.stringify(got.input) !== JSON.stringify(L.input)) bad('the topic opened with input ' + JSON.stringify(got.input).slice(0, 300) + ', the link carries ' + JSON.stringify(L.input).slice(0, 300));
      } else if (L.kind === 'workflow') {
        if (!got.doc) bad('the canvas did not open');
        else {
          const strip = (d) => JSON.stringify({ name: d.name, seed: d.seed, blocks: d.blocks.map((b) => [b.id, b.type, b.params]), wires: d.wires.map((w) => [w.from, w.to]).sort((a, b) => JSON.stringify(a).localeCompare(JSON.stringify(b))) });
          if (strip(got.doc) !== strip(L.doc)) bad('the canvas holds a different workflow: ' + strip(got.doc).slice(0, 300));
          for (const [id, s] of Object.entries(got.states || {})) if (s === 'error') bad('block ' + id + ' fails in the page');
          const head = await R.run(spec);
          for (const [id, v] of Object.entries(got.evaluate || {})) {
            const want = (head.evaluate || {})[id];
            if (!want) continue;
            const a = R.canon({ scores: v.scores, counts: v.counts }), b = R.canon({ scores: want.scores, counts: want.counts === undefined ? null : want.counts });
            if (JSON.stringify(a) !== JSON.stringify(b)) bad('Evaluate ' + id + ' in the page gives ' + JSON.stringify(a).slice(0, 200) + ', headless ' + JSON.stringify(b).slice(0, 200));
          }
        }
      } else if (L.kind === 'playground') {
        if (JSON.stringify(got.setup) !== JSON.stringify(L.setup)) bad('the playground opened with ' + JSON.stringify(got.setup).slice(0, 300));
      } else if (L.kind === 'textlab') {
        if (got.tab !== L.setup.tab) bad('the text lab opened on tab ' + got.tab + ', wanted ' + L.setup.tab);
      }
      log((r.ok ? 'ok   ' : 'FAIL ') + name + ' ' + (r.problems.join('; ') || ''));
      await page.close();
      out.push(r);
    }
  } finally { await browser.close(); }
  return out;
}

// ---- CLI ------------------------------------------------------------------------------------------------------------
const isMain = process.argv[1] && fs.realpathSync(path.resolve(process.argv[1])) === fs.realpathSync(new URL(import.meta.url).pathname);
if (isMain) {
  const args = process.argv.slice(2);
  const flag = (f) => { const i = args.indexOf(f); if (i < 0) return false; args.splice(i, 1); return true; };
  const asJson = flag('--json'), verify = flag('--verify'), dec = flag('--decode'), defs = flag('--defaults');
  (async () => {
    if (!args.length) { console.error('usage: noorlink.mjs [--json|--verify] SPEC.json ... | --decode LINK | --defaults OUT.json'); process.exit(2); }
    if (dec) { console.log(JSON.stringify(await decode(args[0]), null, 1)); return; }
    if (defs) {
      const S = await noor();
      if (!S) throw new Error('Nooral (~/nooral) is needed to write the defaults');
      fs.writeFileSync(args[0], JSON.stringify(makeDefaults(S)) + '\n');
      console.error('wrote ' + args[0]);
      return;
    }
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
  })().catch((e) => { console.error('noorlink: ' + (e.message || e)); process.exit(1); });
}
