#!/usr/bin/env python3
"""
Writes the demo's sample track, its two video clips, its animated GIF and one
of its pictures. Re-run to regenerate all of them, or the ones named:

    python3 media/make_media_samples.py [music] [race] [lighthouse] [run] [dice]

All five are the project's own work - drawn and composed here, with nothing
recorded, downloaded or taken from a font - so the demo and the packages that
carry media/ may be published anywhere.

    audios/morning-light.mp3       64 s of music, stereo: plucked chords from
                                   the first second (the audio pages show the
                                   first eight), then bass, drums and a melody,
                                   so that level, waveform and spectrum change.
    videos/sailing-race.mp4        20 s, 1280 x 720: three sailing boats and a
                                   finish line, with sound.
    videos/lighthouse-night.mp4    20 s, 720 x 1280 (upright, as a phone
                                   films): a turning beam over the sea, with
                                   sound.
    images/morning-run.gif         twelve frames, one stride, without a seam.
    images/game-night.jpg          coloured dice on a table, ray traced.

Needs NumPy, Pillow and ffmpeg (libx264, aac, libmp3lame). The pictures and
the sound are the same on every run; the bytes of the encoded files depend on
the versions of ffmpeg and Pillow.
"""
import math
import multiprocessing
import os
import subprocess
import sys
import tempfile
import wave

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
RATE = 44100
FPS = 30
TAU = 2 * math.pi


# ===== SOUND =====

def midi(note):
    return 440.0 * 2.0 ** ((note - 69) / 12.0)


class Track:
    """A stereo buffer that notes are added to."""

    def __init__(self, seconds):
        self.data = np.zeros((int(seconds * RATE), 2))

    def add(self, at, sound, level=1.0, pan=0.0):
        start = int(at * RATE)
        sound = sound[:max(0, len(self.data) - start)]
        angle = (pan + 1) * math.pi / 4
        self.data[start:start + len(sound), 0] += sound * level * math.cos(angle)
        self.data[start:start + len(sound), 1] += sound * level * math.sin(angle)

    def reverb(self, amount, seconds, seed):
        """A room: the sound folded with noise that dies away."""
        rng = np.random.default_rng(seed)
        n = int(seconds * RATE)
        t = np.arange(n) / RATE
        room = rng.standard_normal((n, 2)) * np.exp(-t * 6.0 / seconds)[:, None]
        total = np.cumsum(room, axis=0)
        room = total - np.vstack([np.zeros((6, 2)), total[:-6]])      # a mean of six: the hiss taken off
        room /= np.sqrt((room ** 2).sum(axis=0))
        size = len(self.data) + n
        for channel in range(2):
            wet = np.fft.irfft(np.fft.rfft(self.data[:, channel], size) * np.fft.rfft(room[:, channel], size), size)
            self.data[:, channel] += amount * wet[:len(self.data)]

    def finish(self, fade_in, fade_out, peak=0.89):
        t = np.arange(len(self.data)) / RATE
        end = len(self.data) / RATE
        ramp = np.clip(t / max(fade_in, 1e-3), 0, 1) * np.clip((end - t) / max(fade_out, 1e-3), 0, 1)
        self.data *= ramp[:, None]
        self.data = np.tanh(self.data / np.abs(self.data).max() * 0.7)
        self.data *= peak / np.abs(self.data).max()
        return self

    def write(self, path):
        with wave.open(path, "wb") as f:
            f.setnchannels(2)
            f.setsampwidth(2)
            f.setframerate(RATE)
            f.writeframes((self.data * 32767).astype("<i2").tobytes())


def seconds_of(length):
    return np.arange(int(length * RATE)) / RATE


def pluck(note, length):
    """A struck string: the high partials die first."""
    t = seconds_of(length)
    f = midi(note)
    sound = sum(np.sin(TAU * f * k * math.sqrt(1 + 0.0004 * k * k) * t) * np.exp(-t * (1.6 + 1.1 * k)) / k ** 1.25
                for k in range(1, 11) if f * k < 15000)
    return sound * np.clip(t / 0.004, 0, 1) * np.clip((length - t) / 0.05, 0, 1)


def pad(note, length):
    """A slow, wide chord tone."""
    t = seconds_of(length)
    f = midi(note)
    sound = np.zeros_like(t)
    for detune, phase in ((0.9975, 0.0), (1.0, 1.7), (1.0028, 3.1)):
        for k in range(1, 7):
            sound += np.sin(TAU * f * detune * k * t + phase * k + 0.25 * np.sin(TAU * 0.23 * t + phase)) / k ** 1.9
    swell = np.clip(t / 0.9, 0, 1) * np.clip((length - t) / 0.9, 0, 1)
    return sound / 3 * np.sin(swell * math.pi / 2) ** 2


def bell(note, length):
    t = seconds_of(length)
    f = midi(note)
    sound = sum(level * np.sin(TAU * f * ratio * t) * np.exp(-t * decay)
                for ratio, level, decay in ((1, 1.0, 1.9), (2.0, 0.45, 2.6), (3.01, 0.22, 4.2), (5.4, 0.1, 7.5)))
    return sound * np.clip(t / 0.006, 0, 1) * np.clip((length - t) / 0.05, 0, 1)


def bass(note, length):
    t = seconds_of(length)
    f = midi(note)
    sound = np.sin(TAU * f * t) + 0.35 * np.sin(TAU * 2 * f * t) + 0.12 * np.sin(TAU * 3 * f * t)
    return sound * np.clip(t / 0.012, 0, 1) * np.exp(-t * 0.8) * np.clip((length - t) / 0.06, 0, 1)


def kick():
    t = seconds_of(0.35)
    return np.sin(TAU * (48 * t + 9 * (1 - np.exp(-t * 28)))) * np.exp(-t * 11)


def noise_hit(seed, length, decay, soften):
    """A shaker, a hat or a clap: noise without its low part."""
    t = seconds_of(length)
    noise = np.random.default_rng(seed).standard_normal(len(t))
    low = np.convolve(noise, np.ones(soften) / soften, "same")
    return (noise - low) * np.exp(-t * decay) * np.clip(t / 0.002, 0, 1)


