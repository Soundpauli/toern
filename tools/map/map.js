export const kinds = { cc: 'CC', note: 'Note', bend: 'Pitch Bend', program: 'Program' }
export const actions = {
  volume: 'Lautstärke',
  turn: 'Drehregler',
  mute: 'Mute',
  single: 'Single',
  filter: 'Filter',
  play: 'Play',
  pause: 'Pause',
  record: 'REC halten',
  fn: 'FN halten',
  left: '← Links',
  right: '→ Rechts',
  down: '↓ Ab',
  up: '↑ Auf',
  menu: 'Menü / OK',
  back: 'Zurück / DRAW',
}
const absolute = { absolute: 'Absolut' }
export function choices(k, a) {
  const button = k === 'note' || k === 'cc'
  const allowed = Object.fromEntries(
    Object.entries(actions).filter(([id]) => {
      if (id === 'volume') return k === 'cc' || k === 'bend'
      if (id === 'turn') return k === 'cc'
      if (id === 'record' || id === 'fn') return button
      return k !== 'bend'
    }),
  )
  const voice = ['volume', 'turn', 'mute', 'single', 'filter'].includes(a)
  const modes =
    a === 'turn'
      ? { ...absolute, sign: 'Rel. 1 / 65', twos: 'Rel. 1 / 127', offset: 'Rel. 65 / 63' }
      : a === 'volume'
        ? absolute
        : { button: k === 'program' ? 'Impuls' : 'Taste' }
  const led =
    button && ['mute', 'single', 'filter', 'play', 'pause', 'record', 'fn', 'menu'].includes(a)
  return { allowed, voice, modes, led }
}
const header = 'TOERN-MIDIMAP,1'
export function validate(rows) {
  if (!rows.length || rows.length > 128) throw Error('Bitte 1 bis 128 Zuordnungen anlegen.')
  const seen = new Set()
  rows.forEach((row, i) => {
    const [k, c, n, a, t, m, l] = row
    const { allowed, voice, modes, led } = choices(k, a)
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
      (voice ? t < 1 || t > 8 : t !== 0) ||
      (l !== 0 && !(l === 1 && led))
    )
      throw Error('Ungültige Zuordnung in Zeile ' + (i + 1))
    const key = [k, c, n].join()
    if (seen.has(key)) throw Error('Doppelter MIDI-Eingang in Zeile ' + (i + 1))
    seen.add(key)
  })
  return rows
}
export function csv(rows) {
  return [header, ...validate(rows).map((r) => r.join())].join('\n') + '\n'
}
export function parse(text) {
  const [signature, ...lines] = text.trimEnd().split(/\r?\n/)
  if (signature !== header) throw Error('Bitte eine midimap.csv in Version 1 wählen.')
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
  const readerTimeout = 'Keine Antwort. TŒRN-Port und MIDIMAP-Firmware prüfen.'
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
            ? 'Wiedergabe und Aufnahme stoppen, MIDIMAP ausschalten.'
            : line === 'ERR MAP file'
              ? 'SD-Karte und Zuordnungen prüfen.'
              : line + ' – MIDIMAP-Firmware und Verbindung prüfen.',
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
        throw Error('Wiedergabe, Aufnahme und Vorschau stoppen, MIDIMAP ausschalten.')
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
