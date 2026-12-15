// Nooral integration: "Replay this in Nooral" buttons (<NooralReplay input="verify/nooral/x.json" label="..." />,
// optionally with topic="id" or workflow="sample-id" to state what the input is for) and links into Nooral's topics,
// lessons, exercises, challenges, courses, tours, parts and pages (nooral:<kind>/<id>, in [!NOORAL] Practice callouts).
//
// The replay link is made at build time by kit/nooral/noorlink.mjs, the same encoder used to check the examples, so the
// link the reader clicks opens exactly the input or workflow that was run in Nooral's engines and compared with the
// chapter's numbers. Lookup order for the encoder: $NOORLINK_MODULE, ../kit/nooral/noorlink.mjs next to the site (the
// blog workspace), then content/kit/noorlink.mjs (the vendored copy used when the site repository builds on its own; it
// makes the same links from content/nooral-defaults.json, which scripts/vendor-content.mjs copies next to it).
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { visit } from 'unist-util-visit';

export const NOORAL_URL = 'https://nooral.jyotiprakash.org/';

type Spec = Record<string, unknown> & { topic?: string; workflow?: unknown };
type NoorLinkModule = {
  link: (spec: Spec, opts?: object) => Promise<{ url: string; kind: string; id: string | null; warnings: string[] }>;
  normalSpec: (spec: Spec) => { kind: string; id: string | null };
};
const here = (() => { try { return path.dirname(fileURLToPath(import.meta.url)); } catch { return process.cwd(); } })();
const firstExisting = (cands: (string | undefined)[]) => (cands.filter(Boolean) as string[]).find((c) => fs.existsSync(c)) || null;

let modPromise: Promise<NoorLinkModule> | null = null;
function noorlink(): Promise<NoorLinkModule> {
  if (modPromise) return modPromise;
  const found = firstExisting([
    process.env.NOORLINK_MODULE,
    path.resolve(here, '../../../kit/nooral/noorlink.mjs'),
    path.resolve(process.cwd(), '../kit/nooral/noorlink.mjs'),
    path.resolve(process.cwd(), 'content/kit/noorlink.mjs'),
    path.resolve(here, '../../content/kit/noorlink.mjs'),
  ]);
  if (!found) throw new Error('[nooral] kit/nooral/noorlink.mjs not found');
  modPromise = import(/* @vite-ignore */ pathToFileURL(found).href) as Promise<NoorLinkModule>;
  return modPromise;
}

const esc = (s: string) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

