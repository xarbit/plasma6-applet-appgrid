#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Screenshots or a video of the installed AppGrid, as a storyboard says.

A storyboard (scripts/playground/storyboards/*.toml) is either a video or a set of
screenshots, never both: what the session has (theme, scale, wallpaper,
apps, favourites, settings), then clips - the launcher or the popup - and
in each the scenes of a video (a subtitle, in every language it has, and
the steps) or the shots (a name and the steps before it). This checks it,
writes the script for the session (showcase/session.sh is the stage) and
runs it in a KWin and on a session bus of their own, never in yours, then
makes the video: clips joined, subtitles as a file per language, in the
picture if asked, a smaller WebM if asked.

Usage: [SHOWCASE_THEMES="light"] [SHOWCASE_SCALES="1"] scripts/playground/showcase.py <storyboard.toml> [out dir]
       scripts/playground/showcase.py --check <storyboard.toml>
       scripts/playground/showcase.py --list-themes
Needs Python 3.11, kwin_wayland, plasmashell, kactivitymanagerd, spectacle,
qdbus6, kwriteconfig6, plasma-apply-colorscheme, g++, gcc, wayland-scanner,
plasma-wayland-protocols, ffmpeg and ImageMagick (magick); for a video pipewire, wireplumber and
qml6 too.

Steps, one a line: open, close, reopen, wait <s>, hover|click|rightclick
<target> [ms], drag <target> to <target> (beside it), drop <target> on
<target> (onto it, held), key <key>, press <Key|Mod+Key>
(pressed and shown in the picture), write <text> (typed, into any field),
pick <menu entry> (in the open menu), quit-app <window class>,
wheel <target> <notches>, swipe <target> <dx> (a finger), type <text>,
text <text>, clear, setting <key>=<value>, park; the look, live, so a
scene can have one of its own: theme <light|dark|global theme>,
plasma-style <name>, colors <scheme>, icons <name>, cursor <name>,
accent <color>, wallpaper <name|path> (what there is: --list-themes;
in setup also "plain": GitHub's background, white or dark by theme);
and for the settings window settings open|close, settings page <n>,
settings scroll <n>.
Targets: app <n|last>, tab <n>, tab all, tab favorites, result <n>,
field, space [view] (free space in the grid), page <n> (a settings page in its sidebar), item <objectName>
(a handle with no text: grip_categories), label <text> (whatever
shows that text: a button, a check box, a choice - scrolled into sight).
After "settings open" the targets are the settings', until "settings close".
"""

import os
import shlex
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

HERE = Path(__file__).resolve().parent
SESSION = HERE / "showcase" / "session.sh"

SETUP_KEYS = {"themes", "scales", "wallpaper", "shown", "favorites", "folders", "recent", "hidden", "settings",
              "plasma_style", "colors", "icons", "user_themes"}
VIDEO_KEYS = {"subtitles", "language", "outputs", "webm_width"}
CLIP_KEYS = {"widget", "settings", "scene", "shot"}
SCENE_KEYS = {"title", "text", "steps", "at_least"}
SHOT_KEYS = {"name", "steps", "menu", "each_page", "scroll"}
WIDGETS = {"launcher": "dev.xarbit.appgrid.launcher", "popup": "dev.xarbit.appgrid.panel"}
DEFAULT_SHOWN = ["org.kde.*", "systemsettings", "firefox", "chromium", "thunderbird", "gimp", "org.gimp.GIMP",
                 "org.inkscape.Inkscape", "blender", "libreoffice-*", "vlc", "steam"]


class StoryboardError(Exception):
    pass


def unknown(table, allowed, where):
    extra = set(table) - allowed
    # A scene's title and line in other languages: title_de, text_de, ...
    extra = {k for k in extra if not (where.endswith("scene") and k.startswith(("text_", "title_")))}
    if extra:
        raise StoryboardError(f"{where}: unknown {', '.join(sorted(extra))}")


def load(path):
    with open(path, "rb") as f:
        board = tomllib.load(f)
    kind = board.get("kind")
    if kind not in ("video", "screenshots"):
        raise StoryboardError('kind must be "video" or "screenshots"')
    unknown(board, {"kind", "title", "setup", "video", "clip"}, "storyboard")
    setup = board.setdefault("setup", {})
    unknown(setup, SETUP_KEYS, "setup")
    if kind == "screenshots" and "video" in board:
        raise StoryboardError("a screenshots storyboard has no [video]")
    unknown(board.setdefault("video", {}), VIDEO_KEYS, "video")
    clips = board.get("clip") or []
    if not clips:
        raise StoryboardError("no [[clip]]")
    for n, clip in enumerate(clips, 1):
        where = f"clip {n}"
        clip["_settings"] = False
        unknown(clip, CLIP_KEYS | {"_settings"}, where)
        if clip.get("widget", "launcher") not in WIDGETS:
            raise StoryboardError(f"{where}: widget is launcher or popup")
        if kind == "video":
            if "shot" in clip:
                raise StoryboardError(f"{where}: a video has scenes, not shots")
            for m, scene in enumerate(clip.get("scene") or [], 1):
                unknown(scene, SCENE_KEYS, f"{where}, scene")
                for step in scene.get("steps", []):
                    compile_step(step, clip, f"{where}, scene {m}")
        else:
            if "scene" in clip:
                raise StoryboardError(f"{where}: screenshots have shots, not scenes")
            for m, shot in enumerate(clip.get("shot") or [], 1):
                unknown(shot, SHOT_KEYS, f"{where}, shot")
                if "name" not in shot:
                    raise StoryboardError(f"{where}, shot {m}: no name")
                for step in shot.get("steps", []):
                    compile_step(step, clip, f"{where}, shot {m}")
    return board


def q(text):
    return shlex.quote(str(text))


def context(clip):
    """Where a step acts: the settings while they are open, else the launcher or the popup."""
    if clip.get("_settings"):
        return "settings"
    return "shell" if clip.get("widget") == "popup" else "daemon"


def target(words, clip, where):
    """(process, objectName, index or None) of a target."""
    process = context(clip)
    if not words:
        raise StoryboardError(f"{where}: a target is missing")
    what, rest = words[0], words[1:]
    index = rest[0] if rest else None
    if what == "app" and index:
        return process, "appGrid", index
    if what == "result" and index:
        return process, "searchResultsList", index
    if what == "field":
        return process, "searchBar", None
    if what == "tab" and index == "all":
        return process, "allTab", None
    if what == "tab" and index == "favorites":
        return process, "favoritesTabRight", None
    if what == "tab" and index:
        return process, "categoryTabStrip", index
    if what == "page" and index:
        return "settings", "sidebar", index
    if what == "space":
        # Free space in a view (the grid by default), as one right-clicks it.
        return process, "space", rest[0] if rest else "appGrid"
    if what == "item" and rest:
        # One with no text of its own: a handle (grip_categories), a field.
        return process, rest[0], None
    if what == "label" and rest:
        # What one reads on screen: a button, a check box, a choice.
        return process, "label", " ".join(rest)
    raise StoryboardError(f"{where}: no target {' '.join(words)}")


def point(t):
    process, name, index = t
    return f'point {process} {name}{" " + q(index) if index else ""}'


def compile_step(step, clip, where):
    """The bash lines of one step."""
    words = shlex.split(step)
    if not words:
        raise StoryboardError(f"{where}: an empty step")
    verb, args = words[0], words[1:]
    popup = clip.get("widget") == "popup"
    process = context(clip)
    if verb == "open":
        return ["qdbus6 org.kde.plasmashell /PlasmaShell org.kde.PlasmaShell.activateLauncherMenu > /dev/null 2>&1 || true; sleep 3; forget_windows"
                if popup else "show_launcher"]
    if verb == "close":
        return ["hand key Escape; sleep 1" if popup else "launcher Hide; sleep 1"]
    if verb == "reopen":
        return ["reopen"]
    if verb == "wait" and len(args) == 1:
        return [f"sleep {float(args[0])}"]
    if verb in ("hover", "click", "rightclick"):
        # A duration after the target: "app 3 900" (not after a label).
        timed = len(args) >= 3 and args[-1].isdigit() and args[0] != "label"
        ms = args[-1] if timed else "700"
        t = target(args[:-1] if timed else args, clip, where)
        lines = [point(t), f'hand move "$x" "$y" {ms}', "hand wait 250"]
        if verb == "click":
            lines.append("hand click; sleep 0.8")
        if verb == "rightclick":
            lines.append("hand click right; sleep 1.2")
        return lines
    if verb == "drag" and "to" in args:
        # Beside the target: before or after it, as a reorder.
        i = args.index("to")
        a, b = target(args[:i], clip, where), target(args[i + 1:], clip, where)
        return [point(a), 'x0=$x y0=$y', point(b), 'hand move "$x0" "$y0" 700', 'hand drag "$((x + 30))" "$y" 1300', "sleep 0.9"]
    if verb == "drop" and "on" in args:
        # Onto the target's icon, held there: into a group, or making one
        # (on a tile, its icon folds and its edges reorder; the icon is above
        # the tile's middle, over its name).
        i = args.index("on")
        a, b = target(args[:i], clip, where), target(args[i + 1:], clip, where)
        return [point(a), 'x0=$x y0=$y', point(b), 'hand move "$x0" "$y0" 700', 'hand drop "$x" "$((y - 20))" 1300', "sleep 1"]
    if verb == "key" and len(args) == 1:
        return [f"hand key {q(args[0])}; sleep 0.4"]
    if verb == "press" and len(args) == 1:
        return [f"press {q(args[0])}"]
    if verb == "write" and args:
        # Quoted as every other step's text: "$", ";" or "|" in it stay text
        # (review 2026-12-27, R11-MIS); hand sends it as one line either way.
        return [f"hand write {q(' '.join(args))}; sleep 0.4"]
    if verb == "pick" and args:
        return [f"pick {process} {q(' '.join(args))}"]
    if verb == "quit-app" and len(args) == 1:
        return [f"quit_app {q(args[0])}"]
    if verb == "type" and args:
        text = " ".join(args)
        return [f"probe {process} {q('type ' + text)} {0.13 * len(text) + 0.6:.1f}"]
    if verb == "text":
        return [f"probe {process} {q('text ' + ' '.join(args))} 1"]
    if verb == "clear":
        return [f"probe {process} 'text ' 0.4"]
    if verb == "setting" and len(args) == 1 and "=" in args[0]:
        key, setting_value = args[0].split("=", 1)
        return [f"setting {q(key)} {q(setting_value)}"]
    if verb in ("theme", "global-theme") and len(args) == 1:
        return [f"look {q(args[0])}"]
    if verb in ("plasma-style", "colors", "icons", "cursor") and len(args) == 1:
        return [f"{verb.replace('-', '_')} {q(args[0])}"]
    if verb == "accent" and len(args) == 1:
        return [f"accent {q(args[0])}"]
    if verb == "wallpaper" and len(args) == 1:
        return [f"wallpaper {q(args[0])}"]
    if verb == "title" and args:
        return [f"retitle {q(' '.join(args))}"]
    if verb == "wheel" and len(args) >= 2 and args[-1].lstrip("-").isdigit():
        # The wheel, over the target: notches, down (negative: up).
        return [point(target(args[:-1], clip, where)), 'hand move "$x" "$y" 500', f"hand scroll {int(args[-1])}", "sleep 0.6"]
    if verb == "swipe" and len(args) >= 2 and args[-1].lstrip("-").isdigit():
        # A finger, from the target, sideways by that many pixels.
        return [point(target(args[:-1], clip, where)), f'hand swipe "$x" "$y" {int(args[-1])}', "sleep 0.8"]
    if verb == "park":
        return ["hand move 1900 20 400"]
    if verb == "settings" and args:
        if args[0] == "open":
            clip["_settings"] = True
            return ["settings_open"]
        if args[0] == "close":
            clip["_settings"] = False
            return ["probe settings close 1", "forget_windows"]
        if args[0] in ("page", "scroll") and len(args) == 2 and args[1].isdigit():
            return [f'probe settings "{args[0]} {args[1]}" 1.2']
    raise StoryboardError(f"{where}: no step {step!r}")


def script(board, path):
    """The script the session runs."""
    setup = board["setup"]
    lines = ["#!/bin/bash", "set -Eeuo pipefail",
             # Where it stopped, in the run's log.
             """trap 'echo "showcase: stopped at line $LINENO: $BASH_COMMAND" >&2' ERR""",
             f". {q(SESSION)}",
             f"storyboard={q(path)}",
             "favourites=(" + " ".join(map(q, setup.get("favorites", []))) + ")",
             "folders=(" + " ".join(q(f"{name}:{' '.join(ids)}") for name, ids in setup.get("folders", {}).items()) + ")",
             "recent=(" + " ".join(map(q, setup.get("recent", []))) + ")",
             "hidden_apps=(" + " ".join(map(q, setup.get("hidden", []))) + ")"]
    for key, v in setup.get("settings", {}).items():
        lines.append(f"kwriteconfig6 --file appgridrc --group General --key {q(key)} {q(value(v))}")
    if board["kind"] == "video":
        lines.append("showcase_pipewire")
    lines.append("showcase_start")
    scene = 0
    for clip in board["clip"]:
        clip["_settings"] = False
        lines.append(f"desktop {WIDGETS[clip.get('widget', 'launcher')]}")
        for key, v in clip.get("settings", {}).items():
            lines.append(f"setting {q(key)} {q(value(v))}")
        if board["kind"] == "video":
            lines.append("record")
            for s in clip.get("scene", []):
                lines.append(f"say {scene}" if s.get("text") or s.get("title") else 'say ""')
                for step in s.get("steps", []):
                    lines += compile_step(step, clip, "")
                if "at_least" in s:
                    lines.append(f"at_least {int(float(s['at_least']) * 1000)}")
                if clip.get("widget", "launcher") == "launcher" and not clip.get("_settings"):
                    lines.append(f"tidy {scene + 1}")
                scene += 1
            lines.append("endclip")
        else:
            process = "shell" if clip.get("widget") == "popup" else "daemon"
            for shot in clip.get("shot", []):
                for step in shot.get("steps", []):
                    lines += compile_step(step, clip, "")
                name = shot["name"]
                if shot.get("each_page"):
                    # Every settings page, each down to its end with scroll.
                    lines += ['probe settings "pages pages"', "n=0",
                              'while read -r page; do',
                              f'    name={q(name)}"-$(printf %02d $((n + 1)))-$(echo "$page" | tr \'A-Z &\' \'a-z--\' | tr -s -)"',
                              '    probe settings "page $n" 1.2', '    shot settings "$name"']
                    if shot.get("scroll"):
                        lines += ['    for down in 1 2 3 4 5 6; do', '        probe settings "scroll $down" 0.8',
                                  '        [ "$(cat "$out/scrolled" 2>/dev/null)" = 1 ] || break',
                                  '        shot settings "$name-$((down + 1))"', '    done']
                    lines += ['    n=$((n + 1))', 'done < "$out/pages"', "probe settings close 1"]
                elif shot.get("menu"):
                    lines.append(f"shot_menu {q(name)}")
                else:
                    who = "settings" if any(s.startswith("settings") for s in shot.get("steps", [])) else process
                    lines.append(f"shot {who} {q(name)}")
        lines.append("desktop_quit")
    return "\n".join(lines) + "\n"


def value(v):
    """A setting as appgridrc spells it."""
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, list):
        return ",".join(map(str, v))
    return str(v)


def run(cmd, **kw):
    return subprocess.run(cmd, check=True, **kw)


def stage(out, inside, theme, scale, setup):
    """The script in a session of its own, its results in out."""
    # Nothing of an earlier run into the same folder: its extra clips went
    # into this run's video, its cues broke the subtitles, its shots were
    # counted (review 2026-12-27, G2-DS, R13-MIS).
    if out.is_dir():
        for old in [*out.glob("clip-*"), *out.glob("full/*.png"), *out.glob("window/*.png"), *out.glob("plain/*")]:
            old.unlink()
    env = dict(os.environ)
    shown = setup.get("shown", DEFAULT_SHOWN)
    env["SHOWCASE_SHOWN"] = "*" if shown == ["*"] else " ".join(shown)
    wallpaper = setup.get("wallpaper", "Next")
    if wallpaper == "plain":
        # GitHub's own background, light or dark: a window recorded on it
        # sits on a README page as if cut out, shadow and all.
        out.mkdir(parents=True, exist_ok=True)
        plain = out / "plain.png"
        colour = "#0d1117" if "dark" in theme.lower() else "#ffffff"
        run(["magick", "-size", "64x64", f"xc:{colour}", str(plain)])
        wallpaper = str(plain)
    elif "/" not in wallpaper:
        wallpaper = f"/usr/share/wallpapers/{wallpaper}"  # Plasma's package: its size, its dark image
    env["SHOWCASE_WALLPAPER"] = wallpaper
    env["SHOWCASE_PLASMA_STYLE"] = setup.get("plasma_style", "")
    env["SHOWCASE_COLORS"] = setup.get("colors", "")
    env["SHOWCASE_ICONS"] = setup.get("icons", "")
    env["SHOWCASE_USER_THEMES"] = "1" if setup.get("user_themes") else ""
    out.mkdir(parents=True, exist_ok=True)
    (out / "full").mkdir(exist_ok=True)
    (out / "window").mkdir(exist_ok=True)
    run(["bash", "-c", f'. {q(SESSION)}; showcase_run {q(out)} {q(inside)} {q(theme)} {q(scale)}'], env=env)


# Titles at the top, large; the lines at the bottom, above the panel; a key
# pressed in a box above the line.
ASS_HEAD = """[Script Info]
ScriptType: v4.00+
PlayResX: 1920
PlayResY: 1080
WrapStyle: 0

[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Title,Noto Sans,64,&H00FFFFFF,&H00FFFFFF,&H64000000,&H00000000,-1,0,0,0,100,100,0,0,1,3,2,8,60,60,70,1
Style: Line,Noto Sans,40,&H00FFFFFF,&H00FFFFFF,&H64000000,&H00000000,0,0,0,0,100,100,0,0,1,2.5,1.5,2,60,60,90,1
Style: Key,Noto Sans Mono,46,&H00FFFFFF,&H00FFFFFF,&H50303030,&H50303030,-1,0,0,0,100,100,0,0,3,14,0,2,60,60,170,1

[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
"""


def ass_time(ms):
    return f"{ms // 3600000}:{ms // 60000 % 60:02d}:{ms // 1000 % 60:02d}.{ms % 1000 // 10:02d}"


def srt_time(ms):
    return f"{ms // 3600000:02d}:{ms // 60000 % 60:02d}:{ms // 1000 % 60:02d},{ms % 1000:03d}"


def make_video(board, run_dir, final):
    """The clips joined, the subtitles per language, the subtitled and WebM versions."""
    clips = sorted(run_dir.glob("clip-*.mp4"))
    if not clips:
        raise StoryboardError(f"no clip recorded: {run_dir}/run.log")
    scenes = [s for clip in board["clip"] for s in clip.get("scene", [])]
    video = board["video"]
    main = video.get("language", "en")
    cues, offset = [], 0  # (from, to, "scene"|"title", scene or text)
    for clip in clips:
        for line in clip.with_suffix(".cues").read_text().splitlines():
            start, end, kind, what = line.split("\t", 3)
            if kind == "key":  # a key pressed, shown as it is
                cues.append((int(start) + offset, int(end) + offset, "key", {"title": what}))
            elif kind == "scene":
                cues.append((int(start) + offset, int(end) + offset, "scene", scenes[int(what)]))
            elif what.startswith("="):  # the scene's own title
                cues.append((int(start) + offset, int(end) + offset, "title", scenes[int(what[1:])]))
            else:  # a title a step set: the same in every language
                cues.append((int(start) + offset, int(end) + offset, "title", {"title": what}))
        length = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", clip],
                                check=True, capture_output=True, text=True).stdout
        offset += int(float(length) * 1000)
    languages = sorted({k.split("_", 1)[1] for s in scenes for k in s if k.startswith(("text_", "title_"))})
    srts, asses = {}, {}
    for language in [main] + [x for x in languages if x != main]:
        def say(entry, key):
            return entry.get(f"{key}_{language}") or entry.get(key) if language != main else entry.get(key)
        # The file for YouTube: the line, and above it the title it is under.
        lines = [(a, b, say(e, "text")) for a, b, kind, e in cues if kind == "scene" and say(e, "text")]
        titles = [(a, b, say(e, "title")) for a, b, kind, e in cues if kind == "title" and say(e, "title")]
        keys = [(a, b, e["title"]) for a, b, kind, e in cues if kind == "key"]
        def title_at(t):
            return next((x for a, b, x in titles if a <= t < b), "")
        entries = [(a, b, (title_at(a) + "\n" if title_at(a) else "") + t) for a, b, t in lines]
        suffix = "" if language == main else f".{language}"
        srt = final / f"appgrid{suffix}.srt"
        srt.write_text("".join(f"{n}\n{srt_time(a)} --> {srt_time(b)}\n{t}\n\n" for n, (a, b, t) in enumerate(entries, 1)))
        srts[language] = srt
        # In the picture: the title at the top, the line at the bottom.
        ass = final / f"appgrid{suffix}.ass"
        ass.write_text(ASS_HEAD + "".join(
            f"Dialogue: 0,{ass_time(a)},{ass_time(b)},{style},,0,0,0,,{t}\n"
            for style, rows in (("Title", titles), ("Line", lines), ("Key", keys)) for a, b, t in rows))
        asses[language] = ass
    listing = run_dir / "clips.txt"
    listing.write_text("".join(f"file '{c}'\n" for c in clips))
    mp4 = final / "appgrid.mp4"
    run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", listing, "-c:v", "libx264", "-preset", "slow",
         "-crf", "18", "-pix_fmt", "yuv420p", "-r", "60", "-movflags", "+faststart", mp4])
    subtitles = video.get("subtitles", "file")
    if subtitles in ("burn", "both"):
        for language, ass in asses.items():
            name = final / ("appgrid-subtitled.mp4" if language == main else f"appgrid-subtitled.{language}.mp4")
            run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-i", mp4, "-vf", f"ass={ass}",
                 "-c:v", "libx264", "-preset", "slow", "-crf", "18", "-pix_fmt", "yuv420p", "-movflags", "+faststart", name])
    for ass in asses.values():
        ass.unlink()
    if subtitles == "burn":
        for srt in srts.values():
            srt.unlink()
    if "webm" in video.get("outputs", ["mp4"]):
        run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-i", mp4, "-vf", f"scale={video.get('webm_width', 1280)}:-2", "-r", "30",
             "-c:v", "libvpx-vp9", "-b:v", "0", "-crf", "36", "-row-mt", "1", final / "appgrid.webm"])
    return f"{offset // 1000} s, {len(cues)} titles and lines, {len(srts)} languages"


def main():
    args = sys.argv[1:]
    if args[:1] == ["--list-themes"]:
        for name, cmd in (("Global themes (theme)", ["plasma-apply-lookandfeel", "--list"]),
                          ("Plasma styles (plasma-style)", ["plasma-apply-desktoptheme", "--list-themes"]),
                          ("Color schemes (colors)", ["plasma-apply-colorscheme", "--list-schemes"]),
                          ("Cursors (cursor)", ["plasma-apply-cursortheme", "--list-themes"])):
            print(f"{name}:\n" + subprocess.run(cmd, capture_output=True, text=True).stdout)
        icons = sorted({p.name for d in ("/usr/share/icons", os.path.expanduser("~/.local/share/icons")) if os.path.isdir(d)
                        for p in Path(d).iterdir() if (p / "index.theme").exists()})
        print("Icons (icons):\n " + "\n ".join(icons))
        print("Wallpapers (wallpaper):\n " + "\n ".join(sorted(p.name for p in Path("/usr/share/wallpapers").iterdir())))
        return
    check = args[:1] == ["--check"]
    if check:
        args = args[1:]
    if not args:
        sys.exit(__doc__)
    path = Path(args[0]).resolve()
    try:
        board = load(path)
    except (StoryboardError, tomllib.TOMLDecodeError) as e:
        sys.exit(f"{path}: {e}")
    if check:
        print(f"{path.name}: {board['kind']}, {len(board['clip'])} clips")
        return
    out = Path(args[1] if len(args) > 1 else tempfile.mkdtemp(suffix="-appgrid-showcase")).resolve()
    out.mkdir(parents=True, exist_ok=True)
    inside = out / "inside.sh"
    inside.write_text(script(board, path))
    run(["bash", "-c", f". {q(SESSION)}; showcase_probe {q(out)}"])
    setup = board["setup"]
    themes = setup.get("themes", ["dark"] if board["kind"] == "video" else ["light", "dark"])
    scales = setup.get("scales", [1] if board["kind"] == "video" else [1, 1.25, 1.5])
    # A quicker run, one theme or scale only: SHOWCASE_THEMES, SHOWCASE_SCALES.
    themes = os.environ.get("SHOWCASE_THEMES", " ".join(map(str, themes))).split()
    scales = os.environ.get("SHOWCASE_SCALES", " ".join(map(str, scales))).split()
    for theme in themes:
        for scale in scales:
            run_dir = out / f"{theme}-{scale}"
            print(f"== {theme}, scale {scale}", flush=True)
            stage(run_dir, inside, theme, scale, setup)
            if board["kind"] == "video":
                print("   " + make_video(board, run_dir, run_dir), flush=True)
            else:
                full = len(list((run_dir / "full").glob("*.png")))
                window = len(list((run_dir / "window").glob("*.png")))
                print(f"   {full} full, {window} window", flush=True)
    print(f"all of it: {out}")


if __name__ == "__main__":
    main()
