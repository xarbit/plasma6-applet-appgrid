/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#ifdef __GLIBC__
#include <malloc.h>
#endif

/**
 * Freed memory back to the system. glibc keeps the heap a process freed - a
 * search's runners, AppStream's catalogue, a hidden window's scene - in the
 * process until it is trimmed, so a resident launcher's footprint would only
 * grow with use (review 2026-12-18). The one place AppGrid trims: after the
 * window has been hidden a while, and when something large it held is gone.
 * Elsewhere than glibc, nothing.
 */
namespace MemoryTrim
{
/** How long a launcher - the daemon's window, the panel's popup - is
 *  hidden, or its settings closed, before it trims: a quick reopen pays nothing. */
inline constexpr int AfterHideMs = 10000;

inline void now()
{
#ifdef __GLIBC__
    malloc_trim(0);
#endif
}
}
