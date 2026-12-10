"""Generate the brief wooden tap used when an accepted chess move lands."""
from math import exp, sin, tau
from pathlib import Path
from random import Random
from struct import pack
from tempfile import TemporaryDirectory
import wave
import aud

destination = Path(__file__).resolve().parents[1] / "FieldChess" / "data" / "chess_move.ogg"
rate = 44100
rng = Random(107)
samples = bytearray()
for n in range(round(0.13 * rate)):
    t = n / rate
    onset = min(1.0, t * 2800)
    body = (0.32 * sin(tau * 725 * t) * exp(-t * 112)
            + 0.19 * sin(tau * 1121 * t) * exp(-t * 165)
            + rng.uniform(-0.19, 0.19) * exp(-t * 420))
    vibration = max(0, t - .012)
    if t >= 0.012:
        body += 0.09 * sin(tau * 495 * vibration) * exp(-vibration * 93)
    samples.extend(pack("<h", round(32767 * onset * body)))

with TemporaryDirectory() as work:
    source = str(Path(work) / "chess_move.wav")
    with wave.open(source, "wb") as file:
        file.setparams((1, 2, rate, 0, "NONE", "not compressed"))
        file.writeframes(samples)
    aud.Sound(source).write(str(destination), rate, aud.CHANNELS_MONO,
                            aud.FORMAT_FLOAT32, aud.CONTAINER_OGG,
                            aud.CODEC_VORBIS, 96000, 4096)
