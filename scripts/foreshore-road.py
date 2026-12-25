"""Generate a wraparound aggregate surface and the freewheel sound."""
import wave
import numpy as np
from PIL import Image

rng = np.random.default_rng(4513)
size = 2048
grit = rng.normal(110, 25, (size, size))
for scale in [2, 8, 16, 64, 128]:
    block = size // scale
    values = rng.normal(0, 8 if scale < 10 else 4, (block, block))
    wrapped = Image.fromarray(np.pad(values, 1, mode="wrap").astype("f"))
    grit += np.array(wrapped.resize((size + 2 * scale,) * 2, Image.Resampling.BICUBIC))[scale:-scale, scale:-scale]
Image.fromarray(grit.clip(0, 255).astype("B")).convert("RGB").save("road.png")
with wave.open("wheels.wav", "wb") as wav:
    wav.setparams((1, 2, 44100, 0, 'NONE', ''))
    noise = rng.normal(size=44100*4)
    sound = sum(np.roll(noise, shift) for shift in range(34)) * 435
    sound += noise*285 + np.roll(sound, 58)*.45
    wav.writeframes(sound.astype("<i2").tobytes())
