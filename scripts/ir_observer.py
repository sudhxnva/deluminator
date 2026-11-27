#!/usr/bin/env python3
"""Score Deluminator shots using receiver consoles or the wand alone."""

import argparse
from collections import Counter
from contextlib import ExitStack
from datetime import datetime, timezone
import json
from pathlib import Path
from queue import Empty, Queue
import re
import sys
from threading import Thread
from time import monotonic, sleep

START = re.compile(r"\[IR\] Starting discovery session (\d+) at \d+ kHz")
HIT = re.compile(r"\[IR\] Valid discovery session (\d+) at \d+ ms")
RESULT = re.compile(r"\[DISCOVERY\] (NO_TARGET|AMBIGUOUS_TARGET|TARGET_ACQUIRED: Lamp \d+)")
ACK = re.compile(r"\[ESP-NOW\] Lamp (\d+) responded from (?:[\dA-F]{2}:){5}[\dA-F]{2}")
TX_READY = re.compile(r"\[WAND\] Ready on GPIO\d+, disarmed\.")
REMOTE_REQUEST = re.compile(r"\[REMOTE\] Requested (\d+)")
REMOTE_RESULT = re.compile(r"\[REMOTE\] Result (\d+) session (\d+) state ([012]) lamp (\d+)")
DEFAULT_RECEIVERS = ("01", "02")
RECEIVER_PINS = {"01": 4, "02": 4, "03": 4, "04": 15}
RUN_LOG_DIR = Path(__file__).resolve().parents[1] / "artifacts" / "bench" / "runs"


def event_log_path(prefix, override=None):
    if override is not None:
        return override
    RUN_LOG_DIR.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    return RUN_LOG_DIR / f"{prefix}-{stamp}.jsonl"


def score_trial(target, lines, receivers=DEFAULT_RECEIVERS):
    starts = [(index, match[1]) for index, (source, line) in enumerate(lines)
              if source == "tx" and (match := START.fullmatch(line))]
    results = [(index, match[1]) for index, (source, line) in enumerate(lines)
               if source == "tx" and (match := RESULT.fullmatch(line))]
    if len(starts) != 1 or len(results) != 1 or starts[0][0] >= results[0][0]:
        return "inconclusive", [], None

    start_index, session = starts[0]
    end_index, result = results[0]
    if receivers:
        return score_session(target, session, lines, result, receivers)

    hits = sorted({int(match[1]) for source, line in lines[start_index + 1:end_index]
                   if source == "tx" and (match := ACK.fullmatch(line))})
    if not hits:
        expected = "NO_TARGET"
    elif len(hits) == 1:
        expected = f"TARGET_ACQUIRED: Lamp {hits[0]:02}"
    else:
        expected = "AMBIGUOUS_TARGET"
    if expected != result or any(f"{lamp:02}" not in RECEIVER_PINS for lamp in hits):
        return "inconclusive", hits, result
    return classify_hits(target, hits, result)


def score_wireless_trial(target, request, lines, receivers=DEFAULT_RECEIVERS):
    for source, line in lines:
        match = REMOTE_RESULT.fullmatch(line)
        if source == "01" and match and int(match[1]) == request and int(match[2]):
            selection, lamp = int(match[3]), int(match[4])
            if (selection == 1 and not 1 <= lamp <= 255) or (selection != 1 and lamp):
                continue
            result = ("NO_TARGET", f"TARGET_ACQUIRED: Lamp {lamp:02}", "AMBIGUOUS_TARGET")[selection]
            return score_session(target, match[2], lines, result, receivers)
    return "inconclusive", [], None


def score_session(target, session, lines, result, receivers=DEFAULT_RECEIVERS):
    # USB may deliver the lamp's line before the wand's start line.
    hits = sorted({int(source) for source, line in lines
                   if source in receivers and (match := HIT.fullmatch(line))
                   and match[1] == session})
    return classify_hits(target, hits, result, two_receivers=len(receivers) == 2)


def classify_hits(target, hits, result, two_receivers=False):
    if len(hits) > 1:
        outcome = "both" if two_receivers else "multiple"
    elif not hits:
        outcome = "miss"
    else:
        outcome = "target_only" if hits[0] == target else "wrong_only"
    return outcome, hits, result


