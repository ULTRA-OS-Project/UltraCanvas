#!/usr/bin/env python3
"""Makes one real picture with an sd-server build, the way UltraAI runs it.

Starts the server with the arguments of the local runtime
(local_detail::BuildEngineArgs for sd-server), checks that it answers only to
its key, asks for one small picture through the job API the UltraAI adapter
speaks, and checks the PNG that comes back: its size, and that it shows
something rather than one flat colour. Run by .github/workflows/sd-server.yml
on every build; it works the same on a developer's machine:

    python3 -I scripts/sd_server_smoke_test.py --server build/bin/sd-server \\
        --diffusion flux-2-klein-4b-Q4_K_M.gguf --text-encoder Qwen3-4B-Q4_K_M.gguf \\
        --vae full_encoder_small_decoder.safetensors

Standard library only.
"""

import argparse
import base64
import json
import os
import pathlib
import secrets
import struct
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
import zlib

# The catalogue's for FLUX.2 klein: nine weights of its file are BF16, which
# not every graphics unit computes with (the one of GitHub's Mac runners does
# not, and the server aborts). They become F16 as they are read.
F16_RULE = (r"(modulation[a-z_.]*\.(lin|1)|final_layer\.linear|(img|txt)_in|in_layer|out_layer)"
            r"\.weight$=f16")


def request(url, key=None, body=None, timeout=60):
    """(status, body bytes) of one request to the server, straight to loopback."""
    headers = {}
    if key:
        headers["Authorization"] = "Bearer " + key
    data = None
    if body is not None:
        data = json.dumps(body).encode()
        headers["Content-Type"] = "application/json"
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    try:
        with opener.open(urllib.request.Request(url, data=data, headers=headers), timeout=timeout) as r:
            return r.status, r.read()
    except urllib.error.HTTPError as e:
        return e.code, e.read()
    except (urllib.error.URLError, OSError):
        return 0, b""