def surf(length, seed, period):
    """Waves on a shore: noise that is louder and brighter as each one breaks."""
    n = int(length * RATE)
    rng = np.random.default_rng(seed)
    t = np.arange(n) / RATE
    spectrum = np.fft.rfft(rng.standard_normal(n))
    f = np.fft.rfftfreq(n, 1 / RATE)
    dark = np.fft.irfft(spectrum * (1 / (1 + (f / 260) ** 2)) * (f > 35), n)
    bright = np.fft.irfft(spectrum * (f / (f + 400)) * (1 / (1 + (f / 3200) ** 2)), n)
    swell = (0.5 + 0.5 * np.sin(TAU * t / period - 1.2)) ** 2.2
    return dark / dark.std() * (0.35 + 0.4 * swell) + bright / bright.std() * 0.5 * swell


# D major, 90 beats a minute: a bar of four beats is 2.667 s, 24 bars are 64 s.
CHORDS = [(50, 57, 62, 66, 69), (47, 54, 59, 62, 66), (43, 50, 59, 62, 67), (45, 52, 57, 61, 64)]
MELODY = [  # one entry for each eighth note of four bars; None is a rest
    78, None, 76, 74, None, 69, 71, 74, 73, None, None, 71, 74, None, 78, None,
    79, None, 78, 74, None, 71, 74, 76, 76, None, 73, None, 69, None, None, None]


def morning_light():
    beat = 60 / 90
    bar = 4 * beat
    track = Track(24 * bar)
    for n in range(24):
        chord = CHORDS[n % 4]
        at = n * bar
        last = n == 23
        full = 8 <= n < 20
        for i, step in enumerate((0, 2, 3, 4, 2, 3, 4, 3) if not last else (0, 2, 3, 4)):
            note = chord[step] + (12 if step else 0)
            swing = 0.02 * (i % 2)
            track.add(at + i * beat / 2 + swing, pluck(note, 2.4), (0.34 if i % 4 else 0.44), -0.35 + 0.1 * i)
        if n >= 2:
            for k, note in enumerate(chord[1:4]):
                track.add(at, pad(note + 12, bar + 0.6), 0.09 if n < 8 else 0.13, (-0.6, 0.0, 0.6)[k])
        if n >= 4 and not last:
            for start, length in ((0, 1.4), (1.5, 0.45), (2.5, 1.4)):
                track.add(at + start * beat, bass(chord[0] - 12 if chord[0] > 45 else chord[0], length * beat), 0.42)
        if 6 <= n < 22:
            for k in range(8):
                track.add(at + k * beat / 2, noise_hit(100 + k, 0.09, 60 if k % 2 else 38, 9), 0.035, 0.3)
        if full:
            for k in (0, 2.5):
                track.add(at + k * beat, kick(), 0.6)
            for k in (1, 3):
                track.add(at + k * beat, noise_hit(200 + k, 0.2, 24, 21), 0.085, -0.1)
        if n >= 8 and not last:
            for k, note in enumerate(MELODY[(n % 4) * 8:(n % 4) * 8 + 8]):
                if note is not None:
                    track.add(at + k * beat / 2, bell(note + (12 if 16 <= n < 20 else 0), 1.9), 0.2, 0.2)
    track.reverb(0.22, 2.2, 7)
    return track.finish(0.0, 3.0)


def race_sound():
    beat = 60 / 132
    track = Track(20)
    track.add(0, surf(20, 3, 3.1), 0.05, -0.4)
    track.add(0, surf(20, 4, 3.7), 0.05, 0.4)
    chords = [(45, 57, 61, 64), (42, 54, 57, 61), (38, 50, 54, 57), (40, 52, 56, 59)]
    for n in range(int(18.4 / (4 * beat))):
        at, chord = n * 4 * beat, chords[n % 4]
        for i in range(8):
            track.add(at + i * beat / 2, pluck(chord[1 + (0, 1, 2, 1, 0, 2, 1, 2)[i]] + 12, 0.9), 0.3, 0.5 - 0.14 * i)
            track.add(at + i * beat / 2, noise_hit(30 + i, 0.07, 60, 9), 0.05, 0.3)
            track.add(at + i * beat / 2, bass(chord[0] + (0 if i % 2 == 0 else 12), beat / 2 * 0.9), 0.32)
        for k in (0, 2):
            track.add(at + k * beat, kick(), 0.6)
            track.add(at + (k + 1) * beat, noise_hit(60 + k, 0.2, 24, 21), 0.12)
    for k, note in enumerate((69, 73, 76, 81)):          # over the line
        track.add(RACE_FINISH + k * 0.11, bell(note + 12, 3.0), 0.4, -0.3 + 0.2 * k)
    track.reverb(0.12, 1.2, 8)
    return track.finish(0.3, 1.2, 0.8)


def lighthouse_sound():
    track = Track(20)
    track.add(0, surf(20, 11, 6.6), 0.13, -0.5)
    track.add(0, surf(20, 12, 7.9), 0.13, 0.5)
    for n, chord in enumerate(((45, 52, 57, 60), (41, 48, 57, 60), (48, 55, 60, 64), (43, 50, 55, 59))):
        for k, note in enumerate(chord):
            track.add(n * 5, pad(note, 5.8), 0.16, -0.6 + 0.4 * k)
    for at, note in ((1.0, 76), (3.5, 72), (6.0, 77), (8.5, 72), (11.0, 79), (13.5, 76), (16.0, 74)):
        track.add(at, bell(note, 3.5), 0.13, 0.25)
    track.reverb(0.3, 2.6, 9)
    return track.finish(0.8, 1.5, 0.7)


# ===== DRAWING =====

def mix(a, b, k):
    return tuple(int(round(p + (q - p) * k)) for p, q in zip(a, b))


def gradient(width, height, stops):
    """A vertical run of colours: [(0..1, colour), ...]."""
    y = np.linspace(0, 1, height)
    at = [s[0] for s in stops]
    rows = np.stack([np.interp(y, at, [s[1][c] for s in stops]) for c in range(3)], axis=1)
    return Image.fromarray(np.repeat(rows[:, None, :], width, axis=1).round().astype(np.uint8), "RGB")


