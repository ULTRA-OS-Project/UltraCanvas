#!/usr/bin/env python3
"""Starts an ULTRA OS image, or a disk it was installed on, in a virtual
machine and checks that it reaches the desktop.

    Distro/tests/boot-test.py [options] <image.iso>
    Distro/tests/boot-test.py [options] --disk <disk.qcow2>

    --firmware uefi|secure-boot|bios   how the machine starts (default: uefi)
    --entry try|install                the boot menu's entry (default: try)
    --disk <file>      a disk in the machine; without an image it starts from
                       it. A file that is not there is made, 32 GB
    --pictures <dir>   keep pictures of the screen and the serial log
    --minutes <n>      how long the desktop may take (default: 5, 20 without
                       the processor's virtualisation)
    --stay             leave the machine running after the test; its control
                       socket (QMP) is <pictures>/qmp

The image is not changed for the test: a unit that reports what runs is
handed to the machine as a systemd credential (SMBIOS, "systemd.extra-unit").
Needs qemu-system-x86_64, OVMF and python3 with PIL.
"""
import argparse
import base64
import json
import os
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from PIL import Image

# Runs inside the machine and writes to its serial port. It waits for the
# desktop of whoever signs in, then says what it found.
REPORT = r"""
say() { echo "ULTRAOS-TEST $*"; }
crashes() {
    journalctl -b --no-pager | grep -oE '[^ ]+: .*(status=[0-9]+/(SEGV|ABRT|BUS|ILL|FPE)|segfault at|trap invalid opcode)' | cut -c1-120 | sort -u | tr '\n' ' '
}
say started
end=$(( $(date +%s) + @SECONDS@ ))
while [ "$(date +%s)" -lt "$end" ]; do
    pgrep -x UltraDesktop >/dev/null && break
    pgrep -f nwg-hello >/dev/null && [ ! -d /run/live/medium ] && break
    sleep 1
done
# The installer looks at the disks and the memory first, then shows its pages.
while [ -e /run/ultraos-install ] && [ "$(date +%s)" -lt "$end" ]; do
    grep -qs "requirements have been checked" /root/.cache/calamares/session.log && break
    [ -n "$(crashes)" ] && break
    sleep 2
done
sleep 15
say "id=$(. /etc/os-release; echo "$ID")"
say "kernel=$(uname -r)"
say "firmware=$([ -d /sys/firmware/efi ] && echo uefi || echo bios)"
say "greetd=$(systemctl is-active greetd)"
for process in labwc UltraDesktop nwg-hello calamares plymouthd swayidle; do
    say "$process=$(pgrep -f "$process" >/dev/null && echo runs || echo no)"
done
say "failed=$(systemctl list-units --state=failed --plain --no-legend | awk '{print $1}' | tr '\n' ' ')"
say "crashed=$(crashes)"
for user in $(loginctl list-users --no-legend | awk '$1 >= 1000 {print $2}'); do
    say "user=$user"
    say "userfailed=$(systemctl --user -M "$user@" list-units --state=failed --plain --no-legend | awk '{print $1}' | tr '\n' ' ')"
    systemctl --user -M "$user@" status --no-pager ultraos-session.target ultradesktop.service 2>&1 | head -n 40
done
say journal
journalctl -b --no-pager -p warning -o short-monotonic | tail -n 150
say done
"""
UNIT = """[Unit]
Description=Reports to the boot test
After=multi-user.target
[Service]
Type=oneshot
StandardOutput=file:/dev/ttyS0
StandardError=file:/dev/ttyS0
Environment=SCRIPT=%s
ExecStart=/bin/sh -c 'echo "$SCRIPT" | base64 -d | sh'
"""
OVMF = Path("/usr/share/OVMF")


