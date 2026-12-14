// Loads chapters from the content folder (<slug>/{index.md,quiz.json,figures/}) and the
// optional chapter_map.json. Everything is computed once per build and shared by all pages.
import fs from 'node:fs';
import path from 'node:path';
import matter from 'gray-matter';
import { contentPaths } from './paths.mjs';
import { renderChapter, slugify, escapeHtml, type Section, type TocItem } from './markdown';
import { normalizeQuiz, renderQuiz, type Quiz, type RawQuiz } from './quiz';

const SITE_ROOT = process.cwd();

export interface Chapter {
  slug: string; title: string; description: string; date: Date; updated: Date;
  tags: string[]; series?: string; seriesSlug?: string; seriesOrder: number;
  teaches: string[]; mentions: string[]; prerequisites: string[]; mergedFrom: string[];
  html: string; toc: TocItem[]; sections: Section[]; quizzes: Quiz[]; readingMinutes: number; words: number;
  certified: boolean; fixture: boolean; dir: string;
}
export interface Series { name: string; slug: string; description: string; order: number; chapters: Chapter[]; planned: { slug: string; title: string; order: number }[] }
export const seriesTotal = (s: Series) => s.chapters.length + s.planned.length;
/** Published and planned chapters merged in series order. */
export const seriesEntries = (s: Series) => [...s.chapters.map((c) => ({ order: c.seriesOrder, slug: c.slug, title: c.title, chapter: c as Chapter | undefined })), ...s.planned.map((p) => ({ ...p, chapter: undefined as Chapter | undefined }))].sort((a, b) => a.order - b.order);
export interface ChapterMap { series?: { name: string; slug: string; description?: string; order?: number }[]; chapters?: any[]; redirects?: Record<string, string> }

const arr = (v: any): string[] => (Array.isArray(v) ? v.map(String) : v ? [String(v)] : []);
const toDate = (v: any) => { const d = new Date(v ?? 0); return isNaN(+d) ? new Date(0) : d; };

function readChapterMap(): ChapterMap {
  const { chapterMap } = contentPaths(SITE_ROOT);
  try {
    if (chapterMap && fs.existsSync(chapterMap)) return JSON.parse(fs.readFileSync(chapterMap, 'utf8'));
  } catch (e) { console.warn(`[content] chapter_map.json unreadable (${(e as Error).message}); falling back to frontmatter`); }
  return {};
}

const ACRONYMS = new Set(['cpu', 'cpi', 'ipc', 'mips', 'amat', 'spec', 'os', 'ram', 'rom', 'io', 'i/o', 'isa', 'alu', 'gpu', 'tlb', 'dma', 'risc', 'cisc', 'mmu', 'pcb', 'ipc', 'api', 'dsa', 'bfs', 'dfs', 'lru', 'fifo', 'sjf', 'rr', 'c', 'gcc', 'simd', 'smt', 'numa', 'dram', 'sram', 'ssd', 'hdd', 'raid', 'tcp', 'udp', 'ip', 'http', 'dns', 'aes', 'rsa']);
export const conceptLabel = (c: string) => c.split('-').map((w, i) => (ACRONYMS.has(w) ? w.toUpperCase() : i === 0 ? w[0]?.toUpperCase() + w.slice(1) : w)).join(' ');
export const tagLabel = conceptLabel;

