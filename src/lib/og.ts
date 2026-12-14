// Build-time Open Graph images (1200x630) rendered with satori and rasterised with sharp.
import fs from 'node:fs';
import path from 'node:path';
import satori from 'satori';
import sharp from 'sharp';

const fontDir = (pkg: string) => path.join(process.cwd(), 'node_modules', pkg, 'files');
let fonts: any[] | null = null;
function loadFonts() {
  return (fonts ??= [
    { name: 'Inter', data: fs.readFileSync(path.join(fontDir('@fontsource/inter'), 'inter-latin-400-normal.woff')), weight: 400, style: 'normal' },
    { name: 'Inter', data: fs.readFileSync(path.join(fontDir('@fontsource/inter'), 'inter-latin-700-normal.woff')), weight: 700, style: 'normal' },
    { name: 'Serif', data: fs.readFileSync(path.join(fontDir('@fontsource/source-serif-4'), 'source-serif-4-latin-700-normal.woff')), weight: 700, style: 'normal' },
  ]);
}
const h = (type: string, style: Record<string, unknown>, children?: unknown) => ({ type, props: { style, children } });

export async function ogImage(o: { title: string; kicker?: string; footer?: string; hue?: string }) {
  const hue = o.hue ?? '#2f5bd3';
  const size = o.title.length > 70 ? 54 : o.title.length > 40 ? 64 : 76;
  const tree = h('div', { width: '100%', height: '100%', display: 'flex', flexDirection: 'column', justifyContent: 'space-between', padding: '64px 72px', background: '#fbfaf7', fontFamily: 'Inter', position: 'relative' }, [
    h('div', { position: 'absolute', top: 0, left: 0, right: 0, height: 14, display: 'flex', background: `linear-gradient(90deg, ${hue}, #f2b134)` }),
    h('div', { position: 'absolute', right: -120, top: -160, width: 520, height: 520, borderRadius: 520, display: 'flex', background: `radial-gradient(circle, ${hue}33, transparent 70%)` }),
    h('div', { display: 'flex', alignItems: 'center', gap: 18 }, [
      h('div', { width: 56, height: 56, borderRadius: 14, background: '#1f3b8f', color: '#fbfaf7', display: 'flex', alignItems: 'center', justifyContent: 'center', fontFamily: 'Serif', fontSize: 30 }, 'jp'),
      h('div', { fontSize: 26, color: '#4f4b45', display: 'flex' }, o.kicker ?? 'blog.jyotiprakash.org'),
    ]),
    h('div', { fontFamily: 'Serif', fontSize: size, lineHeight: 1.1, color: '#1d1c1a', letterSpacing: '-0.02em', display: 'flex', maxWidth: 1000 }, o.title),
    h('div', { display: 'flex', justifyContent: 'space-between', alignItems: 'center', fontSize: 24, color: '#6f6a62' }, [
      h('div', { display: 'flex' }, o.footer ?? 'Jyotiprakash Mishra'),
      h('div', { display: 'flex', color: hue, fontWeight: 700 }, 'blog.jyotiprakash.org'),
    ]),
  ]);
  const svg = await satori(tree as any, { width: 1200, height: 630, fonts: loadFonts() });
  return sharp(Buffer.from(svg)).png({ compressionLevel: 9 }).toBuffer();
}