class Machine:
    """The virtual machine, and the socket that controls it."""

    def __init__(self, folder, options):
        self.folder = folder
        self.log = folder / "serial.log"
        self.accelerated = os.access("/dev/kvm", os.W_OK)
        minutes = options.minutes or (5 if self.accelerated else 20)
        self.seconds = minutes * 60
        script = base64.b64encode(REPORT.replace("@SECONDS@", str(self.seconds)).encode()).decode()
        credentials = {
            "systemd.extra-unit.ultraos-boot-test.service": UNIT % script,
            "systemd.unit-dropin.graphical.target": "[Unit]\nWants=ultraos-boot-test.service\n",
        }
        command = ["qemu-system-x86_64", "-machine", "q35,smm=on", "-m", "4096",
                   "-smp", str(min(4, os.cpu_count() or 1)),
                   "-display", "none", "-vga", "virtio", "-device", "virtio-net-pci,netdev=net",
                   "-netdev", "user,id=net", "-device", "virtio-rng-pci",
                   "-device", "qemu-xhci", "-device", "usb-tablet", "-audiodev", "none,id=sound",
                   "-device", "intel-hda", "-device", "hda-duplex,audiodev=sound",
                   "-serial", f"file:{self.log}", "-qmp", f"unix:{folder}/qmp,server=on,wait=off"]
        # The emulated processor is one without AVX2: QEMU's masked loads
        # (vpmaskmovd) read what a real processor skips, and Qt's drawing
        # crashes on that. A real model, not "max" without AVX2: that still
        # says it has VAES, for which Qt uses AVX2.
        command += (["-enable-kvm", "-cpu", "host"] if self.accelerated
                    else ["-accel", "tcg,thread=multi", "-cpu", "IvyBridge-v1"])
        for number, (name, text) in enumerate(credentials.items()):
            file = folder / f"credential-{number}"
            file.write_text(f"io.systemd.credential.binary:{name}={base64.b64encode(text.encode()).decode()}")
            command += ["-smbios", f"type=11,path={file}"]
        if options.firmware != "bios":
            keys = ".ms" if options.firmware == "secure-boot" else ""
            # What the firmware remembers belongs to the disk, if there is one.
            variables = Path(f"{options.disk}.{options.firmware}.vars") if options.disk else folder / "vars.fd"
            if not variables.exists():
                shutil.copyfile(OVMF / f"OVMF_VARS_4M{keys}.fd", variables)
            command += ["-global", "driver=cfi.pflash01,property=secure,value=on",
                        "-drive", f"if=pflash,format=raw,unit=0,readonly=on,file={OVMF}/OVMF_CODE_4M{keys}.fd",
                        "-drive", f"if=pflash,format=raw,unit=1,file={variables}"]
        if options.disk:
            if not Path(options.disk).exists():
                subprocess.run(["qemu-img", "create", "-q", "-f", "qcow2", options.disk, "32G"], check=True)
            command += ["-drive", f"file={options.disk},if=none,id=disk,cache=unsafe",
                        "-device", f"virtio-blk-pci,drive=disk,bootindex={1 if options.image else 0}"]
        if options.image:
            command += ["-drive", f"file={options.image},if=none,id=cd,media=cdrom,readonly=on",
                        "-device", "ide-cd,drive=cd,bootindex=0"]
        self.process = subprocess.Popen(command)
        self.socket = socket.socket(socket.AF_UNIX)
        while True:
            if self.process.poll() is not None:
                sys.exit("boot-test: qemu did not start")
            try:
                self.socket.connect(f"{folder}/qmp")
                break
            except OSError:
                time.sleep(0.1)
        self.stream = self.socket.makefile("rw")
        self.stream.readline()
        self.command("qmp_capabilities")

    def command(self, name, **arguments):
        self.stream.write(json.dumps({"execute": name, "arguments": arguments}) + "\n")
        self.stream.flush()
        while True:
            answer = json.loads(self.stream.readline())
            if "error" in answer:
                raise RuntimeError(f"{name}: {answer['error']['desc']}")
            if "return" in answer:
                return answer["return"]

    def press(self, key):
        self.command("send-key", keys=[{"type": "qcode", "data": key}])

    def picture(self, name):
        file = self.folder / f"{name}.png"
        self.command("screendump", filename=str(file), format="png")
        for _ in range(50):
            try:
                with Image.open(file) as image:
                    return image.convert("RGB")
            except (OSError, SyntaxError):
                time.sleep(0.1)
        raise RuntimeError("no picture of the screen")

    def serial(self):
        return self.log.read_text(encoding="utf-8", errors="replace") if self.log.exists() else ""