async function loadChapter(dir: string, fixture: boolean): Promise<Chapter | null> {
  const mdFile = path.join(dir, 'index.md');
  if (!fs.existsSync(mdFile)) return null;
  const { data: fm, content } = matter(fs.readFileSync(mdFile, 'utf8'));
  const slug = String(fm.slug ?? path.basename(dir));
  const title = String(fm.title ?? slug);
  let rawQuiz: RawQuiz[] = [];
  const qf = path.join(dir, 'quiz.json');
  if (fs.existsSync(qf)) {
    try { rawQuiz = JSON.parse(fs.readFileSync(qf, 'utf8')); } catch (e) { console.warn(`[content] ${slug}/quiz.json: ${(e as Error).message}`); }
  }
  const r = await renderChapter(content, { slug, dir, title });
  const quizzes = rawQuiz.map(normalizeQuiz);
  const byId = new Map(quizzes.map((q) => [q.id, q]));
  // order quizzes by marker position; any quiz without a marker is appended after its after_section (or at the end)
  const ordered = [...r.quizIds.filter((id) => byId.has(id)).map((id) => byId.get(id)!), ...quizzes.filter((q) => !r.quizIds.includes(q.id))];
  const headingOf = new Map(r.toc.map((t) => [t.id, t.text]));
  let html = r.html;
  ordered.forEach((q, i) => {
    const qhtml = renderQuiz(q, i + 1, ordered.length, { slug, dir, sectionTitle: headingOf.get(q.after_section ?? '') });
    const slot = `<div class="quiz-slot" data-quiz="${escapeHtml(q.id)}"></div>`;
    if (html.includes(slot)) html = html.replace(slot, () => qhtml);
    else html = html.replace(/(<section[^>]*class="footnotes"|$)/, (m) => qhtml + m);
  });
  html = html.replace(/<div class="quiz-slot" data-quiz="[^"]*"><\/div>/g, ''); // markers without quiz data
  const minutes = Math.max(1, Math.round(r.words / 230 + r.codeLines / 40 + ordered.length * 0.75));
  return {
    slug, title, description: String(fm.description ?? ''), date: toDate(fm.date), updated: toDate(fm.updated ?? fm.date),
    tags: arr(fm.tags), series: fm.series ? String(fm.series) : undefined, seriesOrder: Number(fm.series_order ?? 0),
    teaches: arr(fm.teaches), mentions: arr(fm.mentions), prerequisites: arr(fm.prerequisites), mergedFrom: arr(fm.merged_from),
    html, toc: r.toc, sections: r.sections, quizzes: ordered, readingMinutes: minutes, words: r.words,
    certified: process.env.BLOG_ALL_FINAL === '1' || fs.existsSync(path.join(dir, 'CERTIFICATE.md')), fixture, dir,
  };
}

export interface Site { chapters: Chapter[]; bySlug: Map<string, Chapter>; series: Series[]; redirects: Record<string, string>; tags: Map<string, Chapter[]>; map: ChapterMap }

let cache: Promise<Site> | null = null;
export const getSite = () => (cache ??= build());

