import unittest

from scripts.ir_observer import score_wireless_trial


class WirelessTrialTests(unittest.TestCase):
    def test_report_matches_request_and_lamps_match_session(self):
        lines = [
            ("01", "[REMOTE] Result 90 session 12 state 0 lamp 0"),
            ("01", "[IR] Valid discovery session 13 at 12 ms"),
            ("02", "[IR] Valid discovery session 12 at 12 ms"),
            ("01", "[REMOTE] Result 91 session 13 state 1 lamp 1"),
        ]
        self.assertEqual(score_wireless_trial(1, 91, lines),
                         ("target_only", [1], "TARGET_ACQUIRED: Lamp 01"))

    def test_missing_report_is_not_a_miss(self):
        self.assertEqual(score_wireless_trial(2, 91, []), ("inconclusive", [], None))
        self.assertEqual(score_wireless_trial(2, 91, [
            ("01", "[REMOTE] Result 91 session 13 state 0 lamp 0"),
        ]), ("miss", [], "NO_TARGET"))