class Observer:
    def __init__(self, ports, log, wand_only=False):
        self.ports = ports
        self.log = log
        self.buffers = {source: bytearray() for source in ports}
        self.receivers = tuple(lamp for lamp in RECEIVER_PINS if lamp in ports) or DEFAULT_RECEIVERS
        self.wand_only = wand_only
        if self.wand_only:
            self.receivers = ()
        targets = RECEIVER_PINS if self.wand_only else self.receivers
        self.counts = {int(lamp): Counter() for lamp in targets}

    def record(self, event, **details):
        stamp = datetime.now(timezone.utc).isoformat(timespec="milliseconds")
        self.log.write(json.dumps({"time_utc": stamp, "event": event, **details}) + "\n")
        self.log.flush()
        return stamp

    def send(self, source, command):
        self.ports[source].write(command.encode("ascii"))
        self.record("command", source=source, command=command)

    def read_port(self, source, port):
        lines = []
        buffer = self.buffers[source]
        buffer.extend(port.read(min(port.in_waiting, 4096)))
        parts = buffer.split(b"\n")
        self.buffers[source] = parts.pop()
        if len(self.buffers[source]) > 8192:
            raise RuntimeError(f"{source} emitted an overlong serial line")
        for raw in parts:
            line = raw.decode("utf-8", errors="replace").strip()
            if line:
                self.record("serial", source=source, line=line)
                lines.append((source, line))
        return lines

    def poll(self):
        lines = []
        for source, port in self.ports.items():
            lines.extend(self.read_port(source, port))
        return lines

    def capture(self, seconds):
        lines = []
        deadline = monotonic() + seconds
        while monotonic() < deadline:
            lines.extend(self.poll())
            sleep(0.01)
        lines.extend(self.poll())
        return lines

    def check_receivers(self, lines):
        for lamp in self.receivers:
            pin = RECEIVER_PINS[lamp]
            expected = f"[LAMP {lamp}] Listening on GPIO{pin}."
            if not any(source == lamp and line.startswith(expected) for source, line in lines):
                port = self.ports.get(lamp)
                location = port.port if port else "its configured serial port"
                raise RuntimeError(f"Expected Lamp {lamp} on GPIO{pin} at {location}")

    def check_ready(self):
        for source in self.ports:
            self.send(source, "?")
        lines = self.capture(0.6)
        self.check_receivers(lines)
        if "tx" in self.ports and not any(
            source == "tx" and TX_READY.match(line) for source, line in lines
        ):
            raise RuntimeError("Expected a disarmed wand. Send x on its console and retry.")

    def test(self, target, delay):
        if "tx" not in self.ports:
            print("Connect the transmitter and supply --tx to score individual shots.")
            return
        self.check_ready()
        if delay:
            self.aim_countdown(target, delay)
        self.record("trial_start", target=target)
        self.send("tx", "ad")
        lines = self.capture(1.5)
        self.finish_trial(target, lines)

    def aim_countdown(self, target, delay):
        print(f"Aim at Lamp {target:02}. Firing in {delay:g} seconds.", flush=True)
        self.capture(delay)

    def test_wireless(self, target, delay):
        for lamp in self.receivers:
            self.send(lamp, "?")
        self.check_receivers(self.capture(0.6))
        print(f"Aim at Lamp {target:02}. Firing in {delay:g} seconds.", flush=True)
        self.capture(delay)
        self.record("trial_start", target=target, transport="esp_now")
        self.send("01", "w")
        self.finish_trial(target, self.capture(2), wireless=True)

    def finish_trial(self, target, lines, wireless=False):
        # A lost receiver must not count as a clean shot or miss.
        for lamp in self.receivers:
            if lamp in self.ports:
                self.send(lamp, "?")
        status = self.capture(0.6) if self.receivers else []
        all_lines = lines + status
        if wireless:
            requests = [int(match[1]) for source, line in all_lines
                        if source == "01" and (match := REMOTE_REQUEST.fullmatch(line))]
            request = requests[0] if len(requests) == 1 else None
            outcome, hits, wand_result = score_wireless_trial(target, request, all_lines, self.receivers)
        else:
            outcome, hits, wand_result = score_trial(target, all_lines, self.receivers)
        try:
            self.check_receivers(status)
        except RuntimeError as error:
            print(error)
            outcome = "inconclusive"
        if any(line.endswith("Send ? for commands.") or "rst:" in line for _, line in lines):
            outcome = "inconclusive"

        self.counts[target][outcome] += 1
        evidence = {"acknowledged_lamps": hits} if self.wand_only else {"receivers": hits}
        self.record("trial_result", target=target, outcome=outcome, **evidence,
                    wand_result=wand_result, transport="esp_now" if wireless else "usb")
        seen = ", ".join(f"{lamp:02}" for lamp in hits) or "none"
        label = "ESP-NOW ACKs" if self.wand_only else "IR"
        print(f"Aimed at {target:02} | {label}: {seen} | {outcome} | wand: {wand_result or 'unconfirmed'}")

    def baseline(self, receivers=None):
        if receivers is None:
            receivers = self.receivers
        print("Recording 10 seconds of quiet baseline. Keep the transmitter idle.", flush=True)
        self.record("baseline_start", seconds=10)
        lines = self.capture(10)
        frames = {lamp: sum(source == lamp and line.startswith("[IR] Frame:")
                            for source, line in lines) for lamp in receivers}
        discoveries = {lamp: sum(source == lamp and bool(HIT.fullmatch(line))
                                 for source, line in lines) for lamp in receivers}
        self.record("baseline_result", frames=frames, discoveries=discoveries)
        for lamp in frames:
            print(f"Lamp {lamp}: {frames[lamp]} observed frames, {discoveries[lamp]} valid discoveries")

    def summary(self):
        for lamp, counts in self.counts.items():
            multiple = counts["both"] + counts["multiple"]
            cross_hits = counts["wrong_only"] + multiple
            completed = counts["target_only"] + cross_hits + counts["miss"]
            print(f"Aim at {lamp:02}: {completed} scored, {counts['target_only']} target only, "
                  f"{cross_hits} cross-hits ({multiple} with multiple receivers), {counts['miss']} misses, "
                  f"{counts['inconclusive']} inconclusive")


