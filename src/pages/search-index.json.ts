import { getSite } from '../lib/content';
import { plainInline } from '../lib/markdown';

// Section-level search index: one row per h2/h3 section (plus the chapter intro), loaded lazily by the client.
export async function GET() {
  const site = await getSite();
  const chapters = site.chapters;
  const c = chapters.map((ch) => [ch.slug, ch.title, ch.series ?? '', (site.series.findIndex((s) => s.slug === ch.seriesSlug) + 1) * 1000 + ch.seriesOrder, ch.teaches, ch.mentions, ch.tags, ch.description]);
  const s: unknown[] = [];
  chapters.forEach((ch, i) => {
    for (const sec of ch.sections) s.push([i, sec.anchor, sec.depth === 1 ? 'Introduction' : sec.heading, sec.parent ?? '', sec.text]);
    // quiz prompts are searchable too and link to the question
    for (const q of ch.quizzes) s.push([i, `quiz-${q.id}`, 'Check your understanding', '', plainInline(q.prompt)]);
  });
  const concepts = [...new Set(chapters.flatMap((ch) => ch.teaches))];
  return new Response(JSON.stringify({ v: 1, c, s, concepts }), { headers: { 'Content-Type': 'application/json' } });
}