def curve(p0, c, p1, steps=14):
    """A quadratic curve as points."""
    return [((1 - t) ** 2 * p0[0] + 2 * t * (1 - t) * c[0] + t * t * p1[0],
             (1 - t) ** 2 * p0[1] + 2 * t * (1 - t) * c[1] + t * t * p1[1])
            for t in (i / steps for i in range(steps + 1))]


class Pen:
    """ImageDraw at a multiple of the final size, which smooths the edges."""

    def __init__(self, image, scale):
        self.draw = ImageDraw.Draw(image)
        self.k = scale

    def poly(self, points, fill):
        self.draw.polygon([(x * self.k, y * self.k) for x, y in points], fill=fill)

    def line(self, points, fill, width):
        points = [(x * self.k, y * self.k) for x, y in points]
        w = max(1, round(width * self.k))
        self.draw.line(points, fill=fill, width=w, joint="curve")
        r = w / 2
        if w > 3:
            for x, y in (points[0], points[-1]):
                self.draw.ellipse((x - r, y - r, x + r, y + r), fill=fill)

    def disc(self, x, y, rx, fill, ry=None):
        ry = rx if ry is None else ry
        self.draw.ellipse(((x - rx) * self.k, (y - ry) * self.k, (x + rx) * self.k, (y + ry) * self.k), fill=fill)


def placed(points, x, y, scale, turn):
    c, s = math.cos(turn) * scale, math.sin(turn) * scale
    return [(x + px * c - py * s, y + px * s + py * c) for px, py in points]


def wave_edge(width, y, height, length, shift, step=8):
    """The top of a strip of water."""
    return [(x, y + height * (math.sin(TAU * (x + shift) / length) + 0.45 * math.sin(TAU * (x + shift) / (length * 0.43) + 1.3)))
            for x in range(-step, width + 2 * step, step)]


# ===== THE SAILING RACE =====

RACE = (1280, 720)
RACE_SECONDS = 20
RACE_FINISH = 14.6                    # the winner is over the line
BOATS = [                             # lane, size, sail, jib, stripes on the sail
    (418, 0.74, (244, 180, 26), (255, 226, 140), 1),
    (508, 1.02, (214, 48, 49), (255, 176, 160), 2),
    (628, 1.42, (22, 110, 190), (160, 208, 244), 3)]


def boat_x(index, t):
    """Where on the screen a boat is: the red one overtakes and wins."""
    s = min(1.0, max(0.0, (t - 2) / 12))
    s = s * s * (3 - 2 * s)
    start, end = ((900, 610), (330, 860), (640, 330))[index]
    return start + (end - start) * s + 14 * math.sin(0.7 * t + 2 * index)


def draw_boat(pen, index, t):
    lane, size, sail, jib, stripes = BOATS[index]
    x = boat_x(index, t)
    phase = 1.9 * t + 2.1 * index
    y = lane + 5 * size * math.sin(phase)
    turn = 0.07 + 0.035 * math.sin(phase + 0.9)

    def at(points):
        return placed(points, x, y, size, turn)

    for i in range(9):                                       # the wake
        back = 78 + i * 21
        wobble = 2.5 * math.sin(5 * t + i * 1.7)
        pen.disc(x - back * size, lane + (14 + wobble) * size, (15 - i * 0.9) * size,
                 mix((255, 255, 255), (58, 146, 190), 0.25 + i * 0.075), (4.2 - 0.3 * i) * size)
    pen.line(at([(4, -4), (4, -196)]), (92, 64, 44), 4 * size)
    main = [(0, -190)] + curve((0, -190), (-64, -96), (-86, -22)) + [(0, -18)]
    pen.poly(at(main), sail)
    for k in range(stripes):                                 # the boat's sign
        top = -92 + 17 * k
        pen.poly(at([(-14, top), (-14, top + 9), (-34 - k * 3, top + 9), (-31 - k * 3, top)]), (255, 255, 255))
    pen.line(at([(0, -18), (-88, -21)]), (92, 64, 44), 3 * size)
    pen.poly(at([(9, -172)] + curve((9, -172), (44, -84), (82, -14)) + [(12, -16)]), jib)
    flutter = 5 * math.sin(9 * t + index)
    pen.poly(at([(4, -198), (4, -186), (-26, -190 + flutter)]), (255, 255, 255))
    for k, shirt in ((-46, (255, 255, 255)), (-24, (250, 210, 90))):      # the crew, leaning out
        pen.line(at([(k, -8), (k - 6, -24)]), shirt, 9 * size)
        pen.disc(*at([(k - 8, -34)])[0], 6 * size, (222, 170, 134))
    hull = [(-84, -12), (96, -14)] + curve((96, -14), (74, 16), (38, 20)) + curve((-60, 20), (-80, 12), (-84, -12))
    pen.poly(at(hull), (250, 250, 248))
    pen.poly(at([(-83, -4), (89, -5), (82, 3), (-81, 3)]), sail)
    pen.disc(x + 84 * size, lane + 12 * size, 17 * size, (232, 246, 250), 5 * size)      # the bow wave


def finish_line(pen, t, front):
    """Two posts and a rope of floats, slanting towards the viewer."""
    x = 852 + (RACE_FINISH - t) * 230
    if not -260 < x < 1560:
        return
    far, near = (x + 60, 392), (x - 40, 690)
    if not front:
        pen.line([(far[0], far[1]), (far[0], far[1] - 96)], (250, 250, 250), 5)
        flag(pen, far[0], far[1] - 96, 0.7, t)
        for i in range(1, 7):
            k = i / 14
            pen.disc(far[0] + (near[0] - far[0]) * k, far[1] + (near[1] - far[1]) * k, 6, (255, 120, 40), 4)
    else:
        for i in range(8, 14):
            k = i / 14
            pen.disc(far[0] + (near[0] - far[0]) * k, far[1] + (near[1] - far[1]) * k, 10, (255, 120, 40), 6)
        pen.line([(near[0], near[1]), (near[0], near[1] - 190)], (250, 250, 250), 9)
        flag(pen, near[0], near[1] - 190, 1.3, t)


def flag(pen, x, y, size, t):
    cell = 16 * size
    for row in range(4):
        for column in range(6):
            def corner(c, r):
                return (x + c * cell, y + r * cell + 4 * size * math.sin(6 * t - c * 0.9) * c / 3)
            pen.poly([corner(column, row), corner(column + 1, row), corner(column + 1, row + 1), corner(column, row + 1)],
                     (26, 30, 38) if (row + column) % 2 else (252, 252, 252))


