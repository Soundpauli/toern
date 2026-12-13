import { unzipSync } from 'fflate';

const prefix = 'toern-app-source-v1/';
const maxBytes = 384 * 1024;
const slugPattern = /^[a-z][a-z0-9_]{0,39}$/;
const filenamePattern = /^(README\.md|[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,80}\.(cpp|ino|h|hpp))$/;

export function savedApps() {
  const apps = [];
  try {
    for (const key of Object.keys(localStorage)) {
      if (!key.startsWith(prefix)) continue;
      try {
        const project = JSON.parse(localStorage.getItem(key));
        if (key === prefix + project.slug && Array.isArray(project.files)) apps.push(project);
      } catch {}
    }
  } catch {}
  return apps.sort((a,b) => a.slug.localeCompare(b.slug));
}

export function saveApp(project) {
  localStorage.setItem(prefix + project.slug, JSON.stringify(project));
}

export async function readAppZip(file) {
  if (file.size > maxBytes) throw new Error('Choose an app ZIP smaller than 384 KB.');
  const bytes = new Uint8Array(await file.arrayBuffer());
  let slug, size = 0;
  const names = new Set();
  const invalid = 'Choose a Your app ZIP containing one platformio/apps/<name>/ folder.';
  const entries = unzipSync(bytes, {filter(entry) {
    if (entry.name.endsWith('/') && !entry.originalSize) return false;
    const [root, apps, folder, name, ...extra] = entry.name.split('/');
    if (root !== 'platformio' || apps !== 'apps' || !slugPattern.test(folder || '') ||
        !filenamePattern.test(name || '') || extra.length || (slug && slug !== folder)) throw new Error(invalid);
    slug = folder;
    size += entry.originalSize;
    if (names.has(name.toLowerCase()) || names.size >= 32 || size > maxBytes) throw new Error(invalid);
    names.add(name.toLowerCase());
    return true;
  }});
  const decoder = new TextDecoder('utf-8', {fatal:true});
  const files = Object.entries(entries).map(([path,data]) => ({name:path.split('/').pop(), content:decoder.decode(data)}));
  if (!['app.cpp','README.md','toern_app_' + slug + '.ino'].every(name => files.some(f => f.name === name))) {
    throw new Error(invalid);
  }
  return {slug, files};
}