class ConsoleObserver(Observer):
    def record(self, event, **details):
        stamp = super().record(event, **details)
        if event == "serial":
            print(f"{stamp[11:23]} {details['source']}  {details['line']}", flush=True)
        return stamp


def read_commands(commands):
    for line in sys.stdin:
        commands.put(line.strip().lower())
    commands.put("q")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wand-only", action="store_true", help="score the ESP-NOW replies logged by the wand")
    parser.add_argument("--rx1", help="USB serial port for Lamp 01")
    parser.add_argument("--rx2", help="USB serial port for Lamp 02")
    parser.add_argument("--rx3", help="USB serial port for Lamp 03")
    parser.add_argument("--rx4", help="USB serial port for Lamp 04")
    parser.add_argument("--tx", help="USB serial port for the wand")
    parser.add_argument("--delay", type=float, default=0, help="seconds to aim before each shot")
    parser.add_argument("--log", type=Path, help="save events to a new JSONL file")
    parser.add_argument("--label", help="bench conditions to include in the log")
    args = parser.parse_args()
    if not 0 <= args.delay <= 30:
        parser.error("--delay must be between 0 and 30 seconds.")
    devices = {lamp: port for lamp, port in zip(RECEIVER_PINS, (args.rx1, args.rx2, args.rx3, args.rx4))
               if port}
    if args.wand_only and (not args.tx or devices):
        parser.error("--wand-only requires --tx and no receiver ports.")
    if not args.wand_only and not (args.rx1 and args.rx2):
        parser.error("Supply --rx1 and --rx2, or use --wand-only with --tx.")
    if args.tx:
        devices["tx"] = args.tx
    if len(set(devices.values())) != len(devices):
        parser.error("Each board needs a distinct serial port.")
    import serial

    with ExitStack() as stack:
        ports = {}
        for source, device in devices.items():
            link = serial.Serial(baudrate=115200, timeout=0, write_timeout=1, exclusive=True)
            link.port = device
            link.dtr = False
            link.rts = False
            ports[source] = stack.enter_context(link)
        log_path = event_log_path("ir-test", args.log)
        log = stack.enter_context(log_path.open("x", encoding="utf-8"))
        observer = ConsoleObserver(ports, log, wand_only=args.wand_only)
        evidence = "wand_acknowledgments" if args.wand_only else "receiver_logs"
        observer.record("run_start", ports=devices, label=args.label, evidence=evidence)
        sleep(0.3)
        observer.check_ready()
        targets = {str(lamp) for lamp in observer.counts}
        target_commands = "/".join(sorted(targets))
        receiver_commands = "" if args.wand_only else "n = baseline, g = GPIO edge count, p = radio probe, "
        help_text = f"{target_commands} = aim and fire one shot, {receiver_commands}s = summary, q = quit"
        print(f"Saving {log_path}\nCommands: {help_text}", flush=True)
        commands = Queue()
        Thread(target=read_commands, args=(commands,), daemon=True).start()
        try:
            while True:
                observer.poll()
                try:
                    command = commands.get(timeout=0.02)
                except Empty:
                    continue
                if command == "q":
                    break
                if command in targets:
                    observer.test(int(command), args.delay)
                elif command == "n" and not args.wand_only:
                    observer.baseline()
                elif command == "s":
                    observer.summary()
                elif command in {"g", "p"} and not args.wand_only:
                    for lamp in observer.receivers:
                        observer.send(lamp, command)
                elif command:
                    print(f"Commands: {help_text}")
        finally:
            observer.summary()
            observer.record("run_end", counts=observer.counts)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
    except (OSError, RuntimeError) as error:
        raise SystemExit(str(error))
