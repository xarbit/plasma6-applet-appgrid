/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "configautosave.h"

#include <KCoreConfigSkeleton>

#include <QCoreApplication>
#include <QMetaMethod>
#include <QMetaProperty>
#include <QTimer>

namespace ConfigAutosave
{
QTimer *install(KCoreConfigSkeleton *config, int debounceMs)
{
    auto *saveTimer = new QTimer(config);
    saveTimer->setSingleShot(true);
    saveTimer->setInterval(debounceMs);
    QObject::connect(saveTimer, &QTimer::timeout, config, [config]() {
        config->save();
    });
    const QMetaObject *meta = config->metaObject();
    const QMetaMethod start = saveTimer->metaObject()->method(saveTimer->metaObject()->indexOfMethod("start()"));
    // Every property past KCoreConfigSkeleton's, the base classes' too:
    // AppGridConfig's customHeaderActions is AppGridConfigBase's, which
    // propertyOffset() skipped (review 2026-12-15, D6-OP).
    for (int i = KCoreConfigSkeleton::staticMetaObject.propertyCount(); i < meta->propertyCount(); ++i) {
        const QMetaProperty property = meta->property(i);
        if (property.hasNotifySignal()) {
            QObject::connect(config, property.notifySignal(), saveTimer, start);
        }
    }
    QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, config, [config]() {
        config->save();
    });
    return saveTimer;
}
}
