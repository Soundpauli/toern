import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import app_generator as generator

ROOT = Path(__file__).resolve().parents[3]


def project():
    return {'slug': 'pulse', 'files': [
        {'name': 'app.cpp', 'content': '#include "toern_app_pulse.ino"\n'},
        {'name': 'toern_app_pulse.ino', 'content': 'TOERN_REGISTER_APP(pulse);'},
        {'name': 'README.md', 'content': 'Pulse controls'},
    ]}


class AppGeneratorTests(unittest.TestCase):
    def test_generation_supplies_framework_and_returns_only_app_files(self):
        reference = generator.framework_reference(ROOT/'platformio', ROOT/'docs/devdocs/docs')
        result = project()
        result['summary'] = 'Play pulses.'
        for file in result['files']:
            file['purpose'] = f'Purpose of {file["name"]}'
        reply = {'choices': [{'finish_reason': 'stop', 'message': {'content': json.dumps(result)}}]}
        with tempfile.TemporaryDirectory() as folder, patch.dict('os.environ', TOERN_APP_AI_KEY='test'), \
                patch.object(generator.request, 'urlopen', return_value=io.BytesIO(json.dumps(reply).encode())) as post:
            source = Path(folder)
            (source/'app-reference.txt').write_text(reference)
            draft = generator.generate({'stage': 'generate', 'idea': 'Make a pulse',
                                        'plan': 'Use touch pad 1.'}, 'test', source)
            self.assertEqual(draft['files'], project()['files'])
            self.assertEqual(draft['summary'], result['summary'])
            self.assertEqual(set(draft['filePurposes']), {file['name'] for file in project()['files']})
            body = json.loads(post.call_args.args[0].data)
            self.assertIn('Use touch pad 1.', body['messages'][1]['content'])
            for name in ('toern_app_api.h', 'toern_app_controller.h', 'toern_app_generation.h',
                         'toern_app_performance.h', 'core/data-model.md', 'apps/build-an-app.md'):
                self.assertIn(name, body['messages'][0]['content'])

    def test_plan_pass_returns_plan_only_and_generation_requires_review(self):
        reply = {'choices': [{'finish_reason': 'stop', 'message': {'content': '{"plan":"Use touch pad 2."}'}}]}
        with tempfile.TemporaryDirectory() as folder, patch.dict('os.environ', TOERN_APP_AI_KEY='test'), \
                patch.object(generator.request, 'urlopen', return_value=io.BytesIO(json.dumps(reply).encode())):
            source = Path(folder)
            (source/'app-reference.txt').write_text('reference')
            self.assertEqual(generator.generate({'stage':'plan','idea':'Play a pulse'}, 'plan-test', source),
                             {'plan':'Use touch pad 2.'})
            with self.assertRaises(ValueError):
                generator.generate({'stage':'generate','idea':'Play a pulse'}, 'plan-test', source)

    def test_rejects_invalid_package(self):
        for name in ('../app.cpp', 'platformio.ini', 'firmware.hex', 'APP.CPP', 'toern.ino'):
            with self.subTest(name=name):
                result = project()
                result['files'].append({'name': name, 'content': 'x'})
                with self.assertRaises(ValueError):
                    generator.validate_project(result, ROOT/'platformio/apps')