def png_pixels(data):
    """(width, height, channels, bytes) of an 8-bit RGB or RGBA PNG."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    pos, idat, header = 8, b"", None
    while pos + 8 <= len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        chunk = data[pos + 8:pos + 8 + length]
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", chunk)
        elif kind == b"IDAT":
            idat += chunk
        pos += length + 12
    width, height, depth, colour, _, _, interlace = header
    if depth != 8 or colour not in (2, 6) or interlace:
        raise ValueError(f"unexpected PNG layout {header}")
    channels = 3 if colour == 2 else 4
    raw, stride = zlib.decompress(idat), width * channels
    out, previous = bytearray(), bytearray(stride)
    for y in range(height):
        start = y * (stride + 1)
        mode, line = raw[start], bytearray(raw[start + 1:start + 1 + stride])
        for x in range(stride):
            a = line[x - channels] if x >= channels else 0
            b = previous[x]
            c = previous[x - channels] if x >= channels else 0
            if mode == 1:
                line[x] = (line[x] + a) & 255
            elif mode == 2:
                line[x] = (line[x] + b) & 255
            elif mode == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif mode == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        out += line
        previous = line
    return width, height, channels, bytes(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--server", required=True, type=pathlib.Path)
    ap.add_argument("--diffusion", required=True, type=pathlib.Path)
    ap.add_argument("--text-encoder", required=True, type=pathlib.Path)
    ap.add_argument("--vae", required=True, type=pathlib.Path)
    ap.add_argument("--port", type=int, default=8179)
    ap.add_argument("--threads", type=int, default=max(1, (os.cpu_count() or 2)))
    ap.add_argument("--size", type=int, default=256, help="edge of the square picture, a multiple of 16")
    ap.add_argument("--steps", type=int, default=2)
    ap.add_argument("--cpu", action="store_true", help="a build without a GPU part: with the option the runtime gives it")
    ap.add_argument("--timeout", type=int, default=1800, help="seconds for the whole picture")
    ap.add_argument("--expect", default="", help="text the server's log must hold (the GPU backend's name)")
    ap.add_argument("--out", type=pathlib.Path, help="write the picture here")
    args = ap.parse_args()

    work = pathlib.Path(tempfile.mkdtemp(prefix="sd-smoke-"))
    key = secrets.token_hex(32)
    key_file, log_file = work / "key", work / "server.log"
    key_file.write_text(key + "\n")
    server = args.server.resolve()
    command = [str(server), "--listen-ip", "127.0.0.1", "--listen-port", str(args.port),
               "--api-key-file", str(key_file), "--disable-image-metadata",
               "--diffusion-model", str(args.diffusion.resolve()),
               "--llm", str(args.text_encoder.resolve()),
               "--vae", str(args.vae.resolve()),
               "--threads", str(args.threads), "--cfg-scale", "1.0", "--steps", "4",
               "--tensor-type-rules", F16_RULE]
    if args.cpu:
        command += ["--conv-direct", "auto,vae=on"]
    print(" ".join(command), flush=True)
    base = f"http://127.0.0.1:{args.port}"
    started = time.monotonic()

    def log_tail(lines=60):
        return "\n".join(log_file.read_text(errors="replace").splitlines()[-lines:])

    def fail(message):
        print(log_tail())
        print("::error::" + message)
        return 1

    with log_file.open("wb") as log:
        process = subprocess.Popen(command, cwd=server.parent, stdout=log, stderr=subprocess.STDOUT)
    try:
        while True:
            status, _ = request(base + "/v1/models", key)
            if status == 200:
                break
            if process.poll() is not None:
                return fail(f"sd-server ended while starting (exit code {process.returncode})")
            if time.monotonic() - started > 300:
                return fail("no answer from sd-server within 300 s")
            time.sleep(0.5)
        print(f"answers after {time.monotonic() - started:.1f} s", flush=True)
        status, _ = request(base + "/v1/models")
        if status != 401:
            return fail(f"without the key the server answered {status}, not 401")

        status, body = request(base + "/sdcpp/v1/img_gen", key, {
            "prompt": "a red apple on a white wooden table, morning light, photograph",
            "width": args.size, "height": args.size, "seed": 7, "output_format": "png",
            "sample_params": {"sample_steps": args.steps, "guidance": {"txt_cfg": 1.0}},
        })
        if status != 202:
            return fail(f"the job was answered with {status}: {body[:400]!r}")
        poll, shown, began = json.loads(body)["poll_url"], None, time.monotonic()
        lost = 0
        while True:
            status, body = request(base + poll, key, timeout=30)
            if process.poll() is not None:
                return fail(f"sd-server ended while making the picture (exit code {process.returncode})")
            if status == 0 and lost < 4:
                # As the adapter (kMostLostAnswers): a software graphics
                # device can keep the whole computer busy for a minute.
                lost += 1
                print(f"{time.monotonic() - began:7.1f} s  no answer ({lost})", flush=True)
                time.sleep(1)
                continue
            if status != 200:
                return fail(f"the job's state was answered with {status}")
            lost = 0
            job = json.loads(body)
            progress = job.get("progress") or {}
            at = (job["status"], progress.get("stage"), progress.get("completed"), progress.get("total"))
            if at != shown:
                print(f"{time.monotonic() - began:7.1f} s", *at, flush=True)
                shown = at
            if job["status"] in ("completed", "failed", "cancelled"):
                break
            if time.monotonic() - began > args.timeout:
                return fail(f"no picture within {args.timeout} s")
            time.sleep(1)
        if job["status"] != "completed":
            return fail(f"the picture was not made: {job.get('error')}")
        picture = base64.b64decode(job["result"]["images"][0]["b64_json"])
        if args.out:
            args.out.write_bytes(picture)
        width, height, channels, pixels = png_pixels(picture)
        if (width, height) != (args.size, args.size):
            return fail(f"the picture is {width}x{height}")
        values = [v for i, v in enumerate(pixels) if i % channels < 3]
        mean = sum(values) / len(values)
        spread = (sum((v - mean) ** 2 for v in values) / len(values)) ** 0.5
        print(f"{width}x{height}, {len(picture)} bytes, mean {mean:.1f}, spread {spread:.1f}")
        if spread < 15:
            return fail("the picture is one flat colour")
        if str(args.diffusion.resolve()).encode() in picture:
            return fail("the picture names a file of this computer")
        if args.expect and args.expect not in log_file.read_text(errors="replace"):
            return fail(f"the log does not mention {args.expect!r}")
        print(log_tail(25))
        return 0
    finally:
        process.terminate()
        try:
            process.wait(10)
        except subprocess.TimeoutExpired:
            process.kill()


if __name__ == "__main__":
    sys.exit(main())
