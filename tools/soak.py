"""Three-hour USB playback check. Start playback and close other serial clients first.

macOS: caffeinate -i ~/.platformio/penv/bin/python tools/soak.py
Other systems: python3 tools/soak.py (requires pyserial)
"""
import argparse
import json
import time
from datetime import datetime
from pathlib import Path

import serial
from serial.tools import list_ports


def teensy():
    ports = [p.device for p in list_ports.comports() if p.vid == 0x16c0]
    if len(ports) != 1:
        raise ValueError(f"Expected one Teensy, found {ports}. Specify --port.")
    return ports[0]


def request(usb, command):
    usb.write(f"CONFIG {command}\n".encode())
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        line = usb.read_until(b"\n", 16384)
        if line.startswith(b"CONFIG "):
            data = json.loads(line[7:])
            if not data["ok"]:
                raise ValueError(f"CONFIG {command}: {data.get('error')}")
            return data
    raise TimeoutError(f"No CONFIG {command} reply for 3 seconds")


def sample(usb, debug):
    if debug:
        return request(usb, "PERF")
    # Keep the settings dump out of the log.
    state = request(usb, "GET")
    return dict(firmware=state["firmware"], playing=state["playing"],
                clock_io=request(usb, "MIDI"))


def counters(data):
    values = {"MIDI overruns": data["clock_io"]["rx_overruns"]}
    if "loop" in data:
        values.update({
            "Loop stalls": data["loop"]["stalls"],
            "I2C errors": data["i2c"]["errors"],
            "Missed edges": data["analog"]["missed_edges"],
            "PPQN queue drops": data["analog"]["queue_drops"],
            "PPQN steps": data["analog"]["steps"],
            "Analog in": data["clock_io"]["in_analog"],
            "MIDI in": data["clock_io"]["in_midi"],
            "MIDI out": data["clock_io"]["out_midi"],
        })
    return values


def run(args, folder, log):
    start = time.monotonic()
    samples = 0
    totals = {}
    details = []
    last_stall = ""
    status = "INCOMPLETE"
    problems = set()

    def report():
        lines = [status, f"{time.monotonic()-start:.1f} / {args.seconds:g} seconds, "
                 f"{samples} samples", *details]
        lines += [f"{name}: {value}" for name, value in totals.items()]
        if last_stall:
            lines.append(last_stall)
        lines += sorted(problems)
        temp = folder / "summary.tmp"
        temp.write_text("\n".join(lines) + "\n")
        temp.replace(folder / "summary.txt")
        print(lines[0], lines[1], *sorted(problems), flush=True)

    try:
        with serial.Serial(args.port or teensy(), 115200, timeout=1,
                           write_timeout=2, exclusive=True) as usb:
            time.sleep(0.4)
            usb.reset_input_buffer()
            firmware = request(usb, "GET")["firmware"]
            debug = firmware.endswith("-dbg")
            details.append(f"{firmware} on {usb.port}")
            if not debug:
                details.append("Limited: USB, playing flag and MIDI overruns only. "
                               "Clock progress and loop stalls require debug firmware.")
            first = sample(usb, debug)
            if not first["playing"]:
                raise ValueError("Start playback on the instrument before running the test.")
            watch = []
            if debug:
                if first["clock_mode"] == 1:
                    watch = ["MIDI out"]
                elif first["analog_ext"]:
                    watch = ["Analog in", "PPQN steps"]
                else:
                    watch = ["MIDI in"]
                details.append("Checking progress: " + ", ".join(watch))
            print(*details, sep="\n", flush=True)
            previous = counters(first)
            totals = dict.fromkeys(previous, 0)
            start = last = time.monotonic()
            advanced = dict.fromkeys(watch, start)
            status = "RUNNING"
            while True:
                data = first if not samples else sample(usb, debug)
                now = time.monotonic()
                elapsed = now - start
                log.write(json.dumps({"seconds": round(elapsed, 3), "data": data}) + "\n")
                samples += 1
                if now - last > 5:
                    raise ValueError("Monitoring gap over 5 seconds")
                if any(data.get(k) != first.get(k) for k in ("firmware", "clock_mode", "analog_ext")):
                    raise ValueError("Firmware or clock mode changed")
                if not data["playing"]:
                    problems.add("Playback stopped")
                current = counters(data)
                for name, value in current.items():
                    delta = (value - previous[name]) & 0xffffffff
                    if delta > 0x7fffffff:
                        raise ValueError(f"{name} reset; possible reboot")
                    totals[name] += delta
                    if name in advanced:
                        if delta:
                            advanced[name] = now
                        elif now - advanced[name] >= 5:
                            problems.add(f"{name} stopped advancing for 5+ seconds")
                    if delta and name == "Loop stalls":
                        loop = data["loop"]
                        last_stall = (f"Last new stall at ~{elapsed:.1f}s: "
                                      f"{loop['last_stall_stage']} {loop['last_stall_us']} us")
                    if delta and name in ("MIDI overruns", "Missed edges", "PPQN queue drops"):
                        problems.add(f"Detected {name}")
                previous, last = current, now
                if elapsed >= args.seconds:
                    break
                if samples == 1 or samples % 60 == 0:
                    report()
                time.sleep(min(1, args.seconds - elapsed))
            if problems:
                status = "FAIL"
            elif totals.get("Loop stalls") or totals.get("I2C errors"):
                status = "REVIEW"
            else:
                status = "PASS" if debug else "PASS (limited)"
    except (OSError, ValueError, KeyError, TypeError, KeyboardInterrupt) as error:
        status = "INCOMPLETE"
        problems.add(str(error) or "Interrupted")
    finally:
        report()
    return 0 if status.startswith("PASS") else 1


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="USB serial port (default: auto-detect one Teensy)")
    parser.add_argument("--seconds", type=int, default=10800, help="default: 10800 (3 hours)")
    args = parser.parse_args()
    if args.seconds < 6:
        parser.error("Use at least 6 seconds")
    folder = Path.home() / "toern-soak" / datetime.now().strftime("%Y%m%d-%H%M%S")
    folder.mkdir(parents=True)
    print(f"Report: {folder / 'summary.txt'}", flush=True)
    with (folder / "samples.jsonl").open("w", buffering=1) as log:
        raise SystemExit(run(args, folder, log))
