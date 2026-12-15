// Markdown -> HTML rendering for chapters, plus extraction of sections (search index, TOC) and inline rendering for quizzes.
import fs from 'node:fs';
import path from 'node:path';
import { unified } from 'unified';
import remarkParse from 'remark-parse';
import remarkGfm from 'remark-gfm';
import remarkMath from 'remark-math';
import remarkRehype from 'remark-rehype';
import rehypeRaw from 'rehype-raw';
import rehypeKatex from 'rehype-katex';
import rehypeStringify from 'rehype-stringify';
import { visit, SKIP } from 'unist-util-visit';
import { toString as mdToString } from 'mdast-util-to-string';
import { toString as hastToString } from 'hast-util-to-string';
import { createHighlighter, type Highlighter } from 'shiki';
import { transformerMetaHighlight, transformerNotationHighlight } from '@shikijs/transformers';
import { remarkSeeLinks, rehypeSeeAnchors } from './see';
import { remarkProsesReplay, rehypeProsesAnchors } from './proses';
import { remarkArkitekReplay, rehypeArkitekAnchors } from './arkitek';
import { remarkNooralReplay, rehypeNooralAnchors } from './nooral';
import { remarkStruxReplay, rehypeStruxAnchors } from './strux';

export interface TocItem { id: string; text: string; depth: number }
export interface Section { anchor: string; heading: string; depth: number; parent?: string; text: string }
export interface RenderResult { html: string; toc: TocItem[]; sections: Section[]; words: number; quizIds: string[]; codeLines: number }

export const slugify = (s: string) =>
  s.toLowerCase().normalize('NFKD').replace(/[̀-ͯ]/g, '').replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '') || 'section';

export const escapeHtml = (s: string) =>
  String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

// ---------- Shiki --------------------------------------------------------------------------------
const LANGS = ['c', 'cpp', 'python', 'java', 'javascript', 'typescript', 'bash', 'shellsession', 'json', 'yaml', 'toml', 'make',
  'asm', 'riscv', 'rust', 'go', 'sql', 'html', 'css', 'verilog', 'vhdl', 'diff', 'ini', 'markdown', 'latex', 'kotlin', 'csharp', 'php', 'ruby', 'haskell', 'scala', 'lua', 'r', 'matlab', 'dockerfile'];
const ALIASES: Record<string, string> = { sh: 'bash', shell: 'bash', zsh: 'bash', console: 'shellsession', js: 'javascript', ts: 'typescript', py: 'python', 'c++': 'cpp', h: 'c', makefile: 'make', yml: 'yaml', plaintext: 'text', txt: 'text', output: 'text', s: 'asm', x86asm: 'asm', tex: 'latex', cs: 'csharp' };
const LABELS: Record<string, string> = { c: 'C', cpp: 'C++', python: 'Python', java: 'Java', javascript: 'JavaScript', typescript: 'TypeScript', bash: 'Shell', shellsession: 'Terminal', json: 'JSON', yaml: 'YAML', make: 'Makefile', asm: 'Assembly', riscv: 'RISC-V', rust: 'Rust', go: 'Go', sql: 'SQL', html: 'HTML', css: 'CSS', verilog: 'Verilog', vhdl: 'VHDL', diff: 'Diff', text: 'Text', latex: 'LaTeX', csharp: 'C#' };

let hlPromise: Promise<Highlighter> | null = null;
const highlighter = () => (hlPromise ??= createHighlighter({ themes: ['github-light', 'github-dark-dimmed'], langs: LANGS }));

function parseMeta(meta: string) {
  const attr = (k: string) => meta.match(new RegExp(`${k}=(?:"([^"]*)"|'([^']*)'|(\\S+))`))?.slice(1).find((x) => x != null);
  return {
    title: attr('title') ?? attr('filename') ?? attr('file'),
    nums: /\b(showLineNumbers|nums|lineNumbers)\b/.test(meta) ? true : /\b(nonums|noLineNumbers)\b/.test(meta) ? false : undefined,
    start: Number(attr('start') ?? 1) || 1,
  };
}

