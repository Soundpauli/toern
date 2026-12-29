import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import catalog
import server

class ConfigTests(unittest.TestCase):
    def test_explicit_choices_and_cache_identity(self):
        c=catalog.default_config('beta')
        a=catalog.normalize(c)
        c['apps']=list(reversed(c['apps']))+['AGEN']
        self.assertEqual(catalog.key(a,'snapshot'),catalog.key(catalog.normalize(c),'snapshot'))
        self.assertNotEqual(catalog.key(a,'snapshot'),catalog.key(a,'other snapshot'))
        f=catalog.flags(a)
        self.assertEqual(f['TOERN_APP_SONG'],0)
        self.assertEqual(f['TOERN_APP_REMOTE'],1)
        self.assertEqual(f['TOERN_APP_FIRE'],0)
        self.assertEqual(f['TOERN_EXT_TOUCH'],0)
    def test_reject_arbitrary_flags_and_impossible_choices(self):
        for update in ({'shell':'touch /tmp/pwned'}, {'reverb':True}, {'mcp':'false'}, {'apps':['AGEN;whoami']}, {'hardware':'../../etc'}, {'audioBlocks':1000000}, {'sliderLeds':True}, {'usbHost':False}):
            c=catalog.default_config('beta');c.update(update)
            with self.assertRaises(ValueError,msg=str(update)):
                catalog.normalize(c)
        c=catalog.default_config();c['apps']=['PONG']
        with self.assertRaises(ValueError):catalog.normalize(c)
    def test_midimap_replaces_smcmix(self):
        c = catalog.default_config('beta')
        self.assertIn('MIDIMAP', c['apps'])
        self.assertNotIn('SMCMIX', [item[0] for item in catalog.APPS])
        with self.assertRaises(ValueError):
            catalog.normalize(dict(c, apps=['MIDIMAP'], usbHost=False))

    def test_all_apps_are_selectable_with_flags(self):
        c=catalog.default_config('beta','modular');c.update(apps=[a[0] for a in catalog.APPS],sliders=True,sliderLeds=True,mcp=True,reverb=2,audioBlocks=128)
        f=catalog.flags(catalog.normalize(c))
        self.assertTrue(all(f['TOERN_APP_'+a[0]]==1 for a in catalog.APPS))
        self.assertEqual(f['TOERN_NEOSLIDER_LEDS'],1)
    def test_default_keeps_pinned_integrated_code(self):
        f=catalog.flags(catalog.normalize(catalog.default_config()))
        self.assertFalse(any(k.startswith('TOERN_APP_') for k in f))

class BuildTests(unittest.TestCase):
    def test_compile_success_and_memory_failure_are_never_confused(self):
        with tempfile.TemporaryDirectory() as t:
            temp=Path(t);source=temp/'source';state=temp/'state'
            folder=source/'beta/platformio';folder.mkdir(parents=True)
            (folder/'platformio.ini').write_text('[env:teensy41]\nplatform = platformio/teensy@6.0.0\nbuild_flags =\n -D TOERN_LAUNCHPAD_HOST=1\n -D TOERN_REMOTE_CONTROL=0\n -D USB_MIDI_AUDIO_SERIAL\n')
            pio=temp/'pio';pio.write_text('#!/usr/bin/env python3\nimport sys,pathlib\np=pathlib.Path(sys.argv[sys.argv.index("-d")+1])/".pio/build/custom/firmware.hex"\np.parent.mkdir(parents=True,exist_ok=True)\np.write_text(":00000001FF\\n")\nprint("RAM1: free for local variables: 28416")\n');pio.chmod(0o755)
            with patch.object(server,'SOURCE',source),patch.object(server,'STATE',state),patch.object(server,'PIO',str(pio)),patch.object(server,'MANIFEST',{'channels':{'beta':{'source':'abcdef'}}}):
                c=catalog.normalize(catalog.default_config('beta'))
                job=dict(id='a'*64,config=c,status='queued')
                server.compile_job(job)
                self.assertEqual(job['status'],'ready');self.assertEqual(len(job['sha256']),64)
                self.assertIn('28416',job['memory'])
                original_hash=job['sha256']
                # A subsequent link failure leaves a previous HEX in the shared workspace.
                # It must never be published as the new requested combination.
                pio.write_text('#!/usr/bin/env python3\nimport sys\nprint("RAM1 overflow")\nsys.exit(1)\n');pio.chmod(0o755)
                failed=dict(id='b'*64,config=c,status='queued')
                server.compile_job(failed)
                self.assertEqual(failed['status'],'failed')
                self.assertNotIn('sha256',failed)
                self.assertFalse((state/'jobs'/failed['id']/'firmware.hex').exists())
                self.assertEqual(job['sha256'],original_hash)
                ini=(state/'work/beta-abcdef/platformio.ini').read_text()
                self.assertIn('TOERN_APP_SONG=0',ini)

if __name__=='__main__':unittest.main()