async function build(): Promise<Site> {
  const { revampDirs } = contentPaths(SITE_ROOT);
  const certifiedOnly = process.env.BLOG_CERTIFIED_ONLY === '1';
  const chapters: Chapter[] = [];
  for (const base of revampDirs) {
    if (!fs.existsSync(base)) continue;
    const fixture = base.endsWith(path.join('src', 'fixtures'));
    for (const name of fs.readdirSync(base).sort()) {
      const dir = path.join(base, name);
      if (!fs.statSync(dir).isDirectory()) continue;
      const ch = await loadChapter(dir, fixture);
      if (!ch || chapters.some((c) => c.slug === ch.slug)) continue;
      if (certifiedOnly && !ch.certified && !fixture) continue;
      chapters.push(ch);
    }
  }
  chapters.sort((a, b) => +b.date - +a.date);
  const bySlug = new Map(chapters.map((c) => [c.slug, c]));
  const map = readChapterMap();

  // series: chapter_map first, then any series named only in frontmatter
  const series: Series[] = [];
  const findSeries = (nameOrSlug: string) => series.find((s) => s.name === nameOrSlug || s.slug === nameOrSlug || s.slug === slugify(nameOrSlug));
  for (const s of map.series ?? []) {
    if (!s?.name) continue;
    series.push({ name: s.name, slug: s.slug || slugify(s.name), description: s.description ?? '', order: s.order ?? series.length + 1, chapters: [], planned: [] });
  }
  // the map is authoritative for series membership and order
  const mapEntry = new Map<string, any>();
  for (const e of map.chapters ?? []) { const k = e?.slug ?? e?.new_slug; if (k) mapEntry.set(String(k), e); }
  for (const c of chapters) {
    const e = mapEntry.get(c.slug);
    if (e && (e.series ?? e.series_slug)) { c.series = String(e.series ?? e.series_slug); c.seriesOrder = Number(e.series_order ?? e.order ?? c.seriesOrder); }
    if (!c.series) continue;
    let s = findSeries(c.series);
    if (!s) { s = { name: /^[a-z0-9-]+$/.test(c.series) ? conceptLabel(c.series) : c.series, slug: slugify(c.series), description: '', order: 1000 + series.length, chapters: [], planned: [] }; series.push(s); }
    c.series = s.name; c.seriesSlug = s.slug;
    s.chapters.push(c);
  }
  // planned (not yet published) chapters from the map, shown greyed out in series listings
  for (const e of map.chapters ?? []) {
    const slug = e?.slug ?? e?.new_slug; const sname = e?.series ?? e?.series_slug;
    if (!slug || !sname || bySlug.has(slug)) continue;
    const s = findSeries(String(sname));
    if (s) s.planned.push({ slug, title: String(e.title ?? slug), order: Number(e.series_order ?? e.order ?? 999) });
  }
  for (const s of series) {
    s.chapters.sort((a, b) => a.seriesOrder - b.seriesOrder || a.title.localeCompare(b.title));
    s.planned.sort((a, b) => a.order - b.order);
    if (!s.description && s.chapters.length) s.description = `${s.chapters.length} chapter${s.chapters.length > 1 ? 's' : ''} on ${s.name.toLowerCase()}.`;
  }
  const visibleSeries = series.filter((s) => s.chapters.length).sort((a, b) => a.order - b.order || a.name.localeCompare(b.name));

  // redirects: chapter_map + merged_from, never shadowing a real chapter
  const redirects: Record<string, string> = {};
  for (const [from, to] of Object.entries(map.redirects ?? {})) redirects[String(from).replace(/^\/|\/$/g, '')] = String(to).replace(/^\/|\/$/g, '');
  for (const c of chapters) for (const old of c.mergedFrom) if (!(old in redirects)) redirects[old] = c.slug;
  const pending: string[] = [];
  for (const k of Object.keys(redirects)) {
    if (bySlug.has(k) || !k || k === redirects[k] || /[^a-z0-9\-_.]/i.test(k)) delete redirects[k];
    else if (!bySlug.has(redirects[k])) { pending.push(k); delete redirects[k]; } // target not published yet
  }
  if (pending.length) console.log(`[content] ${Object.keys(redirects).length} redirect pages; ${pending.length} old slugs wait for unpublished chapters`);

  // links inside chapters that point at chapters not yet published: mark them so readers know
  const routes = new Set(['series', 'tags', 'archive', 'about', 'search', 'rss.xml', 'og', '404']);
  for (const c of chapters) {
    c.html = c.html.replace(/<a href="\/([a-z0-9\-]+)\/?(#[^"]*)?"/g, (m, sl) =>
      bySlug.has(sl) || sl in redirects || routes.has(sl) ? m : `${m} class="link-pending" title="This chapter is being revised and will be published soon"`);
  }
  try { // read by the redirect-page integration in astro.config.mjs in astro.config.mjs
    fs.mkdirSync(path.join(SITE_ROOT, 'node_modules/.cache'), { recursive: true });
    fs.writeFileSync(path.join(SITE_ROOT, 'node_modules/.cache/jpb-redirects.json'), JSON.stringify(Object.entries(redirects).map(([from, to]) => [from, to, bySlug.get(to)?.title ?? to])));
  } catch { /* not fatal */ }
  const tags = new Map<string, Chapter[]>();
  for (const c of chapters) for (const t of c.tags) tags.set(t, [...(tags.get(t) ?? []), c]);
  return { chapters, bySlug, series: visibleSeries, redirects, tags, map };
}

export function seriesNeighbours(site: Site, c: Chapter) {
  const s = site.series.find((x) => x.slug === c.seriesSlug);
  if (!s) return { series: undefined, index: -1, prev: undefined, next: undefined };
  const i = s.chapters.indexOf(c);
  return { series: s, index: i, prev: s.chapters[i - 1], next: s.chapters[i + 1] };
}

/** Chapters that build on this one: they list it as a prerequisite, or they mention a concept it teaches. */
export function usedNext(site: Site, c: Chapter) {
  const out: { chapter: Chapter; concepts: string[]; prereq: boolean }[] = [];
  for (const o of site.chapters) {
    if (o === c) continue;
    const concepts = c.teaches.filter((t) => o.mentions.includes(t) || o.prerequisites.includes(t));
    const prereq = o.prerequisites.includes(c.slug);
    if (concepts.length || prereq) out.push({ chapter: o, concepts, prereq });
  }
  return out.sort((a, b) => Number(b.prereq) - Number(a.prereq) || b.concepts.length - a.concepts.length).slice(0, 6);
}

export function related(site: Site, c: Chapter, exclude: Chapter[] = []) {
  return site.chapters
    .filter((o) => o !== c && !exclude.includes(o))
    .map((o) => ({ o, score: o.tags.filter((t) => c.tags.includes(t)).length * 2 + (o.seriesSlug === c.seriesSlug ? 1 : 0) + o.teaches.filter((t) => c.mentions.includes(t)).length * 2 }))
    .filter((x) => x.score > 0).sort((a, b) => b.score - a.score).slice(0, 4).map((x) => x.o);
}

export const fmtDate = (d: Date) => d.toLocaleDateString('en-GB', { day: 'numeric', month: 'short', year: 'numeric', timeZone: 'UTC' });
