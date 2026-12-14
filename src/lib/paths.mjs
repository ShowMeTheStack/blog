// Where content lives. Shared by the build (src/lib/content.ts), astro.config.mjs and scripts/sync-content.mjs.
// Lookup order for each input: environment variable, the sibling content directories of the workspace
// (../revamp, ../plan), then a vendored copy inside the site (site/content/..., used in CI).
import fs from 'node:fs';
import path from 'node:path';

const first = (...cands) => cands.find((c) => c && fs.existsSync(c)) ?? cands.filter(Boolean).at(-1);

export function contentPaths(siteRoot) {
  const ws = path.dirname(siteRoot);
  const revamp = first(process.env.REVAMP_DIR, path.join(ws, 'revamp'), path.join(siteRoot, 'content/revamp'));
  const chapterMap = first(process.env.CHAPTER_MAP, path.join(ws, 'plan/chapter_map.json'), path.join(siteRoot, 'content/chapter_map.json'));
  const authorPhoto = first(process.env.AUTHOR_PHOTO, path.join(ws, 'content/assets/author-original.jpg'), path.join(siteRoot, 'content/assets/author-original.jpg'));
  const revampDirs = [revamp];
  // The fixture chapter exercises every rendering feature. It is only built when BLOG_FIXTURES=1.
  if (process.env.BLOG_FIXTURES === '1') revampDirs.push(path.join(siteRoot, 'src/fixtures'));
  return { revamp, revampDirs, chapterMap, authorPhoto };
}
