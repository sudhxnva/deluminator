import array
import io
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr
from pathlib import Path
from unittest import mock

from scripts import pcm_clip


def s16le(samples):
    data = array.array("h", samples)
    if sys.byteorder == "big":
        data.byteswap()
    return data.tobytes()


class RenderHeaderTests(unittest.TestCase):
    def test_clip_is_rendered_with_frames_macro_and_samples(self):
        text = pcm_clip.render_header({"capture": [0, 1, -1]})
        self.assertIn("kClipCaptureFrames = 3", text)
        self.assertIn("DELUMINATOR_HAS_CLIP_CAPTURE", text)
        self.assertIn("kClipCapture[]", text)
        for value in ("0", "1", "-1"):
            self.assertRegex(text, rf"[{{\s,]{value}[,\s}}]")

    def test_no_clips_defines_no_macro(self):
        self.assertNotIn("DELUMINATOR_HAS_CLIP_", pcm_clip.render_header({}))

    def test_clip_longer_than_three_seconds_is_rejected(self):
        with self.assertRaises(ValueError):
            pcm_clip.render_header({"capture": [0] * (3 * 48000 + 1)})

    def test_three_second_clip_is_accepted(self):
        pcm_clip.render_header({"capture": [0] * (3 * 48000)})


class DecodeTests(unittest.TestCase):
    def test_decode_returns_samples_including_negative(self):
        done = subprocess.CompletedProcess(args=[], returncode=0, stdout=s16le([0, 1200, -32768, 32767]), stderr=b"")
        with mock.patch.object(pcm_clip.subprocess, "run", return_value=done) as run:
            self.assertEqual(pcm_clip.decode("clip.wav"), [0, 1200, -32768, 32767])
        command = run.call_args.args[0]
        self.assertIn("s16le", command)
        self.assertIn("48000", command)

    def test_empty_decode_is_rejected(self):
        done = subprocess.CompletedProcess(args=[], returncode=0, stdout=b"", stderr=b"")
        with mock.patch.object(pcm_clip.subprocess, "run", return_value=done):
            with self.assertRaises(ValueError):
                pcm_clip.decode("silent.wav")


class MainErrorTests(unittest.TestCase):
    def run_main(self, side_effect):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "clips.h"
            err = io.StringIO()
            with mock.patch.object(pcm_clip.subprocess, "run", side_effect=side_effect), redirect_stderr(err):
                with self.assertRaises(SystemExit) as exit_info:
                    pcm_clip.main(["--out", str(out), "--capture", "a.mp3"])
            self.assertFalse(out.exists())
        self.assertNotEqual(exit_info.exception.code, 0)
        return err.getvalue()

    def test_missing_ffmpeg_exits_with_clear_message(self):
        message = self.run_main(FileNotFoundError(2, "No such file or directory", "ffmpeg"))
        self.assertIn("ffmpeg", message)
        self.assertNotIn("Traceback", message)

    def test_ffmpeg_failure_prints_its_stderr(self):
        failure = subprocess.CalledProcessError(1, ["ffmpeg"], output=b"", stderr=b"a.mp3: Invalid data found\n")
        message = self.run_main(failure)
        self.assertIn("a.mp3: Invalid data found", message)

    def test_empty_clip_exits_with_clear_message(self):
        done = subprocess.CompletedProcess(args=[], returncode=0, stdout=b"", stderr=b"")
        message = self.run_main(lambda *args, **kwargs: done)
        self.assertIn("a.mp3", message)


if __name__ == "__main__":
    unittest.main()
