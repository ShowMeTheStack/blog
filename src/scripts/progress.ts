// Reader progress in localStorage: which chapters were read and how each quiz question went.
export interface QState { ok: boolean; answer: string; tries: number; firstOk: boolean; ts: number }
export interface ChapterState { read?: number; quiz: Record<string, QState>; total?: number }
interface Store { v: 1; chapters: Record<string, ChapterState> }
const KEY = 'jpb-progress-v1';

function load(): Store {
  try { const s = JSON.parse(localStorage.getItem(KEY) || ''); if (s?.v === 1) return s; } catch {}
  return { v: 1, chapters: {} };
}
function save(s: Store) { try { localStorage.setItem(KEY, JSON.stringify(s)); } catch {} }

export function chapter(slug: string): ChapterState { return load().chapters[slug] ?? { quiz: {} }; }
export function update(slug: string, fn: (c: ChapterState) => void) {
  const s = load();
  const c = (s.chapters[slug] ??= { quiz: {} });
  c.quiz ??= {};
  fn(c);
  save(s);
  window.dispatchEvent(new CustomEvent('jpb-progress', { detail: { slug } }));
}
/** A chapter counts as done when it was read to the end or every quiz question was answered correctly. */
export function isDone(slug: string) {
  const c = load().chapters[slug];
  if (!c) return false;
  if (c.read) return true;
  const qs = Object.values(c.quiz ?? {});
  return !!c.total && qs.length >= c.total && qs.every((q) => q.ok);
}

/** Paint every progress widget on the page: [data-progress-slugs] bars and [data-done-slug] items. */
export function paintProgress() {
  document.querySelectorAll<HTMLElement>('[data-done-slug]').forEach((el) => el.classList.toggle('is-done', isDone(el.dataset.doneSlug!)));
  document.querySelectorAll<HTMLElement>('[data-progress-slugs]').forEach((el) => {
    const slugs = el.dataset.progressSlugs!.split(' ').filter(Boolean);
    const done = slugs.filter(isDone).length;
    el.style.setProperty('--pct', String(slugs.length ? Math.round((done / slugs.length) * 100) : 0));
    const lab = el.querySelector('.progress-label');
    if (lab) lab.textContent = done ? `${done} of ${slugs.length} chapter${slugs.length > 1 ? 's' : ''} completed` : `${slugs.length} chapter${slugs.length > 1 ? 's' : ''} · not started`;
  });
}
