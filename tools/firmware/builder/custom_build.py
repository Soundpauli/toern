"""Run user app builds with private writable dependencies, source tree and network."""
from pathlib import Path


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
cp project/.pio/build/custom/firmware.hex /result.hex
''', 'custom-app-build', pio])
    return args
