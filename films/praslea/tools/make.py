#!/usr/bin/env python3
"""Build, render and print "Prâslea cel voinic şi merele de aur".

  python3 tools/make.py --list                 shot table
  python3 tools/make.py --shot 04 --width 480  one shot (picture only) into out/shots/
  python3 tools/make.py --width 960            every missing shot, the soundtrack and the final print
  python3 tools/make.py --still 750            one frame as out/stills/f750.png

Shots already rendered at the same width are kept, so an interrupted print resumes.
"""
import argparse, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "out")
FPS = 24

def shots():
    src = open(os.path.join(ROOT, "src", "shots.h"), encoding="utf-8").read()
    table = src[src.index("SHOTS[] = {"):src.index("};", src.index("SHOTS[] = {"))]
    return [(float(a), float(b), n) for a, b, n in re.findall(r'\{([\d.]+)f?, ([\d.]+)f?, "([^"]+)"\}', table)]

def build():
    subprocess.check_call(["sh", os.path.join(ROOT, "tools", "build.sh")])
    subprocess.check_call(["g++", "-O2", "-std=c++20", os.path.join(ROOT, "src", "sound.cpp"), "-o", os.path.join(OUT, "sound")])

def render_shot(i, a, b, name, width, force=False):
    h = width * 9 // 16
    os.makedirs(os.path.join(OUT, "shots"), exist_ok=True)
    path = os.path.join(OUT, "shots", f"{name.split()[0]}-{width}.mp4")
    if os.path.exists(path) and not force:
        return path
    f0, f1 = round(a * FPS), round(b * FPS) - 1
    print(f"shot {name}: frames {f0}-{f1} at {width}x{h}", flush=True)
    tmp = path + ".part.mp4"
    r = subprocess.Popen([os.path.join(OUT, "render"), str(width), str(h), str(f0), str(f1)], stdout=subprocess.PIPE)
    enc = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{width}x{h}",
                            "-r", str(FPS), "-i", "-", "-c:v", "libx264", "-preset", "slow", "-crf", "12", "-pix_fmt", "yuv420p", tmp], stdin=r.stdout)
    r.stdout.close()
    if enc.wait() or r.wait():
        sys.exit(f"render failed in shot {name}")
    os.replace(tmp, path)
    return path

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--shot", action="append")
    ap.add_argument("--width", type=int, default=960)
    ap.add_argument("--still", type=int)
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--no-build", action="store_true")
    a = ap.parse_args()
    table = shots()
    if a.list:
        for s0, s1, n in table:
            print(f"{n:16s} {s0:6.2f}-{s1:6.2f} s  frames {round(s0*FPS)}-{round(s1*FPS)-1}")
        return
    if not a.no_build:
        build()
    if a.still is not None:
        os.makedirs(os.path.join(OUT, "stills"), exist_ok=True)
        ppm = os.path.join(OUT, "stills", f"f{a.still}.ppm")
        subprocess.check_call([os.path.join(OUT, "render"), str(a.width), str(a.width * 9 // 16), str(a.still), str(a.still), ppm])
        subprocess.check_call(["ffmpeg", "-loglevel", "error", "-y", "-i", ppm, ppm[:-4] + ".png"]); os.remove(ppm)
        print(ppm[:-4] + ".png"); return
    pick = [s for s in table if not a.shot or s[2].split()[0] in a.shot]
    paths = [render_shot(i, s0, s1, n, a.width, a.force) for i, (s0, s1, n) in enumerate(pick)]
    if a.shot:
        print("\n".join(paths)); return
    wav = os.path.join(OUT, "sound.wav")
    subprocess.check_call([os.path.join(OUT, "sound"), wav])
    lst = os.path.join(OUT, "shots", f"cut-{a.width}.txt")
    with open(lst, "w") as f:
        for p in paths: f.write(f"file '{os.path.basename(p)}'\n")
    final = os.path.join(OUT, f"praslea-{a.width}.mp4")
    subprocess.check_call(["ffmpeg", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", lst, "-i", wav,
                           "-map", "0:v", "-map", "1:a", "-c:v", "libx264", "-preset", "slow", "-crf", "16", "-pix_fmt", "yuv420p",
                           "-c:a", "aac", "-b:a", "192k", "-shortest", "-movflags", "+faststart", final])
    print(final)

if __name__ == "__main__":
    main()
