"""Hardware clocks, continuous stereo capture and bounded fault evidence."""
from collections import deque
import multiprocessing
from contextlib import contextmanager
import queue
import threading
import time
import wave

import numpy as np
import rtmidi
import sounddevice as sd
from scipy import signal
from timing import CycleTiming, QUARTER

RATE = 44100
BLOCK = 882  # 20 ms, exactly four 5-ms windows per block at 44.1 kHz.
BAR = round(RATE * 4 * QUARTER)
PP_RATE = 48000


def pcm_wave(path, blocks):
    with wave.open(str(path), 'wb') as out:
        out.setparams((2, 2, RATE, 0, 'NONE', 'not compressed'))
        for block in blocks:
            out.writeframesraw((np.clip(block, -1, 1) * 32767).astype('<i2').tobytes())


def _capture_audio(index, name, blocks, lost, ready, stop):
    # Initialize Core Audio in a fresh process for each run, including after USB hotplug.
    def receive(data, frames, timing, flags):
        try:
            blocks.put_nowait((data.copy(), str(flags), timing.inputBufferAdcTime, time.monotonic()))
        except queue.Full:
            lost.value += frames

    try:
        devices = sd.query_devices()
        matches = [i for i, d in enumerate(devices) if d['name'] == name and d['max_input_channels'] >= 2]
        if index not in matches:
            if len(matches) != 1:
                raise ValueError(f'Stereo-Eingang {name} erneut auswählen.')
            index = matches[0]
        for attempt in range(2):
            try:
                stream = sd.InputStream(device=index, channels=2, samplerate=RATE, blocksize=BLOCK,
                                        dtype='float32', callback=receive)
                try:
                    stream.start()
                except Exception:
                    stream.close()
                    raise
                break
            except sd.PortAudioError as exc:
                if attempt or -9986 not in exc.args:
                    raise
                time.sleep(.4)
        try:
            ready.send(None)
            stop.wait()
        finally:
            stream.close()
    except Exception as exc:
        ready.send(str(exc))
    finally:
        ready.close()
        blocks.cancel_join_thread()


class Capture:
    def __init__(self, device):
        self.device = device
        self.name = sd.query_devices(device, 'input')['name']
        self.context = multiprocessing.get_context('spawn')
        self.queue = self.context.Queue(maxsize=250)
        self._lost = self.context.Value('Q', 0)

    @property
    def lost(self):
        return self._lost.value

    @property
    @contextmanager
    def stream(self):
        ready, sender = self.context.Pipe(duplex=False)
        stop = self.context.Event()
        child = self.context.Process(target=_capture_audio,
            args=(self.device, self.name, self.queue, self._lost, sender, stop), daemon=True)
        child.start()
        sender.close()
        try:
            if not ready.poll(10):
                raise ValueError(f'{self.name}: Core Audio antwortet beim Start nicht.')
            error = ready.recv()
            if error:
                raise ValueError(f'{self.name} (Stereo, 44,1 kHz): {error}')
            yield
        finally:
            stop.set()
            child.join(2)
            if child.is_alive():
                child.terminate()
                child.join()
            ready.close()
            self.queue.close()


class Clock:
    def __init__(self, mode, selection):
        self.mode = mode
        self.port = None
        self.stream = None
        self.thread = None
        self.stop_event = threading.Event()
        self.ticks = self.starts = self.stops = self.host_faults = 0
        self.long_gaps = 0
        self.max_gap_ms = 0.
        self.midi_intervals = deque()
        self.tick_delta = 0.
        self.last = None
        self.error = ''
        self.frames = 0
        if mode == 'ppqn':
            self.stream = sd.OutputStream(device=selection['output'], channels=2, samplerate=PP_RATE,
                                         dtype='float32', callback=self.pulses)
        elif mode == 'master' and selection.get('midi_in'):
            self.port = rtmidi.MidiIn()
            self.port.ignore_types(sysex=True, timing=False, active_sense=True)
            self.port.set_callback(self.receive)
            self.port.open_port(self.port.get_ports().index(selection['midi_in']))
        elif mode == 'slave':
            self.port = rtmidi.MidiOut()
            self.port.open_port(self.port.get_ports().index(selection['midi_out']))

    def receive(self, event, _):
        message, delta = event
        self.tick_delta += delta
        if message == [0xFA]:
            self.starts += 1
        elif message == [0xFC]:
            self.stops += 1
        elif message == [0xF8]:
            if self.ticks:
                self.midi_intervals.append(self.tick_delta)
            self.tick_delta = 0.
            if self.last == 0xF8:
                self.max_gap_ms = max(self.max_gap_ms, delta * 1000)
                self.long_gaps += int(delta > .032)
            self.ticks += 1
        self.last = message[0]

    def pulses(self, out, frames, timing, flags):
        if flags:
            self.host_faults += 1
        period = round(PP_RATE * QUARTER / 4)
        phase = (np.arange(frames) + self.frames) % period
        out[:, 0] = (phase < 240) * .95
        out[:, 1] = 0
        self.ticks += int(np.count_nonzero(phase == 0))
        self.frames += frames

    def send(self):
        try:
            self.port.send_message([0xFA])
            target = time.monotonic()
            while not self.stop_event.is_set():
                now = time.monotonic()
                late = now - target
                if late > .010:
                    self.host_faults += 1
                    target = now  # Don't replay stale clocks in a burst.
                self.port.send_message([0xF8])
                self.ticks += 1
                target += QUARTER / 24
                self.stop_event.wait(max(0, target - time.monotonic()))
        except Exception as exc:
            self.error = str(exc)

    def start(self):
        if self.stream:
            self.stream.start()
        elif self.mode == 'slave':
            self.thread = threading.Thread(target=self.send, daemon=True)
            self.thread.start()

    def close(self):
        self.stop_event.set()
        try:
            if self.thread:
                self.thread.join()
                self.port.send_message([0xFC])
        finally:
            if self.stream:
                self.stream.close()
            if self.port:
                self.port.close_port()


