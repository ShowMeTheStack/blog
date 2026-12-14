#!/usr/bin/env node
// proseslink.mjs: deep links into Proses (https://proses.jyotiprakash.org), the owner's OS workbench.
//
//   topic links   #topic=<id>?<input>=<encodeURIComponent(JSON)>&...   a topic opened with this input (the topic
//                 player's Share button: ~/proses/src/app/topic-player.js share(), every input in the topic's order)
//   lab links     #labs/<lab>?s=P1.z<base64url(deflate-raw(JSON))>     a lab opened with this setup and seed (the lab's
//                 Share button: src/app/lab-shell.js share() -> src/app/lab-views.js link(); the JSON is
//                 {v: 1, d: {lab, setup, seed}} as src/app/share.js Share.pack writes it)
//   plain links   #topic=<id>  #labs/<lab>  #lesson=<id>  #exercise=<id>  #challenge/<id>  #course=<id>/<k>  #part=<id>
//
// A replay spec (the JSON file a chapter keeps in verify/proses/<name>.json) is one of
//   {"topic": "dl-safety", "input": {"avail": [...], ...}}
//   {"lab": "scheduler", "setup": {...}, "seed": 1}
// plus optional "step" (a 1-based step for screenshots, or "end") and "note". Inputs a spec leaves out take the
// topic's or lab's defaults (from plan/proses-index.json), so the link carries exactly what Proses's own Share
// button would carry. The page parses a topic link by decoding the whole hash once and each value once more
// (src/app/app.js route(), topic-player.js openTopic()); a value whose JSON holds '&', '?', '%' or '#' would not
// survive that, so such a link is written with each value encoded twice, which the page reads back exactly (the
// round trip is checked here for every link).
//
// The encoder has no dependencies, so the site build can import it without Proses present.
//
// CLI
//   node kit/proses/proseslink.mjs SPEC.json                 prints the link
//   node kit/proses/proseslink.mjs --topic ID [--input JSON] | --lab ID [--setup JSON] [--seed N]
//   node kit/proses/proseslink.mjs --decode LINK             prints the spec a link holds
//   node kit/proses/proseslink.mjs --verify SPEC.json        node: the input is valid for Proses (its own checkInput /
//                                                            LabSetup.check), Proses's own Share.unpack reads the code
//   node kit/proses/proseslink.mjs --open SPEC.json [...]    also opens each link in the built page (Playwright,
//                                                            file://) and confirms the stage shows those inputs
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

export const PROSES_URL = 'https://proses.jyotiprakash.org/';
const HERE = path.dirname(fileURLToPath(import.meta.url));
const DEFAULT_INDEX = path.resolve(HERE, '..', '..', 'plan', 'proses-index.json');
const PREFIX = 'P1.';

const b64url = (bytes) => Buffer.from(bytes).toString('base64').replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
const unb64url = (s) => new Uint8Array(Buffer.from(s.replace(/-/g, '+').replace(/_/g, '/'), 'base64'));
async function pipe(bytes, stream) { return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(stream)).arrayBuffer()); }

/** Share.pack (src/app/share.js): any JSON-able value to a code "P1.z..." */
export async function pack(obj) {
  const raw = new TextEncoder().encode(JSON.stringify({ v: 1, d: obj }));
  return PREFIX + 'z' + b64url(await pipe(raw, new CompressionStream('deflate-raw')));
}
/** Share.unpack: a code (or a link holding one) back to the value */
export async function unpack(str) {
  const m = /(P1\.[zr][A-Za-z0-9_-]+)/.exec(String(str || ''));
  if (!m) throw new Error('not a Proses share code');
  const body = m[1].slice(PREFIX.length);
  let raw = unb64url(body.slice(1));
  if (body[0] === 'z') raw = await pipe(raw, new DecompressionStream('deflate-raw'));
  const obj = JSON.parse(new TextDecoder().decode(raw));
  if (!obj || obj.v !== 1) throw new Error('unsupported share code');
  return obj.d;
}

// ------------------------------------------------------------------------------------------- the index (defaults)
let indexCache = null;
export function loadIndex(p = process.env.PROSES_INDEX || DEFAULT_INDEX) {
  if (indexCache && indexCache.path === p) return indexCache.data;
  const data = fs.existsSync(p) ? JSON.parse(fs.readFileSync(p, 'utf8')) : null;
  indexCache = { path: p, data };
  return data;
}
const topicEntry = (idx, id) => (idx && idx.topics ? idx.topics.find((t) => t.id === id) : null);
const labEntry = (idx, id) => (idx && idx.labs ? idx.labs.find((l) => l.id === id) : null);
const clone = (v) => (v === undefined ? v : JSON.parse(JSON.stringify(v)));

