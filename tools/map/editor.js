import { kinds, choices, csv, parse, midi, example, upload } from './map.js'
const $ = (id) => document.getElementById(id)
const storageKey = 'toern.midimap.v1'
let rows = [],
  access,
  input,
  learning = false
function message(text = '', bad = false) {
  $('status').textContent = text
  $('status').classList.toggle('bad', bad)
}
function arm(on) {
  learning = on
  $('learn').textContent = on ? '● Abbrechen' : '＋ MIDI lernen'
  message(on ? 'Jetzt einen Regler bewegen oder eine Taste drücken.' : '')
}
function select(label, values, value, change) {
  const el = document.createElement('select')
  for (const [key, name] of Object.entries(values)) el.add(new Option(name, key))
  el.value = value
  el.disabled = el.length === 1
  el.setAttribute('aria-label', label)
  el.onchange = () => change(el.value)
  return el
}
function draw() {
  $('rows').replaceChildren()
  $('grid').hidden = !rows.length
  $('empty').hidden = !!rows.length
  $('count').textContent = rows.length + ' / 128'
  rows.forEach((row, i) => {
    const line = document.createElement('div')
    line.className = 'row'
    const [k, , , a, , m, l] = row
    const { allowed, modes, voice, led } = choices(k, a)
    function edit(index, value) {
      row[index] = value
      if (index === 0 || index === 3) {
        if (row[0] === 'bend') row[2] = 0
        const options = choices(row[0], row[3]).allowed
        if (!Object.hasOwn(options, row[3])) row[3] = Object.keys(options)[0]
        const shape = choices(row[0], row[3])
        row[4] = shape.voice ? row[4] || 1 : 0
        if (!Object.hasOwn(shape.modes, row[5])) row[5] = Object.keys(shape.modes)[0]
        if (!shape.led) row[6] = 0
        draw()
      } else save()
    }
    function num(label, index, min, max, disabled = false) {
      const el = document.createElement('input')
      Object.assign(el, { type: 'number', min, max, disabled, value: row[index], title: label })
      el.setAttribute('aria-label', label)
      el.oninput = () => edit(index, el.valueAsNumber)
      return el
    }
    const feedback = document.createElement('input')
    Object.assign(feedback, {
      type: 'checkbox',
      checked: !!l,
      disabled: !led,
      title: 'LED-Rückmeldung',
    })
    feedback.onchange = () => edit(6, +feedback.checked)
    const remove = document.createElement('button')
    remove.textContent = '×'
    remove.title = 'Zuordnung löschen'
    remove.onclick = () => {
      rows.splice(i, 1)
      draw()
    }
    line.append(
      select('Typ', kinds, k, (x) => edit(0, x)),
      num('Kanal', 1, 1, 16),
      num('Nummer', 2, 0, 127, k === 'bend'),
      select('Funktion', allowed, a, (x) => edit(3, x)),
      num('Voice', 4, voice ? 1 : 0, 8, !voice),
      select('Verhalten', modes, m, (x) => edit(5, x)),
      feedback,
      remove,
    )
    for (const control of [...line.children].slice(0, -1)) {
      const field = document.createElement('label')
      const caption = document.createElement('span')
      caption.textContent = control.getAttribute('aria-label') || 'LED'
      control.replaceWith(field)
      field.append(caption, control)
    }
    $('rows').append(line)
  })
  save()
}
function save() {
  message()
  $('send').disabled = $('download').disabled = !rows.length
  $('add').disabled = $('learn').disabled = rows.length >= 128
  try {
    if (rows.length) localStorage.setItem(storageKey, csv(rows))
    else localStorage.removeItem(storageKey)
  } catch (e) {
    message(e.message, true)
    $('send').disabled = $('download').disabled = true
  }
}
function add(source) {
  arm(false)
  const existing = rows.findIndex((r) => source.every((v, i) => v === r[i]))
  if (existing >= 0) {
    $('rows').children[existing].querySelector('[aria-label="Funktion"]').focus()
    message('Bereits zugeordnet in Zeile ' + (existing + 1), true)
    return
  }
  if (rows.length >= 128) return
  const continuous = ['cc', 'bend'].includes(source[0])
  rows.push([...source, continuous ? 'volume' : 'mute', 1, continuous ? 'absolute' : 'button', 0])
  draw()
  $('rows').lastChild.querySelector('[aria-label="Funktion"]').focus()
}
$('add').onclick = () => {
  for (let i = 0; i <= 128; i++) {
    const source = ['cc', 1 + (i >> 7), i % 128]
    if (!rows.some((r) => source.every((v, j) => v === r[j]))) return add(source)
  }
}
function listen() {
  arm(false)
  if (input) input.onmidimessage = null
  input = access.inputs.get($('port').value)
  $('signal').textContent = 'Warte auf MIDI …'
  if (input)
    input.onmidimessage = ({ data }) => {
      const packet = midi(data)
      if (!packet) return
      const { source, value } = packet
      const [k, ch, n] = source
      $('signal').textContent =
        kinds[k] + ' · CH ' + ch + (k === 'bend' ? '' : ' · #' + n) + ' → ' + value
      document.querySelector('meter').value = k === 'bend' ? value >> 7 : value
      if (learning && (value || k === 'bend')) add(source)
    }
}
function refresh() {
  const el = $('port')
  const id = el.value
  el.replaceChildren()
  for (const port of access.inputs.values()) el.add(new Option(port.name, port.id))
  el.disabled = !el.length
  if (!el.length) el.add(new Option('Kein Gerät', ''))
  if (access.inputs.has(id)) el.value = id
  if (input !== access.inputs.get(el.value)) listen()
  if (input) message('Verbunden mit ' + input.name)
}
async function connect() {
  if (!navigator.requestMIDIAccess) throw Error('Web MIDI fehlt. Bitte Chrome oder Edge nutzen.')
  access = await navigator.requestMIDIAccess()
  access.onstatechange = refresh
  refresh()
  if (!input) throw Error('Kein MIDI-Eingang gefunden.')
}
$('connect').onclick = () => connect().catch((e) => message(e.message, true))
$('port').onchange = listen
$('learn').onclick = async () => {
  try {
    if (!input) await connect()
    arm(!learning)
  } catch (e) {
    message(e.message, true)
  }
}
function replace(next) {
  if (rows.length && !confirm('Aktuellen Entwurf ersetzen?')) return
  arm(false)
  rows = next
  draw()
}
$('preset').onclick = () => replace(example())
$('open').onclick = () => $('file').click()
$('file').onchange = async (e) => {
  try {
    replace(parse(await e.target.files[0].text()))
  } catch (err) {
    message(err.message, true)
  }
  e.target.value = ''
}
$('download').onclick = () => {
  const a = document.createElement('a')
  a.href = URL.createObjectURL(new Blob([csv(rows)], { type: 'text/csv' }))
  a.download = 'midimap.csv'
  a.click()
  setTimeout(() => URL.revokeObjectURL(a.href), 1000)
}
$('send').onclick = async () => {
  if (!navigator.serial) return message('Web Serial fehlt. Bitte Chrome oder Edge nutzen.', true)
  arm(false)
  document.querySelector('main').inert = true
  try {
    const port = await navigator.serial.requestPort()
    message('Prüfe TŒRN …')
    await upload(port, rows, (i, n) => message('Übertrage ' + i + ' / ' + n))
    message('Auf SD gespeichert und geprüft. MIDIMAP jetzt mit E1 aktivieren.')
  } catch (e) {
    message(e.message, true)
  } finally {
    document.querySelector('main').inert = false
  }
}
try {
  const saved = localStorage.getItem(storageKey)
  if (saved) rows = parse(saved)
  draw()
} catch (e) {
  message(e.message, true)
}
