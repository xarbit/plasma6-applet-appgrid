// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// KWin's screencast of the screen, with the pointer in the picture, for
// video.sh's recorder: asks KWin for the stream (zkde_screencast, which it
// hands to a program its desktop file allows to), prints its PipeWire node
// and keeps it open until its standard input closes.
#include "zkde-screencast-unstable-v1-client-protocol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <unistd.h>
#include <wayland-client.h>

static struct zkde_screencast_unstable_v1 *screencast;
static struct wl_output *output;
static int done;

static void global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version)
{
    (void)data;
    if (strcmp(interface, zkde_screencast_unstable_v1_interface.name) == 0) {
        // 5: "created" with the node; 6 replaced it with an object serial.
        screencast = wl_registry_bind(registry, name, &zkde_screencast_unstable_v1_interface, version < 5 ? version : 5);
    } else if (strcmp(interface, wl_output_interface.name) == 0 && !output) {
        output = wl_registry_bind(registry, name, &wl_output_interface, 1);
    }
}
static void global_remove(void *data, struct wl_registry *registry, uint32_t name)
{
    (void)data, (void)registry, (void)name;
}
static const struct wl_registry_listener registry_listener = {global, global_remove};

static void closed(void *data, struct zkde_screencast_stream_unstable_v1 *stream)
{
    (void)data, (void)stream;
    done = 1;
}
static void created(void *data, struct zkde_screencast_stream_unstable_v1 *stream, uint32_t node)
{
    (void)data, (void)stream;
    printf("%u\n", node);
    fflush(stdout);
}
static void failed(void *data, struct zkde_screencast_stream_unstable_v1 *stream, const char *error)
{
    (void)data, (void)stream;
    fprintf(stderr, "screencast: %s\n", error);
    done = 1;
}
static const struct zkde_screencast_stream_unstable_v1_listener stream_listener = {closed, created, failed};

int main(void)
{
    struct wl_display *display = wl_display_connect(NULL);
    if (!display) {
        fprintf(stderr, "screencast: no Wayland display\n");
        return 1;
    }
    struct wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registry_listener, NULL);
    wl_display_roundtrip(display);
    if (!screencast || !output) {
        fprintf(stderr, "screencast: KWin offers no screencast to this program\n");
        return 1;
    }
    struct zkde_screencast_stream_unstable_v1 *stream =
        zkde_screencast_unstable_v1_stream_output(screencast, output, ZKDE_SCREENCAST_UNSTABLE_V1_POINTER_EMBEDDED);
    zkde_screencast_stream_unstable_v1_add_listener(stream, &stream_listener, NULL);
    // Until KWin says it is over, or standard input closes.
    const int fd = wl_display_get_fd(display);
    while (!done) {
        wl_display_flush(display);
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(fd, &fds);
        FD_SET(0, &fds);
        if (select(fd + 1, &fds, NULL, NULL, NULL) < 0) {
            break;
        }
        if (FD_ISSET(0, &fds)) {
            char buffer[64];
            if (read(0, buffer, sizeof buffer) <= 0) {
                break;
            }
        }
        if (FD_ISSET(fd, &fds) && wl_display_dispatch(display) < 0) {
            break;
        }
    }
    zkde_screencast_stream_unstable_v1_close(stream);
    wl_display_roundtrip(display);
    wl_display_disconnect(display);
    return 0;
}
