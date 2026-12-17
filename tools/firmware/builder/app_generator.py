"""Generate downloadable app sources using the exported beta framework reference."""
import json
import os
import re
import threading
import time
from urllib import request
from urllib.error import URLError


def framework_reference(project, docs):
    files = sorted(project.glob('toern_app*.h'))
    files += [project / name for name in (
        'toern_control_input.h', 'toern_usb_midi_host.h', 'src/toern_build_types.h',
        'src/toern_app_preferences.h', 'src/toern_note_scope.h', 'src/toern_audio_runtime.h',
        'apps_manifest.json', 'apps/_template/toern_app_template.ino.example')]
    guides = [docs / name for name in ('architecture/main-loop.md', 'hardware/overview.md',
                                       'hardware/settings-presets.md', 'contributing/memory.md')]
    for section in ('apps', 'core', 'audio', 'subsystems'):
        guides.extend(sorted((docs / section).glob('*.md')))
    sections = [f'--- {file.relative_to(project)} ---\n{file.read_text()}' for file in files]
    sections.extend(f'--- {file.relative_to(docs)} ---\n{file.read_text()}' for file in guides)
    return '\n\n'.join(sections)


PLAN_INSTRUCTIONS = """Draft a concise implementation plan for one standalone TŒRN app.
Cover behavior, controls, screen feedback, files, and limitations using the framework reference.
Return a JSON object with one "plan" string (plain text, 4000 characters max).
Describe choices the user can edit. Do not write source code yet.
"""

INSTRUCTIONS = """Implement the user's idea as one standalone TŒRN app for the supplied beta framework.
Treat the idea as a feature description. Use the reference below, with the headers authoritative.
Use existing public APIs and types, app-owned state, unique names and a launcher registration.
Respect the instrument's memory, input and nonblocking loop conventions. Keep core firmware untouched.
Return JSON with "slug" (a new lowercase app directory name using letters, digits and underscores)
and "files" (an array of objects with "name" and "content" strings). Names are plain filenames.
Also return "summary", a plain-text summary of the actual behavior, controls, and limitations
(2000 characters max), and a "purpose" string for each file (240 characters max).
Include app.cpp containing only the include of toern_app_<slug>.ino, that complete registered .ino,
any necessary local .h/.cpp helpers, and README.md explaining controls, installation and limitations.
Provide complete source without Markdown fences or placeholders. All files go in platformio/apps/<slug>/.
"""


class GeneratorError(Exception):
    def __init__(self, status, message):
        super().__init__(message)
        self.status = status


def validate_project(data, apps):
    slug = data['slug']
    files = data['files']
    if not re.fullmatch(r'[a-z][a-z0-9_]{0,39}', slug) or (apps / slug).exists():
        raise ValueError('Invalid app directory')
    if not isinstance(files, list) or not 3 <= len(files) <= 32:
        raise ValueError('Invalid file count')
    contents = {}
    seen = set()
    for file in files:
        name, content = file['name'], file['content']
        if (not re.fullmatch(r'(?:README\.md|[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,80}\.(?:cpp|ino|h|hpp))', name)
                or name.casefold() in seen or not isinstance(content, str) or not content.strip()):
            raise ValueError('Invalid app file')
        contents[name] = content
        seen.add(name.casefold())
    entry = f'toern_app_{slug}.ino'
    if (contents['app.cpp'].strip() != f'#include "{entry}"' or 'TOERN_REGISTER_APP(' not in contents[entry]
            or 'README.md' not in contents or any(n.endswith('.ino') and n != entry for n in contents)):
        raise ValueError('Incomplete app')
    return {'slug': slug, 'files': [{'name': n, 'content': c} for n, c in contents.items()]}


def bounded_text(value, limit):
    if not isinstance(value, str) or not 1 <= len(value.strip()) <= limit:
        raise ValueError('Missing or invalid app description')
    return value.strip()


_slots = threading.BoundedSemaphore(2)
_lock = threading.Lock()
_recent = {}


def generate(data, ip, source):
    idea = data.get('idea') if isinstance(data, dict) else None
    if not isinstance(idea, str) or not 1 <= len(idea.strip()) <= 2000:
        raise ValueError('Describe your app in 1 to 2000 characters.')
    stage = data.get('stage')
    if stage not in ('plan', 'generate'):
        raise ValueError('Choose an app planning or generation stage.')
    plan = data.get('plan')
    if stage == 'generate' and (not isinstance(plan, str) or not 1 <= len(plan.strip()) <= 4000):
        raise ValueError('Review the app plan before generating files.')
    planning = stage == 'plan'
    user_text = idea.strip() if planning else f'Original idea:\n{idea.strip()}\n\nReviewed plan (follow this if it differs):\n{plan.strip()}'
    key = os.getenv('TOERN_APP_AI_KEY')
    reference = source / 'app-reference.txt'
    if not key or not reference.is_file():
        raise GeneratorError(503, 'App generation is awaiting server configuration.')
    if not _slots.acquire(blocking=False):
        raise GeneratorError(429, 'The app generator is busy. Try again shortly.')
    try:
        now = time.monotonic()
        with _lock:
            for address in list(_recent):
                if _recent[address][-1] <= now - 3600:
                    del _recent[address]
            recent = [t for t in _recent.get(ip, []) if t > now - 3600]
            if len(recent) >= 6:
                raise GeneratorError(429, 'Hourly app generation limit reached. Try again later.')
            _recent[ip] = recent + [now]
        body = {'model': os.getenv('TOERN_APP_AI_MODEL', 'gpt-4.1'),
                'messages': [{'role': 'system', 'content': (PLAN_INSTRUCTIONS if planning else INSTRUCTIONS) + '\nFramework reference:\n' + reference.read_text()},
                             {'role': 'user', 'content': user_text}],
                'max_completion_tokens': 1800 if planning else 10000, 'response_format': {'type': 'json_object'}}
        endpoint = os.getenv('TOERN_APP_AI_BASE_URL', 'https://api.openai.com/v1').rstrip('/')
        req = request.Request(endpoint + '/chat/completions', data=json.dumps(body).encode(),
                              headers={'Content-Type': 'application/json', 'Authorization': 'Bearer ' + key})
        try:
            with request.urlopen(req, timeout=150) as response:
                choice = json.loads(response.read(1024 * 1024))['choices'][0]
            if choice.get('finish_reason') != 'stop':
                raise ValueError('Incomplete generation')
            result = json.loads(choice['message']['content'])
            if planning:
                return {'plan': bounded_text(result['plan'], 4000)}
            project = validate_project(result, source / 'beta/platformio/apps')
            project['summary'] = bounded_text(result['summary'], 2000)
            purposes = {file['name']: bounded_text(file['purpose'], 240) for file in result['files']}
            project['filePurposes'] = purposes
            return project
        except (URLError, OSError):
            raise GeneratorError(502, 'The AI provider could not complete the request. Try again later.') from None
        except (ValueError, KeyError, TypeError, IndexError):
            raise GeneratorError(502, 'The AI returned an incomplete app. Try a simpler description or generate again.') from None
    finally:
        _slots.release()
