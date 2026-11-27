"""Serve the local Deluminator dashboard and manage its serial connections."""

import argparse
from collections import Counter, deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from math import ceil
from pathlib import Path
from queue import Empty, Queue
import re
from threading import Event, Lock, Thread
from time import monotonic
import webbrowser

from scripts.ir_observer import HIT, RECEIVER_PINS, Observer, event_log_path

RECEIVERS = {"90:70:69:AD:78:18": "01", "E0:72:A1:21:42:60": "02"}
XIAO_SERIAL = "44:BD:8D:70:D8:34"
SHOT_DELAY = 5
TARGETING_DISTANCES = {"targeting-6": 6, "targeting-9": 9}
TARGETING_SPACING_FT = 2
SHOTS_PER_LAMP = 10
WEB_ROOT = Path(__file__).with_name("dashboard")
EDGE_RESULT = re.compile(r"\[IR\] GPIO\d+: (\d+) edges in five seconds, current level (HIGH|LOW)")
ROLES = ("01", "02", "tx")


def find_ports(ports, wand_only=False):
    devices = {}
    bridges = []
    for port in ports:
        identity = (port.serial_number or "").upper()
        if wand_only:
            if identity == XIAO_SERIAL:
                devices["tx"] = port.device
            continue
        if identity in RECEIVERS and (port.vid, port.pid) == (0x303A, 0x1001):
            devices[RECEIVERS[identity]] = port.device
        if (port.vid, port.pid, identity) == (0x10C4, 0xEA60, "0001"):
            bridges.append(port.device)
    if bridges:
        # macOS can expose two names for the same USB bridge.
        devices["tx"] = min(bridges, key=lambda path: ("usbserial" not in path, path))
    return devices