// One highlighter pass shared by the chapter body (async plugin) and quiz strings (sync plugin, highlighter preloaded).
function highlightCodeBlocks(tree: any, hl: Highlighter) {
  const loaded = new Set(hl.getLoadedLanguages());
  const jobs: [any, number, any][] = [];
  visit(tree, 'element', (node: any, index, parent: any) => {
    if (node.tagName !== 'pre' || !parent || index == null) return;
    const code = node.children.find((c: any) => c.tagName === 'code');
    if (!code) return;
    jobs.push([node, index, parent]);
    return SKIP;
  });
  for (const [node, index, parent] of jobs) {
    const code = node.children.find((c: any) => c.tagName === 'code');
    const cls: string[] = code.properties?.className ?? [];
    let lang = (cls.find((c) => c.startsWith('language-')) ?? 'language-text').slice(9).toLowerCase();
    lang = ALIASES[lang] ?? lang;
    const shown = LABELS[lang] ?? lang.toUpperCase();
    if (!loaded.has(lang)) lang = 'text';
    const meta: string = String(code.properties?.dataMeta ?? code.data?.meta ?? '');
    const m = parseMeta(meta);
    const raw = hastToString(code).replace(/\n$/, '');
    const lines = raw.split('\n').length;
    const nums = m.nums ?? (lang !== 'text' && lang !== 'shellsession' && lines >= 4);
    const root: any = hl.codeToHast(raw, {
      lang, themes: { light: 'github-light', dark: 'github-dark-dimmed' }, defaultColor: false,
      meta: { __raw: meta }, transformers: [transformerMetaHighlight(), transformerNotationHighlight()],
    });
    const pre = root.children[0];
    if (lang === 'shellsession') {
      // mark program output (lines without a prompt) so a terminal can show it uncoloured
      visit(pre, 'element', (l: any) => {
        const lc = l.properties?.class ?? l.properties?.className;
        if (l.tagName === 'span' && String(Array.isArray(lc) ? lc.join(' ') : lc).split(' ').includes('line')) {
          if (!/^\s*[$#%>]\s/.test(hastToString(l))) l.properties.class = `${Array.isArray(lc) ? lc.join(' ') : lc} out`;
          return SKIP;
        }
      });
    }
    const cls0 = pre.properties.class ?? pre.properties.className ?? '';
    delete pre.properties.className;
    pre.properties.class = `${Array.isArray(cls0) ? cls0.join(' ') : cls0} ${nums ? 'line-numbers' : 'no-line-numbers'}`;
    pre.properties.tabindex = '0';
    if (m.start !== 1) pre.properties.style = `${pre.properties.style ?? ''};counter-reset:line ${m.start - 1}`;
    const head: any[] = [];
    if (m.title) head.push({ type: 'element', tagName: 'span', properties: { className: ['code-file'] }, children: [{ type: 'text', value: m.title }] });
    head.push({ type: 'element', tagName: 'span', properties: { className: ['code-lang'] }, children: [{ type: 'text', value: shown }] });
    head.push({ type: 'element', tagName: 'button', properties: { type: 'button', className: ['code-copy'], 'aria-label': 'Copy code to clipboard' }, children: [{ type: 'text', value: 'Copy' }] });
    parent.children[index] = {
      type: 'element', tagName: 'figure', properties: { className: ['code-block', m.title ? 'has-file' : ''], 'data-lang': lang },
      children: [{ type: 'element', tagName: 'figcaption', properties: { className: ['code-head'] }, children: head }, pre],
    };
  }
}
function rehypeShiki() {
  return async (tree: any) => highlightCodeBlocks(tree, await highlighter());
}

// ---------- remark plugins -------------------------------------------------------------------------
function remarkCodeMeta() {
  // rehype-raw drops data.meta, so carry the fence meta string as an attribute
  return (tree: any) => visit(tree, 'code', (node: any) => {
    if (node.meta) node.data = { ...(node.data ?? {}), hProperties: { ...(node.data?.hProperties ?? {}), 'data-meta': node.meta } };
  });
}

function remarkHeadingIds() {
  return (tree: any, file: any) => {
    const used = new Set<string>();
    visit(tree, 'heading', (node: any) => {
      let id: string | undefined;
      const last = node.children[node.children.length - 1];
      if (last?.type === 'text') {
        const m = last.value.match(/\s*\{#([A-Za-z0-9_:.\-]+)\}\s*$/);
        if (m) { id = m[1]; last.value = last.value.slice(0, m.index); }
      }
      id ??= slugify(mdToString(node));
      const base = id; let i = 2;
      while (used.has(id)) id = `${base}-${i++}`;
      used.add(id);
      node.data = { ...(node.data ?? {}), id, hProperties: { ...(node.data?.hProperties ?? {}), id } };
    });
    file.data.mdast = tree;
  };
}

// A `*` with a letter or digit on its left is C, not emphasis: "a*b*c", "x*y and z*w", "int *, so a*b". CommonMark
// already refuses intraword `_`; this applies the same rule to `*` in the body and in quiz strings: an emphasis is
// kept as text if its opening run follows a letter/digit, or its closing run sits between two letters/digits.
const ALNUM = /[\p{L}\p{N}]/u;
function remarkNoIntrawordStar() {
  return (tree: any, file: any) => {
    const src = String(file.value ?? '');
    visit(tree, (n: any) => n.type === 'emphasis' || n.type === 'strong', (node: any, index, parent: any) => {
      const a = node.position?.start?.offset, b = node.position?.end?.offset;
      if (!parent || index == null || a == null || b == null || src[a] !== '*') return;
      const d = node.type === 'strong' ? '**' : '*';
      const openIntra = a > 0 && ALNUM.test(src[a - 1]);
      const closeIntra = ALNUM.test(src[b - d.length - 1] ?? '') && ALNUM.test(src[b] ?? '');
      if (!openIntra && !closeIntra) return;
      parent.children.splice(index, 1, { type: 'text', value: d }, ...node.children, { type: 'text', value: d });
      return index + 1;
    });
  };
}

const QUIZ_RE = /^<Quiz\s+id=["']([^"']+)["']\s*\/?>(?:\s*<\/Quiz>)?$/;
function remarkQuizMarkers() {
  return (tree: any, file: any) => {
    const ids: string[] = (file.data.quizIds = []);
    visit(tree, 'html', (node: any) => {
      const m = node.value.trim().match(QUIZ_RE);
      if (!m) return;
      ids.push(m[1]);
      node.value = `<div class="quiz-slot" data-quiz="${escapeHtml(m[1])}"></div>`;
    });
  };
}

const CALLOUT_TITLES: Record<string, string> = {
  note: 'Note', tip: 'Tip', warning: 'Warning', caution: 'Caution', important: 'Important', definition: 'Definition',
  theorem: 'Theorem', lemma: 'Lemma', proof: 'Proof', example: 'Worked example',
  realrun: 'On a real machine', solution: 'Solution', deeper: 'Going deeper',
  see: 'Practice in See',
  proses: 'Practice in Proses',
  arkitek: 'Practice in Arkitek',
  nooral: 'Practice in Nooral',
  strux: 'Practice in Strux',
};
// Callouts whose header shows the kind ("On a real machine") plus an optional author label (the machine, the exercise).
const KIND_LABELLED = new Set(['realrun', 'solution', 'deeper']);
// Collapsible callouts: 'always' starts closed everywhere, 'narrow' starts closed on phones only.
const COLLAPSE: Record<string, 'always' | 'narrow'> = { solution: 'always', deeper: 'narrow' };
const KIND_PREFIX: Record<string, RegExp> = {
  realrun: /^(?:on\s+a\s+real\s+machine|real\s+run)\b\s*(?:[:.,;–—-]\s*)?/i,
  solution: /^(?:show\s+(?:the\s+)?solution|solution)\b\s*(?:[:.,;–—-]\s*)?/i,
  deeper: /^going\s+deeper\b\s*(?:[:.,;–—-]\s*)?/i,
};
const hText = (value: string) => ({ type: 'text', value });
const hSpan = (cls: string, value: string) => ({ type: 'element', tagName: 'span', properties: { className: [cls] }, children: [hText(value)] });

function remarkCallouts() {
  return (tree: any) => {
    let n = 0;
    visit(tree, 'blockquote', (node: any) => {
      const p = node.children[0];
      const t = p?.type === 'paragraph' ? p.children[0] : null;
      if (t?.type !== 'text') return;
      const m = t.value.match(/^\[!([A-Za-z]+)\][ \t]*([^\n]*)(?:\n|$)/);
      if (!m || !(m[1].toLowerCase() in CALLOUT_TITLES)) return;
      const type = m[1].toLowerCase();
      t.value = t.value.slice(m[0].length);
      if (!t.value) p.children.shift();
      if (p.children[0]?.type === 'break') p.children.shift();
      if (!p.children.length) node.children.shift();
      let label = m[2].trim();
      if (KIND_LABELLED.has(type)) {
        // Authors often repeat the kind ("[!DEEPER] Going deeper: the exchange argument"); the header already shows it.
        label = label.replace(KIND_PREFIX[type], '').trim();
        if (label) label = label[0].toUpperCase() + label.slice(1);
        const kind = CALLOUT_TITLES[type];
        const collapse = COLLAPSE[type];
        const cls = ['callout', `callout-${type}`, ...(collapse ? ['callout-collapsible'] : [])];
        node.data = { hName: 'aside', hProperties: { className: cls, 'data-callout': type, ...(collapse ? { 'data-collapse': collapse } : {}) } };
        const head = [hSpan('callout-kind', type === 'solution' && collapse ? 'Show solution' : kind), ...(label ? [hSpan('callout-name', label)] : [])];
        const bodyId = `callout-${type}-${++n}`;
        const title: any = {
          type: 'paragraph', children: [{ type: 'text', value: label ? `${kind}: ${label}` : kind }],
          data: {
            hProperties: { className: ['callout-title'] },
            hChildren: collapse
              ? [{ type: 'element', tagName: 'button', properties: { type: 'button', className: ['callout-toggle'], 'aria-expanded': 'false', 'aria-controls': bodyId }, children: [...head, hSpan('callout-chevron', '')] }]
              : head,
          },
        };
        // The body is wrapped so it can be collapsed; mdast-util-to-hast renders unknown parents as their hName.
        const body = { type: 'calloutBody', data: { hName: 'div', hProperties: { className: ['callout-body'], id: bodyId } }, children: node.children };
        node.children = [title, body];
        return;
      }
      node.data = { hName: 'aside', hProperties: { className: ['callout', `callout-${type}`], 'data-callout': type } };
      node.children.unshift({
        type: 'paragraph', data: { hProperties: { className: ['callout-title'] } },
        children: [{ type: 'text', value: m[2].trim() || CALLOUT_TITLES[type] }],
      });
    });
  };
}

// ---------- rehype enhancements --------------------------------------------------------------------
function svgSize(file: string): [number, number] | null {
  try {
    const head = fs.readFileSync(file, 'utf8').slice(0, 2000);
    const tag = head.match(/<svg[^>]*>/)?.[0] ?? '';
    const vb = tag.match(/viewBox=["']\s*[-\d.]+[\s,]+[-\d.]+[\s,]+([\d.]+)[\s,]+([\d.]+)/);
    if (vb) return [Math.round(+vb[1]), Math.round(+vb[2])];
    const w = tag.match(/\bwidth=["']([\d.]+)/), h = tag.match(/\bheight=["']([\d.]+)/);
    if (w && h) return [Math.round(+w[1]), Math.round(+h[1])];
  } catch { /* missing figure */ }
  return null;
}

export function figureSrc(slug: string, src: string) {
  if (/^(https?:)?\/\//.test(src) || src.startsWith('/') || src.startsWith('data:')) return src;
  return `/${slug}/${src.replace(/^\.\//, '')}`;
}

export function figureSize(dir: string, src: string) {
  return /\.svg$/i.test(src) && !/^(https?:)?\//.test(src) ? svgSize(path.join(dir, src.replace(/^\.\//, ''))) : null;
}

const LONG_ITALIC = 160; // characters; longer all-italic paragraphs are set upright

function rehypeEnhance(opts: { slug: string; dir: string }) {
  // Idempotent: the src is only resolved once (an absolute src is left alone), and size is read from the source SVG.
  const enhanceImg = (img: any) => {
    const src = String(img.properties.src ?? '');
    const size = figureSize(opts.dir, src);
    img.properties.src = figureSrc(opts.slug, src);
    img.properties.loading = 'lazy';
    img.properties.decoding = 'async';
    if (size) { img.properties.width = size[0]; img.properties.height = size[1]; }
  };
  return (tree: any) => {
    let fig = 0;
    visit(tree, 'element', (node: any, index, parent: any) => {
      if (!parent || index == null) return;
      // images -> lazy, sized, absolute paths
      if (node.tagName === 'img') enhanceImg(node);
      // paragraph that holds only an image -> numbered figure with caption and zoom link
      if (node.tagName === 'p') {
        const kids = node.children.filter((c: any) => !(c.type === 'text' && !c.value.trim()));
        if (kids.length === 1 && kids[0].tagName === 'img') {
          const img = kids[0];
          enhanceImg(img); // the figure branch returns SKIP, so the img visitor never reaches this image
          fig++;
          // An italic paragraph right after the image that starts "Figure N." is the author's caption.
          let capNodes: any[] | null = null;
          let j = index + 1;
          while (j < parent.children.length && parent.children[j].type === 'text' && !parent.children[j].value.trim()) j++;
          const nx = parent.children[j];
          if (nx?.tagName === 'p') {
            const k = nx.children.filter((c: any) => !(c.type === 'text' && !c.value.trim()));
            if (k.length === 1 && k[0].tagName === 'em' && /^Figure\s+\d+[.:]/.test(hastToString(k[0]))) {
              capNodes = k[0].children.map((c: any) => ({ ...c }));
              const first = capNodes![0];
              if (first?.type === 'text') first.value = first.value.replace(/^Figure\s+\d+[.:]\s*/, '');
              parent.children[j] = { type: 'text', value: '' };
            }
          }
          const title = img.properties.title ? String(img.properties.title) : '';
          delete img.properties.title;
          const caption = capNodes ?? (title ? [{ type: 'text', value: title }] : []);
          parent.children[index] = {
            type: 'element', tagName: 'figure', properties: { className: ['figure'], id: `figure-${fig}` },
            children: [
              { type: 'element', tagName: 'a', properties: { className: ['figure-zoom'], href: img.properties.src, 'aria-label': `Enlarge figure ${fig}` }, children: [img] },
              { type: 'element', tagName: 'figcaption', properties: caption.length ? {} : { className: ['figure-label-only'] }, children: [
                { type: 'element', tagName: 'span', properties: { className: ['figure-num'] }, children: [{ type: 'text', value: caption.length ? `Figure ${fig}. ` : `Figure ${fig}` }] },
                ...caption,
              ] },
            ],
          };
          return SKIP;
        }
        // A whole paragraph in italics reads as a wall of slanted text. Italics are for short emphasis and figure
        // captions, so a long all-italic paragraph is set upright
        // (bold, code and math inside it are kept).
        if (kids.length === 1 && kids[0].tagName === 'em' && hastToString(kids[0]).length > LONG_ITALIC) {
          node.children = kids[0].children;
          node.properties.className = [...(node.properties.className ?? []), 'italic-unwrapped'];
        }
      }
      if (node.tagName === 'table') {
        parent.children[index] = { type: 'element', tagName: 'div', properties: { className: ['table-wrap'], tabindex: '0', role: 'region', 'aria-label': 'Table (scrolls horizontally)' }, children: [node] };
        return SKIP;
      }
      const cls: string[] = node.properties?.className ?? [];
      if (cls.includes('katex-display')) {
        let tex = '';
        visit(node, 'element', (n: any) => { if (n.tagName === 'annotation') tex = hastToString(n); });
        parent.children[index] = {
          type: 'element', tagName: 'div', properties: { className: ['math-block'], 'data-tex': tex.trim() },
          children: [
            { type: 'element', tagName: 'div', properties: { className: ['math-scroll'], tabindex: '0', role: 'region', 'aria-label': 'Equation' }, children: [node] },
            { type: 'element', tagName: 'button', properties: { type: 'button', className: ['tex-copy'], title: 'Copy LaTeX source', 'aria-label': 'Copy LaTeX source of this equation' }, children: [{ type: 'text', value: 'TeX' }] },
          ],
        };
        return SKIP;
      }
      if (/^h[2-4]$/.test(node.tagName) && node.properties.id) {
        node.children.push({ type: 'element', tagName: 'a', properties: { className: ['h-anchor'], href: `#${node.properties.id}`, 'aria-label': 'Link to this section' }, children: [{ type: 'text', value: '#' }] });
        return SKIP;
      }
      // footnote section: give it a heading users understand
      if (node.tagName === 'section' && node.properties?.dataFootnotes !== undefined) {
        node.properties.className = ['footnotes'];
      }
    });
  };
}

// ---------- section extraction ----------------------------------------------------------------------
const TEX_SYM: Record<string, string> = { times: '×', cdot: '·', le: '≤', leq: '≤', ge: '≥', geq: '≥', ne: '≠', neq: '≠', to: '→', rightarrow: '→', leftarrow: '←', infty: '∞', sum: 'Σ', prod: 'Π', ldots: '…', dots: '…', cdots: '…', langle: '⟨', rangle: '⟩', alpha: 'α', beta: 'β', gamma: 'γ', delta: 'δ', Delta: 'Δ', theta: 'θ', lambda: 'λ', mu: 'μ', pi: 'π', sigma: 'σ', rho: 'ρ', approx: '≈', pm: '±', log: 'log', min: 'min', max: 'max', in: '∈', quad: ' ', qquad: ' ' };
export function cleanTex(t: string) {
  return t.replace(/\\(?:text|mathrm|mathit|mathbf|operatorname|textbf|textit|texttt)\{([^}]*)\}/g, '$1')
    .replace(/\\(?:frac|dfrac|tfrac)\{([^{}]*)\}\{([^{}]*)\}/g, '($1)/($2)')
    .replace(/\\([a-zA-Z]+)/g, (_, c) => (c in TEX_SYM ? ` ${TEX_SYM[c]} ` : ' '))
    .replace(/\\[,;:! ]/g, ' ').replace(/\^\{([^{}]*)\}/g, '^$1').replace(/_/g, '').replace(/[{}&]/g, '').replace(/\\\\/g, ' ')
    .replace(/\s+/g, ' ').replace(/ ([,.;)]) ?/g, '$1 ').replace(/\( /g, '(').trim();
}

function nodeText(n: any): string {
  if (n.type === 'code') return n.value;
  if (n.type === 'math' || n.type === 'inlineMath') return cleanTex(n.value);
  if (n.type === 'html') return n.value.includes('quiz-slot') || n.value.includes('see-link') || n.value.includes('arkitek-replay') || n.value.includes('nooral-replay') || n.value.includes('strux-replay') ? '' : n.value.replace(/<[^>]+>/g, ' ');
  if (n.type === 'image') return n.alt ?? '';
  if (n.type === 'break') return ' ';
  if (n.children) return n.children.map(nodeText).join(n.type === 'paragraph' || n.type === 'heading' || n.type === 'tableCell' ? '' : ' ');
  return n.value ?? '';
}

function extractSections(mdast: any, title: string) {
  const sections: Section[] = [{ anchor: '', heading: title, depth: 1, text: '' }];
  const toc: TocItem[] = [];
  let words = 0, codeLines = 0, h2 = '';
  for (const n of mdast.children) {
    if (n.type === 'heading' && n.depth <= 3) {
      const heading = mdToString(n).trim();
      if (n.depth === 2) h2 = heading;
      sections.push({ anchor: n.data.id, heading, depth: n.depth, parent: n.depth === 3 ? h2 : undefined, text: '' });
      toc.push({ id: n.data.id, text: heading, depth: n.depth });
      continue;
    }
    if (n.type === 'footnoteDefinition') continue;
    const t = nodeText(n).replace(/\s+/g, ' ').trim();
    if (!t) continue;
    if (n.type === 'code') codeLines += n.value.split('\n').length;
    else words += t.split(' ').length;
    const s = sections[sections.length - 1];
    s.text += (s.text ? ' ' : '') + t;
  }
  return { sections: sections.filter((s) => s.text || s.depth > 1), toc, words, codeLines };
}

// ---------- public API ------------------------------------------------------------------------------
export async function renderChapter(src: string, opts: { slug: string; dir: string; title: string }): Promise<RenderResult> {
  const file: any = await unified()
    .use(remarkParse).use(remarkGfm, { singleTilde: false }).use(remarkMath) // "~5 ns" is not strikethrough
    .use(remarkNoIntrawordStar).use(remarkCodeMeta).use(remarkHeadingIds).use(remarkQuizMarkers).use(remarkCallouts)
    .use(remarkSeeLinks, { dir: opts.dir })
    .use(remarkProsesReplay, { dir: opts.dir })
    .use(remarkArkitekReplay, { dir: opts.dir })
    .use(remarkNooralReplay, { dir: opts.dir })
    .use(remarkStruxReplay, { dir: opts.dir })
    .use(remarkRehype, { allowDangerousHtml: true, footnoteLabel: 'Notes', footnoteBackLabel: 'Back to text' })
    .use(rehypeRaw)
    .use(rehypeSeeAnchors)
    .use(rehypeProsesAnchors)
    .use(rehypeArkitekAnchors)
    .use(rehypeNooralAnchors)
    .use(rehypeStruxAnchors)
    .use(rehypeKatex, KATEX_OPTS)
    .use(rehypeShiki)
    .use(rehypeEnhance, opts)
    .use(rehypeStringify)
    .process(src);
  const { sections, toc, words, codeLines } = extractSections(file.data.mdast, opts.title);
  return { html: String(file), toc, sections, words, codeLines, quizIds: file.data.quizIds ?? [] };
}

// ---------- quiz strings -----------------------------------------------------------------------------
// Quiz prompts, choices and explanations go through the same micromark/remark-math/KaTeX path as the body, so code
// spans and math are tokenised before emphasis: `*p`, `int **pp`, $a*b$ stay literal, and bare C such as
// "*p reads 4 bytes ... *d reads" is not italicised (CommonMark flanking rules, not a regex). Block syntax and raw
// HTML are switched off, so `<P1, P0>` or `#include <stdio.h>` show as written and the output fits in a <legend>/<span>.
// Fenced code is the one block construct kept: it is parsed by micromark (so a blank line inside a fence stays inside
// it) and highlighted by the same code as the chapter body, giving the identical .code-block markup. Code text only
// ever reaches the page as hast text nodes, never as raw HTML.
const QUIZ_DISABLED = ['htmlFlow', 'htmlText', 'list', 'headingAtx', 'setextUnderline', 'blockQuote', 'codeIndented',
  'thematicBreak', 'definition', 'labelStartImage'];
function remarkQuizSubset(this: any) {
  const data = this.data();
  (data.micromarkExtensions ??= []).push({ disable: { null: QUIZ_DISABLED } });
}
// A single newline in a quiz string is a line break (as before); a blank line starts a new paragraph.
// Inline `$$...$$` is display math, as authors expect.
function remarkQuizInline() {
  return (tree: any, file: any) => {
    const src = String(file.value ?? '');
    visit(tree, 'inlineMath', (node: any) => {
      if (src.slice(node.position?.start?.offset ?? 0).startsWith('$$'))
        node.data = { ...(node.data ?? {}), hProperties: { className: ['language-math', 'math-display'] } };
    });
    visit(tree, 'text', (node: any, index, parent: any) => {
      if (!parent || index == null || !node.value.includes('\n')) return;
      const out: any[] = [];
      node.value.split(/[ \t]*\n[ \t]*/).forEach((v: string, i: number) => { if (i) out.push({ type: 'break' }); if (v) out.push({ type: 'text', value: v }); });
      parent.children.splice(index, 1, ...out);
      return index + out.length;
    });
  };
}
function rehypeUnwrapParagraphs() {
  // inline contexts (legend, label span): paragraphs become line-separated phrasing content; a code block is a block
  // of its own, so no <br> goes next to it
  return (tree: any) => {
    const out: any[] = [];
    let prevP = false;
    for (const n of tree.children) {
      if (n.type === 'element' && n.tagName === 'p') {
        if (prevP) out.push({ type: 'element', tagName: 'br', properties: {}, children: [] });
        out.push(...n.children); prevP = true;
      } else if (!(n.type === 'text' && !n.value.trim())) { out.push(n); prevP = false; }
    }
    tree.children = out;
  };
}
// Quiz strings are rendered synchronously, so the highlighter is loaded once when the module is.
const quizHighlighter = await highlighter();
function rehypeShikiSync() { return (tree: any) => highlightCodeBlocks(tree, quizHighlighter); }
const KATEX_OPTS = { throwOnError: false, strict: 'ignore', trust: false } as const;
const quizParser = unified().use(remarkParse).use(remarkMath).use(remarkQuizSubset).freeze(); // parse only: plain text drops markers anyway
const quizBlock = unified().use(remarkParse).use(remarkMath).use(remarkQuizSubset).use(remarkNoIntrawordStar).use(remarkCodeMeta).use(remarkQuizInline)
  .use(remarkRehype).use(rehypeKatex, KATEX_OPTS).use(rehypeShikiSync).use(rehypeStringify).freeze();
const quizInline = quizBlock().use(rehypeUnwrapParagraphs).freeze();

/** Safe inline renderer for quiz strings (prompt, choice labels, printed answer): markdown phrasing only. */
export function renderInline(s: string): string {
  return String(quizInline.processSync(String(s ?? ''))).trim();
}

/** Quiz explanations: one <p> per blank-line-separated paragraph. */
export function renderParagraphs(s: string): string {
  return String(quizBlock.processSync(String(s ?? '').trim())).replace(/\n(?=<p>)/g, '');
}

/** Plain text of a quiz string (search index, score panel): code kept verbatim, math simplified, markers dropped. */
export function plainInline(s: string): string {
  return nodeText(quizParser.parse(String(s ?? ''))).replace(/\s+/g, ' ').trim();
}
