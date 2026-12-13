import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import catalog
from custom_build import write_apps


class SelectedAppTests(unittest.TestCase):
    def test_flag_is_active_and_builtins_cannot_be_overridden(self):
        config = catalog.default_config('beta')
        config['customApps'] = [{'slug': 'matze'}]
        self.assertEqual(catalog.flags(config)['TOERN_APP_MATZE'], 1)
        config['customApps'] = [{'slug': 'tchy'}]
        with self.assertRaises(ValueError):
            catalog.flags(config)

    @unittest.skipUnless(shutil.which('c++'), 'requires a C++ compiler')
    def test_linked_selection_is_registered_before_setup(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/'toern_app_api.h').write_text('''#pragma once
struct ToernApp { unsigned flags; short menuOrder; };
constexpr unsigned APP_FLAG_SHOW_IN_APPS_MENU = 64;
bool toernRegisterApp(ToernApp*);
''')
            (root/'main.cpp').write_text('''#include "toern_app_api.h"
#include <assert.h>
ToernApp* registered;
bool toernRegisterApp(ToernApp* app) {assert(!registered); registered=app; return true;}
extern "C" void __real_setup() {
    assert(registered && registered->flags == (64|2) && registered->menuOrder < 0);
}
extern "C" void __wrap_setup();
int main() {__wrap_setup();}
''')
            project = {'slug':'matze', 'files':[
                {'name':'app.cpp', 'content':'#include "toern_app_matze.ino"'},
                {'name':'toern_app_matze.ino', 'content':'''#if TOERN_APP_MATZE
#include "toern_app_api.h"
static ToernApp matze = {2, 0};
TOERN_REGISTER_APP(matze);
#endif
'''}]}
            write_apps(root/'apps',[project])
            exe = root/'launcher'
            command = ['c++','-std=c++14','-I',root,root/'main.cpp',*sorted((root/'apps').rglob('*.cpp')),'-o',exe]
            subprocess.run([*command,'-DTOERN_APP_MATZE=1'],check=True)
            subprocess.run([exe],check=True)
            self.assertNotEqual(subprocess.run(command,capture_output=True).returncode,0)
