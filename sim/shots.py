#!/usr/bin/env python3
"""
Play scripts in the simulator and save pictures of the display.

usage: shots.py <snake_sim.elf> <output directory> [<script> ...]

Each script runs in its own simulator, all of them at the same time. The commands
are those of the shell in main.c, with two exceptions: "shot <name>" saves
<name>.png, and "strip <name> <n> <ms>" saves n pictures with an animation.
"""

import glob
import os
import select
import signal
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

from PIL import Image, ImageChops

SCRIPTS = {
    "title": """
        run 200; shot title_open; stats; run 3500; shot title; snake down; run 100
        shot title_join; stats
    """,
    "lobby": """
        run 1000; snake ok; run 700; shot lobby_open; run 1900; shot lobby_two; run 4000
        shot lobby_full; say "Hello, RIOTeer! Welcome to our itsy bitsy tiny CoAP server!"
        run 3000; shot lobby_say; stats
    """,
    "guest": """
        run 1000; snake down; snake ok; run 4800; shot guest
    """,
    "match": """
        run 1000; snake ok; run 6400; snake ok; run 1000; shot match_countdown; stats
        run 2300; shot match_start; strip match_move 6 66
        snake down; run 700; snake right; run 860; shot match_run; run 1600; shot match_crash
        run 4000; stats; shot match_later
        run 20000; shot match_end; stats
    """,
    "result": """
        run 1000; snake ok; run 2400; snake ok; run 5200; shot result_crash; run 4000
        shot result; stats; snake ok; run 900; shot result_lobby
    """,
    "motion": """
        seed 2; run 300; snake ok; run 1980; strip lobby_join 4 99; run 4300; snake ok; run 1700
        strip countdown 4 99; run 2500; strip eat 8 66
    """,
    "solo": """
        seed 9; run 1000; snake ok; run 600; snake ok; run 9000; shot result_solo
    """,
    # frames of a match with four snakes
    "load": """
        seed 2; run 300; snake ok; run 6400; snake ok; run 1000; stats; run 2000; stats
        run 6000; stats
    """,
    # the pictures of all frames have to be the same as if they were drawn completely
    "check_menus": """
        run 300; check 4000; snake down; check 300; snake up; snake ok; check 7400
    """,
    "check_match": """
        seed 3; run 300; snake ok; run 6400; snake ok; check 16400
    """,
    "check_guest": """
        seed 4; run 300; snake down; snake ok; run 8500; check 14000
    """,
    "check_solo": """
        seed 5; run 300; snake ok; run 600; snake ok; check 900; snake down; check 9500
        snake ok; check 1400
    """,
    # a guest that misses messages of the host, and a lobby that nobody can see
    "check_loss": """
        seed 6; run 300; snake down; snake ok; run 12000; lose 1; check 900; lose 2; check 900
        lose 1; check 900; lose 5; check 900; lose 20; check 900; lose 200; check 3000
        snake back; check 400; snake up; snake ok; run 600; snake ok; run 9000; snake ok
        snake ok; check 2000
    """,
}


# random keys find what the other scripts miss, "random_<seed>" also works for other seeds
RANDOM = ["random_%d" % seed for seed in range(8)]
RANDOM_SCRIPT = "seed %s; run 300; snake ok; run 600; snake ok; check 20000 random"

# answers of the simulator that are worth to be shown, and those that mean an error
GOOD = ("stats:", "changed:", "check: 0 ")
BAD = ("check:", "shell:", "usage:", "cannot")


class Simulator:
    """Runs in its own directory, where it saves its pictures"""

    def __init__(self, elf):
        self.directory = tempfile.TemporaryDirectory()
        self.process = subprocess.Popen(
            [os.path.abspath(elf)], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, env=dict(os.environ, SDL_VIDEODRIVER="dummy"),
            cwd=self.directory.name, start_new_session=True)
        self.wait()

    def wait(self, timeout=30):
        """Read until the prompt of the shell, return the output"""
        out = b""
        while not out.endswith(b"\n> ") and out != b"> ":
            ready = select.select([self.process.stdout], [], [], timeout)[0]
            data = os.read(self.process.stdout.fileno(), 4096) if ready else b""
            if not data:
                raise RuntimeError("no answer from the simulator: " + out.decode(errors="replace"))
            out += data
        return out.decode(errors="replace")

    def command(self, line):
        self.process.stdin.write(line.encode() + b"\n")
        self.process.stdin.flush()
        return self.wait()

    def picture(self, name="shot.ppm"):
        if name == "shot.ppm":
            self.command("shot shot.ppm")
        path = os.path.join(self.directory.name, name)
        return Image.open(path).convert("RGB") if os.path.exists(path) else None

    def close(self):
        os.killpg(self.process.pid, signal.SIGKILL)     # RIOT has a second process for stdin
        self.process.wait()
        self.directory.cleanup()


def save(pictures, path, zoom, columns=2):
    """Save pictures side by side, return what is different from the last run"""
    w, h = pictures[0].size
    rows = (len(pictures) + columns - 1) // columns
    sheet = Image.new("RGB", (w * min(columns, len(pictures)), h * rows))
    for i, picture in enumerate(pictures):
        sheet.paste(picture, (w * (i % columns), h * (i // columns)))
    sheet = sheet.resize((sheet.width * zoom, sheet.height * zoom), Image.NEAREST)
    before = Image.open(path).convert("RGB") if os.path.exists(path) else sheet
    sheet.save(path)
    same = before.size == sheet.size and not ImageChops.difference(before, sheet).getbbox()
    return [] if same else ["changed: " + path]


def play(elf, out, name, script):
    simulator = Simulator(elf)
    report = []
    try:
        for command in script.replace("\n", ";").split(";"):
            words = command.split()
            if not words:
                continue
            path = os.path.join(out, words[1] + ".png") if len(words) > 1 else ""
            if words[0] == "shot":
                report += save([simulator.picture()], path, 3)
            elif words[0] == "strip":
                pictures = []
                for _ in range(int(words[2])):
                    simulator.command("run " + words[3])
                    pictures.append(simulator.picture())
                report += save(pictures, path, 2)
            else:
                report += simulator.command(" ".join(words)).splitlines()
        if simulator.picture("partial.ppm"):
            save([simulator.picture("partial.ppm"), simulator.picture("complete.ppm")],
                 os.path.join(out, name + "_wrong.png"), 3)
    finally:
        simulator.close()
    return ["%s: %s" % (name, line) for line in report if line.startswith(GOOD + BAD)]


def main():
    elf, out, *names = sys.argv[1:]
    failed = False
    os.makedirs(out, exist_ok=True)
    for path in glob.glob(os.path.join(out, "*_wrong.png")):
        os.remove(path)
    with ThreadPoolExecutor() as pool:
        jobs = [pool.submit(play, elf, out, name, RANDOM_SCRIPT % name[len("random_"):]
                            if name.startswith("random_") else SCRIPTS[name])
                for name in names or [*SCRIPTS, *RANDOM]]
        for job in jobs:
            for line in job.result():
                print(line)
                failed |= not line.split(": ", 1)[1].startswith(GOOD)
    sys.exit(failed)


if __name__ == "__main__":
    main()
