from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from scripts import ir_observer


class LogPathTests(unittest.TestCase):
    def test_default_logs_go_under_the_project_and_create_the_run_directory(self):
        self.assertEqual(ir_observer.RUN_LOG_DIR,
                         Path(ir_observer.__file__).resolve().parents[1] / "artifacts/bench/runs")
        with TemporaryDirectory() as tmp:
            run_dir = Path(tmp) / "artifacts/bench/runs"
            with patch.object(ir_observer, "RUN_LOG_DIR", run_dir):
                for prefix in ("ir-test", "ir-test-dashboard"):
                    with self.subTest(prefix=prefix):
                        path = ir_observer.event_log_path(prefix)
                        self.assertEqual(path.parent, run_dir)
                        self.assertRegex(path.name, rf"^{prefix}-\d{{8}}-\d{{6}}-\d{{6}}\.jsonl$")
                        with path.open("x", encoding="utf-8"):
                            pass

    def test_explicit_log_path_is_used_as_given(self):
        path = Path("custom/run.jsonl")
        self.assertEqual(ir_observer.event_log_path("ir-test", path), path)