def race_frame(number):
    t = number / FPS
    width, height = RACE
    k = 2
    image = gradient(width * k, height * k, [(0, (74, 160, 222)), (0.42, (196, 230, 246)), (0.46, (228, 243, 247)), (1, (228, 243, 247))])
    pen = Pen(image, k)
    pen.disc(1040, 112, 58, (255, 246, 206))
    pen.disc(1040, 112, 46, (255, 232, 140))
    for cx, cy, size, speed in ((160, 120, 1.0, 9), (620, 78, 0.7, 6), (930, 190, 0.8, 8), (1370, 140, 1.1, 10)):
        x = (cx - speed * t + 200) % 1680 - 200
        for dx, dy, r in ((-52, 8, 26), (-18, -8, 36), (24, -2, 32), (58, 10, 22)):
            pen.disc(x + dx * size, cy + dy * size, r * size, (255, 255, 255))
        pen.poly([(x - 70 * size, cy + 14 * size), (x + 74 * size, cy + 14 * size), (x + 66 * size, cy + 33 * size), (x - 62 * size, cy + 33 * size)], (255, 255, 255))
    for speed, base, tall, colour, seed in ((10, 344, 62, (142, 178, 196), 0.0), (22, 346, 36, (86, 146, 122), 2.4)):
        ridge = [(x, base - tall * max(0.0, 0.42 + 0.4 * math.sin((x + speed * t) / 170 + seed) + 0.22 * math.sin((x + speed * t) / 61 + 2 * seed)))
                 for x in range(-10, width + 20, 10)]
        pen.poly(ridge + [(width + 10, 360), (-10, 360)], colour)
    # Strips of water from the horizon to the viewer, each boat between two.
    strips = 13
    boats = sorted(range(3), key=lambda i: BOATS[i][0])
    drawn_back = False
    for n in range(strips + 1):
        depth = n / strips
        y = 344 + 400 * depth ** 1.35
        colour = mix((126, 198, 220), (14, 84, 138), depth ** 0.8)
        while boats and BOATS[boats[0]][0] + 8 < y:
            if not drawn_back:
                finish_line(pen, t, False)
                drawn_back = True
            draw_boat(pen, boats.pop(0), t)
        length = 90 + 260 * depth
        edge = wave_edge(width, y, 1.2 + 8 * depth, length, (60 + 260 * depth) * t + 71 * n, 8)
        pen.poly(edge + [(width + 20, height + 20), (-20, height + 20)], colour)
        crest = mix(colour, (255, 255, 255), 0.35)
        if n:
            pen.line(edge, crest, 1.0 + 1.6 * depth)
    finish_line(pen, t, True)
    if t > RACE_FINISH:                                       # paper for the winner
        rng = np.random.default_rng(5)
        age = t - RACE_FINISH
        for i in range(130):
            spin, tint = rng.uniform(3, 9), rng.integers(5)
            vx, vy = rng.normal(0, 95), -abs(rng.normal(250, 95))
            x = boat_x(1, RACE_FINISH) + vx * age * 1.5 + 9 * math.sin(spin * age)
            y = 330 + vy * age + 105 * age * age
            if y < 330 + rng.uniform(150, 330):               # until it falls into the water
                w = 7 * abs(math.cos(spin * age)) + 1.5
                pen.poly([(x - w, y - 4), (x + w, y - 5), (x + w, y + 4), (x - w, y + 5)],
                         ((214, 48, 49), (244, 180, 26), (22, 110, 190), (46, 160, 96), (255, 255, 255))[tint])
    image = image.reduce(k)
    dark = min(1.0, t / 0.4, (RACE_SECONDS - t) / 0.7)
    if dark < 1:
        image = image.point(lambda v: int(v * max(0.0, dark)))
    return image.tobytes()


# ===== THE LIGHTHOUSE AT NIGHT =====

NIGHT = (720, 1280)
NIGHT_SECONDS = 20
LAMP = (232, 470)


