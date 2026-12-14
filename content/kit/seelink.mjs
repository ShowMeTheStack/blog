#!/usr/bin/env node
// seelink.mjs: links into See (https://see.jyotiprakash.org), the owner's in-browser C89 workbench.
//
//   share links    #share=SEE1.z<base64url(deflate-raw(JSON))>   a project packed into the link (See's Share button)
//   lesson links   #lesson=<id>                                  opens one of See's lessons at its start card
//   example links  #example=<category>/<name>                    opens a program of See's example library
//
// The share payload replicates See's own code byte for byte: Files.collect + Files.shareDialog in
// ~/see/src/ide/files.js (meta {name, main, lang: 'c89'}; one file shared alone is named after the file without its
// extension and is its own main; a folder is named after the folder) and Share.pack in ~/see/src/ide/share.js
// (JSON {v: 1, meta, files: {relPath: base64url(bytes)}}, UTF-8, deflate-raw via CompressionStream, base64url
// without padding, prefix "SEE1.z"). It has no dependencies, so the site build can import it without See present.
// `node seelink.mjs --verify ...` checks the round trip with See's own share.js when ~/see is available.
//
// CLI
//   node kit/see/seelink.mjs [--name NAME] [--main FILE] [--base URL] [--code] FILE.c [FILE.h ...]
//   node kit/see/seelink.mjs --lesson ID | --example CAT/NAME
//   node kit/see/seelink.mjs --decode LINK_OR_CODE          prints {meta, files} as JSON
//   node kit/see/seelink.mjs --verify FILE.c [...]          encodes, decodes with See's share.js, compares
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import vm from 'node:vm';

export const SEE_URL = 'https://see.jyotiprakash.org/';
export const PREFIX = 'SEE1.';

const b64url = (bytes) => Buffer.from(bytes).toString('base64').replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
const unb64url = (s) => new Uint8Array(Buffer.from(s.replace(/-/g, '+').replace(/_/g, '/'), 'base64'));

async function pipe(bytes, stream) {
  const res = new Response(new Blob([bytes]).stream().pipeThrough(stream));
  return new Uint8Array(await res.arrayBuffer());
}

const asBytes = (v) => (typeof v === 'string' ? new TextEncoder().encode(v) : new Uint8Array(v));

/**
 * Pack a project exactly as See's Share.pack does.
 * meta: {name, main, lang}; files: {relPath: string | Uint8Array} in the order See would list them.
 */
export async function pack(meta, files) {
  const enc = {};
  for (const [k, v] of Object.entries(files)) enc[k] = b64url(asBytes(v));
  const json = JSON.stringify({ v: 1, meta, files: enc });
  return PREFIX + 'z' + b64url(await pipe(new TextEncoder().encode(json), new CompressionStream('deflate-raw')));
}

