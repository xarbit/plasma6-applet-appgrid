# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# shellcheck shell=bash
#
# The stage of showcase.py: a plain Plasma in a KWin and a session bus of
# their own (Breeze light or dark, English, a wallpaper), with the installed
# AppGrid and the favourites, folders, recently used and hidden apps the
# storyboard asks for. Your session and files are not touched.
#
# Outside: showcase_run <run dir> <script> <theme> <scale> starts the script
# in such a session (SHOWCASE_SHOWN: the apps there are, as patterns of
# their ids; SHOWCASE_WALLPAPER). Inside: showcase_start sets it all up
# (favourites, folders, recent, hidden_apps: arrays the script sets first); then
# desktop, launcher, setting, reopen, probe and shot drive it, hand moves
# the pointer and types as a person does (point says where), and record,
# say and endclip make a video of it.

showcase_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

# --- outside the session ---

showcase_probe() { # <out dir>: the probe and the hand, built once
    local protocol=/usr/share/plasma-wayland-protocols/fake-input.xml
    read -ra flags <<< "$(pkg-config --cflags --libs Qt6Quick Qt6Widgets)"
    g++ -std=c++20 -shared -fPIC -O1 "$showcase_dir/../shots-probe.cpp" -o "$1/shots-probe.so" "${flags[@]}"
    wayland-scanner client-header "$protocol" "$1/fake-input-client-protocol.h"
    wayland-scanner private-code "$protocol" "$1/fake-input-protocol.c"
    read -ra flags <<< "$(pkg-config --cflags --libs wayland-client xkbcommon)"
    gcc -O1 -I"$1" "$showcase_dir/input.c" "$1/fake-input-protocol.c" -o "$1/input" "${flags[@]}" -lm
    protocol=/usr/share/plasma-wayland-protocols/zkde-screencast-unstable-v1.xml
    wayland-scanner client-header "$protocol" "$1/zkde-screencast-unstable-v1-client-protocol.h"
    wayland-scanner private-code "$protocol" "$1/zkde-screencast-protocol.c"
    gcc -O1 -I"$1" "$showcase_dir/screencast.c" "$1/zkde-screencast-protocol.c" -o "$1/screencast" "${flags[@]}"
}

