#!/usr/bin/env python3
"""Writes tests/replays/exrumia_synthetic.rpy: a hand-made, deterministic replay (format: extras/dotnet/src/Danmakufu.Host/Engine/Replay.cs).

It sweeps the player left and right, holds the shot key throughout, and uses slow movement and one bomb along the
way, so a played-back run exercises player movement, shots, collisions, graze and the boss patterns without anyone
having to record a real session. Re-run it only if the replay format changes; the golden report must then be refreshed.
"""
import struct
import sys
import zlib
from pathlib import Path

FRAMES = 2400
SEED = 0x1234ABCD

# replay key slots (Input::replayStart): 2 bits of key state each
LEFT, RIGHT, UP, DOWN, SHOT, BOMB, SLOW = 0, 1, 2, 3, 4, 5, 6
FREE, PUSH, PULL, HOLD = 0, 1, 2, 3


def held_keys(frame):
    keys = {SHOT}
    phase = frame // 60
    # a left-right sweep, with a pause every few seconds
    if phase % 8 < 3:
        keys.add(LEFT)
    elif 4 <= phase % 8 < 7:
        keys.add(RIGHT)
    if 10 <= phase % 20 < 14:
        keys.add(SLOW)
    if 20 <= phase % 30 < 22:
        keys.add(UP)
    if 26 <= phase % 30 < 28:
        keys.add(DOWN)
    if 900 <= frame < 903:
        keys.add(BOMB)
    return keys


def pack_frames():
    words, previous = [], set()
    for frame in range(FRAMES):
        current = held_keys(frame)
        word = 0
        for slot in range(9):
            if slot in current:
                state = HOLD if slot in previous else PUSH
            else:
                state = PULL if slot in previous else FREE
            word |= state << (slot * 2)
        words.append(word)
        previous = current
    return words


def dotnet_string(text):
    data = text.encode("utf-8")
    length, prefix = len(data), bytearray()
    while True:  # 7-bit encoded length
        byte = length & 0x7F
        length >>= 7
        prefix.append(byte | (0x80 if length else 0))
        if not length:
            break
    return bytes(prefix) + data


def build():
    words = pack_frames()
    raw = struct.pack(f"<{len(words)}I", *words)
    deflate = zlib.compressobj(9, zlib.DEFLATED, -15)
    packed = deflate.compress(raw) + deflate.flush()

    out = bytearray(b"DNHR")
    out.append(1)
    for text in ("regression", "ReimuA", "synthetic replay for the regression test"):
        out += dotnet_string(text)
    out += struct.pack("<qq", 0, 0)  # date ticks, total score
    out += struct.pack("<i", 1)  # one stage
    out += struct.pack("<IqII", SEED, 0, len(words), len(packed))
    out += packed
    return bytes(out)


if __name__ == "__main__":
    target = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).with_name("exrumia_synthetic.rpy")
    target.write_bytes(build())
    print(f"wrote {target} ({target.stat().st_size} bytes, {FRAMES} frames)")
