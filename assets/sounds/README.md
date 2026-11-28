# Custom wand sounds

Put MP3 or WAV sources here (they are not part of the sketch). Convert them to the
wand's flash clips (mono, 48 kHz, 16-bit, max 3 s each; needs `ffmpeg`):

```sh
python3 scripts/pcm_clip.py --out bench/Deluminator/src/wand/clips.h \
  [--capture a.mp3] [--release b.mp3] [--ambiguous c.wav] [--empty d.wav] [--fizzle e.wav]
```

Cues without a clip keep the generated sound. A full-scale clip plays with a peak of
`ClipPeak` (16000 of 32767) in [Config.h](../../bench/Deluminator/Config.h); generated cues
use `AudioPeak`. Normalise sources to full scale and lower `ClipPeak` if clips are too loud. Recompile and upload the wand afterwards.
Each second of audio costs about 96 KB of flash. The lamp builds do not include clips.
