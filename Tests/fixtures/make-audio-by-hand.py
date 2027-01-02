#!/usr/bin/env python3
"""Writes the sound files of make-audio-fixtures.sh that FFmpeg has no encoder
for, byte by byte: a tracker module with the two tones, and two files without
any. Monkey's Audio has a mark for a frame of silence, and AMR frames of zeros
are as good as silent: enough to see that such a file opens, and how long it is.

Usage: Tests/fixtures/make-audio-by-hand.py
"""

import hashlib
import math
import os
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))


def write(name, data):
    with open(os.path.join(HERE, name), "wb") as file:
        file.write(data)


def monkeys_audio(rate=22050, seconds=0.5, channels=2):
    """Version 3.99: descriptor, header, seek table, one frame."""
    blocks = int(rate * seconds)
    checksum = zlib.crc32(bytes(blocks * channels * 2)) >> 1
    frame = struct.pack("<II", checksum | 0x80000000, 3) + bytes(8)     # 3: both channels are silent
    header = struct.pack("<HHIIIHHI", 1000, 0x20, 73728, blocks, 1, 16, channels, rate)
    seek = struct.pack("<I", 52 + 24 + 4)
    digest = hashlib.md5(frame + header + seek).digest()
    return (b"MAC " + struct.pack("<HHIIIIIII", 3990, 0, 52, 24, 4, 0, len(frame), 0, 0) + digest +
            header + seek + frame)


def ape_tag(**fields):
    """An APEv2 tag, which most files of Monkey's Audio have at their end."""
    items = b"".join(struct.pack("<II", len(value), 0) + name.encode() + b"\0" + value.encode()
                     for name, value in fields.items())

    def mark(flags):
        return b"APETAGEX" + struct.pack("<IIII", 2000, len(items) + 32, len(fields), flags) + bytes(8)

    return mark(0xA0000000) + items + mark(0x80000000)


def amr(seconds=0.5):
    return b"#!AMR\n" + (b"\x04" + bytes(12)) * int(seconds * 50)     # 20 ms each, at 4.75 kbit/s


def tracker_module():
    """Two sine waves of a ProTracker module, 440 Hz on the left and 880 on the
    right, for half of its one pattern."""
    period = 254
    rate = 7093789.2 / (2 * period)

    def wave(frequency):        # whole waves, so that the loop has no click
        length = 2 * round(rate / frequency * 16 / 2)
        return bytes(round(127 * math.sin(2 * math.pi * 16 * i / length)) & 0xFF for i in range(length))

    def note(sample, pitch, effect):
        return struct.pack(">BBH", (sample & 0xF0) | pitch >> 8, pitch & 0xFF, (sample & 0xF) << 12 | effect)

    samples = [wave(440), wave(880)]
    out = b"tone".ljust(20, b"\0")
    for i in range(31):
        words = len(samples[i]) // 2 if i < len(samples) else 0
        out += bytes(22) + struct.pack(">HBBHH", words, 0, 64 if words else 0, 0, words or 1)
    out += bytes([1, 127]) + bytes(128) + b"M.K."
    for row in range(64):       # channels: left, right, right, left
        end = note(0, 0, 0xD00 if row == 31 else 0)
        # F01: the fastest speed, 20 ms a row
        out += (note(1, period, 0xF01) + note(2, period, 0) if row == 0 else bytes(8)) + end + bytes(4)
    return out + b"".join(samples)


write("audio-silence.ape", monkeys_audio() + ape_tag(Title="Silence"))
write("audio-silence.amr", amr())
write("audio-tone.mod", tracker_module())