showcase_run() { # <run dir> <script> <theme> <scale>
    local run=$1 script=$2 home mark datadirs entry file
    home=$(mktemp -d); mark=$(basename "$home")
    mkdir -p "$home"/.config "$home"/.cache "$home"/.local/share "$home"/.local/state; mkdir -m 700 "$home/run"
    # A global theme writes its defaults to kdedefaults - icons, the Plasma
    # style, the color scheme's name - which Plasma reads first, as
    # startplasma puts it there (XDG_CONFIG_DIRS, below): without it a theme
    # changed the colors alone.
    mkdir -p "$home/.config/kdedefaults"
    # No Bluetooth file transfer: without a system bus the service quits at
    # once, and kded's Bluetooth module asked for it again, thousands of
    # times a minute. The user's own service file comes first, read as the
    # bus starts; this one starts nothing that answers.
    mkdir -p "$home/.local/share/dbus-1/services"
    printf '[D-BUS Service]\nName=org.bluez.obex\nExec=/usr/bin/sleep infinity\n' > "$home/.local/share/dbus-1/services/org.bluez.obex.service"
    # KWin hands its screencast and its fake input only to a program its
    # desktop file allows to: showcase/screencast.c and the hand.
    mkdir -p "$home/.local/share/applications"
    printf '[Desktop Entry]\nType=Application\nName=AppGrid showcase screencast\nExec=%s\nNoDisplay=true\nX-KDE-Wayland-Interfaces=zkde_screencast_unstable_v1\n' \
        "$(dirname "$run")/screencast" > "$home/.local/share/applications/appgrid-showcase-screencast.desktop"
    printf '[Desktop Entry]\nType=Application\nName=AppGrid showcase hand\nExec=%s\nNoDisplay=true\nX-KDE-Wayland-Interfaces=org_kde_kwin_fake_input\n' \
        "$(dirname "$run")/input" > "$home/.local/share/applications/appgrid-showcase-hand.desktop"
    # Your own themes too, if the storyboard wants them: read where they are.
    if [ -n "${SHOWCASE_USER_THEMES:-}" ]; then
        mkdir -p "$home/.local/share/plasma"
        for entry in plasma/desktoptheme plasma/look-and-feel color-schemes icons wallpapers aurorae; do
            [ ! -e "${XDG_DATA_HOME:-$HOME/.local/share}/$entry" ] || ln -s "${XDG_DATA_HOME:-$HOME/.local/share}/$entry" "$home/.local/share/$entry"
        done
    fi
    # The apps the storyboard shows: the session's data folder is /usr/share
    # with an applications folder of those alone (all there are: "*").
    datadirs=${XDG_DATA_DIRS:-/usr/local/share:/usr/share}
    if [ "${SHOWCASE_SHOWN:-*}" != "*" ]; then
        local pattern id
        mkdir -p "$home/share/applications"
        for entry in /usr/share/*; do [ "$(basename "$entry")" = applications ] || ln -s "$entry" "$home/share/"; done
        for file in /usr/share/applications/*.desktop; do
            id=$(basename "$file" .desktop)
            for pattern in $SHOWCASE_SHOWN; do
                # shellcheck disable=SC2053 # a pattern, on purpose
                if [[ $id == $pattern ]]; then ln -s "$file" "$home/share/applications/"; break; fi
            done
        done
        datadirs=$home/share
    fi
    # Not the terminal on stdin: timeout puts the session in a process group of
    # its own, and a tool there reading the terminal (ffmpeg) was stopped
    # (SIGTTIN) for good.
    env -u WAYLAND_DISPLAY -u DISPLAY -u DBUS_SESSION_BUS_ADDRESS -u LC_ALL -u LANGUAGE \
        HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_CACHE_HOME="$home/.cache" XDG_DATA_HOME="$home/.local/share" \
        XDG_STATE_HOME="$home/.local/state" XDG_RUNTIME_DIR="$home/run" XDG_CURRENT_DESKTOP=KDE KDE_FULL_SESSION=true KDE_SESSION_VERSION=6 \
        XDG_DATA_DIRS="$datadirs" XDG_CONFIG_DIRS="$home/.config/kdedefaults:${XDG_CONFIG_DIRS:-/etc/xdg}" \
        DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent/bus QT_FORCE_STDERR_LOGGING=1 LANG=C.UTF-8 \
        SHOWCASE_MARK="$mark" SHOTS_OUT="$run" SHOTS_COMMAND="$home/command" SHOTS_PROBE="$(dirname "$run")/shots-probe.so" \
        SHOWCASE_PLASMA_STYLE="${SHOWCASE_PLASMA_STYLE:-}" SHOWCASE_COLORS="${SHOWCASE_COLORS:-}" SHOWCASE_ICONS="${SHOWCASE_ICONS:-}" \
        SHOTS_THEME="$3" SHOTS_SCALE="$4" SHOTS_WALLPAPER="${SHOWCASE_WALLPAPER:-/usr/share/wallpapers/Next}" \
        timeout 1800 dbus-run-session -- bash "$script" --inside < /dev/null > "$run/run.log" 2>&1 \
        || echo "run failed: $run/run.log"
    # What the bus started outlives it: ended by the mark alone.
    for entry in /proc/[0-9]*; do
        if { tr '\0' '\n' < "$entry/environ"; } 2>/dev/null | grep -qx "SHOWCASE_MARK=$mark"; then kill "${entry#/proc/}" 2>/dev/null || true; fi
    done
    rm -rf "$home"
}

# --- inside the session ---

out=${SHOTS_OUT:-}

installed() { # <app id>...: those there are
    local id dir
    for id in "$@"; do
        for dir in ${XDG_DATA_DIRS//:/ }; do [ -f "$dir/applications/$id.desktop" ] && { echo "$id"; break; }; done
    done
    true
}

showcase_start() {
    local id
    # The global theme (light, dark: Breeze's), as System Settings applies
    # one - its colors, Plasma style, icons, cursor - then what the
    # storyboard sets on top of it.
    QT_QPA_PLATFORM=offscreen plasma-apply-lookandfeel -a "$(global_theme "$SHOTS_THEME")" > /dev/null 2>&1 || true
    [ -z "${SHOWCASE_PLASMA_STYLE:-}" ] || QT_QPA_PLATFORM=offscreen plasma-apply-desktoptheme "$SHOWCASE_PLASMA_STYLE" > /dev/null 2>&1 || true
    [ -z "${SHOWCASE_COLORS:-}" ] || QT_QPA_PLATFORM=offscreen plasma-apply-colorscheme "$SHOWCASE_COLORS" > /dev/null 2>&1 || true
    [ -z "${SHOWCASE_ICONS:-}" ] || QT_QPA_PLATFORM=offscreen /usr/lib/plasma-changeicons "$SHOWCASE_ICONS" > /dev/null 2>&1 || true
    # No software to install among the results (KRunner's Software Center).
    kwriteconfig6 --file krunnerrc --group Plugins --key krunner_appstreamEnabled false
    kbuildsycoca6 > /dev/null 2>&1 || true
    # New windows - the settings - in the middle of the screen.
    kwriteconfig6 --file kwinrc --group Windows --key Placement Centered

    kwin_wayland --virtual --width 1920 --height 1080 --scale "$SHOTS_SCALE" --no-lockscreen --socket wl-showcase > "$out/kwin.log" 2>&1 &
    # Ended with the session by its PID: kwin_wayland has cap_sys_nice, so its
    # environment cannot be read and showcase_run's mark never found it - every
    # run left one behind.
    showcase_kwin=$!
    trap 'kill "$showcase_kwin" 2>/dev/null || true' EXIT
    for _ in $(seq 60); do [ -S "$XDG_RUNTIME_DIR/wl-showcase" ] && break; sleep 0.25; done
    export WAYLAND_DISPLAY=wl-showcase QT_QPA_PLATFORM=wayland
    dbus-update-activation-environment WAYLAND_DISPLAY QT_QPA_PLATFORM XDG_CURRENT_DESKTOP
    # kactivitymanagerd as the bus starts it, once (see scripts/qa/upgrade-from-1.9.sh).
    for _ in $(seq 40); do qdbus6 org.kde.ActivityManager /ActivityManager/Activities CurrentActivity > /dev/null 2>&1 && break; sleep 0.25; done
    showcase_activity=$(qdbus6 org.kde.ActivityManager /ActivityManager/Activities CurrentActivity 2>/dev/null || true)

    # The storyboard's favourites, folders, hidden and recently used apps, of
    # the apps there are.
    local layout="" entry name ids n=0 path
    for entry in "${favourites[@]}"; do
        case "$entry" in
            "~/"*) # a file of its own, made in the session's home
                path=$HOME/${entry#\~/}; mkdir -p "$(dirname "$path")"; [ -e "$path" ] || : > "$path"
                qdbus6 org.kde.ActivityManager /ActivityManager/Resources/Linking LinkResourceToActivity \
                    org.kde.plasma.favorites.documents "$path" ":global" > /dev/null 2>&1 || true
                layout+="app:$path," ;;
            *://*) # a web link
                qdbus6 org.kde.ActivityManager /ActivityManager/Resources/Linking LinkResourceToActivity \
                    org.kde.plasma.favorites.documents "$entry" ":global" > /dev/null 2>&1 || true
                layout+="app:$entry," ;;
            *)
                for id in $(installed "$entry"); do
                    qdbus6 org.kde.ActivityManager /ActivityManager/Resources/Linking LinkResourceToActivity \
                        org.kde.plasma.favorites.applications "applications:$id.desktop" ":global" > /dev/null 2>&1 || true
                    layout+="app:$id.desktop,"
                done ;;
        esac
    done
    for entry in "${folders[@]}"; do # "Name:id id ..."
        name=${entry%%:*}; ids=$(installed ${entry#*:}); n=$((n + 1))
        [ -n "$ids" ] || continue
        for id in $ids; do
            qdbus6 org.kde.ActivityManager /ActivityManager/Resources/Linking LinkResourceToActivity \
                org.kde.plasma.favorites.applications "applications:$id.desktop" ":global" > /dev/null 2>&1 || true
        done
        layout+="folder:f$n,"
        kwriteconfig6 --file appgridrc --group FavoriteFolders --group "f$n" --key Name "$name"
        kwriteconfig6 --file appgridrc --group FavoriteFolders --group "f$n" --key Members "$(printf '%s.desktop\n' $ids | paste -sd,)"
    done
    kwriteconfig6 --file appgridrc --group General --key favoriteLayout "${layout%,}"
    # The "swipe right or press Esc" hint is for a first opening: in a picture
    # it only covers the folder.
    kwriteconfig6 --file "$XDG_STATE_HOME/appgridstaterc" --group General --key SwipeBackLearned true
    ids=$(installed "${hidden_apps[@]}" | sed 's/$/.desktop/' | paste -sd,)
    [ -z "$ids" ] || kwriteconfig6 --file appgridrc --group General --key hiddenApps "$ids"
    for id in $(installed "${recent[@]}"); do
        qdbus6 org.kde.ActivityManager /ActivityManager/Resources RegisterResourceEvent \
            dev.xarbit.appgrid 0 "applications:$id" 0 > /dev/null 2>&1 || true
        sleep 0.2
    done

    # The daemon first, with the probe (the settings it starts inherit it).
    # Asked without starting one: the bus would start the installed daemon,
    # without the probe, and it would take the name.
    LD_PRELOAD="$SHOTS_PROBE" appgrid --daemon > "$out/daemon.log" 2>&1 &
    for _ in $(seq 40); do [ "$(qdbus6 org.freedesktop.DBus / org.freedesktop.DBus.NameHasOwner dev.xarbit.appgrid 2>/dev/null)" = true ] && break; sleep 0.25; done
}

desktop() { # <widget id>: plasmashell with it in the panel
    local image=$SHOTS_WALLPAPER
    [ ! -d "$image" ] || image=$image/ # a package, as Plasma writes one
    sed -e "s|@WIDGET@|$1|" -e "s|@ACTIVITY@|$showcase_activity|" -e "s|@WALLPAPER@|file://$image|" \
        "$showcase_dir/appletsrc" > "$HOME/.config/plasma-org.kde.plasma.desktop-appletsrc"
    LD_PRELOAD="$SHOTS_PROBE" plasmashell --no-respawn >> "$out/plasmashell.log" 2>&1 &
    shell=$!
    sleep 15
    forget_windows
}
desktop_quit() {
    qdbus6 org.kde.plasmashell /MainApplication quit > /dev/null 2>&1 || kill "$shell"
    sleep 3
}
probe() { # <daemon|settings|shell> <command> [seconds to wait after it]
    echo "$2" > "$SHOTS_COMMAND.$1.new"
    mv "$SHOTS_COMMAND.$1.new" "$SHOTS_COMMAND.$1"
    for _ in $(seq 50); do [ -e "$SHOTS_COMMAND.$1" ] || break; sleep 0.1; done
    sleep "${3:-0.6}"
}
launcher() { qdbus6 dev.xarbit.appgrid /Standalone "$1" > /dev/null 2>&1 || true; }
launcher_shown() { [ -n "$(window_at daemon | tr -d ' ')" ]; }
show_launcher() { # open, and wait until it shows: the first one, in a session
    # just started, can take a while - a Show then went nowhere and the shot
    # was the bare desktop. Show, not Toggle: asked again, it stays open.
    local try
    for try in 1 2 3 4 5 6; do
        launcher_shown && { forget_windows; return 0; }
        launcher Show; sleep 2.5; forget_windows
    done
    launcher_shown || echo "showcase: the launcher did not open" >> "$out/hand.log"
}
setting() { kwriteconfig6 --notify --file appgridrc --group General --key "$1" "$2"; sleep 1; }
reopen() { launcher Hide; sleep 1; show_launcher; }
shot() { # <process> <name>: the desktop, and the window alone with its shadow
    spectacle -b -n -f -o "$out/full/$2.png" > /dev/null 2>&1 || true
    spectacle -b -n -a -o "$out/window/$2.png" > /dev/null 2>&1 || probe "$1" "grab window/$2.png" 0.3
}

shot_menu() { # <name>: a menu is a window of its own - the desktop's part
    # with AppGrid's windows and their menus in it, as window/<name>: taken
    # once on a black and once on a white desktop, so it is see-through where
    # the desktop shows (the shadows too), as a window shot is.
    local box plain=$out/plain
    spectacle -b -n -f -o "$out/full/$1.png" > /dev/null 2>&1 || true
    box=$(windows_box)
    mkdir -p "$plain"
    magick -size 64x64 xc:black "$plain/black.png"
    magick -size 64x64 xc:white "$plain/white.png"
    for colour in black white; do
        plasma-apply-wallpaperimage "$plain/$colour.png" > /dev/null 2>&1 || true
        sleep 2 # Plasma fades from one to the next
        spectacle -b -n -f -o "$plain/on-$colour.png" > /dev/null 2>&1 || true
    done
    plasma-apply-wallpaperimage "${showcase_wallpaper:-$SHOTS_WALLPAPER}" > /dev/null 2>&1 || true
    matte "$plain/on-black.png" "$plain/on-white.png" "$box" "$out/window/$1.png" \
        || ffmpeg -nostdin -v error -y -i "$out/full/$1.png" -vf "crop=$box" "$out/window/$1.png" || true
    sleep 2
}
matte() { # <on black> <on white> <w:h:x:y> <out>: the part as it is, see-through by as much as the desktop shows
    local w h x y t
    IFS=: read -r w h x y <<< "$3"
    t=$(mktemp -d) || return 1
    magick "$1" -crop "${w}x${h}+${x}+${y}" +repage "$t/b.png" &&
    magick "$2" -crop "${w}x${h}+${x}+${y}" +repage "$t/w.png" &&
    # How much of the desktop shows: as much as black and white differ, in the channel that differs most.
    magick "$t/b.png" "$t/w.png" -compose difference -composite -separate -evaluate-sequence max -negate "$t/a.png" &&
    # The colour itself: on black, it is the colour times how much of it there is.
    magick "$t/b.png" "$t/a.png" -compose divide_src -composite "$t/c.png" &&
    magick "$t/c.png" "$t/a.png" -alpha off -compose copy_opacity -composite -define png:color-type=6 "$4"
    local ok=$?
    rm -rf "$t"
    return $ok
}
windows_box() { # w:h:x:y around AppGrid's windows (in screen pixels, a margin of 24)
    local id scale=${SHOTS_SCALE:-1}
    id=$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$showcase_dir/geometry.js" "showcase-$RANDOM")
    local from; from=$(wc -l < "$out/kwin.log")
    qdbus6 org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run > /dev/null
    sleep 0.3
    tail -n +"$((from + 1))" "$out/kwin.log" | awk -F'\t' -v s="$scale" '/SHOWCASE (dev\.xarbit\.)?appgrid\t/ {
            if (n++ == 0 || $2 < x0) x0 = $2; if (n == 1 || $3 < y0) y0 = $3
            if ($2 + $4 > x1) x1 = $2 + $4; if ($3 + $5 > y1) y1 = $3 + $5 }
        END { m = 24; x0 -= m; y0 -= m; x1 += m; y1 += m; if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0
              printf "%d:%d:%d:%d", (x1 - x0) * s, (y1 - y0) * s, x0 * s, y0 * s }'
}

kwin_script() { # <file>: run once by KWin
    local id
    id=$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$1" "showcase-$RANDOM")
    qdbus6 org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run > /dev/null
    sleep 0.3
    qdbus6 org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.stop > /dev/null 2>&1 || true
}
settings_open() { # the settings window, at the size of the pictures, in the middle
    launcher Hide; sleep 0.5
    launcher Configure; sleep 4
    probe settings "size 1100x760" 0.8
    kwin_script "$showcase_dir/center.js"
    sleep 0.5
    forget_windows
}

hand() { # <command>: real input (showcase/input.c), done when it says so
    if [ -z "${HAND_PID:-}" ]; then
        coproc HAND { "$(dirname "$SHOTS_PROBE")/input" 2>> "$out/hand.log"; }
    fi
    echo "$*" >&"${HAND[1]}"
    read -r _ <&"${HAND[0]}"
}
window_at() { # <daemon|settings|shell>: "x y" of the window's top left on the screen, none if it is not shown
    local id from
    from=$(wc -l < "$out/kwin.log")
    id=$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$showcase_dir/geometry.js" "showcase-$RANDOM")
    qdbus6 org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run > /dev/null
    sleep 0.3
    qdbus6 org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.stop > /dev/null 2>&1 || true
    # This listing alone: the launcher is AppGrid's window without
    # "Settings" (its class appgrid, the settings' dev.xarbit.appgrid), the
    # popup plasmashell's that is neither the desktop nor the panel.
    tail -n +"$((from + 1))" "$out/kwin.log" | awk -F'\t' -v who="$1" '/SHOWCASE (dev\.xarbit\.)?appgrid\t/ && ((who == "settings") == ($6 ~ /Settings/)) { x = $2; y = $3 }
        /SHOWCASE plasmashell/ && who == "shell" && $4 < 1900 && $5 > 150 { x = $2; y = $3 }
        END { print x, y }'
}
# Where each window is, asked of KWin once and kept until a window opens,
# closes or moves (forget_windows): a pointer step no longer waits for KWin.
declare -A window_place=()
forget_windows() { window_place=(); }
point() { # <process> <name> [index]: x and y, where the item is on the screen
    local wx wy ix iy
    [ -n "${window_place[$1]:-}" ] || window_place[$1]=$(window_at "$1")
    read -r wx wy <<< "${window_place[$1]}"
    rm -f "$out/at"
    probe "$1" "at ${*:2}" 0.1
    # Not found (the probe says so in the log): where the pointer is.
    [ -s "$out/at" ] || { x=${x:-960} y=${y:-540}; return; }
    # A line with no end: read says so, and has read it.
    read -r ix iy < "$out/at" || true
    x=$((wx + ix)) y=$((wy + iy))
}

# --- a video ---

showcase_pipewire() { # what a screencast goes through, before showcase_start
    pipewire > "$out/pipewire.log" 2>&1 &
    sleep 1
    wireplumber > "$out/wireplumber.log" 2>&1 &
}
clip=0
record() { # a new clip, from now: clip-NN.mp4, and its subtitles' times
    clip=$((clip + 1))
    file=$(printf '%s/clip-%02d' "$out" "$clip")
    # Nothing of an earlier run into the same folder: its .stop said "stop"
    # and the new recording ended at its first frame.
    rm -f "$file.stop" "$file.mp4" "$file.log"
    : > "$file.cues"; cue_scene="" cue_title=""
    # The stream, with the pointer in it, open while its helper runs.
    coproc CAST { "$(dirname "$SHOTS_PROBE")/screencast" 2>> "$file.log"; }
    read -r node <&"${CAST[0]}"
    QML_XHR_ALLOW_FILE_READ=1 "$(command -v qml6)" "$showcase_dir/recorder.qml" -- "$node" "$file.mp4" "$file.stop" >> "$file.log" 2>&1 &
    recorder=$!
    for _ in $(seq 100); do grep -q "RECORDER started" "$file.log" && break; sleep 0.1; done
    started=$(date +%s%3N)
}
elapsed() { echo $(( $(date +%s%3N) - started )); }
say() { # <scene>: its title and its line from now to the next scene's (none: no more)
    local now; now=$(elapsed)
    [ -z "$cue_scene" ] || printf '%s\t%s\tscene\t%s\n' "$cue_from" "$now" "$cue_scene" >> "$file.cues"
    [ -z "$cue_title" ] || printf '%s\t%s\ttitle\t%s\n' "$title_from" "$now" "$cue_title" >> "$file.cues"
    cue_from=$now cue_scene=$1 title_from=$now cue_title=${1:+=$1}
}
retitle() { # <text>: the title from now on, in this scene
    local now; now=$(elapsed)
    [ -z "$cue_title" ] || printf '%s\t%s\ttitle\t%s\n' "$title_from" "$now" "$cue_title" >> "$file.cues"
    title_from=$now cue_title=$1
}
at_least() { # <ms>: the scene lasts that long from its subtitle on
    local left=$(( $1 - ($(elapsed) - cue_from) ))
    [ "$left" -le 0 ] || sleep "$(awk -v ms="$left" 'BEGIN { printf "%.3f", ms / 1000 }')"
}
endclip() {
    say ""
    echo stop > "$file.stop"
    wait "$recorder" || true
    exec {CAST[1]}>&-
    wait "$CAST_PID" 2>/dev/null || true
}

# --- the look, as it changes ---

global_theme() { # <light|dark|package>: the look-and-feel package
    case "$1" in light) echo org.kde.breeze.desktop ;; dark) echo org.kde.breezedark.desktop ;; *) echo "$1" ;; esac
}
settle() { # until the screen stands still: two pictures alike, 6 s at most
    local before="" now
    for _ in $(seq 20); do
        spectacle -b -n -f -o "$out/settle.png" > /dev/null 2>&1 || break
        now=$(md5sum < "$out/settle.png")
        [ "$now" = "$before" ] && break
        before=$now
        sleep 0.15
    done
    rm -f "$out/settle.png"
}
look() { # <light|dark|global theme package>: all of it, live, as System Settings applies it
    {
        echo "== look $1"
        # Offscreen: on its own platform it wants X11 (xrdb, xcb) and gave
        # up before it wrote a thing. It writes the settings and says so;
        # Plasma and AppGrid follow.
        QT_QPA_PLATFORM=offscreen plasma-apply-lookandfeel -a "$(global_theme "$1")" 2>&1 || echo "(failed)"
    } >> "$out/look.log"
    settle
    {
        # As Plasma reads them: kdedefaults below the user's own.
        echo "   icons $(kreadconfig6 --file kdeglobals --group Icons --key Theme)" \
            "colors $(kreadconfig6 --file kdeglobals --group General --key ColorScheme)" \
            "style $(kreadconfig6 --file plasmarc --group Theme --key name)" \
            "widgets $(kreadconfig6 --file kdeglobals --group KDE --key widgetStyle)"
    } >> "$out/look.log"
}
plasma_style() { QT_QPA_PLATFORM=offscreen plasma-apply-desktoptheme "$1" > /dev/null 2>&1 || true; settle; }
colors() { QT_QPA_PLATFORM=offscreen plasma-apply-colorscheme "$1" > /dev/null 2>&1 || true; settle; }
icons() { QT_QPA_PLATFORM=offscreen /usr/lib/plasma-changeicons "$1" > /dev/null 2>&1 || true; settle; }
cursor() { QT_QPA_PLATFORM=offscreen plasma-apply-cursortheme "$1" > /dev/null 2>&1 || true; sleep 0.5; }
accent() { # <color>: the accent color, live (#rrggbb or a name)
    QT_QPA_PLATFORM=offscreen plasma-apply-colorscheme --accent-color "$1" > /dev/null 2>&1 || true
    sleep 1
}
wallpaper() { # <name|path>: the desktop's wallpaper, live
    local image=$1
    # A name is Plasma's wallpaper package: it picks the size, and the dark
    # image in a dark theme.
    [[ $image == */* ]] || image=/usr/share/wallpapers/$image
    showcase_wallpaper=$image # for shot_menu, which lends the desktop a plain colour
    # Beside the theme, not after it: a quick change of looks.
    plasma-apply-wallpaperimage "$image" > /dev/null 2>&1 &
    sleep 0.2
}

