#!/usr/bin/env node
// Copies chapter figures into public/<slug>/figures, resizes the author photo and renders the favicon set.
// Runs automatically before `npm run build` and `npm run dev` (see package.json "prebuild"/"predev").
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import sharp from 'sharp';
import { contentPaths } from '../src/lib/paths.mjs';

const root = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const pub = path.join(root, 'public');
const { revampDirs, authorPhoto } = contentPaths(root);

// 1. figures -------------------------------------------------------------------------------
let figCount = 0;
const seen = new Set();
for (const dir of revampDirs) {
  if (!fs.existsSync(dir)) continue;
  for (const slug of fs.readdirSync(dir)) {
    const figs = path.join(dir, slug, 'figures');
    if (!fs.existsSync(figs) || seen.has(slug)) continue;
    seen.add(slug);
    const out = path.join(pub, slug, 'figures');
    fs.rmSync(out, { recursive: true, force: true });
    fs.mkdirSync(out, { recursive: true });
    for (const f of fs.readdirSync(figs)) {
      if (!/\.(svg|png|jpe?g|webp|gif|avif)$/i.test(f)) continue;
      fs.copyFileSync(path.join(figs, f), path.join(out, f));
      figCount++;
    }
  }
}

// remove stale copies (e.g. the fixture chapter after a fixture build)
for (const d of fs.readdirSync(pub)) {
  if (!seen.has(d) && fs.existsSync(path.join(pub, d, 'figures'))) fs.rmSync(path.join(pub, d), { recursive: true, force: true });
}

// 2. author photo ---------------------------------------------------------------------------
const imgOut = path.join(pub, 'img');
fs.mkdirSync(imgOut, { recursive: true });
if (authorPhoto && fs.existsSync(authorPhoto)) {
  for (const w of [160, 320, 640]) {
    const base = sharp(authorPhoto).rotate().resize({ width: w, height: w, fit: 'cover', position: 'attention' });
    await base.clone().webp({ quality: 80 }).toFile(path.join(imgOut, `author-${w}.webp`));
    await base.clone().jpeg({ quality: 82, mozjpeg: true }).toFile(path.join(imgOut, `author-${w}.jpg`));
  }
}

// 3. favicons ---------------------------------------------------------------------------------
const icon = (rounded) => `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">
<rect width="64" height="64" rx="${rounded ? 14 : 0}" fill="#1f3b8f"/>
<path d="M14 46 L50 46" stroke="#f2b134" stroke-width="4" stroke-linecap="round"/>
<text x="32" y="38" text-anchor="middle" font-family="Georgia, 'Times New Roman', serif" font-size="30" font-weight="700" fill="#fbfaf7">jp</text>
</svg>`;
fs.writeFileSync(path.join(pub, 'favicon.svg'), icon(true));
for (const [name, size, rounded] of [['favicon-32.png', 32, true], ['apple-touch-icon.png', 180, false], ['icon-192.png', 192, true], ['icon-512.png', 512, true]]) {
  await sharp(Buffer.from(icon(rounded)), { density: 384 }).resize(size, size).png().toFile(path.join(pub, name));
}
fs.writeFileSync(path.join(pub, 'site.webmanifest'), JSON.stringify({
  name: 'Jyotiprakash Mishra: Notes on computing', short_name: 'JP blog', start_url: '/', display: 'standalone',
  background_color: '#fbfaf7', theme_color: '#1f3b8f',
  icons: [{ src: '/icon-192.png', sizes: '192x192', type: 'image/png' }, { src: '/icon-512.png', sizes: '512x512', type: 'image/png' }],
}, null, 1));

console.log(`[sync-content] ${figCount} figures from ${seen.size} chapters; author photo ${authorPhoto && fs.existsSync(authorPhoto) ? 'resized' : 'MISSING'}; favicons written`);
