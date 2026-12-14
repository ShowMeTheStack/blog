// Global, tiny: theme toggle, menu, search launcher (search code is loaded on first use), toast helper.
const root = document.documentElement;

export function toast(msg: string) {
  const t = document.getElementById('toast');
  if (!t) return;
  t.textContent = msg;
  t.classList.add('show');
  clearTimeout((t as any)._h);
  (t as any)._h = setTimeout(() => t.classList.remove('show'), 1800);
}
(window as any).jpbToast = toast;

// theme ----------------------------------------------------------------------------------------
document.querySelector('.theme-toggle')?.addEventListener('click', () => {
  const next = root.dataset.theme === 'dark' ? 'light' : 'dark';
  root.dataset.theme = next;
  const sys = matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light';
  try { next === sys ? localStorage.removeItem('jpb-theme') : localStorage.setItem('jpb-theme', next); } catch {}
});
matchMedia('(prefers-color-scheme: dark)').addEventListener('change', (e) => {
  let stored: string | null = null;
  try { stored = localStorage.getItem('jpb-theme'); } catch {}
  if (!stored) root.dataset.theme = e.matches ? 'dark' : 'light';
});

// menu -----------------------------------------------------------------------------------------
const menuBtn = document.querySelector<HTMLButtonElement>('.menu-toggle');
const menu = document.getElementById('menu-panel');
menuBtn?.addEventListener('click', (e) => {
  e.stopPropagation();
  const open = menu!.hidden;
  menu!.hidden = !open;
  menuBtn.setAttribute('aria-expanded', String(open));
  if (open) menu!.querySelector('a')?.focus();
});
document.addEventListener('click', (e) => { if (menu && !menu.hidden && !menu.contains(e.target as Node)) { menu.hidden = true; menuBtn?.setAttribute('aria-expanded', 'false'); } });
document.addEventListener('keydown', (e) => { if (e.key === 'Escape' && menu && !menu.hidden) { menu.hidden = true; menuBtn?.setAttribute('aria-expanded', 'false'); menuBtn?.focus(); } });

// search launcher --------------------------------------------------------------------------------
const isMac = /Mac|iPhone|iPad/.test(navigator.platform || navigator.userAgent);
document.querySelectorAll('.kbd-hint').forEach((k) => (k.textContent = isMac ? '⌘K' : 'Ctrl K'));
let searchMod: Promise<typeof import('./search')> | null = null;
const loadSearch = () => (searchMod ??= import('./search'));
async function openSearch(q?: string) { (await loadSearch()).openSearch(q); }
document.querySelectorAll('[data-open-search]').forEach((b) => {
  b.addEventListener('click', () => openSearch((b as HTMLElement).dataset.query));
  b.addEventListener('pointerenter', () => loadSearch().then((m) => m.prefetchIndex()), { once: true });
});
document.addEventListener('keydown', (e) => {
  const t = e.target as HTMLElement;
  const typing = t && (t.isContentEditable || /^(INPUT|TEXTAREA|SELECT)$/.test(t.tagName));
  if ((e.key === 'k' || e.key === 'K') && (e.metaKey || e.ctrlKey)) { e.preventDefault(); openSearch(); }
  else if (e.key === '/' && !typing) { e.preventDefault(); openSearch(); }
});
(window as any).jpbOpenSearch = openSearch;
