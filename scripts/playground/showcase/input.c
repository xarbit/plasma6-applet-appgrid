// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A hand on KWin's pointer and keyboard, for video.sh: real input, as a
// person gives it (KWin's fake input, which it hands to a program its
// desktop file allows to), so a drag, a context menu or a hover happen as
// they do for anyone. Reads one command a line, says "ok" after each:
//
//   move <x> <y> [ms]       the pointer there, eased over ms (default 600)
//   press|release [right]   a button
//   click [right]           both
//   drag <x> <y> [ms]       press here, move there, release
//   drop <x> <y> [ms]       the same, held on the target first (into a group)
//   scroll <steps>          the wheel, down (negative: up), a notch each 120 ms
//   swipe <x> <y> <dx>      a finger on the screen, moved sideways in 320 ms, lifted
//   key <keysym name>       a key, as xkbcommon names it (Return, Down, a)
//   combo <mod>[+<mod>] <keysym>  a key with modifiers held (Control_L, Alt_L,
//                           Shift_L, Super_L)
//   write <text>            the text, a letter each 90 ms, as one types
//   wait <ms>
//
// Coordinates are the screen's, in logical pixels.
#include "fake-input-client-protocol.h"

#include <linux/input-event-codes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

static struct org_kde_kwin_fake_input *input;
static double px = 960, py = 540;

static void global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version)
{
    (void)data;
    if (strcmp(interface, org_kde_kwin_fake_input_interface.name) == 0) {
        input = wl_registry_bind(registry, name, &org_kde_kwin_fake_input_interface, version < 6 ? version : 6);
    }
}
static void global_remove(void *data, struct wl_registry *registry, uint32_t name)
{
    (void)data, (void)registry, (void)name;
}
static const struct wl_registry_listener registry_listener = {global, global_remove};

static void sleep_ms(double ms)
{
    struct timespec t = {(time_t)(ms / 1000), (long)(fmod(ms, 1000) * 1e6)};
    nanosleep(&t, NULL);
}

static void to(struct wl_display *display, double x, double y)
{
    org_kde_kwin_fake_input_pointer_motion_absolute(input, wl_fixed_from_double(x), wl_fixed_from_double(y));
    wl_display_flush(display);
    px = x, py = y;
}

// Eased like a hand: slow out, fast across, slow in.
static void move(struct wl_display *display, double x, double y, double ms)
{
    const double x0 = px, y0 = py;
    const int steps = ms > 16 ? (int)(ms / 16) : 1;
    for (int i = 1; i <= steps; ++i) {
        const double t = (double)i / steps;
        const double e = t < 0.5 ? 4 * t * t * t : 1 - pow(-2 * t + 2, 3) / 2;
        to(display, x0 + (x - x0) * e, y0 + (y - y0) * e);
        sleep_ms(ms / steps);
    }
}

static void button(struct wl_display *display, int right, int pressed)
{
    org_kde_kwin_fake_input_button(input, right ? BTN_RIGHT : BTN_LEFT, pressed);
    wl_display_flush(display);
}

