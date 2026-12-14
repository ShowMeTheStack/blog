// Quiz island: grades answers in the browser, reveals the matching explanation, stores progress and
// draws the per-chapter score panel. Markup comes from src/lib/quiz.ts.
import * as store from './progress';

const article = document.querySelector<HTMLElement>('[data-chapter]');
const slug = article?.dataset.chapter ?? '';
const quizzes = [...document.querySelectorAll<HTMLElement>('.quiz')];
const panel = document.querySelector<HTMLElement>('.score-panel');

function parseNumber(s: string): number | null {
  const t = s.trim().replace(/[,\s_]/g, '').replace(/×10\^?/i, 'e').replace(/x10\^/i, 'e').replace(/%$/, '');
  if (!t) return null;
  const frac = t.match(/^(-?[\d.]+(?:e-?\d+)?)\/(-?[\d.]+(?:e-?\d+)?)$/i);
  if (frac) { const a = Number(frac[1]), b = Number(frac[2]); return b ? a / b : null; }
  const n = Number(t);
  return Number.isFinite(n) ? n : null;
}

function grade(q: HTMLElement, value: string) {
  const type = q.dataset.type, ans = q.dataset.answer!;
  if (type === 'numeric') {
    const n = parseNumber(value), target = Number(ans), tol = Number(q.dataset.tol || 0);
    if (n == null) return null;
    return Math.abs(n - target) <= (tol || Math.abs(target) * 1e-9) + 1e-12;
  }
  return value === ans;
}

function feedback(q: HTMLElement, key: string) {
  return q.querySelector<HTMLTemplateElement>(`template[data-feedback="${CSS.escape(key)}"]`)?.innerHTML ?? '';
}

function show(q: HTMLElement, ok: boolean, value: string, animate = true) {
  const result = q.querySelector<HTMLElement>('.quiz-result')!;
  const type = q.dataset.type;
  q.dataset.state = ok ? 'correct' : 'wrong';
  if (!animate) q.style.setProperty('--no-anim', '1');
  q.querySelectorAll('.quiz-choice').forEach((c) => c.classList.remove('is-correct', 'is-wrong'));
  if (type !== 'numeric') {
    const chosen = q.querySelector<HTMLInputElement>(`input[value="${CSS.escape(value)}"]`);
    if (chosen) { chosen.checked = true; chosen.closest('.quiz-choice')?.classList.add(ok ? 'is-correct' : 'is-wrong'); }
    if (ok) q.querySelectorAll('input').forEach((i) => (i.disabled = true));
  } else {
    const inp = q.querySelector<HTMLInputElement>('input')!;
    inp.value = value;
    inp.setAttribute('aria-invalid', String(!ok));
    if (ok) inp.readOnly = true;
  }
  const explain = ok ? feedback(q, 'correct') : feedback(q, `wrong:${value}`) || feedback(q, 'wrong');
  const fig = feedback(q, 'figure');
  result.className = `quiz-result ${ok ? 'ok' : 'bad'}`;
  result.innerHTML = `<p class="verdict">${ok ? '✓ Correct' : '✕ Not quite'}</p>${explain}${fig}${
    ok ? '' : '<p class="reveal">Read the explanation, then try again. The correct answer stays hidden until you get it or choose to reveal it.</p>'}`;
  if (!ok) {
    const btn = document.createElement('button');
    btn.type = 'button'; btn.className = 'btn btn-ghost quiz-reveal'; btn.textContent = 'Show the answer';
    btn.style.marginTop = '.5rem';
    btn.addEventListener('click', () => revealAnswer(q));
    result.append(btn);
  }
  q.querySelector<HTMLButtonElement>('.quiz-check')!.hidden = ok;
  q.querySelector<HTMLButtonElement>('.quiz-retry')!.hidden = false;
  if (ok) q.dataset.locked = ''; else delete q.dataset.locked;
  wireZoom(result);
}

function revealAnswer(q: HTMLElement) {
  const ans = q.dataset.answer!;
  const result = q.querySelector<HTMLElement>('.quiz-result')!;
  if (q.dataset.type !== 'numeric') q.querySelector(`input[value="${CSS.escape(ans)}"]`)?.closest('.quiz-choice')?.classList.add('is-correct');
  const p = document.createElement('p');
  p.innerHTML = `<strong>Answer:</strong> ${q.querySelector('.quiz-print-answer')!.innerHTML.replace(/^Answer:\s*/, '')}`;
  result.querySelector('.quiz-reveal')?.replaceWith(p);
  const correct = document.createElement('div');
  correct.innerHTML = feedback(q, 'correct');
  result.append(correct);
}

function reset(q: HTMLElement) {
  delete q.dataset.state; delete q.dataset.locked;
  q.querySelectorAll<HTMLInputElement>('input').forEach((i) => { i.disabled = false; i.readOnly = false; if (i.type === 'radio') i.checked = false; else i.value = ''; i.removeAttribute('aria-invalid'); });
  q.querySelectorAll('.quiz-choice').forEach((c) => c.classList.remove('is-correct', 'is-wrong'));
  const r = q.querySelector<HTMLElement>('.quiz-result')!; r.innerHTML = ''; r.className = 'quiz-result';
  q.querySelector<HTMLButtonElement>('.quiz-check')!.hidden = false;
  q.querySelector<HTMLButtonElement>('.quiz-retry')!.hidden = true;
  (q.querySelector('input') as HTMLInputElement | null)?.focus();
}