class Evidence:
    def __init__(self, folder, report):
        self.folder = folder
        self.report = report
        self.history = deque(maxlen=250)
        self.pending = None
        self.remaining = 0
        self.last = {}
        self.total_frames = 0
        self.worst = 'PASS'

    def feed(self, block):
        self.total_frames += len(block)
        self.history.append(block)
        if self.pending is not None:
            self.pending.append(block)
            self.remaining -= len(block)
            if self.remaining <= 0:
                self.flush()

    def flush(self):
        if self.pending:
            output = self.folder/self.filename
            tmp = output.with_suffix('.tmp')
            pcm_wave(tmp, self.pending)
            tmp.replace(output)
            for item in self.report['events']:
                if item.get('clip') == self.folder.name + '/' + self.filename:
                    item['ready'] = True
        self.pending = None

    def event(self, level, reason, seconds, value=None):
        self.worst = 'FAIL' if 'FAIL' in (self.worst, level) else 'REVIEW'
        counts = self.report.setdefault('counts', {})
        counts[reason] = counts.get(reason, 0) + 1
        if seconds - self.last.get(reason, -100) < 10:
            return
        self.last[reason] = seconds
        item = dict(stage=self.folder.name, seconds=round(seconds, 3), level=level, reason=reason, value=value)
        events = self.report['events']
        if self.pending is None and self.history and len(events) < 120:
            self.filename = f'clip-{len(events)+1:04}.wav'
            self.pending = list(self.history)
            self.remaining = 5 * RATE
        if self.pending is not None:
            item['clip'] = self.folder.name + '/' + self.filename
            item['ready'] = False
        events.append(item)


class AudioCheck:
    def __init__(self, cycle_bars=1):
        self.blocks = []
        self.cycle_timing = CycleTiming(cycle_bars)
        self.references = [None] * cycle_bars
        self.phases = [0] * cycle_bars
        self.bars = 0
        self.quiet = 0
        self.scores = []

    def feed(self, block, evidence, seconds):
        peak = np.max(np.abs(block), axis=0)
        self.quiet = self.quiet + 1 if min(peak) < .0003 else 0
        if self.quiet == 6:
            evidence.event('FAIL', 'USB-Kanal mindestens 120 ms stumm', seconds, peak.tolist())
        if np.mean(np.abs(block) >= .9999) > .01:
            evidence.event('FAIL', 'Digitales Clipping über 1 % im Audioblock', seconds)
        self.blocks.append(block)
        if len(self.blocks) * BLOCK < BAR:
            return
        bar = np.concatenate(self.blocks)
        self.blocks.clear()
        self.cycle_timing.feed(bar)
        # 5-ms energy bins across the bar. Circular alignment permits independent DAC/ADC clocks.
        bin_count = round(4 * QUARTER / .005)
        bins = np.linspace(0, BAR, bin_count + 1, dtype=int)
        power = np.mean(bar * bar, axis=1)
        env = np.log1p(10000 * np.add.reduceat(power, bins[:-1]) / np.diff(bins))
        env -= env.mean()
        norm = np.linalg.norm(env)
        slot = self.bars % len(self.references)
        self.bars += 1
        if norm < 1:
            evidence.event('FAIL', 'Kein messbarer Rhythmus im USB-Audio', seconds)
            return
        env /= norm
        if self.references[slot] is None:
            self.references[slot] = env
            return
        corr = signal.correlate(np.tile(env, 2), self.references[slot], mode='valid', method='fft')[:-1]
        phase = int(np.argmax(corr))
        # Prefer the nearby equivalent match for patterns with repeated quarter notes.
        near = (self.phases[slot] + np.arange(-8, 9)) % len(env)
        best = int(near[np.argmax(corr[near])])
        if corr[best] >= corr[phase] - .025:
            phase = best
        # Boom and backbeat repeat every two quarters.
        half_bar = bin_count // 2
        shift = (phase - self.phases[slot] + half_bar//2) % half_bar - half_bar//2
        self.phases[slot] = phase
        score = float(corr[phase])
        self.scores.append(round(score, 3))
        if score < .65:
            evidence.event('REVIEW', 'Sample-Hüllkurve schwach vergleichbar', seconds, round(score, 3))
        elif abs(shift) > 5:
            evidence.event('FAIL', 'Pattern-Rhythmus oder Taktphase abgewichen', seconds,
                           dict(correlation=round(score, 3), shift_ms=shift * 5))
