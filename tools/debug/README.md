# TŒRN field debug

Hosted page: https://debug.toern.live

The page flashes a temporary debug image for either panel, shows live control and clock readings over USB, and stores the package online.

## Branch and dashboard

Keep field instrumentation on `debug/field-3.12`. Do not export this checkout to the regular firmware builder. The two field images identify as v3.12-dbg, built from c3ea6b1f with TOERN_BUILD_COMMIT set to that short hash.

Step 4 combines five touch positions, four knob buttons, four encoder values, optional Modulr faders, clock timing and health. Modulr has no Touch 4: D maps to Touch 5/FN. Counters run from boot. Step 5 reviews and saves the capture.

## Firmware images

- `hex/toern_debug_capacitive.hex` from `teensy41-debug`
- `hex/toern_debug_modulr.hex` from `teensy41-modulr-debug`
- `hex/toern_before_capacitive.hex` and `hex/toern_before_modulr.hex` from commit `1702415`

`CONFIG PERF` is the only telemetry command used by the page. It does not mark the SD host present. The live page asks for a new snapshot as soon as the previous reply arrives.

## Local

```bash
python3 -m http.server --directory tools/debug 8080
TOERN_DEBUG_STORE=/tmp/toern-debug node tools/debug/server.mjs
```

The capture service listens on `127.0.0.1:8877`.

## Deploy

Static files go to `/var/www/debug.tyng.app/`. Apache serves `debug.tyng.app` and `debug.toern.live`, and proxies `/api/captures` to the local Node service.
