/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KConfigBase>
#include <QtGlobal>
#include <kconfig_version.h>

namespace ConfigSync
{
/** Write @p config's pending changes to disk now. KConfig 6.33 deprecates
 *  sync() for syncNow(), which older releases do not have, and this line
 *  builds against both, so this picks by the KConfig built against. */
inline bool now(KConfigBase &config)
{
#if KCONFIG_VERSION >= QT_VERSION_CHECK(6, 33, 0)
    return config.syncNow();
#else
    return config.sync();
#endif
}
}