def night_frame(number):
    t = number / FPS
    width, height = NIGHT
    k = 2
    image = gradient(width * k, height * k, [(0, (8, 12, 38)), (0.45, (28, 42, 92)), (0.66, (92, 84, 130)), (0.70, (150, 112, 132)), (1, (150, 112, 132))])
    pen = Pen(image, k)
    rng = np.random.default_rng(21)
    for i in range(170):
        x, y, r, phase = rng.uniform(0, width), rng.uniform(0, 1) ** 1.4 * 760, rng.uniform(0.6, 1.9), rng.uniform(0, TAU)
        glow = (0.55 + 0.45 * math.sin(1.6 * t + phase)) * (1 - y / 900)
        behind = image.getpixel((0, int(y * k)))
        pen.disc(x, y, r, mix(behind, (255, 250, 232), max(0.0, glow)))
    pen.disc(560, 220, 62, (250, 244, 222))
    for dx, dy, r in ((-20, -14, 13), (16, 8, 17), (-10, 26, 9), (26, -24, 7)):
        pen.disc(560 + dx, 220 + dy, r, (232, 222, 194))
    age = (t - 6.5) / 0.7                                    # a falling star
    if 0 < age < 1:
        head = (120 + 330 * age, 130 + 120 * age)
        for i in range(12):
            pen.disc(head[0] - i * 7, head[1] - i * 2.55, 2.4 - 0.19 * i, mix((255, 255, 255), (28, 40, 90), i / 12))

    # The beam turns once in ten seconds; seen from the side its length goes
    # with the cosine, and the lamp flares when it points at the viewer.
    light = Image.new("L", (width, height), 0)
    beam = ImageDraw.Draw(light)
    turn = TAU * t / 10 + 0.6
    for side in (0, math.pi):
        reach, facing = math.cos(turn + side), math.sin(turn + side)
        length = 900 * reach
        spread = 46 + 62 * max(0.0, facing)
        for layer, level in ((1.0, 46), (0.62, 44), (0.3, 50)):
            beam.polygon([(LAMP[0], LAMP[1] - 5), (LAMP[0], LAMP[1] + 5),
                          (LAMP[0] + length, LAMP[1] + spread * layer * 1.15),
                          (LAMP[0] + length, LAMP[1] - spread * layer)], fill=level + int(26 * max(0.0, facing)))
    flare = max(0.0, abs(math.sin(turn)) - 0.55) / 0.45
    radius = 20 + 58 * flare
    for i in range(10):
        r = radius * (1 - i / 10)
        beam.ellipse((LAMP[0] - r, LAMP[1] - r, LAMP[0] + r, LAMP[1] + r), fill=int(30 + 21 * i))
    light = light.filter(ImageFilter.GaussianBlur(6))
    # It fades along its length, or a short one would end in a wall.
    away = np.abs(np.arange(width) - LAMP[0])
    fall = np.maximum(np.clip(1.15 - away / max(1.0, abs(900 * math.cos(turn))), 0, 1) ** 1.2,
                      np.clip(1.4 - away / max(1.0, radius), 0, 1))
    light = np.asarray(light, dtype=np.float32) * np.minimum(fall, 1)[None, :]

    horizon = 872
    for n in range(12):                                       # the sea
        depth = n / 11
        y = horizon + 420 * depth ** 1.4
        colour = mix((74, 74, 122), (8, 16, 46), depth ** 0.7)
        edge = wave_edge(width, y, 1.5 + 9 * depth, 80 + 220 * depth, (14 + 34 * depth) * t * (1 if n % 2 else -1) + 97 * n)
        pen.poly(edge + [(width + 20, height + 20), (-20, height + 20)], colour)
        pen.line(edge, mix(colour, (190, 190, 220), 0.3), 1 + 1.2 * depth)
        for i in range(5):                                    # the moon on it
            wobble = 26 * math.sin(1.3 * t + 2.1 * n + 1.7 * i) * (0.4 + depth)
            half = (15 + 7 * math.sin(2.1 * t + 3 * i + n)) * (0.6 + depth)
            pen.line([(560 + wobble - half + (i - 2) * 12, y + 5 + i * 5 * (0.4 + depth)),
                      (560 + wobble + half + (i - 2) * 12, y + 5 + i * 5 * (0.4 + depth))],
                     mix(colour, (250, 238, 204), 0.55 - 0.3 * depth), 1.5 + 1.5 * depth)
    rock = [(-20, 1120), (-20, 906), (40, 872), (120, 850), (170, 838), (300, 838), (352, 862), (420, 880), (452, 930),
            (520, 962), (548, 1010), (610, 1046), (632, 1100)]
    pen.poly(rock + [(632, 1130)], (24, 26, 44))
    for a, b, c in (((60, 890), (130, 930), (110, 1010)), ((330, 880), (372, 940), (356, 1020)), ((450, 958), (500, 1000), (520, 1060)), ((220, 868), (232, 930), (206, 990))):
        pen.line([a, b, c], (50, 54, 82), 3)
    for n in range(6):                                        # surf at the rock's foot
        edge = wave_edge(width, 1086 + 24 * n + 3 * n * n, 9 + n, 210 + 24 * n, (40 + 12 * n) * t + 150 * n)
        pen.poly(edge + [(width + 20, height + 20), (-20, height + 20)], mix((28, 42, 92), (7, 13, 38), n / 5))
        pen.line(edge, (150, 160, 200) if n == 0 else mix((82, 94, 146), (40, 50, 92), n / 5), 4 if n == 0 else 2.5)

    base, top = 842, 520                                      # the tower
    left, right = (172, 292), (198, 266)

    def side(y, which):
        s = (base - y) / (base - top)
        return left[which] + (right[which] - left[which]) * s

    for n in range(6):
        y0, y1 = base - (base - top) * n / 6, base - (base - top) * (n + 1) / 6
        red = n % 2 == 0
        for a, b, shade in ((0.0, 1.0, 0.0), (0.62, 1.0, 0.35), (0.84, 1.0, 0.55)):
            def across(y, k2):
                return side(y, 0) + (side(y, 1) - side(y, 0)) * k2
            colour = (178, 44, 52) if red else (222, 220, 228)
            pen.poly([(across(y0, a), y0), (across(y0, b), y0), (across(y1, b), y1), (across(y1, a), y1)], mix(colour, (20, 22, 52), 0.2 + shade))
    for y in (600, 708):
        pen.poly([(224, y + 26), (224, y + 6)] + curve((224, y + 6), (232, y - 6), (240, y + 6)) + [(240, y + 26)], (255, 214, 120))
    pen.poly([(218, base), (218, 806)] + curve((218, 806), (232, 788), (246, 806)) + [(246, base)], (52, 34, 44))
    pen.poly([(182, 522), (282, 522), (276, 510), (188, 510)], (30, 32, 56))
    for x in range(186, 284, 12):
        pen.line([(x, 510), (x, 494)], (58, 62, 94), 2)
    pen.line([(184, 494), (280, 494)], (58, 62, 94), 3)
    pen.poly([(204, 510), (260, 510), (260, 444), (204, 444)], (255, 236, 170))
    for x in (204, 223, 241, 260):
        pen.line([(x, 510), (x, 444)], (30, 32, 56), 4)
    pen.poly([(194, 446), (270, 446)] + curve((270, 446), (256, 408), (232, 402)) + curve((232, 402), (208, 408), (194, 446)), (150, 34, 44))
    pen.disc(232, 398, 6, (150, 34, 44))
    pen.poly([(48, 872), (48, 812), (142, 812), (142, 856)], (120, 118, 146))              # the keeper's house
    pen.poly([(36, 816), (66, 774), (126, 774), (154, 816)], (104, 34, 48))
    pen.poly([(66, 846), (66, 826), (88, 826), (88, 846)], (255, 214, 120))
    pen.poly([(104, 846), (104, 826), (126, 826), (126, 846)], (255, 214, 120))

    picture = np.asarray(image.reduce(k), dtype=np.float32)
    glow = light[:, :, None] / 255 * np.array([255, 238, 182], dtype=np.float32) * 0.95
    picture = 255 - (255 - picture) * (255 - glow) / 255
    dark = min(1.0, t / 0.6, (NIGHT_SECONDS - t) / 0.8)
    return np.clip(picture * max(0.0, dark), 0, 255).astype(np.uint8).tobytes()


