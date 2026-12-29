import assert from 'node:assert/strict'
import { upload, example, crc32, csv } from '../../tools/map/map.js'

const rows = example()
for (const failing of [false, true]) {
  const commands = []
  let receive, closed = false
  const port = {
    async open() {},
    async setSignals({ dataTerminalReady }) { assert(dataTerminalReady) },
    async close() { closed = true },
    readable: new ReadableStream({ start(controller) { receive = controller } }),
    writable: new WritableStream({
      write(bytes) {
        const line = new TextDecoder().decode(bytes).trim()
        commands.push(line)
        const command = line.split(' ')[1]
        const reply = commands.length === 1 ? 'ERR MAP busy'
          : failing && command === 'ROW' ? 'ERR MAP file' : 'OK MAP ' + command
        for (const fragment of ['debug\r\n', reply.slice(0,3), reply.slice(3)+'\r\n'])
          receive.enqueue(new TextEncoder().encode(fragment))
      }
    })
  }
  const transfer = upload(port, rows, () => {})
  if (failing) {
    await assert.rejects(transfer, /SD-Karte/)
    assert.equal(commands.length, 3)
  } else {
    await transfer
    assert.deepEqual(commands, ['MAP BEGIN','MAP BEGIN', ...rows.map(r=>'MAP ROW '+r.join()),
      'MAP SAVE '+crc32(csv(rows))])
  }
  assert(closed && !port.readable.locked && !port.writable.locked)
}
