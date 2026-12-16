// Web MIDI timestamps use the DOM clock. Sequencer events use the audio clock.
export function createMidiOutput(audioNow) {
  let port = null;
  let notes = [];
  let started = false;
  const usedChannels = new Set();

  function send(bytes, when) {
    if (!port || port.state === "disconnected") return;
    const timestamp = when == null ? undefined : performance.now() + Math.max(0, when - audioNow()) * 1000;
    try { port.send(bytes, timestamp); } catch { /* The output can disconnect during a send. */ }
  }

  function release(when) {
    for (const [channel, pitch] of notes) send([0x80 | (channel - 1), pitch, 0], when);
    notes = [];
  }

  function stop() {
    // Remove lookahead events before flushing active notes and transport.
    port?.clear?.();
    release();
    for (const channel of usedChannels) send([0xb0 | (channel - 1), 123, 0]);
    usedChannels.clear();
    if (started) send([0xfc]);
    started = false;
  }

  return {
    select(next) {
      if (next === port) return;
      stop();
      port = next;
    },
    start(when) {
      if (!port) return;
      send([0xfa], when);
      started = true;
    },
    clock(when) { send([0xf8], when); },
    note(channel, pitch, velocity, when) {
      if (!port || !velocity) return;
      send([0x90 | (channel - 1), pitch, velocity], when);
      notes.push([channel, pitch]);
      usedChannels.add(channel);
    },
    release,
    stop,
  };
}
