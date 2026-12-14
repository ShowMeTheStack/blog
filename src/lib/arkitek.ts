// Arkitek integration: "Replay this in Arkitek" buttons (<ArkitekReplay input="verify/arkitek/x.json" label="..." />,
// optionally with topic="id" or lab="id" to state what the input is for) and links into Arkitek's topics, labs,
// lessons, exercises, parts, courses and challenges (arkitek:<kind>/<id>, in [!ARKITEK] Practice callouts).
//
// The replay link is made at build time by kit/arkitek/arklink.mjs, the same encoder used to check the examples, so the
// link the reader clicks opens exactly the setup that was run in Arkitek's engines and compared with the chapter's
// numbers. Lookup order for the encoder: $ARKLINK_MODULE, ../kit/arkitek/arklink.mjs next to the site (the blog
// workspace), then content/kit/arklink.mjs (the vendored copy used when the site repository builds on its own; it lays
// the defaults over from content/arkitek-defaults.json, which scripts/vendor-content.mjs copies next to it).
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { visit } from 'unist-util-visit';

export const ARKITEK_URL = 'https://arkitek.jyotiprakash.org/';

type Spec = Record<string, unknown> & { topic?: string; lab?: string; recipe?: string };
type ArkLinkModule = {
  link: (spec: Spec, opts?: object) => Promise<{ url: string; kind: string; id: string; warnings: string[] }>;
  normalSpec: (spec: Spec) => { kind: string; id: string };
};
const here = (() => { try { return path.dirname(fileURLToPath(import.meta.url)); } catch { return process.cwd(); } })();
const firstExisting = (cands: (string | undefined)[]) => (cands.filter(Boolean) as string[]).find((c) => fs.existsSync(c)) || null;

let modPromise: Promise<ArkLinkModule> | null = null;
function arklink(): Promise<ArkLinkModule> {
  if (modPromise) return modPromise;
  const found = firstExisting([
    process.env.ARKLINK_MODULE,
    path.resolve(here, '../../../kit/arkitek/arklink.mjs'),
    path.resolve(process.cwd(), '../kit/arkitek/arklink.mjs'),
    path.resolve(process.cwd(), 'content/kit/arklink.mjs'),
    path.resolve(here, '../../content/kit/arklink.mjs'),
  ]);
  if (!found) throw new Error('[arkitek] kit/arkitek/arklink.mjs not found');
  modPromise = import(/* @vite-ignore */ pathToFileURL(found).href) as Promise<ArkLinkModule>;
  return modPromise;
}

const esc = (s: string) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

