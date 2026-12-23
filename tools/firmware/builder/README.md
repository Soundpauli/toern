# On-demand firmware builds

`firmware.toern.live` uses a same-origin API and one queued PlatformIO worker.
It compiles actual HEX files; there is no simulated progress or substitute image.

## Sources and choices

- **Default v3.05**: exact `platformio/` source from commit
  `782d78106e845061f468d0ef859ed731369d4dae`; original integrated functionality.
- **Beta v3.11c**: current `codex/framework-standalone-apps` working-tree snapshot
  recorded against commit `ca6d2fe6b2a51fb7159bee3389624e8685ec65d5`, with the
  published sketch version set to `v3.11c`. Its SHA-256 identifies the exact source.
- Normal uses capacitive pads; Modular / MODULR sets `TOERN_EXT_TOUCH=1`.
- Beta allows any subset of the available apps. FIRE remains disabled.
- Flags: USB-HOST, MCP (`TOERN_REMOTE_CONTROL`), reverb quality 0/1/2, audio blocks
  64/96/128, NeoSliders and NeoSlider LEDs. USB MIDI/Audio/Serial, 816 MHz and
  smallest-code optimization remain fixed.
- NOVATION requires USB-HOST. REMOTE without USB-HOST supports CONTROLLER only.
  MCP, larger reverb and large app combinations can exceed RAM1. Compiler failure
  is shown with its log and never offers another build's HEX.

The wizard reviews source/flags, queues the request, resumes it after a page
refresh in the same browser session, and offers download or WebHID flashing only
when ready. The browser checks the HEX's SHA-256 before enabling upload.
The existing guided device setup and RAM-test page remain separate.

## Export and deploy

From the repository root:

```sh
python3 tools/firmware/builder/snapshot.py /tmp/toern-firmware-sources
cp /tmp/toern-firmware-sources/releases.json tools/firmware/public/firmware-releases.json
```

The service uses Python 3.12+, Git and PlatformIO 6.1.18 in
`/opt/toern-firmware/venv`. Initial installation on the server:

```sh
useradd --system --home-dir /var/lib/toern-firmware --shell /usr/sbin/nologin toern-builder
mkdir -p /opt/toern-firmware/builder /opt/toern-firmware/sources
python3 -m venv /opt/toern-firmware/venv
/opt/toern-firmware/venv/bin/pip install platformio==6.1.18
```

Deploy `builder/` into `/opt/toern-firmware/builder/`, and **only when the queue
is idle**, sync the exported sources with `rsync --delete` into
`/opt/toern-firmware/sources/`. This target contains source snapshots only.
Install `toern-firmware.service` into `/etc/systemd/system/`, run
`systemctl daemon-reload`, then `systemctl enable --now toern-firmware` (or restart
an existing service). Startup verifies each source digest against the manifest.

The service listens only on `127.0.0.1:8876`. In the HTTPS Apache virtual host
`/etc/apache2/sites-available/firmware.tyng.app-le-ssl.conf`:

```apache
ProxyPass /api/firmware/ http://127.0.0.1:8876/api/firmware/ connectiontimeout=5 timeout=30
ProxyPassReverse /api/firmware/ http://127.0.0.1:8876/api/firmware/
<Location /api/firmware/>
    RequestHeader set X-Toern-Client-IP "expr=%{REMOTE_ADDR}"
    LimitRequestBody 4096
</Location>
```

Enable `proxy`, `proxy_http`, `headers`; validate with `apache2ctl configtest`
before reloading Apache. Allowed request origins are firmware.toern.app, firmware.toern.live and
firmware.tyng.app. The beta build endpoint also accepts validated custom app packages.

After deployment, request `default_config(channel, hardware)` for both channels
and both hardware types to warm all four recommended builds. `GET /catalog`
returns their deterministic IDs. A page load only reads cached builds; it never
starts a compile. Custom builds start only after the user presses Build.

Then build the static UI with `npm run build --prefix tools/firmware` and upload
`dist/assets/` first, then `dist/index.html` / `dist/ram-test.html` to
`root@tyng.app:/var/www/firmware.tyng.app/`. Keep older hashed assets for open pages.

