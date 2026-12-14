import type { APIContext } from 'astro';
import { getSite } from '../../lib/content';
import { ogImage } from '../../lib/og';
import { seriesHue, SITE } from '../../lib/site';

export async function getStaticPaths() {
  const site = await getSite();
  return [{ params: { slug: 'default' } }, ...site.chapters.map((c) => ({ params: { slug: c.slug } }))];
}
export async function GET({ params }: APIContext) {
  const site = await getSite();
  const c = site.bySlug.get(params.slug!);
  const png = c
    ? await ogImage({ title: c.title, kicker: c.series ? `${c.series}${c.seriesOrder ? ` · Chapter ${c.seriesOrder}` : ''}` : 'Chapter', footer: `${SITE.author} · ${c.readingMinutes} min read${c.quizzes.length ? ` · ${c.quizzes.length} questions` : ''}`, hue: c.seriesSlug ? seriesHue(c.seriesSlug) : undefined })
    : await ogImage({ title: 'How computers really work, derived and measured.', kicker: 'Notes on computing', footer: SITE.author });
  return new Response(new Uint8Array(png), { headers: { 'Content-Type': 'image/png' } });
}
