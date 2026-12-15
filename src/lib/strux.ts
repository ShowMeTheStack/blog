// Strux integration: "Watch this in Strux" buttons (<StruxReplay input="verify/strux/x.json" label="..." />, optionally
// with topic="id" to state what the input is for) and links into Strux's topics, courses and side-by-side comparisons
// (strux:topic/<id>, strux:course/<id>[/<k>], strux:compare/<a>,<b>, in [!STRUX] Practice callouts).
//
// The replay link is made at build time by kit/strux/struxlink.mjs, the same encoder used to check the examples, so the
// link the reader clicks opens exactly the input that was run in Strux's engine and compared with the chapter's
// numbers. Lookup order for the encoder: $STRUXLINK_MODULE, ../kit/strux/struxlink.mjs next to the site (the blog
// workspace), then content/kit/struxlink.mjs (the vendored copy used when the site repository builds on its own; it
// lays the defaults over from content/strux-defaults.json, which scripts/vendor-content.mjs copies next to it).
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { visit } from 'unist-util-visit';

export const STRUX_URL = 'https://strux.jyotiprakash.org/';

type Spec = Record<string, unknown> & { topic?: string };
type StruxLinkModule = {
  link: (spec: Spec, opts?: object) => Promise<{ url: string; kind: string; id: string; warnings: string[] }>;
  normalSpec: (spec: Spec) => { kind: string; id: string };
};
const here = (() => { try { return path.dirname(fileURLToPath(import.meta.url)); } catch { return process.cwd(); } })();
const firstExisting = (cands: (string | undefined)[]) => (cands.filter(Boolean) as string[]).find((c) => fs.existsSync(c)) || null;

let modPromise: Promise<StruxLinkModule> | null = null;
function struxlink(): Promise<StruxLinkModule> {
  if (modPromise) return modPromise;
  const found = firstExisting([
    process.env.STRUXLINK_MODULE,
    path.resolve(here, '../../../kit/strux/struxlink.mjs'),
    path.resolve(process.cwd(), '../kit/strux/struxlink.mjs'),
    path.resolve(process.cwd(), 'content/kit/struxlink.mjs'),
    path.resolve(here, '../../content/kit/struxlink.mjs'),
  ]);
  if (!found) throw new Error('[strux] kit/strux/struxlink.mjs not found');
  modPromise = import(/* @vite-ignore */ pathToFileURL(found).href) as Promise<StruxLinkModule>;
  return modPromise;
}

const esc = (s: string) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