class Dashboard(Observer):
    def __init__(self, log, discover, connect, wand_only=False):
        super().__init__({}, log, wand_only=wand_only)
        self.roles = ("tx",) if wand_only else ROLES
        self.shot_actions = tuple(RECEIVER_PINS) if wand_only else ("01", "02")
        self.available_actions = set(self.shot_actions) | {"stop"}
        if wand_only:
            self.available_actions.update(TARGETING_DISTANCES)
        else:
            self.available_actions.update(("baseline", "edges", "radio"))
        self.targeting_runs = {}
        self.targeting_distance = None
        self.aim_deadline = None
        self.discover = discover
        self.connect = connect
        self.lock = Lock()
        self.actions = Queue()
        self.stop = Event()
        self.activity = deque(maxlen=160)
        self.trials = deque(maxlen=20)
        self.devices = {role: {"port": None, "ready": False, "frames": 0, "rejected": 0,
                               "discoveries": 0, "last_session": None, "edges": None,
                               "radio": None, "error": None, "gateway": False} for role in self.roles}
        self.baseline_result = None
        self.current_action = None
        self.error = None
        self.last_check = {}

    def record(self, event, **details):
        with self.lock:
            run = self.targeting_runs.get(self.targeting_distance)
            targeting_trial = event == "trial_result" and run and run["scored"] < run["total"]
            if targeting_trial:
                details["targeting_distance_ft"] = self.targeting_distance
            stamp = super().record(event, **details)
            if event == "trial_result":
                self.trials.appendleft({"time": stamp, **details})
                if targeting_trial:
                    self.record_targeting_trial(run, details["target"], details["outcome"])
            elif event == "baseline_result":
                self.baseline_result = details
            elif event == "serial":
                self.update_device(stamp, details["source"], details["line"])
        return stamp

    def start_targeting_run(self, distance):
        with self.lock:
            self.targeting_distance = distance
            self.targeting_runs[distance] = {
                "scored": 0, "total": SHOTS_PER_LAMP * len(self.shot_actions),
                "shots_per_lamp": SHOTS_PER_LAMP,
                "counts": {lamp: Counter() for lamp in self.shot_actions},
            }
            super().record("targeting_run_start", distance_ft=distance, spacing_ft=TARGETING_SPACING_FT,
                           lamps=self.shot_actions, shots_per_lamp=SHOTS_PER_LAMP)

    def record_targeting_trial(self, run, target, outcome):
        run["counts"][f"{target:02}"][outcome] += 1
        if outcome != "inconclusive":
            run["scored"] += 1
        if run["scored"] == run["total"]:
            super().record("targeting_run_end", distance_ft=self.targeting_distance,
                           spacing_ft=TARGETING_SPACING_FT, **run)

    def update_device(self, stamp, role, line):
        device = self.devices[role]
        expected = ("[WAND] Ready on GPIO" if role == "tx"
                    else f"[LAMP {role}] Listening on GPIO4.")
        if line.startswith(expected):
            device.update(ready=True, error=None)
        if role == "01" and line == "[REMOTE] Gateway ready":
            device["gateway"] = True
        if role == "tx" and line.startswith("[LAMP"):
            device.update(ready=False, error="The connected ESP32 is running receiver firmware.")
        if "rst:" in line or "Radio setup failed" in line:
            device.update(ready=False, gateway=False)
        if line.startswith("[IR] Frame:"):
            device["frames"] += 1
            device["rejected"] += line.endswith(", rejected")
        if match := HIT.fullmatch(line):
            device["discoveries"] += 1
            device["last_session"] = int(match[1])
        if match := EDGE_RESULT.fullmatch(line):
            device["edges"] = {"count": int(match[1]), "level": match[2], "time": stamp}
        if line.startswith("[ESP-NOW]"):
            device["radio"] = line.removeprefix("[ESP-NOW] ")
        # Status replies keep the connection checked but need not flood the live view.
        if not line.startswith(expected) and line != "[REMOTE] Gateway ready" and line.startswith(
            ("[IR]", "[ESP-NOW]", "[DISCOVERY]", "[WAND]", "[REMOTE]")
        ):
            self.activity.appendleft({"time": stamp, "role": role, "text": line})

    def snapshot(self):
        with self.lock:
            return json.dumps({
                "devices": self.devices, "activity": list(self.activity),
                "trials": list(self.trials), "baseline": self.baseline_result,
                "counts": self.counts.copy(),
                "action": self.current_action, "error": self.error,
                "wand_only": self.wand_only, "shot_actions": self.shot_actions,
                "targeting_distance": self.targeting_distance, "targeting_runs": self.targeting_runs,
                "seconds_left": (None if self.aim_deadline is None else
                                 max(0, ceil(self.aim_deadline - monotonic()))),
            }).encode()

    def enqueue(self, action):
        with self.lock:
            if self.current_action:
                return "A check is already running."
            if action not in self.available_actions:
                return "This check is unavailable in the current mode."
            if self.wand_only:
                if not self.devices["tx"]["ready"]:
                    return "Connect the XIAO wand by USB."
                run = self.targeting_runs.get(self.targeting_distance)
                if action in TARGETING_DISTANCES:
                    if run and run["scored"] < run["total"]:
                        return "Finish the current targeting run before starting another."
                    if TARGETING_DISTANCES[action] in self.targeting_runs:
                        return "This distance already has a completed run."
                if run and action in self.shot_actions:
                    counts = run["counts"][action]
                    if sum(counts.values()) - counts["inconclusive"] >= run["shots_per_lamp"]:
                        return f"Lamp {action} already has ten scored shots in this run."
            else:
                ready = [self.devices[role]["ready"] for role in self.receivers]
                if action in self.shot_actions and not all(ready):
                    return "Connect both receivers before running an aiming trial."
                if action != "stop" and not any(ready):
                    return "Connect a receiver before running a check."
                if action in self.shot_actions and not (
                    self.devices["tx"]["ready"] or self.devices["01"]["gateway"]
                ):
                    return "Connect the transmitter by USB or update Lamp 01 for wireless shots."
                if action == "stop" and not self.devices["tx"]["ready"]:
                    return "Connect the transmitter by USB to stop interval mode."
            self.current_action = action
            self.error = None
            self.actions.put(action)
        return None

    def disconnect(self, role, error=None):
        port = self.ports.pop(role, None)
        if port:
            port.close()
        self.buffers.pop(role, None)
        self.last_check.pop(role, None)
        with self.lock:
            self.devices[role].update(port=None, ready=False, error=error, gateway=False)

    def sync_ports(self):
        devices = self.discover()
        for role, port in list(self.ports.items()):
            if devices.get(role) != port.port:
                self.disconnect(role)
        for role, path in devices.items():
            if role not in self.ports:
                try:
                    self.ports[role] = self.connect(path)
                except OSError as error:
                    with self.lock:
                        self.devices[role].update(port=path, ready=False, error=str(error))
                    continue
                self.buffers[role] = bytearray()
                with self.lock:
                    self.devices[role].update(port=path, ready=False, error=None, gateway=False)
                self.record("connected", source=role, port=path)
            if not self.devices[role]["ready"] and monotonic() - self.last_check.get(role, -5) >= 5:
                self.last_check[role] = monotonic()
                self.send(role, "?")
        for role in self.roles:
            if role not in devices:
                with self.lock:
                    self.devices[role].update(port=None, ready=False, error=None)

    def poll(self):
        lines = []
        for role, port in list(self.ports.items()):
            try:
                lines.extend(self.read_port(role, port))
            except (OSError, RuntimeError) as error:
                self.disconnect(role, str(error))
        return lines

    def aim_countdown(self, target, delay):
        with self.lock:
            self.aim_deadline = monotonic() + delay
        self.capture(delay)

    def perform(self, action):
        receivers = [role for role in self.receivers if self.devices[role]["ready"]]
        if action in TARGETING_DISTANCES:
            self.start_targeting_run(TARGETING_DISTANCES[action])
        elif action == "baseline":
            self.baseline(receivers)
        elif action == "edges":
            for role in receivers:
                self.send(role, "g")
            self.capture(5.5)
        elif action == "radio":
            for role in receivers:
                self.send(role, "p")
            self.capture(1.5)
        elif action == "stop":
            self.send("tx", "x")
        elif self.devices["tx"]["ready"]:
            self.test(int(action), delay=SHOT_DELAY)
        else:
            self.test_wireless(int(action), delay=SHOT_DELAY)

    def run(self):
        next_scan = 0
        try:
            while not self.stop.is_set():
                if monotonic() >= next_scan:
                    try:
                        self.sync_ports()
                    except OSError as error:
                        with self.lock:
                            self.error = str(error)
                    next_scan = monotonic() + 1
                self.poll()
                try:
                    action = self.actions.get(timeout=0.035)
                except Empty:
                    continue
                try:
                    self.perform(action)
                except (OSError, RuntimeError, KeyError) as error:
                    with self.lock:
                        self.error = str(error)
                    self.record("action_error", action=action, error=str(error))
                finally:
                    with self.lock:
                        self.current_action = None
                        self.aim_deadline = None
        finally:
            for role in list(self.ports):
                self.disconnect(role)


