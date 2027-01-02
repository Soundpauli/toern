"""Interval statistics and repeat timing of the two-page audio fixture."""
import math

import numpy as np


BPM = 120
QUARTER = 60 / BPM


class Intervals:
    def __init__(self, beats):
        self.beats = beats
        self.target = QUARTER * beats
        self.count = self.within = 0
        self.mean = self.m2 = self.max_error = 0.

    def add(self, seconds):
        if seconds <= 0 or not math.isfinite(seconds):
            return
        self.count += 1
        change = seconds - self.mean
        self.mean += change / self.count
        self.m2 += change * (seconds - self.mean)
        error = abs(seconds - self.target)
        self.max_error = max(self.max_error, error)
        self.within += int(error <= .01*self.target)

    def summary(self):
        if not self.count:
            return None
        bpm = 60*self.beats / self.mean
        jitter = math.sqrt(max(0., self.m2/self.count))
        return dict(n=self.count, beats=self.beats, mean_ms=self.mean*1000,
                    bpm=bpm, bpm_error_pct=(bpm/BPM-1)*100,
                    jitter_ms=jitter*1000 if self.count > 1 else None,
                    jitter_pct=100*jitter/self.mean if self.count > 1 else None,
                    within_pct=100*self.within/self.count,
                    max_error_ms=1000*self.max_error,
                    drift_ms=1000*self.count*(self.mean-self.target))


class CycleTiming:
    """Locate the same audio passage once per loop, to one 42-sample bin."""
    hz = 1050  # 44.1 kHz / 42

    def __init__(self, bars):
        self.stats = Intervals(4*bars)
        self.period = round(self.stats.target*self.hz)
        self.restarts = 0
        self.reset()

    def reset(self):
        self.template = None
        self.buffer = np.empty(0)
        self.base = 0
        self.last = 0

    def gap(self):
        self.restarts += 1
        self.reset()

    def feed(self, bar):
        envelope = np.log1p(10000*np.mean(bar.reshape(-1,42,2)**2, axis=(1,2)))
        self.buffer = np.concatenate((self.buffer, envelope))
        length = round(self.hz * QUARTER)  # one quarter of material as a matching signature
        if self.template is None:
            template = self.buffer[:length]
            template = template - template.mean()
            norm = np.linalg.norm(template)
            if norm < 1:
                self.gap()
                return
            self.template = template / norm
        predicted = self.last + self.period
        radius = 52  # < half the distance between two sixteenths
        begin = predicted-radius
        end = predicted+radius+length
        if self.base+len(self.buffer) < end:
            return
        window = self.buffer[begin-self.base:end-self.base]
        candidates = np.lib.stride_tricks.sliding_window_view(window, length)
        centered = candidates - candidates.mean(axis=1, keepdims=True)
        scores = (centered @ self.template) / np.maximum(np.linalg.norm(centered,axis=1), 1.e-9)
        best = int(scores.argmax())
        if scores[best] < .75 or best in (0,len(scores)-1):
            self.gap()
            return
        position = begin+best
        self.stats.add((position-self.last)/self.hz)
        self.last = position
        self.buffer = self.buffer[position-self.base:]
        self.base = position
