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
    "57-route": "--third --walk 6.16 21.38 -93 -3 --floor 4.56 --hour 17.77 --open-doors --page 4",
    "58-rail": "--walk -6.041 -44.35 0 -9 --floor 2.1 --hour 15.8 --third --detail 1.02 1.89 --face 180",
    "59-shadow": "--eye 4.46 1.69 11.61 23 -42 --hour 15.63 --quality 1 --season 1 --wind 0 --no-temporal --time 4 --fov 61",
    "60-footwork": "--walk -4.91 -43.57 0 -11 --floor 1.68 --third --detail .37 1.88 --steps .24 --season 1 --hour 15.84",
    "61-finale": "--walk 1.77 45.56 7 -4 --floor 3.36 --third --detail 1.035 4.05 --face 114 --hour 17.91 --season 2 --style 1",
    "62-sleeve": "--walk -6.041 -44.35 30 -82 --first --floor 2.1 --hour 15.8",
    "63-puddles": "--walk 5.16 18.7 0 -24 --third --detail 0.19 2.45 --hour 18.01 --season 0 --weather 3 --steps 1.34 --wind .46",
    "64-tracks": "--walk 5.16 18.7 0 -24 --third --detail 0.19 2.45 --hour 12.63 --season 3 --weather 0 --steps 1.34 --wind .46",
    "65-summit": "--walk -4.26 -56.78 178 -15 --third --floor 23.94 --hour 17.45 --distance 2.38",
    "66-oar": "--canoe 0 5 210 -1 --face 0 --third --hour 16.6 --stroke 1.2 --distance 1.75",
    "67-pagoda": "--eye .8 8.3 -31 -12 16 --fov 62 --hour 18.21",
    "68-lanes": "--third --walk 5.21 -5.72 67 -9 --face 90 --hour 15.07",
    "69-way": "--walk -5.07 -48.4 0 7 --third --floor 3.36 --hour 18.16 --pin 1 --map",
    "70-approach": "--walk -5.15 -50.45 0 10 --first --floor 3.36 --hour 17.5",
    "71-turn": "--walk -5.41 -59.95 0 4 --third --floor 7.57 --steps .24 --hour 15.52",
    "72-bell": "--walk -2.57 -57.79 34 1 --first --floor 23.94 --hour 17.46 --ring .24",
    "73-view": "--walk -4.7 -56.70 175 -21 --first --floor 23.94 --hour 17.96 --season 0",
    "74-lights": "--walk -4.7 -56.70 175 -21 --first --floor 23.94 --hour 19.42 --season 0",
    "75-paddle": "--canoe .186 7 1 -2 --third --hour 17.76 --time 2.6 --stroke 1.55",
    "76-waterline": "--canoe .25 .89 0 -4 --first --hour 17.86 --time 3.41 --stroke 1.24",
    "77-loft": "--walk 5.69 56.46 -6 -16 --third --floor 11.16 --hour 17.81",
    "78-tea": "--walk -27.0 -12.01 -36 9 --first --floor 6.57 --hour 16.88",
    "79-falls": "--walk -31.61 -17.97 -90 -14 --first --floor 7.96 --hour 15.8 --time 5.6",
    "80-colour": "--walk -31.61 -17.97 -90 -14 --first --floor 7.96 --hour 15.8 --time 5.6 --style 2",
    "81-through": "--walk 5.2 -5.72 90 0 --third --hour 14.17 --open-doors",
    "82-skywalk": "--eye -8.7 6.13 19.68 0 -9 --hour 17.32 --fov 62 --open-doors",
    "83-terrace": "--eye -7.893 6.106 6.072 60 -10 --hour 17.23",
    "84-itinerary": "--walk -5.1 -39 0 -8 --third --hour 17.89 --pin 1 --page 4",
    "85-ridge": "--walk -27.15 -9.12 46 -17 --third --floor 11.092 --hour 16.9 --season 2",
    "86-corner": "--eye -9.92 6.16 21.87 85 -10 --hour 17.68 --fov 66",
    "87-threshold": "--walk 5.27 -5.72 90 -8 --third --steps .78 --hour 15.07",
    "88-jade": "--walk 5.27 -5.72 90 -8 --third --steps .78 --hour 15.07 --open-doors",
    "89-clock": "--page 0 --hour 19.12 --third --season 1 --view 1",
    "90-options": "--bindings 0 --third --ui-zoom 2 --hour 17.35",
    "91-keyboard": "--bindings 1 --third --pointer --hour 16.93",
    "92-gamepad": "--bindings 2 --third --hour 18.45 --season 2",
    "93-point": "--third --walk 4.9 18.8 -1 -14 --target 5.29 14.7 --time 2.6 --hour 17.2 --steps .32",
    "94-large": "--page 2 --pointer --third --ui-zoom 3 --quality 1",
    "95-crag": "--eye -15 32 -26 -117 0 --hour 14",
    "96-waterfall": "--eye -33.4 29 -18.14 -90 -31 --hour 13",
    "97-cliff": "--ascent --time 12.16 --hour 15.85 --ui",
    "98-pull": "--ascent --time 21.81 --hour 15.85 --ui",
    "99-dial": "--eye -41 48.3 -9 -90 -13 --hour 12",
    "100-glider": "--ascent --time 37.91 --hour 15.85 --ui",
    "101-tiles": "--ascent --time 45.3 --hour 15.85 --ui",
    "102-railwalk": "--ascent --time 50.45 --hour 16.65 --ui",
    "103-kite": "--ascent --time 40.15 --hour 16.62 --style 2",
    "104-dusk": "--ascent --time 39.52 --hour 20.4 --season 1",
    "105-peak": "--summit --hour 8.25 --season 2 --ui --map",
    "106-quay": "--quay --hour 15.7 --ui",
    "107-shallows": "--river --time 5.81 --hour 15.75 --ui",
    "108-swim": "--river --time 8.88 --hour 16.05 --ui",
    "109-eye": "--river --time 12.93 --hour 16 --ui",
    "110-return": "--river --time 19.24 --hour 16.35 --ui",
    "111-splash": "--river --time 26.69 --hour 16.5 --ui",
    "112-wash": "--river --time 31.45 --style 2 --hour 15.35",
    "113-stroke": "--river --time 8.22 --style 3 --hour 19.82 --season 1",
    "114-current": "--river --time 26.68 --style 1 --hour 15.84",
    "115-spring": "--walk -42.22 -17.04 83 -22 --floor 32.76 --third --hour 10.7 --time 2.1",
    "116-creek": "--walk -32.17 -17.961 90 -5 --floor 5.77 --third --hour 13.1 --ui",
    "117-keys": "--bindings 3 --third --hour 17.53",
    "118-pad": "--bindings 4 --third --hour 16.2 --season 2",
    "119-boat": "--canoe .186 7 1 -2 --third --hour 17.76 --time 2.6 --stroke 1.55 --ui",
    "120-shoulder": "--third --walk -4.884 -1.045 255 -10 --floor 1.412 --open-doors --hour 16.85",
    "121-sill": "--third --walk 6 4.26 259 -9 --floor 1 --open-doors --hour 16.85 --face 261",
    "122-tea-stairs": "--third --walk -21.6 -27.5 -90 -12 --floor 1.55 --hour 15.7 --steps .62",
    "123-loft-stairs": "--third --walk -11.3883 -20.18 0 -15 --floor 2.57 --hour 16.65 --steps 1.22",
    "124-end-post": "--third --walk 2.75 1.04 116.1049 -11 --floor 2.4625 --hour 16.92 --steps 1.17",
    "125-pull": "--canoe .136 6.32 89 -4 --face 0 --third --distance 3.06 --hour 17.36 --time 2.85 --stroke 1.37",
    "126-lift": "--canoe .136 6.32 89 -4 --face 0 --third --distance 3.06 --hour 17.36 --time 2.85 --stroke 2.49",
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
    parser.add_argument("--world-reference", type=Path,
                        help="Record the old tower and player scale from the preceding town build")
    parser.add_argument("--menu-reference", type=Path,
                        help="Record the travel tab before the scalable menu update")
    parser.add_argument("--posture-reference", type=Path,
                        help="Record two matching shoulder shots with a previous game build")
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)

    def render(exe, name, view):
        dest = args.out / (name + ".png")
        print(dest, flush=True)
        subprocess.run([str(exe.resolve()), "--shot", str(dest.resolve()),
                        "--size", "1920", "1080", *view.split()], check=True)

    # One hidden GL context for all stills. Keep the standalone --shot path
    # for older comparison binaries which do not understand --gallery.
    manifest = "".join(f"{name} {view}\n" for name, view in VIEWS.items())
    subprocess.run([str(args.exe.resolve()), "--gallery", str(args.out.resolve()),
                    "--size", "1920", "1080"], input=manifest, text=True, check=True)
    page = Path(__file__).with_name("compare.html").read_text(encoding="utf-8")
    for switch, exe, pairs in (
        ("previous", args.previous_exe, {"ink": "28-color", "oil": "32-terrace"}),
        ("moon", args.moon_reference, {"moon": "39-tower"}),
        ("motion", args.movement_reference, {"rail": "58-rail", "shadow": "59-shadow"}),
        ("world", args.world_reference, {"tower": "67-pagoda", "size": "68-lanes"}),
        ("menu", args.menu_reference, {"menu": "10-camera"}),
        ("close", args.posture_reference, {"shoulder": "120-shoulder", "sill": "121-sill"}),
    ):
        if exe:
            for name, view in pairs.items():
                render(exe, "before-" + name, VIEWS[view])
        if all((args.out / f"before-{name}.png").is_file() for name in pairs):
            page = page.replace(f'data-{switch}="0"', f'data-{switch}="1"')
    for chapter in ("comparison", "posture", "footwork", "rowing", "river", "camera", "ascent", "controls", "stability"):
        if (args.out / f"{chapter.title()}.mp4").is_file():
            page = page.replace(f'<section id="{chapter}" hidden>', f'<section id="{chapter}">')
            page = page.replace(f'<a href="#{chapter}" hidden>', f'<a href="#{chapter}">')
    (args.out / "index.html").write_text(page, encoding="utf-8")


if __name__ == "__main__":
    main()