/** <StruxReplay input="verify/strux/x.json" [topic="id"] [label="..."] /> on its own line or inline */
export const STRUX_REPLAY_RE = /^<StruxReplay\b([^>]*?)\/?>(?:\s*<\/StruxReplay>)?$/;
function parseAttrs(s: string) {
  const out: Record<string, string> = {};
  for (const m of s.matchAll(/([A-Za-z_-]+)\s*=\s*(?:"([^"]*)"|'([^']*)')/g)) out[m[1]] = m[2] ?? m[3] ?? '';
  return out;
}

/** The spec a StruxReplay names, relative to the chapter folder. */
export function readStruxSpec(dir: string, attrs: Record<string, string>): Spec {
  const rel = attrs.input || '';
  if (!rel) throw new Error('no input="verify/strux/<name>.json"');
  const abs = path.resolve(dir, rel);
  if (!abs.startsWith(path.resolve(dir) + path.sep)) throw new Error('outside the chapter: ' + rel);
  if (!fs.existsSync(abs)) throw new Error('missing: ' + rel);
  return JSON.parse(fs.readFileSync(abs, 'utf8')) as Spec;
}

// three bars of different heights (a sort in progress)
const MARK = '<svg viewBox="0 0 16 16" width="14" height="14"><rect x="2" y="8" width="3" height="6" rx=".6" fill="currentColor"/><rect x="6.5" y="3" width="3" height="11" rx=".6" fill="currentColor"/><rect x="11" y="6" width="3" height="8" rx=".6" fill="currentColor"/></svg>';

async function replayHtml(attrs: Record<string, string>, dir: string, block: boolean) {
  const label = attrs.label || 'Watch this in Strux';
  const rel = attrs.input || '';
  try {
    const spec = readStruxSpec(dir, attrs);
    const mod = await struxlink();
    const n = mod.normalSpec(spec);
    if (attrs.topic && n.id !== attrs.topic) throw new Error(`topic="${attrs.topic}" but ${rel} is for topic ${n.id}`);
    const L = await mod.link(spec);
    for (const w of L.warnings) console.warn(`[strux] StruxReplay input="${rel}": ${w}`);
    const a = `<a class="strux-replay" href="${esc(L.url)}" target="_blank" rel="noopener" data-strux-input="${esc(rel)}" data-strux-topic="${esc(L.id)}">`
      + `<span class="strux-replay-mark" aria-hidden="true">${MARK}</span>`
      + `<span class="strux-replay-label">${esc(label)}</span><span class="strux-replay-ext" aria-hidden="true">↗</span>`
      + `<span class="visually-hidden"> (opens Strux in a new tab)</span></a>`;
    return block ? `<p class="strux-replay-row">${a}</p>` : a;
  } catch (e) {
    console.warn(`[strux] StruxReplay input="${rel}": ${(e as Error).message}`);
    const s = `<span class="strux-replay strux-replay-broken" data-strux-input="${esc(rel)}">${esc(label)} (unavailable)</span>`;
    return block ? `<p class="strux-replay-row">${s}</p>` : s;
  }
}

/** remark: <StruxReplay .../> on its own line (a button row) or inside a paragraph. */
export function remarkStruxReplay(opts: { dir: string }) {
  return async (tree: any) => {
    const jobs: Promise<void>[] = [];
    visit(tree, 'html', (node: any, _i, parent: any) => {
      const m = String(node.value).trim().match(STRUX_REPLAY_RE);
      if (!m) return;
      const block = !parent || parent.type === 'root' || parent.type === 'blockquote' || parent.type === 'listItem';
      jobs.push(replayHtml(parseAttrs(m[1]), opts.dir, block).then((h) => { node.value = h; }));
    });
    await Promise.all(jobs);
  };
}

// ---------- plain links: strux:topic/<id>, strux:course/<id>[/<k>], strux:compare/<a>,<b> ---------------------------
const KIND_LABEL: Record<string, string> = { topic: 'Topic', course: 'Course', compare: 'Compare', page: 'Strux' };

/** strux:<kind>/<...> or a full Strux URL -> {url, kind, id} */
export function struxHref(href: string): { url: string; kind: string; id: string | null } | null {
  const m = /^strux:(topic|course|compare)\/([a-z0-9][a-z0-9-]*(?:\/\d+|,[a-z0-9][a-z0-9-]*)?)$/.exec(href);
  if (m) return { url: STRUX_URL + '#' + m[1] + '=' + m[2], kind: m[1], id: m[2] };
  if (!href.startsWith(STRUX_URL) && !href.startsWith(STRUX_URL.replace(/\/$/, '') + '#') && href !== STRUX_URL.replace(/\/$/, '')) return null;
  let h = href.includes('#') ? href.slice(href.indexOf('#') + 1) : '';
  try { h = decodeURIComponent(h); } catch { /* as is */ }
  const r = /^(topic|course|compare)=([^?]+)/.exec(h);
  if (r) return { url: href, kind: r[1], id: r[2] };
  return { url: href, kind: 'page', id: null };
}

/** rehype: Strux links open in a new tab and carry their kind (a tag in [!STRUX] callouts). */
export function rehypeStruxAnchors() {
  return (tree: any) => visit(tree, 'element', (node: any) => {
    if (node.tagName !== 'a' || typeof node.properties?.href !== 'string') return;
    const cls: string[] = node.properties.className ?? [];
    if (cls.includes?.('strux-replay')) return;
    const p = struxHref(node.properties.href);
    if (!p) return;
    node.properties.href = p.url;
    node.properties.target = '_blank';
    node.properties.rel = 'noopener';
    node.properties.className = [...cls, 'strux-ref', `strux-ref-${p.kind}`];
    node.properties.dataStruxKind = KIND_LABEL[p.kind] || 'Strux';
    if (p.id) node.properties.dataStruxId = p.id;
  });
}