# --- more of a hand ---

pick() { # <process> <text>: that entry of the open menu, by keyboard
    local place
    probe "$1" "menu $2" 0.1
    place=$(cat "$out/menu" 2>/dev/null || echo 0)
    if [ "$place" -gt 0 ]; then
        for _ in $(seq "$place"); do hand key Down; hand wait 120; done
        hand wait 300; hand key Return
    else
        echo "showcase: no menu entry $2" >> "$out/hand.log"; hand key Escape
    fi
    sleep 0.8
}
keycap() { # <label>: the key shown in the picture, as it is pressed (SHOWCASE_KEYS)
    [ -n "${SHOWCASE_KEYS:-}" ] || return 0
    [ -z "${file:-}" ] || printf '%s\t%s\tkey\t%s\n' "$(elapsed)" "$(( $(elapsed) + 1400 ))" "$1" >> "$file.cues"
}
press() { # <Key, Mod+Key or Mod+Mod+Key, as one says it>: pressed (and shown)
    local key=$1 mods="" part sym
    keycap "$key"
    # Every part but the last is a modifier.
    while [[ $key == *+* ]]; do
        part=${key%%+*}; key=${key#*+}
        case "$part" in Ctrl) part=Control_L ;; Alt) part=Alt_L ;; Shift) part=Shift_L ;; Meta) part=Super_L ;; esac
        mods+=${mods:++}$part
    done
    case "$key" in Meta) sym=Super_L ;; Enter) sym=Return ;; Esc) sym=Escape ;; *) sym=$key ;; esac
    if [ -n "$mods" ]; then hand combo "$mods" "$sym"; else hand key "$sym"; fi
    sleep 0.5
}
quit_app() { # <window class>: its windows closed, as their close button would
    printf 'for (const w of workspace.stackingOrder) { if (w.resourceClass === "%s") w.closeWindow(); }\n' "$1" > "$out/quit.js"
    kwin_script "$out/quit.js"
    sleep 1
}

tidy() { # <scene>: no dialog left open into the next scene - said, and closed
    launcher_shown || return 0
    rm -f "$out/popups"
    probe daemon popups 0.1
    if [ "$(cat "$out/popups" 2>/dev/null || echo 0)" -gt 0 ]; then
        echo "showcase: scene $1 left a dialog open" >> "$out/hand.log"
        hand key Escape; sleep 0.5
    fi
}