/** Unpack a link or code (same rules as See's Share.unpack). Returns {meta, files: {rel: Uint8Array}}. */
export async function unpack(str) {
  const m = /(?:#share=|^)(SEE1\.[zr][A-Za-z0-9_-]+)/.exec(String(str).trim());
  if (!m) throw new Error('not a See share code');
  const body = m[1].slice(PREFIX.length);
  let raw = unb64url(body.slice(1));
  if (body[0] === 'z') raw = await pipe(raw, new DecompressionStream('deflate-raw'));
  const obj = JSON.parse(new TextDecoder().decode(raw));
  if (!obj || obj.v !== 1 || !obj.files) throw new Error('unsupported share code');
  const files = {};
  for (const [k, v] of Object.entries(obj.files)) files[k] = unb64url(v);
  return { meta: obj.meta || {}, files };
}

/**
 * The meta See's Share button writes. One file: name = file name without extension, main = the file.
 * Several files: name = the project (folder) name, main = the file open in the editor (default: the first .c file
 * that has main(), else the first .c file).
 */
export function shareMeta(fileList, opts = {}) {
  const names = fileList.map((f) => f.name);
  if (names.length === 1 && !opts.name) {
    return { name: names[0].replace(/\.[^.]*$/, ''), main: names[0], lang: 'c89' };
  }
  let main = opts.main || null;
  if (!main) {
    const withMain = fileList.find((f) => /\.c$/.test(f.name) && /\bmain\s*\(/.test(typeof f.text === 'string' ? f.text : ''));
    main = (withMain || fileList.find((f) => /\.c$/.test(f.name)) || fileList[0]).name;
  }
  const name = opts.name || (names.length === 1 ? names[0].replace(/\.[^.]*$/, '') : 'project');
  return { name, main, lang: 'c89' };
}

/** files: [{name, text}] (text string or bytes). Returns the share code (SEE1.z...). */
export async function encodeProject(fileList, opts = {}) {
  if (!fileList.length) throw new Error('no files');
  const files = {};
  for (const f of fileList) {
    if (!/^[A-Za-z0-9_.-][A-Za-z0-9_./-]*$/.test(f.name) || f.name.split('/').includes('..')) throw new Error('bad file name: ' + f.name);
    files[f.name] = f.text;
  }
  return pack(shareMeta(fileList, opts), files);
}

/** Read paths from disk (file names become their base names) and encode them. */
export async function encodeFiles(paths, opts = {}) {
  const list = paths.map((p) => ({ name: path.basename(p), text: fs.readFileSync(p, 'utf8') }));
  return encodeProject(list, opts);
}

export const shareUrl = (code, base = SEE_URL) => base + '#share=' + code;
export const lessonUrl = (id, base = SEE_URL) => base + '#lesson=' + encodeURIComponent(id);
export const exampleUrl = (id, base = SEE_URL) => base + '#example=' + encodeURIComponent(id).replace(/%2F/g, '/');

/** Encode files and return the full link. */
export async function linkForFiles(paths, opts = {}) {
  return shareUrl(await encodeFiles(paths, opts), opts.base || SEE_URL);
}

/** Decode with See's OWN share.js (loaded from ~/see in a sandboxed vm context). */
export async function unpackWithSee(code, seeRoot = process.env.SEE_ROOT || path.join(os.homedir(), 'see')) {
  const src = fs.readFileSync(path.join(seeRoot, 'src/ide/share.js'), 'utf8');
  const ctx = vm.createContext({ SEE: {}, btoa, atob, TextEncoder, TextDecoder, Response, Blob, CompressionStream, DecompressionStream, Uint8Array, Error, JSON, Object, String });
  vm.runInContext(src, ctx, { filename: 'share.js' });
  return ctx.SEE.Share.unpack(code);
}
/** Pack with See's OWN share.js (Node's CompressionStream; the page uses the browser's). */
export async function packWithSee(meta, files, seeRoot = process.env.SEE_ROOT || path.join(os.homedir(), 'see')) {
  const src = fs.readFileSync(path.join(seeRoot, 'src/ide/share.js'), 'utf8');
  const ctx = vm.createContext({ SEE: {}, btoa, atob, TextEncoder, TextDecoder, Response, Blob, CompressionStream, DecompressionStream, Uint8Array, Error, JSON, Object, String });
  vm.runInContext(src, ctx, { filename: 'share.js' });
  const bytes = {};
  for (const [k, v] of Object.entries(files)) bytes[k] = asBytes(v);
  return ctx.SEE.Share.pack(meta, bytes);
}

/** Round trip: our code decodes with See's unpack to the same files and meta, and See's pack gives the same code. */
export async function verifyRoundTrip(paths, opts = {}) {
  const list = paths.map((p) => ({ name: path.basename(p), text: fs.readFileSync(p, 'utf8') }));
  const code = await encodeProject(list, opts);
  const back = await unpackWithSee(code);
  const problems = [];
  const meta = shareMeta(list, opts);
  if (JSON.stringify(back.meta) !== JSON.stringify(meta)) problems.push('meta differs: ' + JSON.stringify(back.meta));
  const names = Object.keys(back.files);
  if (names.join('\n') !== list.map((f) => f.name).join('\n')) problems.push('file list differs: ' + names.join(', '));
  for (const f of list) {
    const got = back.files[f.name] ? new TextDecoder().decode(back.files[f.name]) : null;
    if (got !== f.text) problems.push('content differs: ' + f.name);
  }
  const seeCode = await packWithSee(meta, Object.fromEntries(list.map((f) => [f.name, f.text])));
  if (seeCode !== code) problems.push("See's own pack gives a different code");
  return { ok: !problems.length, problems, code, bytes: code.length, meta };
}

// ------------------------------------------------------------------------------------------------- CLI
async function main(argv) {
  const opts = {};
  const files = [];
  let mode = 'link';
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (a === '--name') opts.name = argv[++i];
    else if (a === '--main') opts.main = argv[++i];
    else if (a === '--base') opts.base = argv[++i];
    else if (a === '--code') mode = 'code';
    else if (a === '--verify') mode = 'verify';
    else if (a === '--lesson') { console.log(lessonUrl(argv[++i], opts.base)); return 0; }
    else if (a === '--example') { console.log(exampleUrl(argv[++i], opts.base)); return 0; }
    else if (a === '--decode') {
      const r = await unpack(argv[++i]);
      console.log(JSON.stringify({ meta: r.meta, files: Object.fromEntries(Object.entries(r.files).map(([k, v]) => [k, new TextDecoder().decode(v)])) }, null, 1));
      return 0;
    } else if (a === '-h' || a === '--help') { console.log(fs.readFileSync(new URL(import.meta.url), 'utf8').split('\n').slice(1, 20).join('\n')); return 0; }
    else files.push(a);
  }
  if (!files.length) { console.error('usage: seelink.mjs [--name N] [--main F] [--code|--verify] FILE.c [FILE.h ...]'); return 2; }
  if (mode === 'verify') {
    const r = await verifyRoundTrip(files, opts);
    console.log(JSON.stringify({ ok: r.ok, problems: r.problems, meta: r.meta, chars: r.bytes }, null, 1));
    return r.ok ? 0 : 1;
  }
  const code = await encodeFiles(files, opts);
  console.log(mode === 'code' ? code : shareUrl(code, opts.base || SEE_URL));
  return 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === path.resolve(new URL(import.meta.url).pathname)) {
  main(process.argv.slice(2)).then((c) => process.exit(c), (e) => { console.error(e.message); process.exit(1); });
}
