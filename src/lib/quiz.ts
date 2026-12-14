// Server-side rendering of quiz questions. The client script (src/scripts/quiz.ts) only grades and reveals.
import { escapeHtml, renderInline, renderParagraphs, figureSrc, figureSize, plainInline } from './markdown';

export interface RawQuiz {
  id: string; after_section?: string; type: 'numeric' | 'tf' | 'mcq'; prompt: string;
  choices?: string[] | Record<string, string>; answer: any; tolerance?: number;
  explain_correct?: string; explain_wrong?: string | Record<string, string>; figure?: string; unit?: string;
}
export interface Quiz extends RawQuiz { choiceList: { key: string; label: string }[]; answerKey: string; wrongByKey: Record<string, string>; wrongDefault: string }

const LETTERS = 'ABCDEFGHIJKLMNOP';

export function normalizeQuiz(q: RawQuiz): Quiz {
  let choiceList: { key: string; label: string }[] = [];
  let answerKey = '';
  const wrongByKey: Record<string, string> = {};
  let wrongDefault = typeof q.explain_wrong === 'string' ? q.explain_wrong : '';
  if (q.type === 'mcq') {
    if (Array.isArray(q.choices)) {
      choiceList = q.choices.map((label, i) => ({ key: LETTERS[i], label: String(label) }));
      const byLabel = new Map(choiceList.map((c) => [c.label, c.key]));
      answerKey = byLabel.get(String(q.answer)) ?? (LETTERS.includes(String(q.answer)) ? String(q.answer) : typeof q.answer === 'number' ? LETTERS[q.answer] : '');
      if (q.explain_wrong && typeof q.explain_wrong === 'object')
        for (const [k, v] of Object.entries(q.explain_wrong)) wrongByKey[byLabel.get(k) ?? k] = v;
    } else {
      choiceList = Object.entries(q.choices ?? {}).map(([key, label]) => ({ key, label: String(label) }));
      answerKey = String(q.answer);
      if (q.explain_wrong && typeof q.explain_wrong === 'object') Object.assign(wrongByKey, q.explain_wrong);
    }
  } else if (q.type === 'tf') {
    choiceList = [{ key: 'true', label: 'True' }, { key: 'false', label: 'False' }];
    answerKey = String(q.answer === true || String(q.answer).toLowerCase() === 'true');
    if (q.explain_wrong && typeof q.explain_wrong === 'object') {
      for (const [k, v] of Object.entries(q.explain_wrong)) wrongByKey[k.toLowerCase()] = v;
    }
  } else {
    answerKey = String(q.answer);
  }
  if (!wrongDefault && Object.keys(wrongByKey).length === 0) wrongDefault = 'Not quite. Re-read the section above and try again.';
  return { ...q, choiceList, answerKey, wrongByKey, wrongDefault };
}

export function renderQuiz(q: Quiz, n: number, total: number, ctx: { slug: string; dir: string; sectionTitle?: string }) {
  const id = `quiz-${q.id}`;
  const name = `${id}-answer`;
  let body = '';
  if (q.type === 'numeric') {
    body = `<div class="quiz-numeric">
      <label for="${id}-input">Your answer</label>
      <input id="${id}-input" name="${name}" type="text" inputmode="decimal" autocomplete="off" spellcheck="false" placeholder="e.g. 1.25" aria-describedby="${id}-hint" required>
      ${q.unit ? `<span class="quiz-unit">${escapeHtml(q.unit)}</span>` : ''}
      <p class="quiz-hint" id="${id}-hint">Numbers like <code>1.5</code>, <code>2e9</code> or <code>3/4</code> are accepted${q.tolerance ? `; answers within ±${q.tolerance} count` : ''}.</p>
    </div>`;
  } else {
    body = `<div class="quiz-choices ${q.type === 'tf' ? 'quiz-tf' : ''}">` + q.choiceList.map((c) => `
      <label class="quiz-choice">
        <input type="radio" name="${name}" value="${escapeHtml(c.key)}" required>
        ${q.type === 'mcq' ? `<span class="quiz-key" aria-hidden="true">${escapeHtml(c.key)}</span>` : ''}
        <span class="quiz-label">${renderInline(c.label)}</span>
      </label>`).join('') + '</div>';
  }
  const tpl = (k: string, html: string) => `<template data-feedback="${escapeHtml(k)}">${html}</template>`;
  const fb = [
    tpl('correct', renderParagraphs(q.explain_correct ?? 'Correct.')),
    tpl('wrong', renderParagraphs(q.wrongDefault || q.explain_correct || '')),
    ...Object.entries(q.wrongByKey).map(([k, v]) => tpl(`wrong:${k}`, renderParagraphs(v))),
  ];
  let figure = '';
  if (q.figure) {
    const size = figureSize(ctx.dir, q.figure);
    const src = figureSrc(ctx.slug, q.figure);
    figure = `<figure class="figure quiz-figure"><a class="figure-zoom" href="${escapeHtml(src)}" aria-label="Enlarge explanation figure"><img src="${escapeHtml(src)}" alt="Explanation figure for question ${n}" loading="lazy" decoding="async"${size ? ` width="${size[0]}" height="${size[1]}"` : ''}></a></figure>`;
  }
  // The key is prefixed outside the markdown string, so a choice that starts with a code fence still starts a line.
  const answerHtml = q.type === 'mcq' ? `${escapeHtml(q.answerKey)}. ${renderInline(q.choiceList.find((c) => c.key === q.answerKey)?.label ?? '')}` : renderInline(q.type === 'tf' ? (q.answerKey === 'true' ? 'True' : 'False') : String(q.answer));
  return `<section class="quiz" id="${id}" data-quiz-id="${escapeHtml(q.id)}" data-type="${q.type}" data-answer="${escapeHtml(q.answerKey)}" data-tol="${q.tolerance ?? 0}" data-section="${escapeHtml(q.after_section ?? '')}" aria-labelledby="${id}-title">
  <div class="quiz-head"><span class="quiz-badge" id="${id}-title">Question ${n} <span class="quiz-of">of ${total}</span></span><span class="quiz-type">${q.type === 'numeric' ? 'Numeric' : q.type === 'tf' ? 'True or false' : 'Multiple choice'}</span><span class="quiz-state" aria-hidden="true"></span></div>
  <form class="quiz-form" novalidate>
    <fieldset>
      <legend class="quiz-prompt">${renderInline(q.prompt)}</legend>
      ${body}
    </fieldset>
    <div class="quiz-actions">
      <button type="submit" class="btn btn-primary quiz-check">Check answer</button>
      <button type="button" class="btn btn-ghost quiz-retry" hidden>Try again</button>
      <noscript><span class="quiz-noscript">Turn on JavaScript to check answers.</span></noscript>
    </div>
  </form>
  <div class="quiz-result" role="status" aria-live="polite" aria-atomic="true"></div>
  <div class="quiz-print-answer" aria-hidden="true">Answer: ${answerHtml}</div>
  ${fb.join('')}
  ${figure ? `<template data-feedback="figure">${figure}</template>` : ''}
  <script type="application/json" class="quiz-meta">${JSON.stringify({ prompt: plainInline(q.prompt).slice(0, 140), section: q.after_section ?? '', sectionTitle: ctx.sectionTitle ?? '' }).replace(/</g, '\\u003c')}</script>
</section>`;
}