/** <NooralReplay input="verify/nooral/x.json" [topic="id" | workflow="sample-id"] [label="..."] /> */
export const NOORAL_REPLAY_RE = /^<NooralReplay\b([^>]*?)\/?>(?:\s*<\/NooralReplay>)?$/;
function parseAttrs(s: string) {
  const out: Record<string, string> = {};
  for (const m of s.matchAll(/([A-Za-z_-]+)\s*=\s*(?:"([^"]*)"|'([^']*)')/g)) out[m[1]] = m[2] ?? m[3] ?? '';
  return out;
}

function readReplaySpec(dir: string, attrs: Record<string, string>): Spec {
  const rel = attrs.input || attrs.src || '';
  if (!rel) throw new Error('no input="verify/nooral/<name>.json"');
  const abs = path.resolve(dir, rel);
  if (!abs.startsWith(path.resolve(dir) + path.sep)) throw new Error('outside the chapter: ' + rel);
  if (!fs.existsSync(abs)) throw new Error('missing: ' + rel);
  return JSON.parse(fs.readFileSync(abs, 'utf8')) as Spec;
}

const MARK = '<svg viewBox="0 0 16 16" width="14" height="14"><circle cx="3" cy="4" r="1.6" fill="currentColor"/><circle cx="3" cy="12" r="1.6" fill="currentColor"/><circle cx="8" cy="8" r="1.6" fill="currentColor"/><circle cx="13" cy="8" r="1.6" fill="currentColor"/><path d="M4.4 4.7 6.6 7.3M4.4 11.3 6.6 8.7M9.6 8h1.8" stroke="currentColor" stroke-width="1.3" stroke-linecap="round" fill="none"/></svg>';

async function replayHtml(attrs: Record<string, string>, dir: string, block: boolean) {
  const label = attrs.label || 'Replay this in Nooral';
  const rel = attrs.input || attrs.src || '';
  try {
    const spec = readReplaySpec(dir, attrs);
    const mod = await noorlink();
    const n = mod.normalSpec(spec);
    if (attrs.topic && !(n.kind === 'topic' && n.id === attrs.topic)) throw new Error(`topic="${attrs.topic}" but ${rel} is for ${n.kind} ${n.id ?? ''}`);
    if (attrs.workflow && !(n.kind === 'workflow' && n.id === attrs.workflow)) throw new Error(`workflow="${attrs.workflow}" but ${rel} is for ${n.kind} ${n.id ?? '(not a sample)'}`);
    const L = await mod.link(spec);
    for (const w of L.warnings) if (!/^Nooral is not available/.test(w)) console.warn(`[nooral] NooralReplay input="${rel}": ${w}`);
    const data = L.id ? ` data-nooral-${L.kind}="${esc(L.id)}"` : ` data-nooral-kind="${esc(L.kind)}"`;
    const a = `<a class="nooral-replay" href="${esc(L.url)}" target="_blank" rel="noopener" data-nooral-input="${esc(rel)}"${data}>`
      + `<span class="nooral-replay-mark" aria-hidden="true">${MARK}</span>`
      + `<span class="nooral-replay-label">${esc(label)}</span><span class="nooral-replay-ext" aria-hidden="true">↗</span>`
      + `<span class="visually-hidden"> (opens Nooral in a new tab)</span></a>`;
    return block ? `<p class="nooral-replay-row">${a}</p>` : a;
  } catch (e) {
    console.warn(`[nooral] NooralReplay input="${rel}": ${(e as Error).message}`);
    const s = `<span class="nooral-replay nooral-replay-broken" data-nooral-input="${esc(rel)}">${esc(label)} (unavailable)</span>`;
    return block ? `<p class="nooral-replay-row">${s}</p>` : s;
  }
}

/** remark: <NooralReplay .../> on its own line (a button row) or inside a paragraph. */
export function remarkNooralReplay(opts: { dir: string }) {
  return async (tree: any) => {
    const jobs: Promise<void>[] = [];
    visit(tree, 'html', (node: any, _i, parent: any) => {
      const m = String(node.value).trim().match(NOORAL_REPLAY_RE);
      if (!m) return;
      const block = !parent || parent.type === 'root' || parent.type === 'blockquote' || parent.type === 'listItem';
      jobs.push(replayHtml(parseAttrs(m[1]), opts.dir, block).then((h) => { node.value = h; }));
    });
    await Promise.all(jobs);
  };
}

// ---------- plain links: nooral:<kind>/<id> ------------------------------------------------------------------------
const KIND_LABEL: Record<string, string> = { topic: 'Topic', lesson: 'Lesson', exercise: 'Exercise', challenge: 'Challenge', course: 'Course', tour: 'Tour', part: 'Part', playground: 'Playground', textlab: 'Text lab', canvas: 'Canvas', share: 'Setup', page: 'Nooral' };
const PLAIN: Record<string, string> = { topic: 'topic=', lesson: 'lesson=', exercise: 'exercise=', challenge: 'challenge=', course: 'course=', tour: 'tour=', part: 'part=' };
const PAGE: Record<string, [string, string]> = {
  canvas: ['canvas', 'canvas'], playground: ['playground', 'playground'], textlab: ['textlab', 'textlab'], 'textlab-bpe': ['textlab/bpe', 'textlab'],
  'textlab-gpt': ['textlab/gpt', 'textlab'], 'textlab-sample': ['textlab/sample', 'textlab'], challenges: ['challenges', 'page'], learn: ['learn', 'page'], topics: ['topics', 'page'], courses: ['courses', 'page'],
};

/** nooral:topic/<id> (and lesson, exercise, challenge, course, tour, part, page) or a full Nooral URL */
export function nooralHref(href: string): { url: string; kind: string; id: string | null } | null {
  const m = /^nooral:(topic|lesson|exercise|challenge|course|tour|part|page)\/([A-Za-z0-9][A-Za-z0-9_-]*)$/.exec(href);
  if (m && m[1] === 'page') { const p = PAGE[m[2]]; return p ? { url: NOORAL_URL + '#' + p[0], kind: p[1], id: null } : null; }
  if (m) return { url: NOORAL_URL + '#' + PLAIN[m[1]] + m[2], kind: m[1], id: m[2] };
  if (!href.startsWith(NOORAL_URL) && !href.startsWith(NOORAL_URL.replace(/\/$/, '') + '#')) return null;
  let h = href.slice(href.indexOf('#') + 1);
  try { h = decodeURIComponent(h); } catch { /* as is */ }
  const r = /^(topic|lesson|exercise|part|course|tour|challenge)[=/]([a-z0-9-]+)/.exec(h);
  if (r) return { url: href, kind: r[1], id: r[2] };
  if (/^share=/.test(h)) return { url: href, kind: 'share', id: null };
  const pg = /^(playground|textlab|canvas)\b/.exec(h);
  return { url: href, kind: pg ? pg[1] : 'page', id: null };
}

/** rehype: Nooral links open in a new tab and carry their kind (a tag in [!NOORAL] callouts). */
export function rehypeNooralAnchors() {
  return (tree: any) => visit(tree, 'element', (node: any) => {
    if (node.tagName !== 'a' || typeof node.properties?.href !== 'string') return;
    const cls: string[] = node.properties.className ?? [];
    if (cls.includes?.('nooral-replay')) return;
    const p = nooralHref(node.properties.href);
    if (!p) return;
    node.properties.href = p.url;
    node.properties.target = '_blank';
    node.properties.rel = 'noopener';
    node.properties.className = [...cls, 'nooral-ref', `nooral-ref-${p.kind}`];
    node.properties.dataNooralKind = KIND_LABEL[p.kind] || 'Nooral';
    if (p.id) node.properties.dataNooralId = p.id;
  });
}
