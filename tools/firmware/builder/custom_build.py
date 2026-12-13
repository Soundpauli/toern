"""Run user app builds with private writable dependencies, source tree and network."""
from pathlib import Path


def write_apps(apps, projects):
    # The Arduino core calls setup() after C++ initialization. Referencing each
    # descriptor from that hook makes a missing registration a link failure.
    launcher = ['#include "toern_app_api.h"', 'extern "C" void __real_setup();']
    calls = []
    for project in projects:
        slug = project['slug']
        getter = 'toern_selected_' + slug
        folder = apps/slug
        folder.mkdir(parents=True)
        for file in project['files']:
            source = file['content']
            if file['name'] == 'app.cpp':
                source = ('#include "toern_app_api.h"\n#undef TOERN_REGISTER_APP\n'
                          f'#define TOERN_REGISTER_APP(app) extern "C" ToernApp& {getter}() {{ return app; }}\n'
                          + source)
            (folder/file['name']).write_text(source)
        launcher.append(f'extern "C" ToernApp& {getter}();')
        calls.append(f'    addSelected({getter}());')
    launcher.extend(['static void addSelected(ToernApp& app) {',
                     '    app.flags |= APP_FLAG_SHOW_IN_APPS_MENU;',
                     '    app.menuOrder = -32768;',
                     '    toernRegisterApp(&app);', '}',
                     'extern "C" void __wrap_setup() {', *calls, '    __real_setup();', '}'])
    folder = apps/'_selected'
    folder.mkdir()
    (folder/'launcher.cpp').write_text('\n'.join(launcher) + '\n')


def command(source, prepared, core, apps, output, pio):
    # Only the single fresh result file is writable outside the namespace.
    args = ['/usr/bin/bwrap', '--unshare-all', '--unshare-user', '--disable-userns', '--die-with-parent',
            '--clearenv', '--setenv', 'PATH', '/usr/bin:/bin', '--setenv', 'HOME', '/tmp',
            '--setenv', 'PLATFORMIO_CORE_DIR', '/tmp/core', '--setenv', 'PLATFORMIO_SETTING_ENABLE_TELEMETRY', 'no',
            '--ro-bind', '/usr', '/usr', '--symlink', 'usr/bin', '/bin',
            '--symlink', 'usr/lib', '/lib', '--symlink', 'usr/lib64', '/lib64',
            '--dev', '/dev', '--proc', '/proc', '--size', str(1024**3), '--tmpfs', '/tmp']
    venv = Path(pio).parent.parent
    for host, guest in [(venv, venv), (source, '/inputs/project'), (prepared/'platformio.ini', '/inputs/config'),
                        (prepared/'.pio/libdeps', '/inputs/libdeps'), (core/'platforms', '/inputs/platforms'),
                        (core/'packages', '/inputs/packages'), (apps, '/inputs/apps')]:
        args.extend(['--ro-bind', str(host), str(guest)])
    args.extend(['--bind', str(output), '/result.hex', '--chdir', '/tmp', '--',
                 '/usr/bin/prlimit', '--fsize=67108864', '--', '/bin/sh', '-ec', '''
mkdir -p core project/.pio
cp -R /inputs/platforms /inputs/packages core/
cp -R /inputs/project/. project/
cp /inputs/config project/platformio.ini
cp -R /inputs/libdeps project/.pio/
cp -R /inputs/apps/. project/apps/
"$1" run -d /tmp/project -e custom -j 2
# Prove the startup hook survived section garbage collection in the linked image.
core/packages/toolchain-gccarmnoneeabi-teensy/bin/arm-none-eabi-nm project/.pio/build/custom/firmware.elf | grep -q ' T __wrap_setup$'
cp project/.pio/build/custom/firmware.hex /result.hex
''', 'custom-app-build', pio])
    return args
