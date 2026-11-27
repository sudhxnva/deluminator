from io import StringIO
import json
from types import SimpleNamespace
import unittest

from scripts.ir_dashboard import Dashboard, find_ports


def usb(device, serial_number=None, vid=0x303A, pid=0x1001):
    return SimpleNamespace(device=device, serial_number=serial_number, vid=vid, pid=pid)


class DeviceTests(unittest.TestCase):
    def test_receivers_follow_hardware_identity_after_ports_change(self):
        ports = [
            usb("/dev/cu.usbmodem1101", "e0:72:a1:21:42:60"),
            usb("/dev/cu.usbmodem2101", "90:70:69:AD:78:18"),
            usb("/dev/cu.usbmodem3101", "unknown"),
        ]
        self.assertEqual(find_ports(ports), {
            "01": "/dev/cu.usbmodem2101", "02": "/dev/cu.usbmodem1101",
        })

    def test_recognizes_the_classic_wand_bridge_once(self):
        ports = [
            usb("/dev/cu.usbserial-0001", "0001", 0x10C4, 0xEA60),
            usb("/dev/cu.SLAB_USBtoUART", "0001", 0x10C4, 0xEA60),
        ]
        self.assertEqual(find_ports(ports), {"tx": "/dev/cu.usbserial-0001"})

    def test_wand_only_uses_the_xiao_identity(self):
        ports = [
            usb("/dev/cu.usbmodem101", "44:bd:8d:70:d8:34"),
            usb("/dev/cu.usbmodem2101", "90:70:69:AD:78:18"),
        ]
        self.assertEqual(find_ports(ports, wand_only=True), {"tx": "/dev/cu.usbmodem101"})

    def test_wand_only_dashboard_queues_all_four_shots_using_the_wand(self):
        for action in ("01", "02", "03", "04"):
            with self.subTest(action=action):
                dashboard = Dashboard(StringIO(), lambda: {}, None, wand_only=True)
                self.assertIsNotNone(dashboard.enqueue(action))
                dashboard.devices["tx"]["ready"] = True
                self.assertIsNone(dashboard.enqueue(action))
                self.assertEqual(dashboard.actions.get_nowait(), action)
        self.assertIsNotNone(dashboard.enqueue("radio"))

    def test_targeting_run_counts_ten_scored_shots_per_lamp_and_saves_summary(self):
        log = StringIO()
        dashboard = Dashboard(log, lambda: {}, None, wand_only=True)
        dashboard.devices["tx"]["ready"] = True
        dashboard.perform("targeting-6")
        self.assertIsNotNone(dashboard.enqueue("targeting-9"))
        dashboard.record("trial_result", target=1, outcome="inconclusive")
        for target in range(1, 5):
            dashboard.record("trial_result", target=target, outcome="wrong_only")
            dashboard.record("trial_result", target=target, outcome="multiple")
            dashboard.record("trial_result", target=target, outcome="miss")
            for _ in range(7):
                dashboard.record("trial_result", target=target, outcome="target_only")
            self.assertIsNotNone(dashboard.enqueue(f"{target:02}"))
        snapshot = json.loads(dashboard.snapshot())
        self.assertEqual(snapshot["targeting_runs"]["6"]["scored"], 40)
        self.assertEqual(snapshot["targeting_runs"]["6"]["counts"]["01"], {
            "inconclusive": 1, "wrong_only": 1, "multiple": 1, "miss": 1, "target_only": 7
        })
        events = [json.loads(line) for line in log.getvalue().splitlines()]
        self.assertEqual(events[-1]["event"], "targeting_run_end")
        self.assertEqual(events[-1]["distance_ft"], 6)
        self.assertEqual(events[-1]["spacing_ft"], 2)
        self.assertEqual(events[1]["targeting_distance_ft"], 6)
        self.assertIsNone(dashboard.enqueue("targeting-9"))
        dashboard.perform(dashboard.actions.get_nowait())
        self.assertEqual(json.loads(dashboard.snapshot())["targeting_runs"]["9"]["scored"], 0)