def handler_for(dashboard, address):
    origin = f"http://{address}"

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *_):
            pass

        def reply(self, status, content, mime):
            self.send_response(status)
            self.send_header("Content-Type", mime)
            self.send_header("Content-Length", str(len(content)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(content)

        def do_GET(self):
            if self.headers.get("Host") != address:
                self.send_error(403)
                return
            if self.path == "/state":
                self.reply(200, dashboard.snapshot(), "application/json")
                return
            assets = {"/": ("index.html", "text/html"), "/style.css": ("style.css", "text/css"),
                      "/app.js": ("app.js", "text/javascript")}
            if self.path in assets:
                name, mime = assets[self.path]
                self.reply(200, (WEB_ROOT / name).read_bytes(), mime + "; charset=utf-8")
            else:
                self.send_error(404)

        def do_POST(self):
            if self.headers.get("Origin") != origin or self.headers.get("Host") != address:
                self.send_error(403)
                return
            action = self.path.removeprefix("/action/")
            if action not in dashboard.available_actions:
                self.send_error(404)
                return
            error = dashboard.enqueue(action)
            self.reply(409 if error else 202, json.dumps({"error": error}).encode(), "application/json")

    return Handler


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--wand-only", action="store_true", help="use the XIAO wand's acknowledgment logs")
    parser.add_argument("--tx", help="override the detected wand USB port in wand-only mode")
    parser.add_argument("--open", action="store_true", help="open the dashboard in your browser")
    args = parser.parse_args()
    if args.tx and not args.wand_only:
        parser.error("--tx requires --wand-only.")

    import serial
    from serial.tools import list_ports

    def connect(device):
        link = serial.Serial(baudrate=115200, timeout=0, write_timeout=1, exclusive=True)
        link.port = device
        link.dtr = False
        link.rts = False
        link.open()
        return link

    log_path = event_log_path("ir-test-dashboard")
    address = f"127.0.0.1:{args.port}"
    with log_path.open("x", encoding="utf-8") as log:
        def discover():
            if args.tx:
                return {"tx": args.tx} if Path(args.tx).exists() else {}
            return find_ports(list_ports.comports(), wand_only=args.wand_only)

        dashboard = Dashboard(log, discover, connect, wand_only=args.wand_only)
        evidence = "wand_acknowledgments" if args.wand_only else "receiver_logs"
        dashboard.record("run_start", evidence=evidence)
        with ThreadingHTTPServer(("127.0.0.1", args.port), handler_for(dashboard, address)) as server:
            worker = Thread(target=dashboard.run)
            worker.start()
            print(f"Dashboard: http://{address}\nSerial log: {log_path}", flush=True)
            if args.open:
                webbrowser.open(f"http://{address}")
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                pass
            finally:
                dashboard.stop.set()
                worker.join()
                dashboard.record("run_end", counts=dashboard.counts)


if __name__ == "__main__":
    main()
