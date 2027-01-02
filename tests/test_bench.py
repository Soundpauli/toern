"""Signal, protocol and orchestration regression tests without claiming hardware results."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import wave

import numpy as np

from device import load_test_pattern, profile_settings
from measure import AudioCheck, BAR, BLOCK, Clock, Evidence, RATE, PP_RATE
from runner import Run, check_pilot, pulse_fixture
from bench_server import selection


class BenchTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)
        self.sub = dict(events=[])
        self.evidence = Evidence(self.folder, self.sub)

    def test_patterns_both_widths(self):
        for width in (16,32):
            blob = load_test_pattern(width)
            self.assertEqual(len(blob), 20494)
            channels = blob[:16384:4]
            self.assertEqual(set(channels) - {0}, set(range(1,9)))
            self.assertEqual(sum(bool(ch) for ch in channels), width*15//4)
            self.assertEqual(blob[:width*64], blob[width*64:width*128])
            self.assertFalse(any(channels[width*32:]))
            for step in range(2*width):
                voices = channels[step*16:step*16+16]
                self.assertEqual(1 in voices, step % 4 == 0)
                self.assertEqual(2 in voices, step % 8 == 4)
        self.assertEqual(pulse_fixture()[:1024].count(bytes((1,120,100,1))), 4)
        for mode, clock, analog in [('master',1,0),('slave',0,0),('ppqn',0,1)]:
            config = bytes.fromhex(profile_settings('00'*60,mode))
            self.assertEqual((config[1],config[52],config[53],config[59]),(clock,analog,2,0))

    def test_ppqn_edges_across_callback_boundaries(self):
        clock = Clock.__new__(Clock)
        clock.frames = clock.ticks = clock.host_faults = 0
        data = np.zeros((PP_RATE * 12, 2), dtype=np.float32)
        for start in range(0,len(data),513):
            part = data[start:start+513]
            clock.pulses(part,len(part),None,False)
        self.assertEqual(clock.ticks,96)
        self.assertFalse(data[:,1].any())
        edges = np.flatnonzero(np.diff(data[:,0],prepend=0)>0)
        np.testing.assert_array_equal(edges, np.arange(96)*6000)
        self.assertEqual(int(np.count_nonzero(data[:,0])), 23040)

    def test_pilot_rejects_missing_or_double_beats(self):
        for gap, valid in ((.5,True),(.25,False),(1.,False)):
            data = np.zeros((RATE*6,2),np.float32)
            for i in np.arange(.1,5.9,gap):
                data[int(RATE*i):int(RATE*i)+441]=.5
            if valid:
                self.assertEqual(check_pilot([data])['median_ms'],500)
            else:
                with self.assertRaises(ValueError):
                    check_pilot([data])

    def test_rhythm_and_silence_with_stereo_clip(self):
        audio = AudioCheck()
        rng = np.random.default_rng(42)
        bar = np.zeros((BAR,2),dtype=np.float32)
        for i in range(16):
            start = i*BAR//16
            n = (i+1)*BAR//16 - start
            envelope = np.exp(-np.arange(n)/(500 if i%4 else 1300))
            bar[start:start+n] = .25 * rng.uniform(.7,1.,(n,2)) * envelope[:,None]
        def feed(data):
            for block in np.split(data,len(data)//BLOCK):
                self.evidence.feed(block)
                audio.feed(block,self.evidence,self.evidence.total_frames/RATE)
        for _ in range(5):
            feed(bar)
        self.assertEqual(self.evidence.worst,'PASS')
        feed(np.roll(bar, BAR//2, axis=0))
        self.assertEqual(self.evidence.worst,'PASS')
        feed(np.roll(bar, BAR//16, axis=0))
        self.assertIn('Pattern-Rhythmus oder Taktphase abgewichen', self.sub['counts'])
        feed(np.zeros_like(bar))
        self.assertIn('USB-Kanal mindestens 120 ms stumm',self.sub['counts'])
        self.evidence.flush()
        self.assertEqual(self.evidence.worst,'FAIL')
        with wave.open(str(next(self.folder.glob('*.wav')))) as clip:
            self.assertEqual(clip.getnchannels(),2)
            self.assertGreater(clip.getnframes(),RATE*5)

    def test_required_ports_per_mode(self):
        ports = dict(serial=['board'],input=[dict(id=0)],output=[dict(id=1)],midi_in=['in'],midi_out=[])
        data = dict(modes=['master','ppqn'],serial='board', input=0, output=1,midi_in='in',seconds=5400)
        for seconds in (30, 1800, 5400, 7200, 10800):
            self.assertEqual(selection(dict(data, seconds=seconds), ports)['seconds'], seconds)
        data.pop('midi_in')
        ports['midi_in'] = []
        self.assertIsNone(selection(data,ports)['midi_in'])
        with patch('measure.rtmidi.MidiIn') as midi_in:
            clock = Clock('master',data)
            clock.start()
            clock.close()
            midi_in.assert_not_called()
        data['modes'].append('slave')
        with self.assertRaises(ValueError):
            selection(data,ports)

    def test_abort_restores_and_never_passes(self):
        data = dict(modes=['ppqn'],serial='fake',auto_kit=False,input=0)
        run = Run(self.folder, data)
        def snapshot(*_):
            (self.folder/'restore-pending').touch()
            run.cancel.set()
        with patch('runner.Capture') as capture, patch.object(run.device, 'snapshot', side_effect=snapshot), \
             patch.object(run.device, 'restore') as restore:
            capture.return_value.queue.get.return_value = (np.zeros((BLOCK,2)), '', 0., 0.)
            capture.return_value.name = 'USB'
            run.execute()
            restore.assert_called_once()
        self.assertEqual(json.loads((self.folder/'report.json').read_text())['status'],'REVIEW')

    def test_all_measurement_paths_with_virtual_hardware(self):
        from contextlib import nullcontext
        from types import SimpleNamespace
        from unittest.mock import Mock
        import runner
        for mode in ('master','slave','ppqn'):
            with self.subTest(mode=mode):
                timer = SimpleNamespace(now=100.)
                started = []
                clock = Mock(starts=1,stops=0,host_faults=0,long_gaps=0,max_gap_ms=20,error='')
                # Generate repeated per-step envelope with an accent once per bar.
                step = np.arange(BAR//16)
                reference = np.concatenate([(.2 if i%4 else .6)*np.exp(-step/1200) for i in range(16)])
                pilot = np.zeros(RATE*12)
                for onset in np.arange(.1,11.9,.5):
                    i=int(onset*RATE)
                    pilot[i:i+441]=.5
                index = [0]
                def block(timeout):
                    offset = index[0]
                    source = pilot if stage[0] else reference
                    data = np.take(source,np.arange(offset,offset+BLOCK),mode='wrap')
                    index[0] += BLOCK
                    timer.now += BLOCK/RATE
                    clock.ticks = int(timer.now*(8 if mode=='ppqn' else 48))
                    return np.repeat(data[:,None],2,axis=1).astype('float32'),'',timer.now,timer.now
                capture = SimpleNamespace(stream=nullcontext(),lost=0,queue=SimpleNamespace(empty=lambda:True,get=block))
                port=Mock()
                port.get_state.return_value={'playing':True}
                port.request.return_value=dict(playing=True,loop_stalls=0,i2c_errors=0,cpu_bp=5000,ch11_active=[1,1,1],
                                         midi={'rx_overruns':0,'realtime_rejected':0})
                folder=self.folder/mode
                folder.mkdir()
                run=Run(folder,dict(serial='fake',seconds=30,input=1))
                run.device.width=16
                run.capture=capture
                run.device.remote=port
                run.device.panel=Mock()
                def start():
                    started.append(True)
                    clock.ticks=int(timer.now*(8 if mode=='ppqn' else 48))
                    port.get_state.side_effect=lambda: dict(playing=True,cursor=dict(page=1+int(timer.now/2)%2))
                clock.start.side_effect=start
                def stop(remote,cmd):
                    self.assertEqual(cmd,'STOP')
                    port.get_state.side_effect=None
                    port.get_state.return_value={'playing':False}
                run.cancel=Mock()
                run.cancel.wait.return_value=False
                run.cancel.is_set.return_value=False
                sub=dict(mode=mode,status='RUNNING',events=[])
                run.report['profiles']=[sub]
                with patch.object(runner,'Capture',return_value=capture),patch.object(runner,'Clock',return_value=clock), \
                     patch.object(runner,'config',side_effect=stop),patch.object(runner.time,'monotonic',side_effect=lambda:timer.now):
                    stage=[True]
                    run.measure(mode,folder,sub,True)
                    stage[0]=False
                    index[0]=0
                    run.measure(mode,folder,sub,False)
                self.assertEqual(sub['status'],'PASS',sub['events'])
                self.assertEqual(len(started),2)
                self.assertEqual(clock.close.call_count,2)
                self.assertEqual(sub['seconds'],30)
                self.assertTrue((folder/'last'/'metrics.jsonl').is_file())

    def test_browser_can_seek_stereo_fault_clip(self):
        import http.client
        import threading
        import bench_server
        run_id = '20270101-120000-abcdef'
        stage = self.folder/run_id/'ppqn'/'last'
        stage.mkdir(parents=True)
        evidence = Evidence(stage, self.sub)
        evidence.feed(np.ones((BLOCK,2),dtype=np.float32)*.1)
        evidence.event('REVIEW','Mac-Aufnahmelücke',.02)
        self.assertFalse(self.sub['events'][0]['ready'])
        evidence.flush()
        self.assertTrue(self.sub['events'][0]['ready'])
        with patch.object(bench_server,'RESULTS',self.folder):
            server = bench_server.ThreadingHTTPServer(('127.0.0.1',0),bench_server.Handler)
            thread = threading.Thread(target=server.serve_forever)
            thread.start()
            try:
                http = http.client.HTTPConnection('127.0.0.1',server.server_port)
                url=f'/results/{run_id}/ppqn/'+self.sub['events'][0]['clip']
                http.request('GET',url,headers={'Range':'bytes=0-11'})
                response=http.getresponse()
                self.assertEqual(response.status,206)
                self.assertEqual(response.read()[8:],b'WAVE')
                http.close()
            finally:
                server.shutdown()
                thread.join()
                server.server_close()
