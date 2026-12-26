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
}


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=Path("build/Zhenhe.exe"))
    parser.add_argument("--out", type=Path, default=Path("previews"))
    parser.add_argument("--previous-exe", type=Path,
                        help="Also record matching ink and oil frames from an earlier release")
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
    (args.out / "index.html").write_text(page, encoding="utf-8")


if __name__ == "__main__":
    main()
