#!/usr/bin/env python3
"""Writes the built-in alarm sounds beside this script: fall.wav, a falling
two-tone call, rise.wav, a short rising chime, and warning.wav, three short
beeps. Run it again only to change
them; the WAV files are kept in git."""

import math
import os
import struct
import wave

RATE = 44100
VOLUME = 0.6
FADE_S = 0.01


def tone(freq, seconds, decay=0.0):
    """A sine with soft ends; 'decay' makes it die away like a bell."""
    count = int(RATE * seconds)
    fade = int(RATE * FADE_S)
    samples = []
    for i in range(count):
        edge = min(1.0, i / fade, (count - 1 - i) / fade)
        bell = math.exp(-decay * i / RATE)
        value = math.sin(2 * math.pi * freq * i / RATE)
        # A little of the octave makes it carry better on small speakers.
        value = 0.8 * value + 0.2 * math.sin(4 * math.pi * freq * i / RATE)
        samples.append(VOLUME * edge * bell * value)
    return samples


def silence(seconds):
    return [0.0] * int(RATE * seconds)


def write(name, samples):
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), name)
    with wave.open(path, "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(b"".join(struct.pack("<h", int(s * 32767)) for s in samples))


def main():
    fall = []
    for _ in range(3):
        fall += tone(880, 0.25) + tone(587, 0.35) + silence(0.12)
    write("fall.wav", fall)

    rise = []
    for freq in (523, 659, 784):
        rise += tone(freq, 0.18, decay=4.0)
    rise += tone(1047, 0.5, decay=5.0)
    write("rise.wav", rise)

    warning = []
    for _ in range(3):
        warning += tone(988, 0.1) + silence(0.08)
    write("warning.wav", warning)


if __name__ == "__main__":
    main()