def is_menu(picture):
    """The boot menu: its chosen line is a wide bar of one red (branding/
    make-artwork.py) - unlike the logo, which is on the boot picture too."""
    small = picture.resize((320, 200)).load()
    return any(sum(1 for x in range(320)
                   if 138 <= small[x, y][0] <= 172 and small[x, y][1] <= 26 and small[x, y][2] <= 34) > 100
               for y in range(200))


def colours(picture):
    return len(set(picture.resize((160, 100)).getdata()))


def main():
    parser = argparse.ArgumentParser(description="Boots ULTRA OS in a virtual machine.")
    parser.add_argument("image", nargs="?")
    parser.add_argument("--firmware", choices=("uefi", "secure-boot", "bios"), default="uefi")
    parser.add_argument("--entry", choices=("try", "install"), default="try")
    parser.add_argument("--disk")
    parser.add_argument("--pictures")
    parser.add_argument("--minutes", type=int)
    parser.add_argument("--stay", action="store_true")
    options = parser.parse_args()
    if not options.image and not options.disk:
        parser.error("an image or --disk is needed")

    folder = Path(options.pictures or tempfile.mkdtemp(prefix="ultraos-boot-")).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    for old in ("serial.log", "qmp"):
        (folder / old).unlink(missing_ok=True)
    # Ended from outside, the test takes its machine with it.
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))
    machine = Machine(folder, options)
    failures = []
    stays = False

    def check(what, passed):
        print(("ok:     " if passed else "FAILED: ") + what, flush=True)
        if not passed:
            failures.append(what)

    try:
        end = time.time() + 180
        while not (shown := is_menu(machine.picture("menu"))) and time.time() < end:
            time.sleep(0.5)
        check("the boot menu shows", shown)
        if options.image:
            machine.press("t" if options.entry == "try" else "i")
        else:
            machine.press("ret")

        end, number = time.time() + machine.seconds + 120, 0
        while time.time() < end and "ULTRAOS-TEST done" not in machine.serial():
            if machine.process.poll() is not None:
                break
            machine.picture(f"start-{number:02d}")
            number += 1
            time.sleep(10)
        found = dict(line.split("ULTRAOS-TEST ", 1)[1].strip().split("=", 1)
                     for line in machine.serial().splitlines()
                     if line.startswith("ULTRAOS-TEST ") and "=" in line)
        check("the system starts", "ULTRAOS-TEST done" in machine.serial())
        check("it is ULTRA OS", found.get("id") == "ultraos")
        check(f"it started with {options.firmware}",
              found.get("firmware") == ("bios" if options.firmware == "bios" else "uefi"))
        check("the sign-in service runs", found.get("greetd") == "active")
        if options.image:
            check("the live user's desktop runs", found.get("UltraDesktop") == "runs" and found.get("labwc") == "runs")
            check("the installer " + ("runs" if options.entry == "install" else "waits to be asked"),
                  (found.get("calamares") == "runs") == (options.entry == "install"))
            check(f"the desktop's units run (failed: {found.get('userfailed', '?')})", found.get("userfailed") == "")
        else:
            check("the sign-in screen or a desktop runs",
                  "runs" in (found.get("nwg-hello"), found.get("UltraDesktop")))
        check(f"no unit failed (failed: {found.get('failed', '?')})", found.get("failed") == "")
        check(f"nothing crashed ({found.get('crashed', '?')})", found.get("crashed") == "")
        check("something is on the screen", colours(machine.picture("end")) > 100)
        if options.stay:
            stays = True
            print(f"the machine stays: process {machine.process.pid}, {folder}/qmp")
    finally:
        if not stays:
            machine.process.terminate()
            machine.process.wait()
    print(f"pictures and the serial log: {folder}")
    print("boot-test: " + (f"{len(failures)} failure(s)" if failures else "passed"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
