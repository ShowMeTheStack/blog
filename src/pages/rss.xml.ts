import rss from '@astrojs/rss';
import type { APIContext } from 'astro';
import { getSite } from '../lib/content';
import { SITE } from '../lib/site';

export async function GET(context: APIContext) {
  const site = await getSite();
  return rss({
    title: SITE.title,
    description: SITE.description,
    site: context.site ?? SITE.url,
    items: site.chapters.map((c) => ({
      title: c.title, description: c.description, link: `/${c.slug}/`, pubDate: c.updated,
      categories: c.tags, ...(c.series ? { customData: `<series>${c.series.replace(/[<&]/g, '')}</series>` } : {}),
    })),
    customData: '<language>en</language>',
  });
}
