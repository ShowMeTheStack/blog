// Chapter page behaviour: reading progress, TOC scroll-spy, drawers, code/TeX copy, figure lightbox,
// sidenotes (wide) / footnote popovers (narrow), back-to-top, "read" tracking and series progress.
import * as store from './progress';

const article = document.querySelector<HTMLElement>('[data-chapter]');
const slug = article?.dataset.chapter ?? '';
const toast = (m: string) => (window as any).jpbToast?.(m);
const reduced = matchMedia('(prefers-reduced-motion: reduce)').matches;

// reading progress + back to top + read-to-end ----------------------------------------------------
const bar = document.querySelector<HTMLElement>('.read-progress span');
const back = document.querySelector<HTMLElement>('.back-top');
let ticking = false;
function onScroll() {
  ticking = false;
  if (!article) return;
  const r = article.getBoundingClientRect();
  const total = r.height - innerHeight * 0.6;
  const p = Math.min(1, Math.max(0, -r.top / Math.max(1, total)));
  bar?.style.setProperty('--p', p.toFixed(4));
  back?.classList.toggle('show', scrollY > innerHeight * 1.5);
  if (p > 0.97 && slug && !store.chapter(slug).read) { store.update(slug, (c) => { c.read = Date.now(); }); store.paintProgress(); }
}
addEventListener('scroll', () => { if (!ticking) { ticking = true; requestAnimationFrame(onScroll); } }, { passive: true });
onScroll();
back?.addEventListener('click', () => { scrollTo({ top: 0, behavior: reduced ? 'auto' : 'smooth' }); document.getElementById('main')?.focus({ preventScroll: true }); });

