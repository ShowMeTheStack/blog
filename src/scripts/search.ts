// Client-side deep search over a section-level index built at compile time (/search-index.json).
// Approach adapted from the owner's thesis_site search (tools/build_search_index.py): one document per
// section, compound words split into parts, stop words dropped, results ordered by foundational (series) order.
// Results are split into DIRECT (the chapter teaches the concept, or its title / a heading matches) and
// REFERRAL (the concept only appears in body text or in the chapter's "mentions").

type ChapterRow = [slug: string, title: string, series: string, order: number, teaches: string[], mentions: string[], tags: string[], description: string];
type SectionRow = [chapter: number, anchor: string, heading: string, parent: string, text: string];
interface Index { v: number; c: ChapterRow[]; s: SectionRow[]; concepts: string[] }

const STOP = new Set('a an the and or of for to in on at by is are was were be been with that this from as it its into than then them they their will can may all any each how what when where which who why also more most such only own same other over under after before between during about because while these those there here does did done just like using use used via per our your you not but if so'.split(' '));

let indexPromise: Promise<Index> | null = null;
export function prefetchIndex() { return (indexPromise ??= fetch('/search-index.json').then((r) => r.json())); }

interface Prepared { idx: Index; lowText: string[]; lowHead: string[]; lowTitle: string[]; conceptNorm: { teaches: string[]; mentions: string[] }[] }
let prepared: Prepared | null = null;
async function getPrepared() {
  if (prepared) return prepared;
  const idx = await prefetchIndex();
  const norm = (c: string) => c.toLowerCase().replace(/[-_]+/g, ' ');
  prepared = {
    idx,
    lowText: idx.s.map((s) => s[4].toLowerCase()),
    lowHead: idx.s.map((s) => (s[2] + ' ' + s[3]).toLowerCase()),
    lowTitle: idx.c.map((c) => c[1].toLowerCase()),
    conceptNorm: idx.c.map((c) => ({ teaches: c[4].map(norm), mentions: c[5].map(norm) })),
  };
  return prepared;
}

const esc = (s: string) => s.replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]!));
const reEsc = (s: string) => s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');

