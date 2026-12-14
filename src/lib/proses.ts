// Proses integration: "Replay this in Proses" buttons (<ProsesReplay input="verify/proses/t0.json" label="..." />),
// links into Proses's topics, labs, lessons, exercises and challenges (in [!PROSES] Practice callouts), and "In xv6"
// links into xv6, line by line (inside [!DEEPER] boxes).
//
// The replay link is made at build time by kit/proses/proseslink.mjs, the same encoder used to check the examples, so
// the link the reader clicks opens exactly the input that was run in Proses and compared with the chapter's numbers.
// Lookup order for the encoder: $PROSESLINK_MODULE, ../kit/proses/proseslink.mjs next to the site (the blog
// workspace), then content/kit/proseslink.mjs (the vendored copy used when the site repository builds on its own;
// scripts/vendor-content.mjs copies it there together with the topic and lab defaults it needs).
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { visit } from 'unist-util-visit';

export const PROSES_URL = 'https://proses.jyotiprakash.org/';
export const XV6_URL = 'https://xv6.jyotiprakash.org/';

type Spec = { topic?: string; lab?: string; input?: object; setup?: object; seed?: number };
type ProsesLinkModule = {
  linkForSpec: (spec: Spec, opts?: object) => Promise<{ url: string; kind: string; id: string; warnings: string[] }>;
  prosesRef: (href: string) => { kind: string; id: string | null; url: string } | null;
  loadIndex: (p?: string) => any;
};
const here = (() => { try { return path.dirname(fileURLToPath(import.meta.url)); } catch { return process.cwd(); } })();
const firstExisting = (cands: (string | undefined)[]) => (cands.filter(Boolean) as string[]).find((c) => fs.existsSync(c)) || null;

let modPromise: Promise<ProsesLinkModule> | null = null;
function proseslink(): Promise<ProsesLinkModule> {
  if (modPromise) return modPromise;
  const found = firstExisting([
    process.env.PROSESLINK_MODULE,
    path.resolve(here, '../../../kit/proses/proseslink.mjs'),
    path.resolve(process.cwd(), '../kit/proses/proseslink.mjs'),
    path.resolve(process.cwd(), 'content/kit/proseslink.mjs'),
    path.resolve(here, '../../content/kit/proseslink.mjs'),
  ]);
  if (!found) throw new Error('[proses] kit/proses/proseslink.mjs not found');
  // the defaults the encoder fills in: the workspace index, else the vendored slim copy
  if (!process.env.PROSES_INDEX) {
    const ix = firstExisting([
      path.resolve(here, '../../../plan/proses-index.json'),
      path.resolve(process.cwd(), '../plan/proses-index.json'),
      path.resolve(process.cwd(), 'content/proses-defaults.json'),
      path.resolve(here, '../../content/proses-defaults.json'),
    ]);
    if (ix) process.env.PROSES_INDEX = ix;
  }
  modPromise = import(/* @vite-ignore */ pathToFileURL(found).href) as Promise<ProsesLinkModule>;
  return modPromise;
}

const esc = (s: string) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