## API and operations

Routes have the prefix `/api/firmware`:

- `GET /catalog`: version/source metadata, app labels, flags and recommended IDs.
- `POST /jobs`: JSON configuration; returns a queued, building, ready or failed job.
- `GET /jobs/<sha256>`: status, configuration, selected flags, compiler output and
  successful HEX digest / memory report.
- `GET /jobs/<sha256>/firmware.hex`: only a successfully compiled matching HEX.

One build runs at a time, two compiler processes, a 20-minute deadline and a
12-job waiting queue. New uncached requests are limited to 2/minute and 6/hour
per IP; cached results do not count. The unit runs as an unprivileged user with a
3 GB memory limit, two-core quota, read-only system/source and no device access.
Separate PlatformIO cores isolate stable/beta dependency patches.

State is in `/var/lib/toern-firmware`: `jobs/` holds HEX and JSON metadata,
`work/` holds reusable build directories and `cores/` holds dependencies.
At 500 cached jobs new requests stop until the maintainer prunes old job folders
while idle and restarts the service. Remove failed job folders to force immediate
retry; normal failed retries become available after 30 seconds. On restart,
interrupted jobs are marked failed and can be requested again.

Use `journalctl -u toern-firmware`, inspect `jobs/*/job.json` for logs, and check
queue status before updates. No device is flashed by the server.

## Validation

```sh
python3 -m unittest discover -s tools/firmware/builder -p 'test_*.py'
npm test --prefix tools/firmware
npm run build --prefix tools/firmware
```

The backend tests reject injected/unknown choices, check cache identity, and
verify a failed link never publishes a previous combination's stale HEX.

## Your app generator

The same service handles `POST /api/firmware/your-app`. Send an `idea` with
`stage: "plan"` for an editable plan, then send the reviewed `plan` and the
original `idea` with `stage: "generate"` for the source draft and summaries.
Both stages require the password in the `X-Toern-Beta-Password` header.
Configure `TOERN_APP_AI_KEY` and `TOERN_BETA_PASSWORD` in a mode-0600,
root-owned `/etc/toern-firmware.env`. Restart the service to rotate either secret.
Optionally set `TOERN_APP_AI_BASE_URL` (defaults to the OpenAI v1 endpoint)
and `TOERN_APP_AI_MODEL` (defaults to `gpt-4.1`). The provider must support
chat completions with JSON object output and a context window large enough
for the framework reference plus 10,000 output tokens.

Export and deploy the snapshot as above, including `app-reference.txt` at
the source root. The export assembles the beta public headers, starter app,
app catalog and developer guides. Restart the service after configuring it.
In the Apache vhost, put this specific proxy rule **before** the general
firmware proxy rule and the specific Location **after** the general Location:

```apache
ProxyPass /api/firmware/your-app http://127.0.0.1:8876/api/firmware/your-app connectiontimeout=5 timeout=180
<Location /api/firmware/jobs>
    LimitRequestBody 524288
</Location>
<Location /api/firmware/your-app>
    LimitRequestBody 32768
</Location>
```

Generation returns editable source only. The ZIP extracts at the repository
root. Review the generated summary and files, then use **Save app** to store
them locally by app folder name. Subsequent edits to a saved app auto-save. In Beta → Customize firmware → Apps, select saved apps or import
a downloaded ZIP. Each build accepts up to eight custom apps within the 512 KiB
request limit and the 16-entry device registry. Each selected custom folder
gets a matching compiler flag (for example, `TOERN_APP_MATZE=1`). The custom
build links its descriptors into the startup hook and registers them at the
front of MENU → APPS. A compiled-out descriptor fails the link. App source and
the custom builder revision participate in the build cache key.

Install `bubblewrap` on the builder host and enable unprivileged user namespaces.
Warm a standard beta build first to populate its pinned libraries and toolchain.
Custom compilations get a fresh offline namespace, private temporary source and
dependency copies, and one writable HEX output. Built-in-only jobs retain the
existing reusable compiler workspace.
