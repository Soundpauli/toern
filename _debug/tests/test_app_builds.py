"""Verify app isolation in real linked firmware; build the listed profiles first."""
from pathlib import Path
import argparse,os,subprocess

root=Path(__file__).resolve().parents[2]
core=Path(os.environ.get('PLATFORMIO_CORE_DIR',str(Path.home()/'.platformio')))
nm=core/'packages/toolchain-gccarmnoneeabi-teensy/bin/arm-none-eabi-nm'
apps={'agen':'agenApp','backing':'backingApp','auto':'autoApp','song':'songApp','touchy':'touchyApp','launchpad':'launchpadApp','midimap':'midimapApp','firework':'fireworkApp','img':'imageApp','pong':'pongApp','4demo':'fourDemoApp','remote':'remotePanelApp','looper':'(anonymous namespace)::looperApp','scribe':'toern_scribe::gridEnabled()'}
parser=argparse.ArgumentParser()
parser.add_argument('--build-root',type=Path,default=root/'platformio/.pio/build')
profiles={'teensy41':{'agen','touchy','launchpad','remote','looper','midimap'},'teensy41-base':set()}
for profile in ('teensy41-modulr', 'teensy41-midimap', 'teensy41-modulr-midimap'):
    profiles[profile] = profiles['teensy41']
profiles['teensy41-no-usbhost'] = profiles['teensy41'] - {'launchpad','midimap'}
profiles.update({'teensy41-app-'+app:{app} for app in apps})
parser.add_argument('--profiles',nargs='+',choices=list(profiles),help='Check only these already-built profiles')
args=parser.parse_args()
for profile in args.profiles or profiles:
    expected=profiles[profile]
    elf=args.build_root/profile/'firmware.elf'
    assert elf.exists(),f'Build {profile} first'
    output=subprocess.check_output([str(nm),'-C',str(elf)],text=True)
    symbols={line.split(maxsplit=2)[-1] for line in output.splitlines() if len(line.split(maxsplit=2))==3}
    if profile in ('teensy41','teensy41-modulr'):
        addresses = {fields[2]: int(fields[0],16) for line in output.splitlines()
                     if len(fields := line.split(maxsplit=2)) == 3 and fields[1] in ('T','t')}
        for function in ('paint()', 'unpaint()', 'drawCursor()'):
            assert addresses[function] < 0x80000, (profile,function,'outside ITCM')
            assert all(addr < 0x80000 for name,addr in addresses.items()
                       if name.startswith(function+' [clone')), (profile,function,'clone outside ITCM')
    assert "smcmixApp" not in symbols
    found={app for app,symbol in apps.items() if symbol in symbols}
    assert found==expected,(profile,found,expected)
    if 'agen' not in expected:assert 'agenWork' not in symbols,(profile,'AGEN engine leaked into another build')
    assert 'fireApp' not in symbols and not any('fireFlies' in symbol or 'fireSpawn' in symbol for symbol in symbols),(profile,'Archived FIRE leaked into firmware')
    if 'pong' not in expected:assert not any('pongBall' in symbol or 'pongTail' in symbol for symbol in symbols),(profile,'PONG engine leaked into another build')
    if 'backing' not in expected:assert 'backingTrackAudio' not in symbols,(profile,'BACK player leaked into another build')
    print(f'PASS: {profile} links '+(', '.join(sorted(found)) or 'no optional apps'))