int main(void)
{
    struct wl_display *display = wl_display_connect(NULL);
    if (!display) {
        fprintf(stderr, "input: no Wayland display\n");
        return 1;
    }
    struct wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registry_listener, NULL);
    wl_display_roundtrip(display);
    if (!input) {
        fprintf(stderr, "input: KWin offers no fake input to this program\n");
        return 1;
    }
    org_kde_kwin_fake_input_authenticate(input, "AppGrid video", "Shows what AppGrid does");
    wl_display_roundtrip(display);

    char line[256];
    setvbuf(stdout, NULL, _IOLBF, 0);
    while (fgets(line, sizeof line, stdin)) {
        char word[32] = "", arg[64] = "";
        double a = 0, b = 0, c = 0;
        const int n = sscanf(line, "%31s %lf %lf %lf", word, &a, &b, &c);
        sscanf(line, "%31s %63s", word, arg);
        const int right = strstr(line, "right") != NULL;
        if (strcmp(word, "move") == 0 && n >= 3) {
            move(display, a, b, n >= 4 ? c : 600);
        } else if (strcmp(word, "press") == 0) {
            button(display, right, 1);
        } else if (strcmp(word, "release") == 0) {
            button(display, right, 0);
        } else if (strcmp(word, "click") == 0) {
            button(display, right, 1);
            sleep_ms(60);
            button(display, right, 0);
        } else if (strcmp(word, "drag") == 0 && n >= 3) {
            button(display, 0, 1);
            sleep_ms(250); // long enough for a drag to start, short of a long press
            move(display, px + (a - px) * 0.05, py + (b - py) * 0.05, 120);
            move(display, a, b, n >= 4 ? c : 900);
            sleep_ms(300);
            button(display, 0, 0);
        } else if (strcmp(word, "drop") == 0 && n >= 3) {
            button(display, 0, 1);
            sleep_ms(250);
            move(display, px + (a - px) * 0.05, py + (b - py) * 0.05, 120);
            move(display, a, b, n >= 4 ? c : 900);
            // Resting there as a hand does - never quite still: a drag
            // notices where it is only as it moves.
            for (int i = 0; i < 12; ++i) {
                to(display, a + (i % 2 ? 1 : -1), b);
                sleep_ms(100);
            }
            to(display, a, b);
            sleep_ms(100);
            button(display, 0, 0);
        } else if (strcmp(word, "scroll") == 0 && n >= 2) {
            for (int i = 0; i < (int)fabs(a); ++i) {
                org_kde_kwin_fake_input_axis(input, WL_POINTER_AXIS_VERTICAL_SCROLL, wl_fixed_from_double(a > 0 ? 15 : -15));
                wl_display_flush(display);
                sleep_ms(120);
            }
        } else if (strcmp(word, "swipe") == 0 && n >= 4) {
            org_kde_kwin_fake_input_touch_down(input, 0, wl_fixed_from_double(a), wl_fixed_from_double(b));
            org_kde_kwin_fake_input_touch_frame(input);
            wl_display_flush(display);
            for (int i = 1; i <= 20; ++i) {
                org_kde_kwin_fake_input_touch_motion(input, 0, wl_fixed_from_double(a + c * i / 20.0), wl_fixed_from_double(b));
                org_kde_kwin_fake_input_touch_frame(input);
                wl_display_flush(display);
                sleep_ms(16);
            }
            org_kde_kwin_fake_input_touch_up(input, 0);
            org_kde_kwin_fake_input_touch_frame(input);
            wl_display_flush(display);
        } else if (strcmp(word, "key") == 0 && arg[0]) {
            const xkb_keysym_t sym = xkb_keysym_from_name(arg, XKB_KEYSYM_NO_FLAGS);
            org_kde_kwin_fake_input_keyboard_keysym(input, sym, 1);
            wl_display_flush(display);
            sleep_ms(40);
            org_kde_kwin_fake_input_keyboard_keysym(input, sym, 0);
            wl_display_flush(display);
        } else if (strcmp(word, "combo") == 0) {
            char mods[64] = "", name[32] = "";
            if (sscanf(line, "%*s %63s %31s", mods, name) == 2) {
                xkb_keysym_t held[4];
                int count = 0;
                for (char *m = strtok(mods, "+"); m && count < 4; m = strtok(NULL, "+")) {
                    held[count++] = xkb_keysym_from_name(m, XKB_KEYSYM_NO_FLAGS);
                }
                const xkb_keysym_t k = xkb_keysym_from_name(name, XKB_KEYSYM_NO_FLAGS);
                for (int i = 0; i < count; ++i) {
                    org_kde_kwin_fake_input_keyboard_keysym(input, held[i], 1);
                }
                org_kde_kwin_fake_input_keyboard_keysym(input, k, 1);
                wl_display_flush(display);
                sleep_ms(60);
                org_kde_kwin_fake_input_keyboard_keysym(input, k, 0);
                for (int i = count - 1; i >= 0; --i) {
                    org_kde_kwin_fake_input_keyboard_keysym(input, held[i], 0);
                }
                wl_display_flush(display);
            }
        } else if (strcmp(word, "write") == 0) {
            const char *text = line + 6;
            for (const unsigned char *c = (const unsigned char *)text; *c && *c != '\n'; ++c) {
                // ASCII only: a letter's keysym is its code.
                const xkb_keysym_t sym = xkb_utf32_to_keysym(*c);
                org_kde_kwin_fake_input_keyboard_keysym(input, sym, 1);
                wl_display_flush(display);
                sleep_ms(30);
                org_kde_kwin_fake_input_keyboard_keysym(input, sym, 0);
                wl_display_flush(display);
                sleep_ms(60);
            }
        } else if (strcmp(word, "wait") == 0 && n >= 2) {
            sleep_ms(a);
        }
        wl_display_roundtrip(display);
        puts("ok");
    }
    wl_display_disconnect(display);
    return 0;
}
