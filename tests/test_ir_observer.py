import unittest

from scripts.ir_observer import Observer, score_trial


class TrialTests(unittest.TestCase):
    def test_matching_sessions_count_once_and_old_frames_are_ignored(self):
        result = score_trial(1, [
            ("tx", "[IR] Starting discovery session 42 at 38 kHz"),
            ("02", "[IR] Valid discovery session 41 at 900 ms"),
            ("01", "[IR] Valid discovery session 42 at 901 ms"),
            ("01", "[IR] Valid discovery session 42 at 902 ms"),
            ("tx", "[DISCOVERY] TARGET_ACQUIRED: Lamp 01"),
        ])
        self.assertEqual(result, ("target_only", [1], "TARGET_ACQUIRED: Lamp 01"))

    def test_cross_hits_are_distinct_from_wrong_only_and_misses(self):
        for lamps, expected in [([], "miss"), ([2], "wrong_only"), ([1, 2], "both")]:
            with self.subTest(lamps=lamps):
                lines = [("tx", "[IR] Starting discovery session 42 at 38 kHz")]
                lines += [(f"{lamp:02}", "[IR] Valid discovery session 42 at 900 ms")
                          for lamp in lamps]
                lines.append(("tx", "[DISCOVERY] NO_TARGET"))
                self.assertEqual(score_trial(1, lines)[0], expected)

    def test_unbounded_or_unconfirmed_trials_are_inconclusive(self):
        start = ("tx", "[IR] Starting discovery session 10 at 38 kHz")
        end = ("tx", "[DISCOVERY] NO_TARGET")
        for lines in ([], [start], [end], [start, start, end], [end, start]):
            with self.subTest(lines=lines):
                self.assertEqual(score_trial(2, lines)[0], "inconclusive")

    def test_four_lamp_trials_score_every_configured_receiver(self):
        receivers = ("01", "02", "03", "04")
        start = ("tx", "[IR] Starting discovery session 42 at 38 kHz")
        end = ("tx", "[DISCOVERY] TARGET_ACQUIRED: Lamp 04")
        hit = "[IR] Valid discovery session 42 at 900 ms"
        for lamps, expected in [([4], "target_only"), ([3], "wrong_only"),
                                ([1, 3, 4], "multiple"), ([1, 2, 3, 4], "multiple")]:
            with self.subTest(lamps=lamps):
                lines = [start, *((f"{lamp:02}", hit) for lamp in lamps), end]
                self.assertEqual(score_trial(4, lines, receivers),
                                 (expected, lamps, "TARGET_ACQUIRED: Lamp 04"))

    def test_wand_only_scores_acknowledgments_for_all_four_lamps(self):
        start = ("tx", "[IR] Starting discovery session 42 at 38 kHz")
        cases = [
            ([], "NO_TARGET", "miss"),
            ([4], "TARGET_ACQUIRED: Lamp 04", "target_only"),
            ([2], "TARGET_ACQUIRED: Lamp 02", "wrong_only"),
            ([1, 2, 3, 4], "AMBIGUOUS_TARGET", "multiple"),
            ([1, 3], "TARGET_ACQUIRED: Lamp 03", "inconclusive"),
        ]
        for lamps, result, outcome in cases:
            with self.subTest(lamps=lamps, result=result):
                lines = [start]
                lines.extend(("tx", f"[ESP-NOW] Lamp {lamp:02} responded from 12:34:56:78:90:AB")
                             for lamp in lamps)
                lines.append(("tx", f"[DISCOVERY] {result}"))
                self.assertEqual(score_trial(4, lines, ()), (outcome, lamps, result))

    def test_classic_esp32_receiver_status_uses_gpio15(self):
        observer = Observer(dict.fromkeys(("01", "02", "03", "04")), None)
        observer.check_receivers([
            (lamp, f"[LAMP {lamp}] Listening on GPIO{pin}. Send ? for commands.")
            for lamp, pin in [("01", 4), ("02", 4), ("03", 4), ("04", 15)]
        ])