def write_video(name, size, seconds, frame, sound):
    path = os.path.join(HERE, "videos", name)
    with tempfile.TemporaryDirectory() as folder:
        track = os.path.join(folder, "sound.wav")
        sound().write(track)
        encoder = subprocess.Popen(
            ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{size[0]}x{size[1]}",
             "-r", str(FPS), "-i", "-", "-i", track, "-c:v", "libx264", "-profile:v", "main", "-preset", "slow",
             "-crf", "24", "-g", str(FPS * 2), "-pix_fmt", "yuv420p", "-colorspace", "bt709",
             "-color_primaries", "bt709", "-color_trc", "bt709",
             "-vf", "scale=out_color_matrix=bt709:out_range=tv", "-c:a", "aac", "-b:a", "128k",
             "-shortest", "-map_metadata", "-1", "-fflags", "+bitexact", "-movflags", "+faststart", path],
            stdin=subprocess.PIPE)
        with multiprocessing.Pool(max(1, (os.cpu_count() or 2) - 1)) as pool:
            for picture in pool.imap(frame, range(seconds * FPS), chunksize=4):
                encoder.stdin.write(picture)
        encoder.stdin.close()
        if encoder.wait():
            raise SystemExit(f"ffmpeg could not write {path}")
    return path


# ===== THE RUNNER (.gif) =====

# One stride as (hip, knee) angles in degrees, forward positive, for one leg at
# eight moments; the other leg is half a stride behind.
STRIDE = [(28, 14), (12, 24), (-8, 14), (-26, 10), (-22, 62), (6, 108), (38, 92), (46, 44)]


def stride(phase):
    """The pose between two entries of STRIDE, eased round the loop."""
    at = phase % 1.0 * len(STRIDE)
    i, k = int(at), at % 1.0
    p = [STRIDE[(i + d) % len(STRIDE)] for d in (-1, 0, 1, 2)]
    return [0.5 * (2 * p[1][c] + (p[2][c] - p[0][c]) * k + (2 * p[0][c] - 5 * p[1][c] + 4 * p[2][c] - p[3][c]) * k * k
                   + (3 * p[1][c] - p[0][c] - 3 * p[2][c] + p[3][c]) * k ** 3) for c in (0, 1)]


def run_frame(number, frames):
    size, k = 500, 4
    phase = number / frames
    image = Image.new("RGB", (size * k, size * k), (255, 196, 128))
    pen = Pen(image, k)
    for y, colour in ((0, (255, 158, 112)), (70, (255, 174, 118)), (140, (255, 190, 126)), (205, (255, 206, 140)), (262, (255, 222, 160))):
        pen.poly([(0, y), (size, y), (size, size), (0, size)], colour)
    pen.disc(356, 232, 74, (255, 236, 184))
    pen.disc(356, 232, 58, (255, 248, 218))
    # Every layer moves by a whole number of its own periods in one loop.
    for period, base, tall, colour in ((500, 318, 58, (214, 128, 120)), (250, 352, 40, (150, 92, 116))):
        shift = phase * period
        ridge = [(x, base - tall * (0.5 + 0.34 * math.sin(TAU * (x + shift) / period) + 0.2 * math.sin(TAU * 2 * (x + shift) / period + 1.1)))
                 for x in range(-10, size + 11, 5)]
        pen.poly(ridge + [(size + 10, size), (-10, size)], colour)
    pen.poly([(0, 372), (size, 372), (size, size), (0, size)], (74, 58, 92))
    pen.poly([(0, 418), (size, 418), (size, size), (0, size)], (56, 44, 76))
    for n in range(5):                                        # trees beside the road, dashes on it
        x = n * 167 - phase * 167
        pen.line([(x, 374), (x, 338)], (52, 40, 70), 6)
        pen.disc(x, 318, 20, (52, 40, 70), 28)
    for n in range(4):
        x = n * 250 - phase * 500 % 250
        pen.poly([(x, 462), (x + 110, 462), (x + 104, 470), (x - 6, 470)], (240, 200, 150))

    skin, shirt, shorts, shoe = (150, 88, 70), (26, 132, 150), (36, 40, 84), (238, 74, 62)
    skin_far, shirt_far, shorts_far, shoe_far = (116, 66, 60), (20, 104, 122), (26, 28, 62), (190, 54, 50)
    bounce = 9 * math.cos(TAU * 2 * (phase + 0.02))
    hip = (232, 296 - bounce)
    lean = math.radians(11)
    neck = (hip[0] + 92 * math.sin(lean), hip[1] - 92 * math.cos(lean))
    pen.disc(236, 436, 66 - bounce, (42, 33, 60), 8)          # the shadow

    def reach(start, length, degrees):
        a = math.radians(degrees)
        return (start[0] + length * math.sin(a), start[1] + length * math.cos(a))

    def leg(at, flesh, cloth, boot):
        thigh, bend = stride(at)
        knee = reach(hip, 66, thigh)
        ankle = reach(knee, 64, thigh - bend)
        toe = reach(ankle, 25, thigh - bend + 84 - 0.12 * bend)
        pen.line([knee, ankle], flesh, 15)
        pen.line([hip, knee], flesh, 21)
        pen.line([hip, reach(hip, 40, thigh)], cloth, 28)
        pen.line([ankle, toe], boot, 14)

    def arm(at, flesh, cloth):
        swing = 44 * math.sin(TAU * at)
        shoulder = (neck[0] - 3, neck[1] + 13)
        elbow = reach(shoulder, 44, swing - 8)
        hand = reach(elbow, 40, swing + 82 + 12 * math.sin(TAU * at))
        pen.line([elbow, hand], flesh, 12)
        pen.disc(*hand, 8, flesh)
        pen.line([shoulder, elbow], cloth, 17)

    arm(phase + 0.25 + 0.5, skin_far, shirt_far)
    leg(phase + 0.5, skin_far, shorts_far, shoe_far)
    pen.line([(hip[0], hip[1] - 4), (neck[0] - 2, neck[1] + 14)], shirt, 42)
    leg(phase, skin, shorts, shoe)
    pen.line([neck, (neck[0] + 5, neck[1] - 14)], skin, 15)
    head = (neck[0] + 13, neck[1] - 34)
    pen.disc(*head, 24, skin, 27)
    pen.poly([(head[0] - 25, head[1] - 4)] + curve((head[0] - 25, head[1] - 4), (head[0] - 14, head[1] - 38), (head[0] + 18, head[1] - 22)) + [(head[0] + 4, head[1] - 10), (head[0] - 14, head[1] + 8)], (48, 30, 40))
    tail = 8 * math.sin(TAU * 2 * phase + 0.8)
    pen.poly([(head[0] - 20, head[1] - 14)] + curve((head[0] - 20, head[1] - 14), (head[0] - 46, head[1] - 22 + tail), (head[0] - 62, head[1] + 8 + tail))
             + curve((head[0] - 62, head[1] + 8 + tail), (head[0] - 42, head[1] - 2 + tail), (head[0] - 22, head[1] + 2)), (48, 30, 40))
    pen.line([(head[0] - 23, head[1] - 9), (head[0] + 21, head[1] - 14)], shoe, 6)
    arm(phase + 0.25, skin, shirt)
    return image.reduce(k)