/** <ProsesReplay input="verify/proses/x.json" [topic="id" | lab="id"] [label="..."] /> on its own line or inline */
export const PROSES_REPLAY_RE = /^<ProsesReplay\b([^>]*?)\/?>(?:\s*<\/ProsesReplay>)?$/;
export function parseAttrs(s: string) {
  const out: Record<string, string> = {};
  for (const m of s.matchAll(/([A-Za-z_-]+)\s*=\s*(?:"([^"]*)"|'([^']*)')/g)) out[m[1]] = m[2] ?? m[3] ?? '';
  return out;
}

/** The replay spec a ProsesReplay names, relative to the chapter folder (checked against topic=/lab= when given). */
export function readReplaySpec(dir: string, attrs: Record<string, string>): Spec {
  const rel = attrs.input || attrs.src || '';
  if (!rel) throw new Error('no input="verify/proses/<name>.json"');
  const abs = path.resolve(dir, rel);
  if (!abs.startsWith(path.resolve(dir) + path.sep)) throw new Error('outside the chapter: ' + rel);
  if (!fs.existsSync(abs)) throw new Error('missing: ' + rel);
  const spec = JSON.parse(fs.readFileSync(abs, 'utf8')) as Spec;
  if (attrs.topic && spec.topic !== attrs.topic) throw new Error(`topic="${attrs.topic}" but ${rel} is for ${spec.topic ? 'topic ' + spec.topic : 'lab ' + spec.lab}`);
  if (attrs.lab && spec.lab !== attrs.lab) throw new Error(`lab="${attrs.lab}" but ${rel} is for ${spec.lab ? 'lab ' + spec.lab : 'topic ' + spec.topic}`);
  return spec;
}

async function replayHtml(attrs: Record<string, string>, dir: string, block: boolean) {
  const label = attrs.label || 'Replay this in Proses';
  const rel = attrs.input || attrs.src || '';
  try {
    const spec = readReplaySpec(dir, attrs);
    const L = await (await proseslink()).linkForSpec(spec);
    for (const w of L.warnings) console.warn(`[proses] ProsesReplay input="${rel}": ${w}`);
    const a = `<a class="proses-replay" href="${esc(L.url)}" target="_blank" rel="noopener" data-proses-input="${esc(rel)}" data-proses-${L.kind}="${esc(L.id)}">`
      + `<span class="proses-replay-mark" aria-hidden="true"><svg viewBox="0 0 16 16" width="14" height="14"><path d="M4 2.5v11l9-5.5z" fill="currentColor"/></svg></span>`
      + `<span class="proses-replay-label">${esc(label)}</span><span class="proses-replay-ext" aria-hidden="true">↗</span>`
      + `<span class="visually-hidden"> (opens Proses in a new tab)</span></a>`;
    return block ? `<p class="proses-replay-row">${a}</p>` : a;
  } catch (e) {
    console.warn(`[proses] ProsesReplay input="${rel}": ${(e as Error).message}`);
    const s = `<span class="proses-replay proses-replay-broken" data-proses-input="${esc(rel)}">${esc(label)} (unavailable)</span>`;
    return block ? `<p class="proses-replay-row">${s}</p>` : s;
  }
}

/** remark: <ProsesReplay .../> on its own line (a button row) or inside a paragraph. */
export function remarkProsesReplay(opts: { dir: string }) {
  return async (tree: any) => {
    const jobs: Promise<void>[] = [];
    visit(tree, 'html', (node: any, _i, parent: any) => {
      const m = String(node.value).trim().match(PROSES_REPLAY_RE);
      if (!m) return;
      const block = !parent || parent.type === 'root' || parent.type === 'blockquote' || parent.type === 'listItem';
      jobs.push(replayHtml(parseAttrs(m[1]), opts.dir, block).then((h) => { node.value = h; }));
    });
    await Promise.all(jobs);
  };
}

// ---------- plain links: proses:<kind>/<id> and xv6:<path>#<function>|#L<n> | xv6:concept/<id> -------------
const PROSES_KIND_LABEL: Record<string, string> = { topic: 'Topic', lab: 'Lab', setup: 'Lab', lesson: 'Lesson', exercise: 'Exercise', challenge: 'Challenge', course: 'Course', part: 'Part', share: 'Setup', page: 'Proses' };
const PLAIN: Record<string, string> = { topic: 'topic=', lab: 'labs/', lesson: 'lesson=', exercise: 'exercise=', challenge: 'challenge/', course: 'course=', part: 'part=' };

/** proses:topic/<id> (and lab, lesson, exercise, challenge, course, part) or a full Proses URL */
let prosesIndex: any = undefined;
function prosesIx() {
  if (prosesIndex !== undefined) return prosesIndex;
  const p = firstExisting([process.env.PROSES_INDEX, path.resolve(here, '../../../plan/proses-index.json'), path.resolve(process.cwd(), '../plan/proses-index.json'), path.resolve(process.cwd(), 'content/proses-defaults.json'), path.resolve(here, '../../content/proses-defaults.json')]);
  prosesIndex = p ? JSON.parse(fs.readFileSync(p, 'utf8')) : null;
  return prosesIndex;
}
/** proses:setup/<lab>/<n>: the n-th ready-made setup of a lab (its share link from the index) */
function setupHref(lab: string, n: number) {
  const l = prosesIx()?.labs?.find((x: any) => x.id === lab);
  const st = l?.setups?.find((x: any) => x.n === n);
  if (!st) throw new Error(`Proses index has no setup ${n} of lab ${lab}`);
  return { url: st.url as string, kind: 'setup', id: `${lab}/${n}` };
}
export function prosesHref(href: string): { url: string; kind: string; id: string | null } | null {
  const su = /^proses:setup\/([a-z0-9-]+)\/(\d+)$/.exec(href);
  if (su) return setupHref(su[1], +su[2]);
  const m = /^proses:(topic|lab|lesson|exercise|challenge|course|part)\/([A-Za-z0-9][A-Za-z0-9_/-]*)$/.exec(href);
  if (m) return { url: PROSES_URL + '#' + PLAIN[m[1]] + m[2], kind: m[1], id: m[2] };
  if (!href.startsWith(PROSES_URL) && !href.startsWith(PROSES_URL.replace(/\/$/, '') + '#')) return null;
  let h = href.slice(href.indexOf('#') + 1);
  try { h = decodeURIComponent(h); } catch { /* as is */ }
  const r = /^(topic|lesson|exercise|part)[=/]([a-z0-9-]+)/.exec(h) || /^(lab)s?[=/]([a-z0-9-]+)/.exec(h) || /^(challenge)s?[=/]([a-z0-9-]+)/.exec(h) || /^(course)[=/]([a-z0-9-]+)/.exec(h);
  if (r) return { url: href, kind: r[1], id: r[2] };
  return { url: href, kind: /^share=/.test(h) ? 'share' : 'page', id: null };
}

let xv6Index: any = undefined;
function xv6Ix() {
  if (xv6Index !== undefined) return xv6Index;
  const p = firstExisting([process.env.XV6_INDEX, path.resolve(here, '../../../plan/xv6-index.json'), path.resolve(process.cwd(), '../plan/xv6-index.json'), path.resolve(process.cwd(), 'content/xv6-index.json'), path.resolve(here, '../../content/xv6-index.json')]);
  xv6Index = p ? JSON.parse(fs.readFileSync(p, 'utf8')) : null;
  return xv6Index;
}
/** xv6:kernel/proc.c#scheduler, xv6:kernel/proc.c#L429, xv6:kernel/proc.c, xv6:concept/<id>, or a full xv6 URL */
export function xv6Href(href: string): { url: string; label: string } | null {
  if (href.startsWith(XV6_URL)) {
    const m = /src\/(.+?)\.html(?:#L(\d+))?$/.exec(href);
    return { url: href, label: m ? m[1].split('/').pop() + (m[2] ? ':' + m[2] : '') : 'xv6' };
  }
  const m = /^xv6:(.+)$/.exec(href);
  if (!m) return null;
  const ix = xv6Ix();
  const c = /^concept\/([a-z0-9-]+)$/.exec(m[1]);
  if (c) {
    const e = ix && ix.concepts && ix.concepts[c[1]];
    if (!e) throw new Error('xv6 index has no concept ' + c[1]);
    return { url: e.url, label: (e.file || '').split('/').pop() + (e.function ? ' ' + e.function + '()' : '') };
  }
  const [file, frag] = m[1].split('#');
  const f = ix && ix.files && ix.files[file];
  if (ix && !f) throw new Error('xv6 index has no file ' + file);
  const base = f ? f.url : XV6_URL + 'src/' + file + '.html';
  if (!frag) return { url: base, label: file.split('/').pop()! };
  if (/^L\d+$/.test(frag)) return { url: base + '#' + frag, label: file.split('/').pop() + ':' + frag.slice(1) };
  const fn = f && f.functions && f.functions[frag];
  if (ix && !fn) throw new Error('xv6 index has no function ' + frag + ' in ' + file);
  return { url: fn ? fn.url : base, label: frag + (/\.S$/.test(file) ? '' : '()') };
}

/** rehype: Proses links open in a new tab, carry their kind (a tag in [!PROSES] callouts); xv6 links get the
 *  "In xv6" style. */
export function rehypeProsesAnchors() {
  return (tree: any) => visit(tree, 'element', (node: any) => {
    if (node.tagName !== 'a' || typeof node.properties?.href !== 'string') return;
    const cls: string[] = node.properties.className ?? [];
    if (cls.includes?.('proses-replay')) return;
    const href = node.properties.href;
    let p: { url: string; kind: string; id: string | null } | null = null;
    try { p = prosesHref(href); } catch (e) { console.warn('[proses] ' + href + ': ' + (e as Error).message); p = { url: PROSES_URL, kind: 'page', id: null }; }
    if (p) {
      node.properties.href = p.url;
      node.properties.target = '_blank';
      node.properties.rel = 'noopener';
      node.properties.className = [...cls, 'proses-ref', `proses-ref-${p.kind}`];
      node.properties.dataProsesKind = PROSES_KIND_LABEL[p.kind] || 'Proses';
      if (p.id) node.properties.dataProsesId = p.id;
      return;
    }
    let x: { url: string; label: string } | null = null;
    try { x = xv6Href(href); } catch (e) { console.warn('[xv6] ' + href + ': ' + (e as Error).message); x = { url: href.startsWith('xv6:') ? XV6_URL : href, label: 'xv6' }; }
    if (x) {
      node.properties.href = x.url;
      node.properties.target = '_blank';
      node.properties.rel = 'noopener';
      node.properties.className = [...cls, 'xv6-ref'];
      node.properties.dataXv6 = x.label;
      node.properties.title = node.properties.title || 'xv6, line by line: ' + x.label;
    }
  });
}
