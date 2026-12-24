import { createServer } from 'node:http';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import { randomBytes } from 'node:crypto';
import { join } from 'node:path';

const port = Number(process.env.TOERN_DEBUG_PORT || 8877);
const store = process.env.TOERN_DEBUG_STORE || '/var/lib/toern-debug';
const maxBody = 1024 * 1024;
const hits = new Map();

await mkdir(store, { recursive: true });

function clientIp(req) {
  return String(req.headers['x-toern-client-ip'] || req.socket.remoteAddress || 'unknown');
}

function allowed(ip) {
  const now = Date.now();
  const recent = (hits.get(ip) || []).filter(t => now - t < 60 * 60 * 1000);
  if (recent.length >= 30) return false;
  recent.push(now);
  hits.set(ip, recent);
  return true;
}

function send(res, status, body, type = 'application/json') {
  const data = typeof body === 'string' ? body : JSON.stringify(body);
  res.writeHead(status, {
    'content-type': type,
    'cache-control': 'no-store',
    'access-control-allow-origin': '*',
  });
  res.end(data);
}

const server = createServer(async (req, res) => {
  try {
    const url = new URL(req.url || '/', 'http://127.0.0.1');
    if (req.method === 'OPTIONS') {
      res.writeHead(204, {
        'access-control-allow-origin': '*',
        'access-control-allow-methods': 'GET,POST,OPTIONS',
        'access-control-allow-headers': 'content-type',
      });
      res.end();
      return;
    }
    if (req.method === 'POST' && url.pathname === '/api/captures') {
      if (!allowed(clientIp(req))) return send(res, 429, { ok: false, error: 'rate' });
      const chunks = [];
      let size = 0;
      for await (const chunk of req) {
        size += chunk.length;
        if (size > maxBody) return send(res, 413, { ok: false, error: 'too_large' });
        chunks.push(chunk);
      }
      const raw = Buffer.concat(chunks).toString('utf8');
      const payload = JSON.parse(raw);
      if (!payload || payload.schema !== 'toern-field-debug/1') {
        return send(res, 400, { ok: false, error: 'schema' });
      }
      const id = randomBytes(9).toString('base64url');
      await writeFile(join(store, `${id}.json`), JSON.stringify(payload));
      return send(res, 200, { ok: true, id });
    }
    const match = url.pathname.match(/^\/api\/captures\/([A-Za-z0-9_-]+)$/);
    if (req.method === 'GET' && match) {
      const text = await readFile(join(store, `${match[1]}.json`), 'utf8');
      return send(res, 200, text);
    }
    send(res, 404, { ok: false, error: 'not_found' });
  } catch (error) {
    send(res, error && error.code === 'ENOENT' ? 404 : 400, { ok: false, error: 'bad_request' });
  }
});

server.listen(port, '127.0.0.1');
