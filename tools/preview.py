"""Record an in-engine town tour, character, movement, art or exploration reel."""
from pathlib import Path
import argparse
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("--exe", type=Path, default=Path("build/Zhenhe.exe"))
parser.add_argument("--out", type=Path)
reels = parser.add_mutually_exclusive_group()
reels.add_argument("--river", action="store_true", help="Wade, swim under the stone bridge and climb onto the quay")
reels.add_argument("--ascent", action="store_true", help="Climb from the tea path and land a paper kite on the opposite bank")
reels.add_argument("--posture", action="store_true", help="Walk stairs, follow a bridge rail, orbit at a window, visit the silk shop and board in first person")
reels.add_argument("--footwork", action="store_true", help="Walk up to a post, cross a steep slope and climb in profile")
reels.add_argument("--rowing", action="store_true", help="Board, steer, coast, brake and step ashore")
reels.add_argument("--controls", action="store_true", help="Replay the tested mouse, keyboard and gamepad inputs")
reels.add_argument("--traveler", action="store_true", help="Record the close-up character and gait study")
reels.add_argument("--journey", action="store_true", help="Cross the town by lane, tea trail, canoe and tower stair")
reels.add_argument("--motion", action="store_true", help="Watch turns, rail clearance and stair footfalls")
reels.add_argument("--explore", action="store_true", help="Walk up to the balcony and onto the stage")
reels.add_argument("--painting", action="store_true", help="Record the ink and oil painting study")
parser.add_argument("--width", type=int, default=1920)
parser.add_argument("--height", type=int, default=1080)
parser.add_argument("--fps", type=int, default=60)
args = parser.parse_args()
films = {"river": "River", "ascent": "Ascent", "controls": "Controls", "rowing": "Rowing", "footwork": "Footwork", "posture": "Posture", "journey": "Journey", "motion": "Movement", "explore": "Exploration", "painting": "Painting", "traveler": "Traveler"}
selected = next((key for key in films if getattr(args, key)), None)
if args.out is None:
    film = films.get(selected, "Zhenhe")
    args.out = Path("previews") / (film + ".mp4")
if not (320 <= args.width <= 7680 and 200 <= args.height <= 4320 and 1 <= args.fps <= 120):
    parser.error("Expected 320–7680 by 200–4320 pixels, 1–120 fps")
if args.width % 2 or args.height % 2:
    parser.error("The H.264 video needs even width and height")
args.out.parent.mkdir(exist_ok=True, parents=True)
choice = ["--" + selected] if selected else []
if selected == "river":
    choice.extend(["--hour", "15.7", "--ui"])
if selected == "ascent":
    choice.extend(["--hour", "15.85"])
if selected in ("controls", "rowing", "footwork", "posture"):
    if args.width < 960 or args.height < 540 or args.fps < 20:
        parser.error("The control replay requires 960 × 540 or larger and at least 20 fps")
    # The test client has access to the same private GLFW event queue as
    # the input checks. The live game doesn't accept injected replay input.
    client = args.exe.resolve().with_name("input_checks" + args.exe.suffix)
    mode = "--reel" if selected == "controls" else f"--{selected}-reel"
    command = [str(client), mode, str(args.width), str(args.height), str(args.fps)]
else:
    command = [str(args.exe.resolve()), "--size", str(args.width), str(args.height),
               "--stream", str(args.fps), *choice]
renderer = subprocess.Popen(command, stdout=subprocess.PIPE)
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

