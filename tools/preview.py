"""Record the complete town tour or the separate 24 s traveler study."""
from pathlib import Path
import argparse
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("--exe", type=Path, default=Path("build/Zhenhe.exe"))
parser.add_argument("--out", type=Path)
parser.add_argument("--traveler", action="store_true", help="Record the close-up character and gait study")
parser.add_argument("--width", type=int, default=1920)
parser.add_argument("--height", type=int, default=1080)
parser.add_argument("--fps", type=int, default=60)
args = parser.parse_args()
if args.out is None:
    args.out = Path("previews") / ("Traveler.mp4" if args.traveler else "Zhenhe.mp4")
if not (320 <= args.width <= 7680 and 200 <= args.height <= 4320 and 1 <= args.fps <= 120):
    parser.error("Expected 320–7680 by 200–4320 pixels, 1–120 fps")
if args.width % 2 or args.height % 2:
    parser.error("The H.264 video needs even width and height")
args.out.parent.mkdir(exist_ok=True, parents=True)
renderer = subprocess.Popen([str(args.exe.resolve()), "--size", str(args.width), str(args.height),
                            "--stream", str(args.fps), *(["--traveler"] if args.traveler else [])],
                           stdout=subprocess.PIPE)
try:
    encode = subprocess.run(["ffmpeg", "-loglevel", "error", "-stats", "-y",
                             "-f", "rawvideo", "-pix_fmt", "rgb24", "-video_size",
                             f"{args.width}x{args.height}", "-framerate", str(args.fps),
                             "-i", "pipe:0", "-an", "-vf", "vflip", "-c:v", "libx264",
                             "-preset", "medium", "-crf", "19", "-pix_fmt", "yuv420p",
                             "-movflags", "+faststart", str(args.out)], stdin=renderer.stdout)
    encode.check_returncode()
finally:
    renderer.stdout.close()
    if renderer.wait() != 0:
        raise RuntimeError("Renderer failed")

