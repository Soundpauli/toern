import { zipSync, strToU8 } from 'fflate';
import './your-app.css';
import { saveApp, savedApps } from './custom-apps.js';

const byId = id => document.getElementById(id);
const form = byId('appForm');
const idea = byId('appIdea');
const generate = byId('generateApp');
const status = byId('appStatus');
const workspace = byId('appWorkspace');
const selector = byId('appFiles');
const editor = byId('appEditor');
let project;

function showSection() {
  const section = location.hash === '#your-app' ? 'your-app' : 'firmware';
  for (const link of document.querySelectorAll('.tool-sections a')) {
    const active = link.hash === '#' + section;
    byId(link.hash.slice(1)).hidden = !active;
    if (active) link.setAttribute('aria-current', 'page');
    else link.removeAttribute('aria-current');
  }
}
window.addEventListener('hashchange', showSection);
showSection();

function openFile() {
  const file = project.files[selector.selectedIndex];
  editor.value = file.content;
  editor.setAttribute('aria-label', 'Edit ' + file.name);
}

function showProject(result) {
  project = result;
  selector.replaceChildren(...project.files.map(file => new Option(file.name, file.name)));
  selector.value = 'toern_app_' + project.slug + '.ino';
  openFile();
  byId('appFolder').textContent = 'platformio/apps/' + project.slug + '/';
  workspace.hidden = false;
}

function updateSavedList() {
  const saved = savedApps();
  const list = byId('savedAppList');
  list.replaceChildren(new Option('Choose an app',''), ...saved.map(p => new Option(p.slug,p.slug)));
  list.value = project?.slug || '';
  byId('savedAppPicker').hidden = !saved.length;
}
byId('savedAppList').addEventListener('change', event => {
  const saved = savedApps().find(p => p.slug === event.target.value);
  if (saved) {
    showProject(saved);
    status.textContent = 'Opened saved app. Edits are saved in this browser.';
  }
});
updateSavedList();

function storeEdits() {
  try {
    saveApp(project);
    return true;
  } catch {
    status.textContent = 'Browser storage is unavailable or full. Download your ZIP to use it in Customize firmware.';
    return false;
  }
}
selector.addEventListener('change', openFile);
editor.addEventListener('input', () => {
  project.files[selector.selectedIndex].content = editor.value;
  storeEdits();
});

form.addEventListener('submit', async event => {
  event.preventDefault();
  if (generate.disabled) return;
  if (!idea.value.trim()) {
    status.textContent = 'Describe your app first.';
    idea.focus();
    return;
  }
  if (project && !window.confirm('Replace the open app and its edits with a new generation?')) return;
  generate.disabled = true;
  idea.readOnly = true;
  editor.readOnly = true;
  status.textContent = 'Generating your app files…';
  try {
    const response = await fetch('/api/firmware/your-app', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json', 'X-Toern-Beta-Password': byId('appPassword').value },
      body: JSON.stringify({ idea: idea.value.trim() }),
    });
    if (!response.headers.get('content-type')?.includes('application/json')) {
      throw new Error('The app generator is unavailable. Try again later.');
    }
    const result = await response.json();
    if (!response.ok) throw new Error(result.error || 'App generation failed.');
    showProject(result);
    if (storeEdits()) status.textContent = 'Saved in this browser. Select this app in Beta → Customize firmware → Apps, or download its ZIP.';
    updateSavedList();
    selector.focus();
  } catch (error) {
    status.textContent = error.message;
  } finally {
    generate.disabled = false;
    idea.readOnly = false;
    editor.readOnly = false;
  }
});

function download(name, blob) {
  const url = URL.createObjectURL(blob);
  const link = document.createElement('a');
  link.href = url;
  link.download = name;
  link.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

byId('downloadFile').addEventListener('click', () => {
  const file = project.files[selector.selectedIndex];
  download(file.name, new Blob([file.content], { type: 'text/plain;charset=utf-8' }));
});
byId('downloadApp').addEventListener('click', () => {
  const files = Object.fromEntries(project.files.map(file => [
    'platformio/apps/' + project.slug + '/' + file.name, strToU8(file.content),
  ]));
  download(project.slug + '.zip', new Blob([zipSync(files)], { type: 'application/zip' }));
});