// TOC scroll-spy ---------------------------------------------------------------------------------------
const headings = [...document.querySelectorAll<HTMLElement>('.prose h2[id]:not(#footnote-label), .prose h3[id]')];
const tocLinks = new Map<string, HTMLAnchorElement[]>();
document.querySelectorAll<HTMLAnchorElement>('.toc a[href^="#"]').forEach((a) => {
  const id = decodeURIComponent(a.hash.slice(1));
  tocLinks.set(id, [...(tocLinks.get(id) ?? []), a]);
});
const curLabel = document.querySelector<HTMLElement>('.chapter-mobilebar .cur');
let current = '';
function spy() {
  const y = innerHeight * 0.28;
  let id = headings[0]?.id ?? '';
  for (const h of headings) { if (h.getBoundingClientRect().top - y <= 0) id = h.id; else break; }
  if (id === current) return;
  current = id;
  tocLinks.forEach((links, k) => links.forEach((a) => { a.classList.toggle('active', k === id); if (k === id) a.setAttribute('aria-current', 'location'); else a.removeAttribute('aria-current'); }));
  const desk = tocLinks.get(id)?.find((a) => a.closest('.chapter-aside'));
  if (desk) {
    const box = desk.closest('.sticky') as HTMLElement;
    const br = box.getBoundingClientRect(), ar = desk.getBoundingClientRect();
    if (ar.top < br.top + 40 || ar.bottom > br.bottom - 40) box.scrollTop += ar.top - br.top - br.height / 3;
  }
  if (curLabel) curLabel.textContent = headings.find((h) => h.id === id)?.textContent?.replace(/#$/, '').trim() ?? '';
}
if (headings.length) { addEventListener('scroll', () => requestAnimationFrame(spy), { passive: true }); spy(); }

// highlight a heading when arriving by link, even if the hash does not change ---------------------------
function flash(id: string) {
  const el = document.getElementById(id);
  if (!el) return;
  el.classList.remove('flash-target'); void el.offsetWidth; el.classList.add('flash-target');
}
document.addEventListener('click', (e) => {
  const a = (e.target as HTMLElement).closest<HTMLAnchorElement>('a[href^="#"]');
  if (!a || !a.hash) return;
  const id = decodeURIComponent(a.hash.slice(1));
  if (location.hash === a.hash) setTimeout(() => flash(id), 50);
  const d = a.closest('dialog'); if (d && (d as HTMLDialogElement).open && d.classList.contains('drawer')) (d as HTMLDialogElement).close();
});

// drawers ------------------------------------------------------------------------------------------------
document.querySelectorAll<HTMLButtonElement>('[data-drawer]').forEach((b) => {
  const d = document.getElementById(b.dataset.drawer!) as HTMLDialogElement | null;
  b.addEventListener('click', () => { d?.showModal(); d?.querySelector<HTMLElement>('[aria-current], a')?.focus(); });
});
document.querySelectorAll<HTMLDialogElement>('dialog.drawer').forEach((d) => {
  d.addEventListener('click', (e) => { if (e.target === d) d.close(); });
  d.querySelector('[data-close]')?.addEventListener('click', () => d.close());
});

// copy code / copy TeX -----------------------------------------------------------------------------------
async function copy(text: string) {
  try { await navigator.clipboard.writeText(text); return true; } catch {
    const ta = document.createElement('textarea'); ta.value = text; ta.style.position = 'fixed'; ta.style.opacity = '0';
    document.body.append(ta); ta.select(); const ok = document.execCommand('copy'); ta.remove(); return ok;
  }
}
// Delegated: quiz explanations are inserted after load and carry code blocks too.
document.addEventListener('click', async (ev) => {
  const b = (ev.target as Element | null)?.closest<HTMLButtonElement>('.code-copy');
  if (!b) return;
  const code = b.closest('.code-block')?.querySelector('code');
  const text = [...(code?.querySelectorAll('.line') ?? [])].map((l) => l.textContent).join('\n') || code?.textContent || '';
  if (await copy(text)) { b.textContent = 'Copied'; b.classList.add('copied'); setTimeout(() => { b.textContent = 'Copy'; b.classList.remove('copied'); }, 1600); }
});
document.querySelectorAll<HTMLButtonElement>('.tex-copy').forEach((b) => b.addEventListener('click', async () => {
  const tex = b.closest<HTMLElement>('.math-block')?.dataset.tex ?? '';
  if (await copy(tex)) toast('LaTeX copied');
}));

// collapsible callouts: [!SOLUTION] starts closed, [!DEEPER] starts closed on phones only -----------------------
// The body uses hidden="until-found", so find-in-page (and links into it) can still open it.
const narrow = matchMedia('(max-width: 640px)');
document.querySelectorAll<HTMLElement>('.callout-collapsible').forEach((box) => {
  const btn = box.querySelector<HTMLButtonElement>(':scope > .callout-title .callout-toggle');
  const body = box.querySelector<HTMLElement>(':scope > .callout-body');
  if (!btn || !body) return;
  const kind = btn.querySelector<HTMLElement>('.callout-kind');
  const set = (open: boolean) => {
    btn.setAttribute('aria-expanded', String(open));
    box.classList.toggle('is-open', open);
    if (open) body.removeAttribute('hidden'); else body.setAttribute('hidden', 'until-found');
    if (kind && box.dataset.callout === 'solution') kind.textContent = open ? 'Hide solution' : 'Show solution';
  };
  const target = location.hash ? document.getElementById(decodeURIComponent(location.hash.slice(1))) : null;
  set((box.dataset.collapse === 'narrow' && !narrow.matches) || !!(target && body.contains(target)));
  box.classList.add('is-ready');
  btn.addEventListener('click', () => set(btn.getAttribute('aria-expanded') !== 'true'));
  body.addEventListener('beforematch', () => set(true));
});
addEventListener('hashchange', () => {
  const t = location.hash && document.getElementById(decodeURIComponent(location.hash.slice(1)));
  const body = t ? t.closest<HTMLElement>('.callout-collapsible > .callout-body[hidden]') : null;
  if (body) { body.closest('.callout-collapsible')?.querySelector<HTMLButtonElement>('.callout-toggle')?.click(); t!.scrollIntoView(); }
});

// lightbox -----------------------------------------------------------------------------------------------
const escapeHtml = (t: string) => t.replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]!));
let lb: HTMLDialogElement | null = null;
function lightbox(src: string, caption: string, alt: string) {
  if (!lb) {
    lb = document.createElement('dialog');
    lb.className = 'lightbox';
    lb.setAttribute('aria-label', 'Figure viewer');
    lb.innerHTML = `<div class="lightbox-bar"><button type="button" data-z="-1" aria-label="Zoom out">−</button><button type="button" data-z="1" aria-label="Zoom in">+</button><button type="button" data-close aria-label="Close figure viewer">✕</button></div><div class="lightbox-stage"><img alt=""></div><p class="lightbox-caption"></p>`;
    document.body.append(lb);
    let z = 1;
    const img = lb.querySelector('img')!;
    const apply = () => (img.style.width = `min(${z * 100}%, ${z * 60}rem)`);
    (lb as any)._reset = () => { z = 1; apply(); };
    lb.querySelectorAll<HTMLButtonElement>('[data-z]').forEach((b) => b.addEventListener('click', () => { z = Math.min(4, Math.max(1, z + Number(b.dataset.z) * 0.5)); apply(); }));
    lb.querySelector('[data-close]')!.addEventListener('click', () => lb!.close());
    lb.addEventListener('click', (e) => { if ((e.target as HTMLElement).classList.contains('lightbox-stage')) lb!.close(); });
  }
  const img = lb.querySelector('img')!;
  img.src = src; img.alt = alt;
  lb.querySelector('.lightbox-caption')!.innerHTML = caption;
  (lb as any)._reset();
  lb.showModal();
  lb.querySelector<HTMLButtonElement>('[data-close]')!.focus();
}
function wireZoom(root: ParentNode) {
  root.querySelectorAll<HTMLAnchorElement>('a.figure-zoom').forEach((a) => {
    if (a.dataset.wired) return; a.dataset.wired = '1';
    a.addEventListener('click', (e) => {
      e.preventDefault();
      const img = a.querySelector('img');
      const fc = a.closest('figure')?.querySelector('figcaption');
      lightbox(a.href, fc && !fc.classList.contains('figure-label-only') ? fc.innerHTML : escapeHtml(img?.alt ?? ''), img?.alt ?? '');
    });
  });
}
(window as any).jpbWireZoom = wireZoom;
wireZoom(document);

