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
        reply = {'choices': [{'finish_reason': 'stop', 'message': {'content': json.dumps(project())}}]}
        with tempfile.TemporaryDirectory() as folder, patch.dict('os.environ', TOERN_APP_AI_KEY='test'), \
                patch.object(generator.request, 'urlopen', return_value=io.BytesIO(json.dumps(reply).encode())) as post:
            source = Path(folder)
            (source/'app-reference.txt').write_text(reference)
            self.assertEqual(generator.generate({'idea': 'Make a pulse'}, 'test', source), project())
            body = json.loads(post.call_args.args[0].data)
            self.assertEqual(body['messages'][1]['content'], 'Make a pulse')
            for name in ('toern_app_api.h', 'toern_app_controller.h', 'toern_app_generation.h',
                         'toern_app_performance.h', 'core/data-model.md', 'apps/build-an-app.md'):
                self.assertIn(name, body['messages'][0]['content'])

    def test_rejects_invalid_package(self):
        for name in ('../app.cpp', 'platformio.ini', 'firmware.hex', 'APP.CPP', 'toern.ino'):
            with self.subTest(name=name):
                result = project()
                result['files'].append({'name': name, 'content': 'x'})
                with self.assertRaises(ValueError):
                    generator.validate_project(result, ROOT/'platformio/apps')
