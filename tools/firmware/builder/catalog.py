"""Allowlisted build choices shared by the API, manifest and tests."""
import hashlib
import json

APPS = [
    ('AGEN', 'AGENT', 'Temporary evolving arrangements'),
    ('TCHY', 'KITTY', 'Five-pad sample instrument'),
    ('LAUNCHPAD', 'NOVATION', 'Launchpad Mini MK3 USB-host controls'),
    ('MIDIMAP', 'MIDIMAP', 'Configurable USB MIDI controls via map.toern.live'),
    ('SMCMIX', 'SMCMIX', 'M-VAVE SMC-Mixer USB-host controls for voices 1–8'),
    ('REMOTE', 'REMOTE', 'Second TOERN as MAIN / CONTROLLER'),
    ('AUTO', 'AUTOGEN', 'Generate pattern pages'),
    ('BACK', 'MP3-PLAY', 'Stereo WAV file player'),
    ('IMG', 'PAINT', 'Paint on the matrix'),
    ('PONG', 'PONG', 'Bouncing-ball note generator'),
    ('LOOPER', 'LOOPER', 'Four recording voices with clock sync, undo and explicit kit and pattern saves'),
    ('TUNE', 'TUNE', 'Live mic pitch shifting to the notes of a grid voice'),
    ('SCRIBE', 'SCRIBE', 'Transcribe live mic or line notes onto the grid'),
    ('SONG', 'SONG', 'Song arranger'),
    ('4DEMO', 'DEMO-BTN', 'Touch 4 plays CH13 C4'),
]
DEFAULT_APPS = ['AGEN', 'TCHY', 'LAUNCHPAD', 'REMOTE', 'LOOPER']

def normalize(raw):
    if not isinstance(raw, dict):
        raise ValueError('Expected a build configuration')
    expected = {'channel', 'hardware', 'apps', 'usbHost', 'mcp', 'reverb', 'audioBlocks', 'sliders', 'sliderLeds'}
    if set(raw) != expected:
        raise ValueError('Unknown or missing build options')
    c = dict(raw)
    if c['channel'] not in ('default', 'beta') or c['hardware'] not in ('normal', 'modular'):
        raise ValueError('Unknown firmware or hardware version')
    for key in ('usbHost', 'mcp', 'sliders', 'sliderLeds'):
        if type(c[key]) is not bool:
            raise ValueError('Invalid '+key)
    if type(c['reverb']) is not int or c['reverb'] not in (0, 1, 2):
        raise ValueError('Invalid reverb quality')
    if type(c['audioBlocks']) is not int or c['audioBlocks'] not in (64, 96, 128):
        raise ValueError('Invalid audio memory size')
    if not isinstance(c['apps'], list) or any(type(a) is not str or a not in {a[0] for a in APPS} for a in c['apps']):
        raise ValueError('Unknown app')
    c['apps'] = sorted(set(c['apps']))
    if c['channel'] == 'default' and c['apps']:
        raise ValueError('App selection requires beta; default has its original integrated functions')
    for app, name in [('LAUNCHPAD', 'NOVATION'), ('SMCMIX', 'SMCMIX'), ('MIDIMAP', 'MIDIMAP')]:
        if app in c['apps'] and not c['usbHost']:
            raise ValueError(name+' requires USB-HOST')
    if c['sliderLeds'] and (not c['sliders'] or c['hardware'] != 'modular'):
        raise ValueError('Slider LEDs require Modular hardware and sliders')
    return c

def flags(c):
    result = {
        'TOERN_EXT_TOUCH': int(c['hardware'] == 'modular'),
        'TOERN_LAUNCHPAD_HOST': int(c['usbHost'] and (c['channel'] == 'default' or 'LAUNCHPAD' in c['apps'])),
        'TOERN_REMOTE_CONTROL': int(c['mcp']),
        'TOERN_TREEVERB_QUALITY': c['reverb'],
        'TOERN_AUDIO_MEMORY_BLOCKS': c['audioBlocks'],
        'TOERN_NEOSLIDERS': int(c['sliders']),
        'TOERN_NEOSLIDER_LEDS': int(c['sliderLeds']),
    }
    if c['channel'] == 'beta':
        result['TOERN_USB_HOST'] = int(c['usbHost'])
        result.update({'TOERN_APP_'+a[0]: int(a[0] in c['apps']) for a in APPS})
        result['TOERN_APP_FIRE'] = 0
        for project in c.get('customApps', []):
            name = 'TOERN_APP_' + project['slug'].upper()
            if name in result:
                raise ValueError('Custom app folder conflicts with a built-in app flag: ' + project['slug'])
            result[name] = 1
    return result

def key(c, source):
    return hashlib.sha256(json.dumps({'options': c, 'source': source, 'builder': 2 if c.get('customApps') else 1}, sort_keys=True).encode()).hexdigest()

def default_config(channel='default', hardware='normal'):
    return dict(channel=channel, hardware=hardware, apps=DEFAULT_APPS[:] if channel == 'beta' else [],
                usbHost=channel == 'beta', mcp=False, reverb=0, audioBlocks=96,
                sliders=True, sliderLeds=False)