def write_run():
    frames = 12
    pictures = [run_frame(n, frames) for n in range(frames)]
    # One palette for all frames, or the still parts would flicker.
    sheet = Image.new("RGB", (500, 500 * frames))
    for n, picture in enumerate(pictures):
        sheet.paste(picture, (0, 500 * n))
    palette = sheet.quantize(96, Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pictures = [p.quantize(palette=palette, dither=Image.Dither.NONE) for p in pictures]
    path = os.path.join(HERE, "images", "morning-run.gif")
    pictures[0].save(path, save_all=True, append_images=pictures[1:], duration=60, loop=0, optimize=False)
    return path


# ===== THE DICE (.jpg) =====

DICE = [  # centre, turn about x / y / z in degrees, colour
    ((-1.62, 0.80, 0.55), (0, 28, 0), (0.80, 0.07, 0.08)),
    ((0.42, 0.80, -0.75), (90, -22, 0), (0.05, 0.22, 0.74)),
    ((0.95, 1.52, 1.55), (34, 38, 27), (0.96, 0.60, 0.04)),
    ((2.75, 0.80, 0.25), (0, 62, 90), (0.03, 0.46, 0.20))]
PIPS = {1: [(0, 0)], 2: [(-1, -1), (1, 1)], 3: [(-1, -1), (0, 0), (1, 1)], 4: [(-1, -1), (-1, 1), (1, -1), (1, 1)],
        5: [(-1, -1), (-1, 1), (0, 0), (1, -1), (1, 1)], 6: [(-1, -1), (-1, 0), (-1, 1), (1, -1), (1, 0), (1, 1)]}
HALF, ROUND, PIP, PIP_STEP = 0.80, 0.17, 0.155, 0.40


def turned(angles):
    x, y, z = (math.radians(a) for a in angles)
    rx = np.array([[1, 0, 0], [0, math.cos(x), -math.sin(x)], [0, math.sin(x), math.cos(x)]])
    ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    rz = np.array([[math.cos(z), -math.sin(z), 0], [math.sin(z), math.cos(z), 0], [0, 0, 1]])
    return ry @ rx @ rz


def pip_centres():
    """Opposite faces of a die add up to seven."""
    centres = []
    for axis, (low, high) in enumerate(((3, 4), (6, 1), (5, 2))):
        for sign, value in ((-1, low), (1, high)):
            for a, b in PIPS[value]:
                centre = [0.0, 0.0, 0.0]
                centre[axis] = sign * (HALF + 0.055)
                centre[(axis + 1) % 3] = a * PIP_STEP
                centre[(axis + 2) % 3] = b * PIP_STEP
                centres.append(centre)
    return np.array(centres)


CENTRES = pip_centres()
TURNS = [turned(d[1]).astype(np.float32) for d in DICE]


def die_distance(points, index):
    local = (points - np.array(DICE[index][0], np.float32)) @ TURNS[index]
    q = np.abs(local) - (HALF - ROUND)
    box = np.sqrt((np.maximum(q, 0) ** 2).sum(-1)) + np.minimum(q.max(-1), 0) - ROUND
    near = box < 0.12
    if near.any():
        gap = local[near][:, None, :] - CENTRES[None].astype(np.float32)
        dents = np.sqrt((gap ** 2).sum(-1)).min(-1) - PIP
        box[near] = np.maximum(box[near], -dents)
        return box, near, dents
    return box, near, None


def scene(points):
    distances = np.stack([points[:, 1]] + [die_distance(points, i)[0] for i in range(len(DICE))])
    return distances.min(0), distances.argmin(0)


def march(origin, ray, far, steps):
    t = np.full(len(ray), 0.02, np.float32)
    active = np.ones(len(ray), bool)
    for _ in range(steps):
        index = np.flatnonzero(active)
        if not len(index):
            break
        d, _ = scene(origin[index] + ray[index] * t[index, None])
        t[index] += d * 0.9
        active[index] = (d > 0.0012) & (t[index] < far)
    return t


def normal_at(points):
    e = 0.002
    n = np.stack([scene(points + np.eye(3, dtype=np.float32)[a] * e)[0] - scene(points - np.eye(3, dtype=np.float32)[a] * e)[0]
                  for a in range(3)], -1)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)


def shadow(points, to_light, far):
    """1 in the light, 0 behind a die, and soft between."""
    result = np.ones(len(points), np.float32)
    t = np.full(len(points), 0.03, np.float32)
    for _ in range(34):
        d, _ = scene(points + to_light * t[:, None])
        result = np.minimum(result, np.clip(9 * d / t, 0, 1))
        t += np.clip(d, 0.03, 0.4)
        if (t > far).all():
            break
    return result


def table(points):
    """Wooden boards, from two scales of stretched sine noise."""
    x, z = points[:, 0], points[:, 2]
    board = np.floor(z / 1.15)
    along = x + board * 3.7
    grain = (np.sin(z * 34 + 2.4 * np.sin(along * 0.9 + board) + 1.1 * np.sin(along * 2.3)) * 0.5
             + np.sin(z * 91 + 3 * np.sin(along * 1.7 + 2 * board)) * 0.28)
    tone = 0.80 + 0.13 * np.sin(board * 12.9) + 0.09 * grain
    seam = np.clip(np.abs(z / 1.15 - np.round(z / 1.15)) * 60, 0.25, 1)
    return np.array([0.36, 0.185, 0.085], np.float32) * (tone * seam)[:, None]


