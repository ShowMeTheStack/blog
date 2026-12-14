// See integration: "Try it in See" buttons (<SeeLink src="verify/see/swap.c" label="..." />) and links into See's
// lessons and example library (in [!SEE] Practice callouts).
//
// The share payload is made at build time by kit/see/seelink.mjs, the same encoder used to check the examples, so the
// link the reader clicks carries exactly the program that was compiled and run in See. Lookup order for the encoder:
// $SEELINK_MODULE, ../kit/see/seelink.mjs next to the site (the blog workspace), then content/kit/seelink.mjs (the
// vendored copy used when the site repository builds on its own; scripts/vendor-content.mjs copies it there).
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { visit } from 'unist-util-visit';

export const SEE_URL = 'https://see.jyotiprakash.org/';

type SeeLinkModule = { encodeProject: (files: { name: string; text: string }[], opts?: { name?: string; main?: string }) => Promise<string> };
let modPromise: Promise<SeeLinkModule> | null = null;
function seelink(): Promise<SeeLinkModule> {
  if (modPromise) return modPromise;
  const here = (() => { try { return path.dirname(fileURLToPath(import.meta.url)); } catch { return process.cwd(); } })();
  const cands = [
    process.env.SEELINK_MODULE,
    path.resolve(here, '../../../kit/see/seelink.mjs'),
    path.resolve(process.cwd(), '../kit/see/seelink.mjs'),
    path.resolve(process.cwd(), 'content/kit/seelink.mjs'),
    path.resolve(here, '../../content/kit/seelink.mjs'),
  ].filter(Boolean) as string[];
  const found = cands.find((c) => fs.existsSync(c));
  if (!found) throw new Error('[see] kit/see/seelink.mjs not found (looked in ' + cands.join(', ') + ')');
  modPromise = import(/* @vite-ignore */ pathToFileURL(found).href) as Promise<SeeLinkModule>;
  return modPromise;
}

const esc = (s: string) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