function wireZoom(root: HTMLElement) { (window as any).jpbWireZoom?.(root); }

for (const q of quizzes) {
  const id = q.dataset.quizId!;
  const form = q.querySelector<HTMLFormElement>('form')!;
  form.addEventListener('submit', (e) => {
    e.preventDefault();
    const value = q.dataset.type === 'numeric' ? q.querySelector<HTMLInputElement>('input')!.value : (form.querySelector<HTMLInputElement>('input:checked')?.value ?? '');
    const r = q.querySelector<HTMLElement>('.quiz-result')!;
    if (!value) { r.className = 'quiz-result bad'; r.innerHTML = '<p class="verdict">Choose or type an answer first.</p>'; return; }
    const ok = grade(q, value);
    if (ok == null) { r.className = 'quiz-result bad'; r.innerHTML = '<p class="verdict">That does not look like a number.</p><p>Try a form like 1.25, 2e9 or 3/4.</p>'; return; }
    show(q, ok, value);
    store.update(slug, (c) => {
      const prev = c.quiz[id];
      c.total = quizzes.length;
      c.quiz[id] = { ok, answer: value, tries: (prev?.tries ?? 0) + 1, firstOk: prev ? prev.firstOk : ok, ts: Date.now() };
    });
    renderPanel();
  });
  q.querySelector('.quiz-retry')!.addEventListener('click', () => reset(q));
  // restore
  const saved = store.chapter(slug).quiz[id];
  if (saved) show(q, saved.ok, saved.answer, false);
}

// ---------- score panel ----------
function ring(ok: number, bad: number, total: number) {
  const r = 44, C = 2 * Math.PI * r;
  const a = total ? (ok / total) * C : 0, b = total ? (bad / total) * C : 0;
  return `<svg class="score-ring" viewBox="0 0 108 108" role="img" aria-label="${ok} correct, ${bad} wrong, ${total - ok - bad} unanswered of ${total}">
    <circle class="track" cx="54" cy="54" r="${r}"/>
    ${a ? `<circle class="seg-ok" cx="54" cy="54" r="${r}" stroke-dasharray="${a} ${C}" transform="rotate(-90 54 54)"/>` : ''}
    ${b ? `<circle class="seg-bad" cx="54" cy="54" r="${r}" stroke-dasharray="${b} ${C}" stroke-dashoffset="${-a}" transform="rotate(-90 54 54)"/>` : ''}
    <text x="54" y="56" text-anchor="middle">${ok}/${total}</text><text class="sub" x="54" y="72" text-anchor="middle">correct</text></svg>`;
}

function renderPanel() {
  if (!panel || !quizzes.length) return;
  const st = store.chapter(slug).quiz;
  let ok = 0, bad = 0;
  const rows = quizzes.map((q, i) => {
    const id = q.dataset.quizId!;
    const meta = JSON.parse(q.querySelector('.quiz-meta')?.textContent || '{}');
    const s = st[id];
    if (s?.ok) ok++; else if (s) bad++;
    const cls = s?.ok ? 'ok' : s ? 'bad' : '';
    const mark = s?.ok ? '✓' : s ? '✕' : String(i + 1);
    const status = s?.ok ? (s.firstOk ? 'Correct on the first try' : `Correct after ${s.tries} tries`) : s ? 'Answered wrong; worth another look' : 'Not answered yet';
    return `<li class="${cls}"><span class="st" aria-hidden="true">${mark}</span><div><div class="q"><span class="visually-hidden">Question ${i + 1}: </span>${meta.prompt ? meta.prompt.replace(/[<&]/g, (c: string) => (c === '<' ? '&lt;' : '&amp;')) + (meta.prompt.length >= 140 ? '…' : '') : `Question ${i + 1}`}</div>
      <div class="links"><span style="color:var(--text-3)">${status}</span><a href="#${q.id}">Go to question</a>${meta.section ? `<a href="#${meta.section}">Revisit “${(meta.sectionTitle || 'the section').replace(/[<&]/g, '')}”</a>` : ''}</div></div></li>`;
  });
  const total = quizzes.length;
  const firstTry = Object.values(st).filter((s) => s.firstOk).length;
  panel.querySelector('.score-body')!.innerHTML = `
    <div class="score-top">${ring(ok, bad, total)}
      <div class="score-summary"><strong>${ok === total ? 'All questions correct. Well done.' : ok + bad === 0 ? 'No answers yet' : `${ok} of ${total} correct so far`}</strong>
      <span>${ok + bad} answered · ${firstTry} right on the first try · ${total - ok - bad} to go</span>
      <span class="legend"><span><i style="background:var(--ok)"></i>Correct</span><span><i style="background:var(--bad)"></i>Needs review</span><span><i style="background:var(--line)"></i>Unanswered</span></span></div></div>
    <ol class="score-list">${rows.join('')}</ol>`;
  store.paintProgress();
}
panel?.querySelector('.score-reset')?.addEventListener('click', () => {
  if (!confirm('Clear your answers for this chapter?')) return;
  store.update(slug, (c) => { c.quiz = {}; });
  quizzes.forEach(reset);
  renderPanel();
  (window as any).jpbToast?.('Answers cleared');
});
renderPanel();
