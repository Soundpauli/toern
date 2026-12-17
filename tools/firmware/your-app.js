import { zipSync, strToU8 } from 'fflate';
import './your-app.css';
import { saveApp, savedApps } from './custom-apps.js';

const byId = id => document.getElementById(id);
const form = byId('appForm');
const idea = byId('appIdea');
const draftButton = byId('planApp');
const generate = byId('generateApp');
const access = byId('appAccess');
const passwordField = byId('appPassword');
const planForm = byId('appPlanForm');
const plan = byId('appPlan');
const savedPicker = byId('savedAppList');
let password = '';
let nextStage;
let reviewedIdea;
let projectSaved = false;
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

function showProject(result, saved = false) {
  projectSaved = saved;
  project = result;
  selector.replaceChildren(...project.files.map(file => new Option(file.name, file.name)));
  selector.value = 'toern_app_' + project.slug + '.ino';
  openFile();
  byId('appFolder').textContent = 'platformio/apps/' + project.slug + '/';
  byId('appSummary').textContent = project.summary || '';
  byId('appFileSummary').replaceChildren(...project.files.map(file => {
    const row = document.createElement('li');
    const name = document.createElement('code');
    name.textContent = file.name;
    row.append(name);
    if (project.filePurposes?.[file.name]) row.append(' — ' + project.filePurposes[file.name]);
    return row;
  }));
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
    showProject(saved, true);
    status.textContent = 'Opened saved app. Edits are saved in this browser.';
  }
});
updateSavedList();

function storeEdits() {
  try {
    saveApp(project);
    projectSaved = true;
    return true;
  } catch {
    status.textContent = 'Browser storage is unavailable or full. Download your ZIP to use it in Customize firmware.';
    return false;
  }
}
selector.addEventListener('change', openFile);
editor.addEventListener('input', () => {
  project.files[selector.selectedIndex].content = editor.value;
  if (projectSaved) storeEdits();
});
byId('saveGeneratedApp').addEventListener('click', () => {
  if (savedApps().some(saved => saved.slug === project.slug) && !projectSaved &&
      !window.confirm('Replace the saved app with this version?')) return;
  if (storeEdits()) {
    updateSavedList();
    status.textContent = 'App saved. Select it in Beta → Customize firmware → Apps.';
  }
});

idea.addEventListener('input', () => {
  if (idea.value.trim() !== reviewedIdea) planForm.hidden = true;
});

function requestAccess(stage) {
  nextStage = stage;
  passwordField.value = '';
  access.showModal();
}
byId('cancelAppAccess').addEventListener('click', () => access.close());
byId('appAccessForm').addEventListener('submit', event => {
  event.preventDefault();
  password = passwordField.value;
  passwordField.value = '';
  access.close();
  void runStage(nextStage);
});

form.addEventListener('submit', event => {
  event.preventDefault();
  if (!idea.value.trim()) { idea.focus(); return; }
  requestAccess('plan');
});
planForm.addEventListener('submit', event => {
  event.preventDefault();
  if (!plan.value.trim() || idea.value.trim() !== reviewedIdea) return;
  if (project && !projectSaved && !window.confirm('Replace the open draft?')) return;
  if (password) void runStage('generate');
  else requestAccess('generate');
});

async function runStage(stage) {
  const planning = stage === 'plan';
  const description = idea.value.trim();
  const body = planning ? { stage, idea: description } :
    { stage, idea: reviewedIdea, plan: plan.value.trim() };
  draftButton.disabled = generate.disabled = savedPicker.disabled = true;
  idea.readOnly = plan.readOnly = editor.readOnly = true;
  status.textContent = planning ? 'Drafting your plan…' : 'Generating your app files…';
  let focusTarget;
  try {
    const response = await fetch('/api/firmware/your-app', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json', 'X-Toern-Beta-Password': password },
      body: JSON.stringify(body),
    });
    if (response.status === 403) password = '';
    if (!response.headers.get('content-type')?.includes('application/json')) {
      throw new Error('The app generator is unavailable. Try again later.');
    }
    const result = await response.json();
    if (!response.ok) throw new Error(result.error || 'App generation failed.');
    if (planning) {
      reviewedIdea = description;
      plan.value = result.plan;
      planForm.hidden = false;
      status.textContent = 'Plan ready for review.';
      focusTarget = plan;
    } else {
      password = '';
      showProject(result);
      updateSavedList();
      status.textContent = 'Draft ready. Review the summary and edit any file before saving or downloading.';
      focusTarget = selector;
    }
  } catch (error) {
    status.textContent = error.message;
  } finally {
    draftButton.disabled = generate.disabled = savedPicker.disabled = false;
    idea.readOnly = plan.readOnly = editor.readOnly = false;
    focusTarget?.focus();
  }
}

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
