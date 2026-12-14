// @ts-check
import { defineConfig } from 'astro/config';
import sitemap from '@astrojs/sitemap';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const SITE = 'https://blog.jyotiprakash.org';
const esc = (s) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

/** Static redirect pages for old slugs (GitHub Pages has no server-side redirects). The list is computed by
 *  src/lib/content.ts during the build (chapter_map.json redirects + merged_from, published targets only). */
function redirectPages() {
  return {
    name: 'jpb-redirect-pages',
    hooks: {
      'astro:build:done': ({ dir, logger }) => {
        const out = fileURLToPath(dir);
        let list = [];
        try { list = JSON.parse(fs.readFileSync('node_modules/.cache/jpb-redirects.json', 'utf8')); } catch { /* none */ }
        for (const [from, to, title] of list) {
          const target = `/${to}/`, abs = SITE + target;
          const html = `<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>Moved: ${esc(title)}</title>
<meta name="viewport" content="width=device-width, initial-scale=1"><meta name="robots" content="noindex">
<link rel="canonical" href="${esc(abs)}"><meta http-equiv="refresh" content="0; url=${esc(target)}">
<script>location.replace(${JSON.stringify(target)} + location.search + location.hash)</script>
<style>body{font:17px/1.6 system-ui,-apple-system,'Segoe UI',sans-serif;margin:0;min-height:100vh;display:grid;place-items:center;background:#fbfaf7;color:#1d1c1a;text-align:center;padding:1.5rem;box-sizing:border-box}a{color:#1f45a8;font-weight:600;overflow-wrap:anywhere}p{max-width:30rem;margin:.5rem auto}.k{font-size:.8rem;letter-spacing:.1em;text-transform:uppercase;opacity:.7}.t{font-size:1.3rem;font-weight:650}@media (prefers-color-scheme:dark){body{background:#111317;color:#e7e4dd}a{color:#93b2ff}}</style>
</head><body><main><p class="k">This page has moved</p><p class="t">${esc(title)}</p>
<p>It now lives at <a href="${esc(target)}">${esc(abs)}</a>. If you are not taken there automatically, follow the link.</p></main></body></html>
`;
          const d = path.join(out, from);
          if (fs.existsSync(path.join(d, 'index.html'))) continue; // never overwrite a real page
          fs.mkdirSync(d, { recursive: true });
          fs.writeFileSync(path.join(d, 'index.html'), html);
        }
        logger.info(`${list.length} redirect pages written`);
      },
    },
  };
}

export default defineConfig({
  site: SITE,
  trailingSlash: 'ignore',
  build: { format: 'directory', inlineStylesheets: 'auto' },
  server: { host: '127.0.0.1' },
  devToolbar: { enabled: false },
  integrations: [
    sitemap({ filter: (page) => !/\/(og|search)\//.test(new URL(page).pathname) && !page.endsWith('/404/') }),
    redirectPages(),
  ],
  vite: { build: { assetsInlineLimit: 0 } },
});
