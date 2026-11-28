import unittest

from scripts import pcm_clip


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


if __name__ == "__main__":
    unittest.main()
