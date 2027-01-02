import json
from contextlib import ExitStack
import queue
import os
import subprocess
import sys
import threading
import time
import zlib

import numpy as np
from scipy import signal

from device import FX, Instrument, config, load_test_pattern, put_pattern, save_json
from timing import BPM, QUARTER, Intervals
from measure import AudioCheck, BLOCK, Capture, Clock, Evidence, RATE

MODES = ('master', 'slave', 'ppqn')


class Interrupted(Exception):
    pass


def pulse_fixture():
    image = bytearray(load_test_pattern(16))
    image[:16384] = bytes((0, 0, 100, 1)) * 4096
    image[16398:] = b'\xff' * 4096
    for step in range(0, 32, 4):
        i = (step * 16 + 1) * 4
        image[i:i+4] = bytes((1, 120, 100, 1))
    return image


def check_pilot(blocks):
    # Find repeated leading transients on KIT 1 voice 1; reject half/double rate.
    audio = np.concatenate(blocks)
    energy = np.sqrt(np.mean(audio.reshape(-1, BLOCK//2, 2)**2, axis=(1, 2)))
    novelty = np.maximum(0, np.diff(energy))
    peaks, _ = signal.find_peaks(novelty, height=max(.0004, novelty.max() * .28), distance=15)
    gaps = np.diff(peaks) * .01
    if len(gaps) < 6 or np.mean(np.abs(gaps - QUARTER) <= .035) < .9:
        raise ValueError(f'Pegel-/Clocktest: Viertelanschläge bei 500 ms fehlen ({len(gaps)} Intervalle).')
    # Refine each coarse attack in the original sample data using 1-ms energy bins.
    edges = np.round(np.arange(int(len(audio)*1000/RATE)+1)*RATE/1000).astype(int)
    power = np.mean(audio*audio, axis=1)
    fine = np.sqrt(np.add.reduceat(power,edges[:-1])/np.diff(edges))
    attack = np.diff(fine)
    times = []
    for peak in peaks:
        lo = max(0, int(peak)*10-10)
        hi = min(len(attack), int(peak)*10+20)
        times.append((lo + int(np.argmax(attack[lo:hi])))*.001)
    intervals = Intervals(1)
    for gap in np.diff(times):
        intervals.add(gap)
    return dict(beats=len(peaks), median_ms=round(float(np.median(gaps))*1000, 1),
                timing=intervals.summary())


def diagnostics(data):
    midi = data['midi']
    result = {'MIDI-RX-Overrun': midi['rx_overruns'], 'MIDI-Realtime verworfen': midi['realtime_rejected']}
    if 'loop_stalls' in data:
        result.update({'Loop-Stall': data['loop_stalls'], 'I²C-Fehler': data['i2c_errors']})
    usb = data.get('usb_tx')
    if usb:
        for name in ('underruns', 'overruns', 'discarded_frames'):
            result['USB-TX ' + name] = usb[name]
    return result


class Run:
    def __init__(self, path, selection):
        self.path = path
        self.selection = selection
        self.device = Instrument(selection['serial'], path)
        self.cancel = threading.Event()
        self.ready = threading.Event()
        self.capture = None
        self.report = dict(id=path.name, status='RUNNING', phase='Sicherung', profiles=[],
                           selection=selection, created=time.time(),
                           workload=dict(kit=1, bpm=BPM, pages=[1,2], voices=list(range(1,9)), fx=FX),
                           limits=dict(min_bar_correlation=.65, max_bar_shift_ms=25,
                                       silent_ms=120, max_midi_gap_ms=32, clock_tolerance_percent=.25))
        self.publish()

    def publish(self):
        save_json(self.path/'report.json', self.report)

    def phase(self, message):
        self.report['phase'] = message
        self.publish()
        if self.cancel.is_set():
            raise Interrupted('Manuell abgebrochen')

    def manual_setup(self):
        self.report.update(control='standard', waiting_setup=True)
        self.phase('Standard-Firmware · KIT 1 und Effekte am Gerät vorbereiten')
        while not self.ready.wait(.25):
            if self.cancel.is_set():
                raise Interrupted('Manuell abgebrochen')
        self.report['waiting_setup'] = False
        self.phase('Einstellungen und Pattern sichern')

    def execute(self):
        streams = ExitStack()
        awake = None
        try:
            if sys.platform == 'darwin':
                awake = subprocess.Popen(['/usr/bin/caffeinate', '-i', '-w', str(os.getpid())])
            self.phase('USB-Stereo-Eingang prüfen')
            self.capture = Capture(self.selection['input'])
            streams.enter_context(self.capture.stream)
            try:
                block, _, _, _ = self.capture.queue.get(timeout=3)
            except queue.Empty:
                raise ValueError('USB-Audio geöffnet, aber keine Eingangsdaten empfangen.')
            self.report['audio_input'] = dict(name=self.capture.name, rate=RATE, channels=block.shape[1])
            self.report['firmware'] = self.device.snapshot(self.selection['auto_kit'], self.manual_setup)
            self.phase('Zweiseitiges Lastpattern vorbereiten')
            width = self.device.width
            fixture = load_test_pattern(width)
            self.report['workload'].update(steps_per_page=width, steps=2*width, triggers=sum(bool(ch) for ch in fixture[:16384:4]),
                                           pattern_crc=f'{zlib.crc32(fixture):08X}')
            if self.selection['auto_kit'] and not self.device.manual:
                self.phase('Gesichertes KIT 1 von SD laden')
                self.device.load_kit(1)
            for mode in self.selection['modes']:
                sub = dict(mode=mode, status='RUNNING', seconds=0, events=[])
                self.report['profiles'].append(sub)
                folder = self.path/mode
                folder.mkdir()
                self.phase('Clock, Pattern und Effekte einstellen')
                self.device.prepare(mode)
                put_pattern(self.device.remote, pulse_fixture())
                self.phase('Vorabcheck mit einzelnen Viertelanschlägen')
                self.measure(mode, folder, sub, pilot=True)
                put_pattern(self.device.remote, fixture)
                self.phase('Dichtes Lastpattern messen')
                self.measure(mode, folder, sub, pilot=False)
            states = [p['status'] for p in self.report['profiles']]
            self.report['status'] = 'FAIL' if 'FAIL' in states else ('REVIEW' if 'REVIEW' in states else 'PASS')
        except Exception as exc:
            self.report.update(status='REVIEW', error=str(exc))
            if self.report['profiles']:
                current = self.report['profiles'][-1]
                current['status'] = 'FAIL' if any(e['level']=='FAIL' for e in current['events']) else 'REVIEW'
            if any(p['status']=='FAIL' for p in self.report['profiles']):
                self.report['status'] = 'FAIL'
        finally:
            self.report['waiting_setup'] = False
            self.report['phase'] = 'Wiederherstellung'
            self.publish()
            try:
                if (self.path/'restore-pending').exists():
                    self.device.restore()
            except Exception as exc:
                self.report['restore_error'] = str(exc)
                if self.report['status'] == 'PASS':
                    self.report['status'] = 'REVIEW'
            finally:
                streams.close()
                if awake:
                    awake.terminate()
                    awake.wait()
                self.device.remote.disconnect()
                self.report.update(phase='Beendet', finished=time.time())
                self.publish()

    def measure(self, mode, folder, sub, pilot):
        label = 'pilot' if pilot else 'last'
        stage = folder/label
        stage.mkdir()
        evidence = Evidence(stage, sub)
        observes_pulses = mode != 'master' or bool(self.selection.get('midi_in'))
        sub['clock_measurement'] = 'usb_audio_only' if not observes_pulses else mode
        audio = AudioCheck(2 * self.device.width // 16 if not pilot else 1)
        duration = 6 if pilot else self.selection['seconds']
        blocks = []
        remote = self.device.remote
        try:
            with ExitStack() as stack:
                log = stack.enter_context((stage/'metrics.jsonl').open('w', buffering=1))
                capture = self.capture
                clock = Clock(mode, self.selection)
                stack.callback(clock.close)
                transport_log = sub.setdefault('transport', {}).setdefault(label, {})
                def stop_transport():
                    transport_log['stop_request'] = time.time()
                    config(remote, 'STOP')
                    if remote.get_state()['playing']:
                        raise ValueError('STOP am Gerät nicht bestätigt')
                    transport_log['stop_confirmed'] = time.time()
                stack.callback(stop_transport)
                transport_log['start_request'] = time.time()
                manual_play = self.device.manual and mode != 'slave'
                if manual_play:
                    stage_name = 'Vorabcheck' if pilot else 'Lastpattern'
                    self.phase(f'{stage_name} bereit · jetzt PLAY am TŒRN drücken')
                elif mode != 'slave':
                    self.device.panel.press('touch', 1)
                clock.start()
                transport = time.monotonic()
                while not remote.get_state()['playing']:
                    if manual_play:
                        while not capture.queue.empty():
                            capture.queue.get_nowait()
                    if self.cancel.wait(.05):
                        raise Interrupted('Manuell abgebrochen')
                    if time.monotonic() - transport > (300 if manual_play else 5):
                        raise ValueError('Kein PLAY bestätigt. Clock-Verbindung und Transport prüfen.')
                if manual_play:
                    self.phase('Vorabcheck läuft' if pilot else 'Lastpattern läuft')
                transport_log['play_confirmed'] = time.time()
                if mode == 'master' and observes_pulses and not clock.starts:
                    raise ValueError('MIDI Start fehlt am Mac-Eingang. TRS OUT und Interface prüfen.')
                # Discard capture collected before play and allow effects/USB streams to settle.
                if self.cancel.wait(1 if pilot else 3):
                    raise Interrupted('Manuell abgebrochen')
                previous = diagnostics(self.device.performance())
                # A multiprocessing feeder can still hold old blocks when empty()
                # returns true. Synchronize to a callback after the warm-up.
                boundary = time.monotonic()
                while True:
                    _, _, last_adc, received = capture.queue.get(timeout=1)
                    if received >= boundary:
                        break
                external_master = mode == 'master' and observes_pulses
                midi_timing = Intervals(1/24)
                skip_first = True
                if external_master:
                    clock.midi_intervals.clear()
                start = time.monotonic()
                tick_base = clock.ticks
                base_faults = clock.host_faults
                base_gaps = clock.long_gaps
                baseline_lost = capture.lost
                next_poll = start + 1
                previous_ticks = 0
                previous_poll = start
                cpu_samples = []
                previous_page = None
                last_change = start
                if not pilot:
                    sub['started'] = time.time()
                while True:
                    if self.cancel.is_set():
                        raise Interrupted('Manuell abgebrochen')
                    try:
                        block, flags, adc, _ = capture.queue.get(timeout=.5)
                    except queue.Empty:
                        raise ValueError('USB-Audio liefert keine Blöcke mehr')
                    now = time.monotonic()
                    elapsed = now - start
                    evidence.feed(block)
                    if flags or capture.lost != baseline_lost or (last_adc is not None and abs(adc-last_adc-BLOCK/RATE) > .010):
                        evidence.event('REVIEW', 'Lücke in der Mac-Audioaufnahme', elapsed, flags)
                        baseline_lost = capture.lost
                        audio.cycle_timing.gap()
                        audio.blocks.clear()
                    last_adc = adc
                    if pilot:
                        blocks.append(block)
                    else:
                        audio.feed(block, evidence, elapsed)
                    if clock.error:
                        raise ValueError(clock.error)
                    if now >= next_poll or elapsed >= duration:
                        ticks = clock.ticks - tick_base
                        poll_at = time.monotonic()
                        perf = self.device.performance()
                        response_ms = round((time.monotonic()-poll_at)*1000, 1)
                        if 'cpu_bp' in perf:
                            cpu_samples.append(perf['cpu_bp']/100)
                        page = None
                        if not pilot and not self.device.manual:
                            page = remote.get_state()['cursor']['page']
                            if page != previous_page:
                                if previous_page is not None:
                                    sub['page_changes'] = sub.get('page_changes', 0) + 1
                                previous_page = page
                                last_change = now
                            if page not in (1, 2) or now - last_change > self.device.width * QUARTER / 4 + 1.5:
                                evidence.event('FAIL', 'Seitenwechsel 1 ↔ 2 ausgeblieben', elapsed, page)
                        current = diagnostics(perf)
                        for name, value in current.items():
                            if value != previous[name]:
                                evidence.event('REVIEW' if name in ('Loop-Stall','I²C-Fehler') else 'FAIL',
                                               name, elapsed, value - previous[name])
                        previous = current
                        if not perf['playing'] or clock.stops:
                            evidence.event('FAIL', 'Unerwarteter Transportstopp', elapsed)
                        if clock.host_faults != base_faults:
                            evidence.event('REVIEW', 'Mac-Clock verspätet oder Ausgangs-Unterlauf', elapsed)
                            base_faults = clock.host_faults
                        if clock.long_gaps != base_gaps:
                            evidence.event('FAIL', 'MIDI-Clock-Lücke über 32 ms am Eingang', elapsed, round(clock.max_gap_ms, 2))
                            base_gaps = clock.long_gaps
                        # Allow normal independent device oscillator drift (0.25%); keep residuals in log.
                        rate = (4 if mode == 'ppqn' else 24) / QUARTER
                        expected = elapsed * rate
                        interval_error = ticks - previous_ticks - (now - previous_poll) * rate
                        previous_ticks, previous_poll = ticks, now
                        if observes_pulses and abs(interval_error) > 3:
                            evidence.event('FAIL', 'Clock-Fortschritt im Messintervall abgewichen', elapsed, round(interval_error, 2))
                        if observes_pulses and abs(ticks - expected) > max(3, expected * .0025):
                            evidence.event('FAIL', 'Clock-Pulszahl außerhalb Toleranz', elapsed, round(ticks-expected, 2))
                        record = dict(page=page, seconds=round(elapsed, 3), ticks=ticks if observes_pulses else None, expected=round(expected, 2) if observes_pulses else None,
                                      cpu_percent=perf['cpu_bp']/100 if 'cpu_bp' in perf else None, max_midi_gap_ms=round(clock.max_gap_ms, 2) if mode == 'master' and observes_pulses else None,
                                      audio_frames=evidence.total_frames, remote_response_ms=response_ms, diagnostics=current,
                                      peak_dbfs=round(float(20*np.log10(max(1.e-9, np.abs(block).max()))), 1),
                                      rhythm_correlation=audio.scores[-1] if audio.scores else None)
                        log.write(json.dumps(record)+'\n')
                        sub['metrics'] = record
                        if not pilot:
                            if external_master:
                                while clock.midi_intervals:
                                    gap = clock.midi_intervals.popleft()
                                    if not skip_first:
                                        midi_timing.add(gap)
                                    skip_first = False
                            sub['timing'] = dict(audio=audio.cycle_timing.stats.summary(),
                                                 audio_restarts=audio.cycle_timing.restarts,
                                                 midi=midi_timing.summary())
                            sub['seconds'] = min(duration, round(elapsed, 2))
                        self.publish()
                        next_poll = now + 1
                    if elapsed >= duration:
                        break
                transport_log['measurement_end'] = time.time()
                if abs(evidence.total_frames / RATE - elapsed) > max(.25, elapsed * .001):
                    evidence.event('REVIEW', 'USB-Audio deckt das Messfenster unvollständig ab', elapsed)
                if pilot:
                    try:
                        sub['pilot'] = check_pilot(blocks)
                    except ValueError as exc:
                        evidence.event('REVIEW', str(exc), elapsed)
                    if evidence.worst != 'PASS':
                        raise ValueError('Vorabcheck fehlgeschlagen. Verkabelung, Pegel und Fehlerclip prüfen.')
                elif audio.bars < 3 or not audio.scores:
                    raise ValueError('Zu wenig auswertbares Pattern-Audio')
                else:
                    if cpu_samples:
                        sub['audio_cpu_percent'] = dict(mean=round(float(np.mean(cpu_samples)), 2), peak=max(cpu_samples))
                    sub['status'] = evidence.worst
        except Interrupted:
            raise
        except Exception as exc:
            evidence.event('REVIEW', str(exc), evidence.total_frames / RATE)
            raise
        finally:
            evidence.flush()
            self.publish()