/** S.inputOf: every input of the topic in its own order, the given value or the default */
export function fullTopicInput(id, given, idx = loadIndex()) {
  const t = topicEntry(idx, id);
  if (!t) return { input: clone(given || {}), known: false, unknownKeys: [] };
  const o = {};
  for (const i of t.inputs) o[i.id] = given && given[i.id] !== undefined ? clone(given[i.id]) : clone(i.def);
  const unknownKeys = Object.keys(given || {}).filter((k) => !t.inputs.some((i) => i.id === k));
  return { input: o, known: true, unknownKeys };
}
/** LabSetup.merge: the lab's fields in order, the given value or the default (only the lab's own fields) */
export function fullLabSetup(id, given, idx = loadIndex()) {
  const l = labEntry(idx, id);
  if (!l) return { setup: clone(given || {}), known: false, unknownKeys: [] };
  const o = {};
  for (const f of l.fields) o[f.id] = given && given[f.id] !== undefined ? clone(given[f.id]) : clone(f.def);
  const unknownKeys = Object.keys(given || {}).filter((k) => !l.fields.some((f) => f.id === k));
  return { setup: o, known: true, unknownKeys };
}

// ------------------------------------------------------------------------------------------- what the page parses
/** app.js route(): the hash decoded once (as is when it does not decode) */
function routeHash(hash) {
  const h = String(hash).replace(/^#\/?/, '');
  try { return decodeURIComponent(h); } catch { return h; }
}
/** The page's reading of a topic link: {id, given} (topic-player.js openTopic, values it cannot parse dropped) */
export function parseTopicHash(hash) {
  const rest = routeHash(hash);
  if (!/^topic[=/]/.test(rest)) return null;
  const [id, q] = rest.slice(6).split('?');
  const given = {};
  if (q) for (const part of q.split('&')) { const i = part.indexOf('='); if (i < 0) continue; try { given[part.slice(0, i)] = JSON.parse(decodeURIComponent(part.slice(i + 1))); } catch { /* ignored, as the page does */ } }
  return { id, given };
}
/** The page's reading of a lab link: {lab, code} (labs.js open + lab-views.js readLink) */
export function parseLabHash(hash) {
  const rest = routeHash(hash);
  const m = /^labs?[=/]([a-z0-9-]+)(?:[/?](.*))?$/.exec(rest);
  if (!m) return null;
  const c = /(?:^|[?&])s=([A-Za-z0-9._-]+)/.exec(m[2] || '');
  return { lab: m[1], code: c ? c[1] : null };
}
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);

// ------------------------------------------------------------------------------------------- links
/** The hash Proses's topic Share button writes for this input (falls back to double encoding when needed). */
export function topicHash(id, input) {
  const once = Object.entries(input).map(([k, v]) => k + '=' + encodeURIComponent(JSON.stringify(v))).join('&');
  let hash = 'topic=' + id + (once ? '?' + once : '');
  let encoding = 'proses';
  const back = parseTopicHash(hash);
  if (!back || back.id !== id || !same(back.given, input)) {
    const twice = Object.entries(input).map(([k, v]) => k + '=' + encodeURIComponent(encodeURIComponent(JSON.stringify(v)))).join('&');
    hash = 'topic=' + id + (twice ? '?' + twice : '');
    encoding = 'double';
    const b2 = parseTopicHash(hash);
    if (!b2 || b2.id !== id || !same(b2.given, input)) throw new Error('topic ' + id + ': the input does not survive the page\'s link parsing');
  }
  return { hash, encoding };
}
/** The hash Proses's lab Share button writes: labs/<id>?s=<Share.pack({lab, setup, seed})> */
export async function labHash(id, setup, seed = 1) {
  const code = await pack({ lab: id, setup, seed });
  return 'labs/' + id + '?s=' + code;
}

/**
 * spec -> {url, hash, kind: 'topic'|'lab', id, input|setup (complete), seed, encoding, warnings}
 * opts: {base, index}
 */
