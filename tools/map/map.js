export const kinds = { cc: 'CC', note: 'Note', bend: 'Pitch Bend', program: 'Program' }
export const actions = {
  volume: 'Voice volume',
  turn: 'Fast filter / mixer',
  encoder: 'Encoder turn',
  press: 'Encoder press',
  touch: 'Touch pad',
  mute: 'Toggle mute',
  muteall: 'Mute all / restore',
  single: 'Single view',
  filter: 'Filter view',
  play: 'Play',
  pause: 'Pause',
  playpause: 'Play / pause',
  record: 'Hold REC',
  fn: 'Hold FN',
  page: 'Select page',
  prev: 'Previous page',
  next: 'Next page',
  note: 'Toggle note',
  left: '← Left',
  right: '→ Right',
  down: '↓ Down',
  up: '↑ Up',
  menu: 'Menu / OK',
  back: 'Back to DRAW',
}
const turns = ['turn', 'encoder']
const continuous = ['volume', 'page', ...turns]
const holds = ['record', 'fn', 'press', 'touch']
export function choices(k, a) {
  const allowed = Object.fromEntries(
    Object.entries(actions).filter(([id]) => {
      if (continuous.includes(id)) return k === 'cc' || k === 'bend'
      return k !== 'program' || !holds.includes(id)
    }),
  )
  const voice = ['volume', 'turn', 'mute', 'single', 'filter'].includes(a)
  const limit = voice ? 8 : a === 'touch' ? 5 : ['press', 'encoder'].includes(a) ? 4 : 0
  const prefix = voice ? 'V' : a === 'touch' ? 'T' : 'E'
  const targets = limit
    ? Object.fromEntries(Array.from({ length: limit }, (_, i) => [i + 1, prefix + (i + 1)]))
    : { 0: '—' }
  let modes
  if (continuous.includes(a)) {
    modes = { absolute: turns.includes(a) ? 'Absolute delta' : 'Absolute' }
    if (turns.includes(a) && k === 'cc')
      Object.assign(modes, { sign: 'Rel. 1 / 65', twos: 'Rel. 1 / 127', offset: 'Rel. 65 / 63' })
  } else if (k === 'bend') {
    modes = { upper: 'Above 75%', lower: 'Below 25%' }
  } else {
    modes = { button: k === 'program' ? 'Trigger' : holds.includes(a) ? 'Press / release' : 'Button' }
  }
  const led =
    ['note', 'cc'].includes(k) &&
    [
      'mute',
      'single',
      'filter',
      'play',
      'pause',
      'record',
      'fn',
      'menu',
      'muteall',
      'playpause',
    ].includes(a)
  return { allowed, targets, modes, led }
}
const header = 'TOERN-MIDIMAP,1'
export function validate(rows) {
  if (!rows.length || rows.length > 128) throw Error('Add between 1 and 128 mappings.')
  const seen = new Set()
  rows.forEach((row, i) => {
    const [k, c, n, a, t, m, l] = row
    const { allowed, targets, modes, led } = choices(k, a)
    if (
      row.length !== 7 ||
      !Object.hasOwn(kinds, k) ||
      !Object.hasOwn(allowed, a) ||
      !Object.hasOwn(modes, m) ||
      ![c, n, t, l].every(Number.isInteger) ||
      c < 1 ||
      c > 16 ||
      n < 0 ||
      n > 127 ||
      (k === 'bend' && n) ||
      !Object.hasOwn(targets, t) ||
      (l !== 0 && !(l === 1 && led))
    )
      throw Error('Invalid mapping in row ' + (i + 1))
    const key = [k, c, n].join()
    if (seen.has(key)) throw Error('Duplicate MIDI source in row ' + (i + 1))
    seen.add(key)
  })
  return rows
}
export function csv(rows) {
  return [header, ...validate(rows).map((r) => r.join())].join('\n') + '\n'
}
export function parse(text) {
  const [signature, ...lines] = text.trimEnd().split(/\r?\n/)
  if (signature !== header) throw Error('Choose a version 1 midimap.csv file.')
  return validate(
    lines.map((line) =>
      line.split(',').map((x, i) => ([1, 2, 4, 6].includes(i) && /^\d+$/.test(x) ? Number(x) : x)),
    ),
  )
}
export function midi([status, n, v]) {
  const k = { 8: 'note', 9: 'note', 11: 'cc', 12: 'program', 14: 'bend' }[status >> 4]
  if (!k) return
  const value = k === 'bend' ? n + 128 * v : k === 'program' ? 127 : status >> 4 === 8 ? 0 : v
  return { source: [k, (status & 15) + 1, k === 'bend' ? 0 : n], value }
}
export function example() {
  const rows = []
  for (let i = 0; i < 8; i++) {
    rows.push(
      ['bend', i + 1, 0, 'volume', i + 1, 'absolute', 0],
      ['cc', 1, 16 + i, 'turn', i + 1, 'sign', 0],
    )
    ;['filter', 'single', 'mute'].forEach((a, j) =>
      rows.push(['note', 1, 8 * j + i, a, i + 1, 'button', 1]),
    )
  }
  for (const [n, a] of Object.entries({
    46: 'back',
    47: 'menu',
    70: 'fn',
    91: 'fn',
    93: 'pause',
    94: 'play',
    95: 'record',
    96: 'up',
    97: 'down',
    98: 'left',
    99: 'right',
  }))
    rows.push(['note', 1, +n, a, 0, 'button', +(n !== '70' && choices('note', a).led)])
  return rows
}
export function crc32(text) {
  let crc = -1
  for (const byte of new TextEncoder().encode(text)) {
    crc ^= byte
    for (let i = 0; i < 8; i++) crc = (crc >>> 1) ^ (crc & 1 ? 0xedb88320 : 0)
  }
  return (~crc >>> 0).toString(16).padStart(8, '0')
}
export async function upload(port, rows, progress) {
  const data = csv(rows)
  const readerTimeout = 'No response. Check the TŒRN port and MIDIMAP firmware.'
  let reader,
    writer,
    buffer = ''
  const decoder = new TextDecoder()
  async function request(command) {
    await writer.write(new TextEncoder().encode('MAP ' + command + '\n'))
    const expected = 'OK MAP ' + command.split(' ')[0]
    for (;;) {
      const index = buffer.indexOf('\n')
      if (index < 0) {
        const { done, value } = await reader.read()
        if (done) throw Error(readerTimeout)
        buffer += decoder.decode(value, { stream: true })
        if (buffer.length > 65536) throw Error(readerTimeout)
        continue
      }
      const line = buffer.slice(0, index).trim()
      buffer = buffer.slice(index + 1)
      if (line === expected) return
      if (command === 'BEGIN' && line === 'ERR MAP busy') return 'busy'
      if (line.startsWith('ERR'))
        throw Error(
          line === 'ERR MAP busy'
            ? 'Stop playback and recording and turn MIDIMAP off.'
            : line === 'ERR MAP file'
              ? 'Check your SD card, mappings and MIDIMAP firmware version.'
              : line + ' – Check the MIDIMAP firmware and connection.',
        )
    }
  }
  async function send(command) {
    let timer
    try {
      return await Promise.race([
        request(command),
        new Promise((_, reject) => {
          timer = setTimeout(() => reject(Error(readerTimeout)), 5000)
        }),
      ])
    } finally {
      clearTimeout(timer)
    }
  }
  await port.open({ baudRate: 115200 })
  try {
    await port.setSignals({ dataTerminalReady: true })
    reader = port.readable.getReader()
    writer = port.writable.getWriter()
    // DTR must be stable for 15 ms. The firmware also requires a quiet
    // audio window of 120 ms after transport stops. Never retry SAVE.
    await new Promise((resolve) => setTimeout(resolve, 50))
    if ((await send('BEGIN')) === 'busy') {
      await new Promise((resolve) => setTimeout(resolve, 200))
      if ((await send('BEGIN')) === 'busy')
        throw Error('Stop playback, recording and preview and turn MIDIMAP off.')
    }
    for (const [i, row] of rows.entries()) {
      await send('ROW ' + row.join())
      progress(i + 1, rows.length)
    }
    await send('SAVE ' + crc32(data))
  } finally {
    await reader?.cancel().catch(() => {})
    reader?.releaseLock()
    writer?.releaseLock()
    await port.close()
  }
}