def shade(origin, ray, bounces):
    colour = np.zeros((len(ray), 3), np.float32)
    t = march(origin, ray, 40.0, 110)
    hit = t < 40
    # What is not hit is the dim room: a warm lamp glow high up.
    up = np.clip(ray[:, 1:2], 0, 1)
    colour[:] = np.array([0.035, 0.026, 0.03]) + up * np.array([0.42, 0.33, 0.24])
    if not hit.any():
        return colour
    ray, points = ray[hit], origin[hit] + ray[hit] * t[hit, None]
    _, what = scene(points)
    normal = normal_at(points)
    base = np.zeros((len(points), 3), np.float32)
    gloss = np.full(len(points), 0.35, np.float32)
    floor = what == 0
    base[floor] = table(points[floor])
    gloss[floor] = 0.16
    for i, die in enumerate(DICE):
        mine = np.flatnonzero(what == i + 1)
        if not len(mine):
            continue
        base[mine] = die[2]
        _, near, dents = die_distance(points[mine], i)
        if dents is not None:
            white = np.flatnonzero(near)[dents < 0.006]
            base[mine[white]] = (0.94, 0.93, 0.90)
            gloss[mine[white]] = 0.05
    light = np.array([-4.2, 8.5, -4.6], np.float32) - points
    away = np.linalg.norm(light, axis=1)
    light /= away[:, None]
    lit = np.clip((normal * light).sum(1), 0, 1) * shadow(points + normal * 0.01, light, 9.0)
    half = light - ray
    half /= np.linalg.norm(half, axis=1, keepdims=True)
    shine = np.clip((normal * half).sum(1), 0, 1) ** 70 * (lit > 0.02)
    fill = 0.5 + 0.5 * normal[:, 1]
    closed = np.clip(scene(points + normal * 0.28)[0] / 0.28, 0, 1)      # darker in the corners
    pool = np.clip(1.25 - np.hypot(points[:, 0] - 0.5, points[:, 2]) / 11, 0.12, 1)
    result = base * ((lit * 2.3 * pool)[:, None] * np.array([1.0, 0.93, 0.80])
                     + (fill * closed * 0.36)[:, None] * np.array([0.75, 0.80, 1.0]))
    result += (shine * 0.9 * (gloss > 0.2))[:, None] * np.array([1.0, 0.96, 0.88])
    if bounces:
        edge = (1 - np.clip(-(ray * normal).sum(1), 0, 1)) ** 5
        mirror = ray - 2 * (ray * normal).sum(1)[:, None] * normal
        seen = shade(points + normal * 0.02, mirror.astype(np.float32), bounces - 1)
        k = (gloss * (0.12 + 0.88 * edge))[:, None]
        result = result * (1 - k) + seen * k
    colour[hit] = result
    return colour


def dice_rows(rows):
    width, height, k = 960, 540, 2
    eye = np.array([0.9, 4.3, -8.6], np.float32)
    aim = np.array([0.62, 0.72, 0.2], np.float32) - eye
    aim /= np.linalg.norm(aim)
    right = np.cross(np.array([0, 1, 0], np.float32), aim)
    right /= np.linalg.norm(right)
    up = np.cross(aim, right)
    y, x = np.mgrid[rows[0] * k:rows[1] * k, 0:width * k].astype(np.float32)
    u, v = (x + 0.5 - width * k / 2) / (height * k), (height * k / 2 - y - 0.5) / (height * k)
    ray = aim + 0.78 * (u[..., None] * right + v[..., None] * up)
    ray = (ray / np.linalg.norm(ray, axis=-1, keepdims=True)).reshape(-1, 3).astype(np.float32)
    colour = shade(np.broadcast_to(eye, ray.shape), ray, 1)
    colour = colour.reshape(rows[1] - rows[0], k, width, k, 3).mean((1, 3))
    return 1 - np.exp(-1.5 * colour)


def write_dice():
    slices = [(y, min(y + 12, 540)) for y in range(0, 540, 12)]
    with multiprocessing.Pool(max(1, (os.cpu_count() or 2) - 1)) as pool:
        picture = np.concatenate(pool.map(dice_rows, slices, chunksize=1))
    y, x = np.mgrid[0:540, 0:960]
    picture = picture * (1 - 0.42 * np.clip(np.hypot((x - 480) / 640, (y - 285) / 400) - 0.35, 0, 1))[..., None]
    image = Image.fromarray((np.clip(picture, 0, 1) ** (1 / 2.2) * 255).round().astype(np.uint8), "RGB")
    path = os.path.join(HERE, "images", "game-night.jpg")
    image.save(path, quality=88, optimize=True)
    return path


def write_music():
    path = os.path.join(HERE, "audios", "morning-light.mp3")
    with tempfile.TemporaryDirectory() as folder:
        track = os.path.join(folder, "track.wav")
        morning_light().write(track)
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", track, "-c:a", "libmp3lame", "-b:a", "192k",
                        "-map_metadata", "-1", "-fflags", "+bitexact", "-metadata", "title=Morning Light",
                        "-metadata", "artist=UltraCanvas", path], check=True)
    return path


SAMPLES = {
    "music": write_music,
    "race": lambda: write_video("sailing-race.mp4", RACE, RACE_SECONDS, race_frame, race_sound),
    "lighthouse": lambda: write_video("lighthouse-night.mp4", NIGHT, NIGHT_SECONDS, night_frame, lighthouse_sound),
    "run": write_run,
    "dice": write_dice,
}


def main():
    wanted = sys.argv[1:] or list(SAMPLES)
    for name in wanted:
        if name not in SAMPLES:
            raise SystemExit(f"no sample '{name}' - one of: {', '.join(SAMPLES)}")
    for name in wanted:
        path = SAMPLES[name]()
        print(f"{os.path.relpath(path, HERE)}: {os.path.getsize(path)} bytes")


if __name__ == "__main__":
    main()