export async function linkForSpec(spec, opts = {}) {
  const base = opts.base || PROSES_URL;
  const idx = opts.index === undefined ? loadIndex() : opts.index;
  const warnings = [];
  if (spec.topic) {
    const { input, known, unknownKeys } = fullTopicInput(spec.topic, spec.input || {}, idx);
    if (!known) warnings.push('topic ' + spec.topic + ' is not in plan/proses-index.json: only the given inputs are in the link');
    if (unknownKeys.length) warnings.push('topic ' + spec.topic + ' has no input ' + unknownKeys.join(', '));
    const { hash, encoding } = topicHash(spec.topic, input);
    return { url: base + '#' + hash, hash, kind: 'topic', id: spec.topic, input, encoding, warnings };
  }
  if (spec.lab) {
    const { setup, known, unknownKeys } = fullLabSetup(spec.lab, spec.setup || {}, idx);
    if (!known) warnings.push('lab ' + spec.lab + ' is not in plan/proses-index.json: only the given fields are in the link');
    if (unknownKeys.length) warnings.push('lab ' + spec.lab + ' has no field ' + unknownKeys.join(', '));
    const seed = spec.seed === undefined ? 1 : spec.seed;
    const hash = await labHash(spec.lab, setup, seed);
    return { url: base + '#' + hash, hash, kind: 'lab', id: spec.lab, setup, seed, encoding: 'proses', warnings };
  }
  throw new Error('a spec needs "topic" or "lab"');
}
export const readSpec = (p) => JSON.parse(fs.readFileSync(p, 'utf8'));
export async function linkForFile(p, opts = {}) { return linkForSpec(readSpec(p), opts); }

/** A link back to a spec (topic: what the page would read; lab: the packed setup) */
export async function decodeLink(link) {
  const h = String(link).includes('#') ? String(link).slice(String(link).indexOf('#')) : String(link);
  const t = parseTopicHash(h);
  if (t) return { topic: t.id, input: t.given };
  const l = parseLabHash(h);
  if (l && l.code) { const d = await unpack(l.code); return { lab: d.lab, setup: d.setup, seed: d.seed }; }
  if (l) return { lab: l.lab };
  const s = /share=(P1\.[zr][A-Za-z0-9_-]+)/.exec(h);
  if (s) return { share: await unpack(s[1]) };
  throw new Error('not a Proses topic or lab link');
}

/** Plain links: a page of Proses by kind and id (the routes of src/app/*.js) */
export function plainUrl(kind, id, base = PROSES_URL) {
  const map = { topic: 'topic=', lab: 'labs/', lesson: 'lesson=', exercise: 'exercise=', challenge: 'challenge/', course: 'course=', part: 'part=' };
  if (!map[kind]) throw new Error('unknown kind ' + kind);
  return base + '#' + map[kind] + id;
}
/** proses:topic/<id>, proses:lab/<id>, proses:lesson/<id>, ... or a full URL: {kind, id, url} or null */
export function prosesRef(href, base = PROSES_URL) {
  let m = /^proses:(topic|lab|lesson|exercise|challenge|course|part)\/([A-Za-z0-9][A-Za-z0-9_-]*)$/.exec(href);
  if (m) return { kind: m[1], id: m[2], url: plainUrl(m[1], m[2], base) };
  if (!href.startsWith(base) && !href.startsWith(base.replace(/\/$/, '') + '#')) return null;
  const h = routeHash(href.slice(href.indexOf('#') + 1));
  m = /^topic[=/]([a-z0-9-]+)/.exec(h); if (m) return { kind: 'topic', id: m[1], url: href };
  m = /^labs?[=/]([a-z0-9-]+)/.exec(h); if (m) return { kind: 'lab', id: m[1], url: href };
  m = /^(lesson|exercise)[=/]([a-z0-9-]+)/.exec(h); if (m) return { kind: m[1], id: m[2], url: href };
  m = /^challenges?[=/]([a-z0-9-]+)/.exec(h); if (m) return { kind: 'challenge', id: m[1], url: href };
  m = /^course[=/]([a-z0-9-]+)/.exec(h); if (m) return { kind: 'course', id: m[1], url: href };
  m = /^part[=/]([a-z0-9-]+)/.exec(h); if (m) return { kind: 'part', id: m[1], url: href };
  m = /^share=/.exec(h); if (m) return { kind: 'share', id: null, url: href };
  return { kind: 'page', id: null, url: href };
}