/** <ArkitekReplay input="verify/arkitek/x.json" [topic="id" | lab="id"] [label="..."] /> on its own line or inline */
export const ARKITEK_REPLAY_RE = /^<ArkitekReplay\b([^>]*?)\/?>(?:\s*<\/ArkitekReplay>)?$/;
export function parseAttrs(s: string) {
  const out: Record<string, string> = {};
  for (const m of s.matchAll(/([A-Za-z_-]+)\s*=\s*(?:"([^"]*)"|'([^']*)')/g)) out[m[1]] = m[2] ?? m[3] ?? '';
  return out;
}

/** The spec an ArkitekReplay names, relative to the chapter folder. */
export function readReplaySpec(dir: string, attrs: Record<string, string>): Spec {
  const rel = attrs.input || attrs.src || '';
  if (!rel) throw new Error('no input="verify/arkitek/<name>.json"');
  const abs = path.resolve(dir, rel);
  if (!abs.startsWith(path.resolve(dir) + path.sep)) throw new Error('outside the chapter: ' + rel);
  if (!fs.existsSync(abs)) throw new Error('missing: ' + rel);
  return JSON.parse(fs.readFileSync(abs, 'utf8')) as Spec;
}

async function replayHtml(attrs: Record<string, string>, dir: string, block: boolean) {
  const label = attrs.label || 'Replay this in Arkitek';
  const rel = attrs.input || attrs.src || '';
  try {
    const spec = readReplaySpec(dir, attrs);
    const mod = await arklink();
    const n = mod.normalSpec(spec);
    if (attrs.topic && !(n.kind === 'topic' && n.id === attrs.topic)) throw new Error(`topic="${attrs.topic}" but ${rel} is for ${n.kind} ${n.id}`);
    if (attrs.lab && !(n.kind === 'lab' && n.id === attrs.lab)) throw new Error(`lab="${attrs.lab}" but ${rel} is for ${n.kind} ${n.id}`);
    const L = await mod.link(spec);
    for (const w of L.warnings) console.warn(`[arkitek] ArkitekReplay input="${rel}": ${w}`);
    const a = `<a class="arkitek-replay" href="${esc(L.url)}" target="_blank" rel="noopener" data-arkitek-input="${esc(rel)}" data-arkitek-${L.kind}="${esc(L.id)}">`
      + `<span class="arkitek-replay-mark" aria-hidden="true"><svg viewBox="0 0 16 16" width="14" height="14"><rect x="4" y="4" width="8" height="8" rx="1.2" fill="none" stroke="currentColor" stroke-width="1.6"/><path d="M6 1.5v2.5M10 1.5v2.5M6 12v2.5M10 12v2.5M1.5 6h2.5M1.5 10h2.5M12 6h2.5M12 10h2.5" stroke="currentColor" stroke-width="1.4" stroke-linecap="round"/></svg></span>`
      + `<span class="arkitek-replay-label">${esc(label)}</span><span class="arkitek-replay-ext" aria-hidden="true">↗</span>`
      + `<span class="visually-hidden"> (opens Arkitek in a new tab)</span></a>`;
    return block ? `<p class="arkitek-replay-row">${a}</p>` : a;
  } catch (e) {
    console.warn(`[arkitek] ArkitekReplay input="${rel}": ${(e as Error).message}`);
    const s = `<span class="arkitek-replay arkitek-replay-broken" data-arkitek-input="${esc(rel)}">${esc(label)} (unavailable)</span>`;
    return block ? `<p class="arkitek-replay-row">${s}</p>` : s;
  }
}

/** remark: <ArkitekReplay .../> on its own line (a button row) or inside a paragraph. */
export function remarkArkitekReplay(opts: { dir: string }) {
  return async (tree: any) => {
    const jobs: Promise<void>[] = [];
    visit(tree, 'html', (node: any, _i, parent: any) => {
      const m = String(node.value).trim().match(ARKITEK_REPLAY_RE);
      if (!m) return;
      const block = !parent || parent.type === 'root' || parent.type === 'blockquote' || parent.type === 'listItem';
      jobs.push(replayHtml(parseAttrs(m[1]), opts.dir, block).then((h) => { node.value = h; }));
    });
    await Promise.all(jobs);
  };
}

// ---------- plain links: arkitek:<kind>/<id> -----------------------------------------------------------------------
const KIND_LABEL: Record<string, string> = { topic: 'Topic', lab: 'Lab', lesson: 'Lesson', exercise: 'Exercise', challenge: 'Challenge', course: 'Course', part: 'Part', share: 'Setup', page: 'Arkitek' };
const PLAIN: Record<string, string> = { topic: 'topic=', lab: 'labs/', lesson: 'lesson=', exercise: 'exercise=', challenge: 'challenge=', course: 'course=', part: 'part=' };

/** arkitek:topic/<id> (and lab, lesson, exercise, challenge, course, part) or a full Arkitek URL */
export function arkitekHref(href: string): { url: string; kind: string; id: string | null } | null {
  const m = /^arkitek:(topic|lab|lesson|exercise|challenge|course|part)\/([A-Za-z0-9][A-Za-z0-9_-]*)$/.exec(href);
  if (m) return { url: ARKITEK_URL + '#' + PLAIN[m[1]] + m[2], kind: m[1], id: m[2] };
  if (!href.startsWith(ARKITEK_URL) && !href.startsWith(ARKITEK_URL.replace(/\/$/, '') + '#')) return null;
  let h = href.slice(href.indexOf('#') + 1);
  try { h = decodeURIComponent(h); } catch { /* as is */ }
  const r = /^(topic|lesson|exercise|part|course|challenge)[=/]([a-z0-9-]+)/.exec(h) || /^(lab)s?[=/]([a-z0-9-]+)/.exec(h);
  if (r) return { url: href, kind: r[1], id: r[2] };
  return { url: href, kind: /^share=/.test(h) ? 'share' : 'page', id: null };
}

/** rehype: Arkitek links open in a new tab and carry their kind (a tag in [!ARKITEK] callouts). */
export function rehypeArkitekAnchors() {
  return (tree: any) => visit(tree, 'element', (node: any) => {
    if (node.tagName !== 'a' || typeof node.properties?.href !== 'string') return;
    const cls: string[] = node.properties.className ?? [];
    if (cls.includes?.('arkitek-replay')) return;
    const p = arkitekHref(node.properties.href);
    if (!p) return;
    node.properties.href = p.url;
    node.properties.target = '_blank';
    node.properties.rel = 'noopener';
    node.properties.className = [...cls, 'arkitek-ref', `arkitek-ref-${p.kind}`];
    node.properties.dataArkitekKind = KIND_LABEL[p.kind] || 'Arkitek';
    if (p.id) node.properties.dataArkitekId = p.id;
  });
}