// footnotes: sidenotes on wide screens, popovers on narrow ones ------------------------------------------------
const refs = [...document.querySelectorAll<HTMLAnchorElement>('.prose sup a[data-footnote-ref]')];
if (refs.length && article) {
  article.classList.add('has-sidenotes');
  refs.forEach((ref, i) => {
    const li = document.getElementById(decodeURIComponent(ref.hash.slice(1)));
    if (!li) return;
    const note = document.createElement('aside');
    note.className = 'sidenote';
    note.setAttribute('role', 'note');
    note.innerHTML = `<span class="sn-num">${ref.textContent || i + 1}</span>` + li.innerHTML;
    note.querySelectorAll('[data-footnote-backref]').forEach((b) => b.remove());
    const block = ref.closest('p, li, td, .callout, blockquote') ?? ref.parentElement!;
    block.before(note);
    ref.addEventListener('click', (e) => {
      if (matchMedia('(min-width: 1180px)').matches) { e.preventDefault(); flashEl(note); return; }
      e.preventDefault();
      popover(ref, li.innerHTML);
    });
  });
}
function flashEl(el: HTMLElement) { el.classList.remove('flash-target'); void el.offsetWidth; el.classList.add('flash-target'); }
let pop: HTMLElement | null = null;
function popover(anchor: HTMLElement, html: string) {
  if (!pop) {
    pop = document.createElement('div');
    pop.className = 'fn-pop';
    pop.setAttribute('popover', 'auto');
    pop.setAttribute('role', 'note');
    document.body.append(pop);
  }
  pop.innerHTML = html;
  const supportsPopover = typeof (pop as any).showPopover === 'function';
  if (!supportsPopover) { location.hash = anchor.getAttribute('href')!; return; }
  (pop as any).showPopover();
  const r = anchor.getBoundingClientRect(), w = pop.offsetWidth, h = pop.offsetHeight;
  const left = Math.min(innerWidth - w - 12, Math.max(12, r.left + r.width / 2 - w / 2));
  const top = r.bottom + 8 + h > innerHeight ? r.top - h - 8 : r.bottom + 8;
  pop.style.left = `${left}px`; pop.style.top = `${Math.max(8, top)}px`;
}

// series progress, chapter "done" state ------------------------------------------------------------------
store.paintProgress();
addEventListener('jpb-progress', () => store.paintProgress());
addEventListener('storage', () => store.paintProgress());
