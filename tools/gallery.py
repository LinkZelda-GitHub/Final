"""Create a reproducible set of PNGs directly with the OpenGL renderer."""
from argparse import ArgumentParser
from pathlib import Path
import subprocess

BRIDGE = "--view 1 --third --face -32 --season 1 --hour 16.7 --time 4"
VIEWS = {
    "01-spring": "--first",
    "02-summer": "--view 1 --hour 20.1 --season 1 --time 2",
    "03-autumn": "--walk 4.76 -12 2 -4 --season 2 --hour 16.5",
    "04-winter": "--view 4 --hour 7.8 --season 3 --time 4",
    "05-rain": "--third --time 2.5 --steps .19 --weather 3 --hour 18.7",
    "06-walking": "--third --steps .18",
    "07-ink": BRIDGE + " --style 2",
    "08-oil": BRIDGE + " --style 3",
    "09-controls": "--page 3 --style 2 --view 1 --third --quality 1",
    "10-camera": "--page 2 --third --quality 1",
    "11-photo": BRIDGE + " --style 0",
    "12-anime": BRIDGE + " --style 1",
    "13-garden": "--view 8 --season 1 --hour 13 --time 2.82",
    "14-lane": "--walk 17.14 -24.9 -165 -6 --hour 13 --season 1",
    "15-portrait": "--third --walk 5.13 17.8 0 0 --season 1 --hour 15.8 --face 153 --detail .90 3.75 --aperture .31 --focus 3.65",
    "16-window": "--walk 5.31 16.82 68 11 --hour 18.15 --season 1",
    "17-alley": "--view 9 --hour 15.5 --season 2",
    "18-night": "--third --walk 5.25 17.8 -6 -6 --hour 20.4 --time 4.1 --season 1 --steps .19",
    "19-first": "--first --steps .18",
    "20-footfall": "--first --walk 4.95 16.9 0 -75 --season 1 --hour 14 --steps .19",
    "21-planters": "--walk 5.47 18.35 36 -27 --hour 17.55 --season 0 --fov 55 --aperture .65 --focus 1.67 --time 4.71",
    "22-waterline": "--view 3 --fov 55 --hour 17.3 --season 1",
    "23-veranda": "--walk 8.25 -28 -90 15 --season 1 --hour 18.82 --time 4.86",
    "24-hunter": "--third --walk 5.44 17.4 -6 -2 --season 0 --hour 14 --face 162 --detail 1.351 1.72 --aperture .19 --focus 1.625",
    "25-travel": "--third --walk 5.13 17.8 0 0 --season 1 --hour 14 --face 17 --detail 1.23 2.21 --aperture .20 --focus 2.04",
    "26-shade": "--third --walk 5.33 16.9 0 -11 --steps .19 --season 1 --detail .332 1.72 --hour 14",
    "27-wet": "--third --walk 5.33 16.9 0 -11 --steps .19 --season 1 --detail .332 1.72 --hour 23.3 --weather 3",
    "28-color": "--third --steps .18 --style 2",
    "29-plain": "--third --steps .18 --style 2 --ink-tint 0",
    "30-blue": "--third --walk 5.25 17.8 -6 -6 --steps .19 --season 1 --hour 21.4 --style 2",
    "31-canal": "--view 3 --fov 55 --style 2 --hour 15.4",
    "32-terrace": "--first --hour 21 --time 4 --style 3",
    "33-water": "--view 3 --hour 22 --time 4 --style 3",
    "34-petals": "--first --walk 5.12 14.22 -14 14 --hour 17 --style 2 --time 2.4",
    "35-ridges": "--view 7 --style 2 --time 2.4 --hour 16",
    "36-street": "--third --style 3 --hour 20.72 --time 4.6 --steps .21",
    "37-shower": "--third --style 3 --weather 3 --wind 3 --time 14 --hour 19.57 --steps .31",
    "38-moon": "--eye .2 2.1 16.1 -8 1 --hour 21.3 --time 2.5 --fov 78 --season 0",
    "39-tower": "--first --walk 0.35 -1.025 -4 8.5 --fov 55 --hour 22.25 --time 2.44 --season 0",
    "40-clear": "--view 1 --hour 8.91 --season 1 --time 2.6 --weather 0",
    "41-fog": "--view 1 --hour 8.91 --season 1 --time 2.6 --weather 4",
    "42-drizzle": "--view 3 --weather 5 --hour 20.14 --season 1 --time 2.6",
    "43-evening": "--view 4 --fov 65 --hour 19.88 --time 1.47 --weather 4",
    "44-pavilion": "--third --walk 7.28 36.24 45 -9 --steps .31 --hour 15.37 --season 1",
    "45-entrance": "--third --walk 5.924 21.28 90 1 --map --hour 16",
    "46-silk": "--first --walk 8.19 21.24 90 -7 --hour 15.42 --open-doors",
    "47-wine": "--first --walk -8.18 -21.7 -98 -9 --open-doors --hour 14.09",
    "48-staircase": "--third --walk 11.656 20.35 180 2 --steps .23 --floor 3.18 --hour 16 --open-doors",
    "49-loft": "--first --walk 10.59 22.82 -65 -8 --floor 4.56 --hour 14.92 --open-doors",
    "50-veranda": "--first --walk 6.17 20.68 -51 -6 --floor 4.56 --hour 17.15 --season 0",
    "51-nightlook": "--first --walk 6.17 20.68 -51 -6 --floor 4.56 --hour 19.55 --season 0",
    "52-stage": "--eye 1.48 3.98 38.3 188 1 --hour 18.9 --weather 5 --season 2 --time 4.6",
    "53-screen": "--first --walk -.1 45.89 181 -6 --floor 3.36 --hour 19.15",
    "54-across": "--third --walk .04 46.34 -4 -6 --floor 3.36 --hour 18.91",
    "55-terrace": "--third --walk .53 -46.68 184 -5 --floor 3.36 --hour 17.51 --season 0",
    "56-weather": "--page 1 --weather 4 --view 1 --hour 9",
    "57-route": "--third --walk 6.16 21.38 -93 -3 --floor 4.56 --hour 17.77 --open-doors --page 2",
    "58-rail": "--walk -6.041 -44.35 0 -9 --floor 2.1 --hour 15.8 --third --detail 1.02 1.89 --face 180",
    "59-shadow": "--eye 4.46 1.69 11.61 23 -42 --hour 15.63 --quality 1 --season 1 --wind 0 --no-temporal --time 4 --fov 61",
    "60-footwork": "--walk -4.91 -43.57 0 -11 --floor 1.68 --third --detail .37 1.88 --steps .24 --season 1 --hour 15.84",
    "61-finale": "--walk 1.77 45.56 7 -4 --floor 3.36 --third --detail 1.035 4.05 --face 114 --hour 17.91 --season 2 --style 1",
    "62-sleeve": "--walk -6.041 -44.35 30 -82 --first --floor 2.1 --hour 15.8",
    "63-puddles": "--walk 5.16 18.7 0 -24 --third --detail 0.19 2.45 --hour 18.01 --season 0 --weather 3 --steps 1.34 --wind .46",
    "64-tracks": "--walk 5.16 18.7 0 -24 --third --detail 0.19 2.45 --hour 12.63 --season 3 --weather 0 --steps 1.34 --wind .46",
}


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=Path("build/Zhenhe.exe"))
    parser.add_argument("--out", type=Path, default=Path("previews"))
    parser.add_argument("--previous-exe", type=Path,
                        help="Also record matching ink and oil frames from an earlier release")
    parser.add_argument("--moon-reference", type=Path,
                        help="Record the original moon from a pre-exploration release")
    parser.add_argument("--movement-reference", type=Path,
                        help="Record the same railing and tree shadow with a pre-movement executable")
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)

    def render(exe, name, view):
        dest = args.out / (name + ".png")
        print(dest, flush=True)
        subprocess.run([str(exe.resolve()), "--shot", str(dest.resolve()),
                        "--size", "1920", "1080", *view.split()], check=True)

    for name, view in VIEWS.items():
        render(args.exe, name, view)
    page = Path(__file__).with_name("compare.html").read_text(encoding="utf-8")
    if args.previous_exe:
        render(args.previous_exe, "before-ink", VIEWS["28-color"])
        render(args.previous_exe, "before-oil", VIEWS["32-terrace"])
        page = page.replace('data-previous="0"', 'data-previous="1"')
    if args.moon_reference:
        render(args.moon_reference, "before-moon", VIEWS["39-tower"])
        page = page.replace('data-moon="0"', 'data-moon="1"')
    if args.movement_reference:
        render(args.movement_reference, "before-rail", VIEWS["58-rail"])
        render(args.movement_reference, "before-shadow", VIEWS["59-shadow"])
        page = page.replace('data-motion="0"', 'data-motion="1"')
    if (args.out / "Stability.mp4").is_file():
        page = page.replace('<section id="stability" hidden>', '<section id="stability">')
    (args.out / "index.html").write_text(page, encoding="utf-8")


if __name__ == "__main__":
    main()