/** Attributes of a <SeeLink .../> tag: src (a file, a space-separated list, or a folder), label, name, main. */
export const SEELINK_RE = /^<SeeLink\b([^>]*?)\/?>(?:\s*<\/SeeLink>)?$/;
export function parseSeeLinkAttrs(s: string) {
  const out: Record<string, string> = {};
  for (const m of s.matchAll(/([A-Za-z_-]+)\s*=\s*(?:"([^"]*)"|'([^']*)')/g)) out[m[1]] = m[2] ?? m[3] ?? '';
  return out;
}

/** The files a SeeLink src names, relative to the chapter folder: a .c file, several, or a folder of .c/.h files. */
export function seeLinkFiles(dir: string, src: string) {
  const parts = src.split(/\s+/).filter(Boolean);
  const files: { name: string; text: string; path: string }[] = [];
  let folder: string | null = null;
  for (const p of parts) {
    const abs = path.resolve(dir, p);
    if (!abs.startsWith(path.resolve(dir) + path.sep)) throw new Error('outside the chapter: ' + p);
    if (!fs.existsSync(abs)) throw new Error('missing: ' + p);
    if (fs.statSync(abs).isDirectory()) {
      folder = path.basename(abs);
      for (const n of fs.readdirSync(abs).filter((n) => /\.(c|h)$/.test(n)).sort()) files.push({ name: n, text: fs.readFileSync(path.join(abs, n), 'utf8'), path: path.join(abs, n) });
    } else files.push({ name: path.basename(abs), text: fs.readFileSync(abs, 'utf8'), path: abs });
  }
  return { files, folder };
}

async function seeLinkHtml(attrs: Record<string, string>, dir: string, block: boolean) {
  const label = attrs.label || 'Try it in See';
  const src = attrs.src || '';
  try {
    const { files, folder } = seeLinkFiles(dir, src);
    if (!files.length) throw new Error('no .c files in ' + src);
    const multi = files.length > 1;
    const code = await (await seelink()).encodeProject(files.map(({ name, text }) => ({ name, text })), {
      name: attrs.name || (multi ? folder || path.basename(files[0].name, '.c') : undefined), main: attrs.main,
    });
    const a = `<a class="see-link" href="${SEE_URL}#share=${code}" target="_blank" rel="noopener" data-see-src="${esc(src)}">`
      + `<span class="see-link-mark" aria-hidden="true">C</span><span class="see-link-label">${esc(label)}</span>`
      + `<span class="see-link-ext" aria-hidden="true">↗</span><span class="visually-hidden"> (opens See in a new tab)</span></a>`;
    return block ? `<p class="see-link-row">${a}</p>` : a;
  } catch (e) {
    console.warn(`[see] SeeLink src="${src}": ${(e as Error).message}`);
    const s = `<span class="see-link see-link-broken" data-see-src="${esc(src)}">${esc(label)} (unavailable)</span>`;
    return block ? `<p class="see-link-row">${s}</p>` : s;
  }
}

/** remark: <SeeLink src=... /> on its own line (a button row under the code block above it) or inside a paragraph. */
export function remarkSeeLinks(opts: { dir: string }) {
  return async (tree: any) => {
    const jobs: Promise<void>[] = [];
    visit(tree, 'html', (node: any, _i, parent: any) => {
      const v = String(node.value).trim();
      const m = v.match(SEELINK_RE);
      if (!m) return;
      const block = !parent || parent.type === 'root' || parent.type === 'blockquote' || parent.type === 'listItem';
      jobs.push(seeLinkHtml(parseSeeLinkAttrs(m[1]), opts.dir, block).then((h) => { node.value = h; }));
    });
    await Promise.all(jobs);
  };
}

/** A link into See: see:lesson/<id>, see:example/<cat>/<name>, or a full https://see.jyotiprakash.org/#... URL. */
export function seeHref(href: string): { url: string; kind: 'lesson' | 'example' | 'bug' | 'share' | 'see' } | null {
  let m = href.match(/^see:lesson\/(.+)$/);
  if (m) return { url: SEE_URL + '#lesson=' + encodeURIComponent(m[1]), kind: 'lesson' };
  m = href.match(/^see:example\/(.+)$/);
  if (m) return { url: SEE_URL + '#example=' + encodeURIComponent(m[1]).replace(/%2F/g, '/'), kind: m[1].startsWith('bugs/') ? 'bug' : 'example' };
  if (href.startsWith(SEE_URL) || href.startsWith(SEE_URL.replace(/\/$/, '') + '#')) {
    const h = href.slice(href.indexOf('#'));
    if (h.startsWith('#lesson=')) return { url: href, kind: 'lesson' };
    if (h.startsWith('#example=')) return { url: href, kind: decodeURIComponent(h.slice(9)).startsWith('bugs/') ? 'bug' : 'example' };
    if (h.startsWith('#share=')) return { url: href, kind: 'share' };
    return { url: href, kind: 'see' };
  }
  return null;
}

const KIND_LABEL: Record<string, string> = { lesson: 'Lesson', example: 'Example', bug: 'Find the bug', share: 'Program', see: 'See' };

/** rehype: links into See open in a new tab and carry their kind (styled as a small tag in [!SEE] callouts). */
export function rehypeSeeAnchors() {
  return (tree: any) => visit(tree, 'element', (node: any) => {
    if (node.tagName !== 'a' || typeof node.properties?.href !== 'string') return;
    if ((node.properties.className ?? []).includes?.('see-link')) return;
    const s = seeHref(node.properties.href);
    if (!s) return;
    node.properties.href = s.url;
    node.properties.target = '_blank';
    node.properties.rel = 'noopener';
    node.properties.className = [...(node.properties.className ?? []), 'see-ref', `see-ref-${s.kind}`];
    node.properties.dataSeeKind = KIND_LABEL[s.kind];
  });
}