// ------------------------------------------------------------------------------------------- checks with Proses
/**
 * Node checks against Proses's own code: the topic or lab exists, Proses's checkInput / LabSetup.check accepts the
 * input (else the page silently falls back to the defaults), Proses's own Share.unpack reads a lab code back to the
 * same setup, and the complete input equals Proses's own inputOf / LabSetup.merge.
 */
export async function verifyInNode(spec, opts = {}) {
  const { loadProses } = await import('./prosescommon.mjs');
  const S = loadProses();
  const L = await linkForSpec(spec, opts);
  const problems = [...L.warnings];
  if (L.kind === 'topic') {
    const t = S.byId(L.id);
    if (!t) return { ok: false, problems: ['Proses has no topic ' + L.id], link: L };
    const given = parseTopicHash('#' + L.hash).given;
    const input = JSON.parse(JSON.stringify(S.inputOf(t, given)));
    if (!same(input, L.input)) problems.push('Proses fills the input differently: ' + JSON.stringify(input));
    const err = S.checkInput(t, S.inputOf(t, given));
    if (err) problems.push('Proses refuses the input (the page would show the defaults): ' + err);
  } else {
    const lab = S.Labs.get(L.id);
    if (!lab) return { ok: false, problems: ['Proses has no lab ' + L.id], link: L };
    const code = parseLabHash('#' + L.hash).code;
    const back = await S.Share.unpack(code);
    if (!same(back, { lab: L.id, setup: L.setup, seed: L.seed })) problems.push("Proses's own Share.unpack reads a different setup");
    const merged = JSON.parse(JSON.stringify(S.LabSetup.merge(lab, back.setup)));
    if (!same(merged, L.setup)) problems.push('Proses merges the setup differently: the index defaults are stale');
    const err = S.LabSetup.check(lab, S.LabSetup.merge(lab, back.setup));
    if (err) problems.push('Proses refuses the setup: ' + err);
  }
  return { ok: !problems.length, problems, link: L };
}

// ------------------------------------------------------------------------------------------- CLI
async function main(argv) {
  let mode = 'link';
  const specs = [];
  let spec = null;
  const opts = {};
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (a === '--topic') spec = Object.assign(spec || {}, { topic: argv[++i] });
    else if (a === '--lab') spec = Object.assign(spec || {}, { lab: argv[++i] });
    else if (a === '--input') spec.input = JSON.parse(argv[++i]);
    else if (a === '--setup') spec.setup = JSON.parse(argv[++i]);
    else if (a === '--seed') spec.seed = +argv[++i];
    else if (a === '--base') opts.base = argv[++i];
    else if (a === '--verify') mode = 'verify';
    else if (a === '--open') mode = 'open';
    else if (a === '--json') opts.json = true;
    else if (a === '--decode') { console.log(JSON.stringify(await decodeLink(argv[++i]), null, 1)); return 0; }
    else if (a === '-h' || a === '--help') { console.log(fs.readFileSync(fileURLToPath(import.meta.url), 'utf8').split('\n').slice(1, 33).join('\n')); return 0; }
    else specs.push({ file: a, spec: readSpec(a) });
  }
  if (spec) specs.push({ file: null, spec });
  if (!specs.length) { console.error('usage: proseslink.mjs SPEC.json | --topic ID [--input JSON] | --lab ID [--setup JSON] [--seed N] [--verify|--open]'); return 2; }
  let bad = 0;
  if (mode === 'open') {
    const { openAndConfirm } = await import('./prosespage.mjs');
    const res = await openAndConfirm(specs.map((s) => s.spec));
    res.forEach((r, k) => { if (!r.ok) bad++; console.log(JSON.stringify({ file: specs[k].file, ok: r.ok, problems: r.problems, url: r.url, shown: r.shown })); });
    return bad ? 1 : 0;
  }
  for (const { file, spec: sp } of specs) {
    if (mode === 'verify') {
      const r = await verifyInNode(sp, opts);
      if (!r.ok) bad++;
      console.log(JSON.stringify({ file, ok: r.ok, problems: r.problems, url: r.link.url, encoding: r.link.encoding }));
    } else {
      const L = await linkForSpec(sp, opts);
      for (const w of L.warnings) console.error('warning: ' + w);
      console.log(opts.json ? JSON.stringify(L) : L.url);
    }
  }
  return bad ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main(process.argv.slice(2)).then((c) => process.exit(c), (e) => { console.error(e.message); process.exit(1); });
}