function stem(t: string) {
  if (t.length > 5 && t.endsWith('ies')) return t.slice(0, -3);
  if (t.length > 5 && /(ches|shes|sses|xes)$/.test(t)) return t.slice(0, -2);
  if (t.length > 3 && t.endsWith('s') && !t.endsWith('ss')) return t.slice(0, -1);
  return t;
}
interface Term { raw: string; stem: string; re: RegExp; reG: RegExp }
function parseQuery(q: string): Term[] {
  let words = q.toLowerCase().replace(/[^a-z0-9+#.\-_' ]+/g, ' ').split(/[\s\-_]+/).map((w) => w.replace(/^[.']+|[.']+$/g, '')).filter(Boolean);
  const content = words.filter((w) => !STOP.has(w));
  if (content.length) words = content;
  return [...new Set(words)].slice(0, 8).map((raw) => {
    const s = stem(raw);
    const body = `(^|[^a-z0-9])(${reEsc(s)})`;
    return { raw, stem: s, re: new RegExp(body), reG: new RegExp(body, 'g') };
  });
}

function count(re: RegExp, s: string, cap = 6) { let n = 0; re.lastIndex = 0; while (n < cap && re.exec(s)) n++; return n; }

function conceptHit(concepts: string[], terms: Term[], phrase: string) {
  return concepts.filter((c) => c === phrase || c.includes(phrase) || terms.every((t) => t.re.test(c)));
}

interface SectionHit { i: number; score: number; strong: boolean }
interface ChapterHit { c: number; score: number; direct: boolean; teaches: string[]; mentions: string[]; sections: SectionHit[] }

export function runSearch(p: Prepared, q: string): ChapterHit[] {
  const terms = parseQuery(q);
  if (!terms.length) return [];
  const phrase = terms.map((t) => t.raw).join(' ');
  const { idx } = p;
  const byChapter = new Map<number, ChapterHit>();
  const hitFor = (c: number) => {
    let h = byChapter.get(c);
    if (!h) {
      const cn = p.conceptNorm[c];
      h = { c, score: 0, direct: false, teaches: conceptHit(cn.teaches, terms, phrase), mentions: conceptHit(cn.mentions, terms, phrase), sections: [] };
      byChapter.set(c, h);
    }
    return h;
  };
  const scan = (needAll: boolean) => {
    for (let i = 0; i < idx.s.length; i++) {
      const text = p.lowText[i], head = p.lowHead[i], c = idx.s[i][0], title = p.lowTitle[c];
      let found = 0, score = 0, inHeadAll = true, inBody = 0;
      for (const t of terms) {
        const inText = text.includes(t.stem) && t.re.test(text);
        const inHead = head.includes(t.stem) && t.re.test(head);
        const inTitle = title.includes(t.stem) && t.re.test(title);
        if (!inHead) inHeadAll = false;
        if (inText || inHead) inBody++;
        if (inText || inHead || inTitle) found++;
        if (inHead) score += 12;
        if (inTitle) score += 4;
        if (inText) score += Math.min(count(t.reG, text), 6) * 1.2;
      }
      if (!inBody) continue;
      if (needAll ? found < terms.length : found < Math.ceil(terms.length / 2)) continue;
      if (terms.length > 1 && head.includes(phrase)) score += 30;
      else if (terms.length > 1 && text.includes(phrase)) score += 10;
      const h = hitFor(c);
      h.sections.push({ i, score, strong: inHeadAll && terms.length > 0 });
    }
  };
  scan(true);
  if (!byChapter.size) scan(false);
  // chapters that teach the concept even if no section text matched (e.g. concept slugs vs prose wording)
  idx.c.forEach((_, c) => { const cn = p.conceptNorm[c]; if (!byChapter.has(c) && conceptHit(cn.teaches, terms, phrase).length) hitFor(c); });

  for (const h of byChapter.values()) {
    h.sections.sort((a, b) => b.score - a.score);
    const titleAll = terms.every((t) => t.re.test(p.lowTitle[h.c]));
    const strongHead = h.sections.some((s) => s.strong);
    h.direct = h.teaches.length > 0 || titleAll || strongHead;
    h.score = (h.sections[0]?.score ?? 0) + h.sections.length * .5 + (h.teaches.length ? 40 : 0) + (titleAll ? 25 : 0) + (strongHead ? 10 : 0) + (h.mentions.length ? 4 : 0);
  }
  return [...byChapter.values()].sort((a, b) => Number(b.direct) - Number(a.direct) || b.score - a.score || idx.c[a.c][3] - idx.c[b.c][3]);
}

function snippet(text: string, terms: Term[]) {
  const low = text.toLowerCase();
  let pos = -1;
  for (const t of [...terms].sort((a, b) => b.stem.length - a.stem.length)) {
    t.re.lastIndex = 0;
    const m = t.re.exec(low);
    if (m) { pos = m.index + m[1].length; break; }
  }
  if (pos < 0) pos = 0;
  let start = Math.max(0, pos - 70);
  if (start > 0) { const sp = text.indexOf(' ', start); if (sp > 0 && sp < pos) start = sp + 1; }
  let end = Math.min(text.length, start + 190);
  if (end < text.length) { const sp = text.lastIndexOf(' ', end); if (sp > pos) end = sp; }
  // Highlight on the raw text and escape each piece, so a term never matches inside an entity
  // (searching "lt" or "amp" must not turn "&lt;" into "&<mark>lt</mark>;").
  const raw = text.slice(start, end);
  const hl = new RegExp(`(^|[^a-z0-9])(${terms.map((t) => reEsc(t.stem)).join('|')})([a-z0-9]*)`, 'gi');
  let out = '', last = 0, m: RegExpExecArray | null;
  while ((m = hl.exec(raw))) {
    const at = m.index + m[1].length;
    out += esc(raw.slice(last, at)) + `<mark>${esc(m[2] + m[3])}</mark>`;
    last = hl.lastIndex;
    if (!m[0]) hl.lastIndex++;
  }
  out += esc(raw.slice(last));
  return (start > 0 ? '… ' : '') + out + (end < text.length ? ' …' : '');
}

// ---------- UI ---------------------------------------------------------------------------------------
const dialog = document.getElementById('search-dialog') as HTMLDialogElement;
const input = document.getElementById('search-input') as HTMLInputElement;
const results = document.getElementById('search-results') as HTMLElement;
const status = document.getElementById('search-status') as HTMLElement;
let active = -1;
let opener: Element | null = null;

const label = (c: string) => c.replace(/-/g, ' ');

function renderEmpty(p: Prepared | null) {
  const sample = p ? [...new Set(p.idx.c.flatMap((c) => c[4]))].slice(0, 10) : [];
  results.innerHTML = `<div class="search-empty"><p>Search every section of every chapter. Chapters that <b>teach</b> a concept come first (Direct); chapters that only <b>mention</b> it follow (Referral). Each result opens the exact section.</p>${
    sample.length ? `<ul class="chip-row">${sample.map((c) => `<li><button type="button" class="chip" data-q="${esc(label(c))}">${esc(label(c))}</button></li>`).join('')}</ul>` : ''}</div>`;
  results.querySelectorAll<HTMLButtonElement>('[data-q]').forEach((b) => b.addEventListener('click', () => { input.value = b.dataset.q!; update(); input.focus(); }));
}

let seq = 0;
async function update() {
  const q = input.value.trim();
  const my = ++seq;
  if (!q) { renderEmpty(prepared); status.textContent = ''; active = -1; input.removeAttribute('aria-activedescendant'); return; }
  if (!prepared) results.innerHTML = '<div class="search-empty">Loading the search index…</div>';
  const p = await getPrepared();
  if (my !== seq) return;
  const hits = runSearch(p, q);
  const terms = parseQuery(q);
  const here = location.pathname.replace(/\/$/, '');
  let n = 0;
  const group = (direct: boolean) => {
    const list = hits.filter((h) => h.direct === direct).slice(0, direct ? 12 : 10);
    if (!list.length) return '';
    return `<div class="search-group ${direct ? 'g-direct' : 'g-referral'}" role="group" aria-label="${direct ? 'Direct' : 'Referral'} results">
      <div class="search-group-title"><span class="pill">${direct ? 'Direct' : 'Referral'}</span><span class="desc">${direct ? 'chapters that teach this' : 'chapters that use or mention it'}</span></div>
      ${list.map((h) => {
        const [slug, title, series] = p.idx.c[h.c];
        const secs = h.sections.slice(0, direct ? 3 : 2);
        const items = secs.length ? secs : [{ i: -1, score: 0, strong: false }];
        return `<div class="sr-chapter"><div class="sr-chapter-title">${esc(title)}${series ? `<span class="series">${esc(series)}</span>` : ''}</div>
          ${h.teaches.length ? `<div class="sr-concepts">${h.teaches.slice(0, 4).map((c) => `<span>teaches ${esc(c)}</span>`).join('')}</div>` : ''}
          ${items.map((s) => {
            const row = s.i >= 0 ? p.idx.s[s.i] : null;
            const anchor = row?.[1] ?? '';
            const href = `/${slug}/${anchor ? '#' + anchor : ''}`;
            const head = row ? (row[3] && row[3] !== row[2] ? `<span class="path">${esc(row[3])} › </span>${esc(row[2])}` : esc(row[2])) : esc(title);
            const snip = row ? snippet(row[4], terms) : esc(p.idx.c[h.c][7]);
            const id = `sr-${n++}`;
            return `<a class="sr-item" role="option" id="${id}" href="${href}" data-same="${here === '/' + slug ? 1 : 0}" data-anchor="${esc(anchor)}" aria-selected="false"><span class="h">${head}</span><span class="s">${snip}</span></a>`;
          }).join('')}</div>`;
      }).join('')}</div>`;
  };
  const html = group(true) + group(false);
  results.innerHTML = html || `<div class="search-empty">No sections match “${esc(q)}”. Try a shorter or more general term.</div>`;
  const nd = hits.filter((h) => h.direct).length;
  status.textContent = hits.length ? `${nd} direct and ${hits.length - nd} referral chapters` : 'No results';
  setActive(results.querySelector('.sr-item') ? 0 : -1, false);
}

function items() { return [...results.querySelectorAll<HTMLAnchorElement>('.sr-item')]; }
function setActive(i: number, scroll = true) {
  const all = items();
  all.forEach((a, j) => a.setAttribute('aria-selected', String(j === i)));
  active = i;
  if (i >= 0 && all[i]) { input.setAttribute('aria-activedescendant', all[i].id); if (scroll) all[i].scrollIntoView({ block: 'nearest' }); }
  else input.removeAttribute('aria-activedescendant');
}

function go(a: HTMLAnchorElement, e?: Event) {
  if (a.dataset.same === '1') {
    e?.preventDefault();
    dialog.close();
    const id = a.dataset.anchor;
    if (id) {
      history.pushState(null, '', '#' + id);
      const el = document.getElementById(id);
      if (el) { el.scrollIntoView({ behavior: matchMedia('(prefers-reduced-motion: reduce)').matches ? 'auto' : 'smooth', block: 'start' }); el.classList.remove('flash-target'); void el.offsetWidth; el.classList.add('flash-target'); }
    } else window.scrollTo({ top: 0 });
  } else if (!e) location.href = a.href;
}

let timer = 0;
input.addEventListener('input', () => { clearTimeout(timer); timer = window.setTimeout(update, 70); });
input.addEventListener('keydown', (e) => {
  const all = items();
  if (e.key === 'ArrowDown') { e.preventDefault(); if (all.length) setActive((active + 1) % all.length); }
  else if (e.key === 'ArrowUp') { e.preventDefault(); if (all.length) setActive((active - 1 + all.length) % all.length); }
  else if (e.key === 'Enter') { e.preventDefault(); if (all[active]) go(all[active]); }
});
results.addEventListener('click', (e) => { const a = (e.target as HTMLElement).closest<HTMLAnchorElement>('.sr-item'); if (a) go(a, e); });
dialog.querySelector('[data-close-search]')?.addEventListener('click', () => dialog.close());
dialog.addEventListener('click', (e) => { if (e.target === dialog) dialog.close(); });
dialog.addEventListener('close', () => { if (opener instanceof HTMLElement) opener.focus(); });

export function openSearch(q?: string) {
  opener = document.activeElement;
  if (!dialog.open) dialog.showModal();
  if (q != null) input.value = q;
  input.focus();
  input.select();
  prefetchIndex();
  update();
}
