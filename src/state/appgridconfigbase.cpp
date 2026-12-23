/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "state/appgridconfigbase.h"
#include "state/configsync.h"

#include <KConfigGroup>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <functional>
#include <utility>

namespace
{
const QString kGroup = QStringLiteral("General");
const QString kKey = QStringLiteral("customHeaderActions");
const QString kActionsGroup = QStringLiteral("CustomHeaderActions");

// The record fields: map key in QML, entry key on disk.
struct Field {
    QString map;
    QString entry;
};
const Field kLabel{QStringLiteral("label"), QStringLiteral("Label")};
const Field kIcon{QStringLiteral("icon"), QStringLiteral("Icon")};
const Field kCommand{QStringLiteral("command"), QStringLiteral("Command")};
const Field kTerminal{QStringLiteral("runInTerminal"), QStringLiteral("RunInTerminal")};
const Field kPlacement{QStringLiteral("placement"), QStringLiteral("Placement")};
const QString kId = QStringLiteral("id");

// An id has to be a usable group name.
bool usableId(const QString &id)
{
    return !id.isEmpty() && !id.contains(QLatin1Char('[')) && !id.contains(QLatin1Char(']'));
}

QVariantList readActions(const KConfig &config)
{
    const QStringList ids = config.group(kGroup).readEntry(kKey, QStringList());
    const KConfigGroup actions = config.group(kActionsGroup);
    QVariantList out;
    for (const QString &id : ids) {
        if (!usableId(id) || !actions.hasGroup(id)) {
            continue;
        }
        const KConfigGroup g = actions.group(id);
        out.append(QVariantMap{
            {kId, id},
            {kLabel.map, g.readEntry(kLabel.entry, QString())},
            {kIcon.map, g.readEntry(kIcon.entry, QString())},
            {kCommand.map, g.readEntry(kCommand.entry, QString())},
            {kTerminal.map, g.readEntry(kTerminal.entry, false)},
            {kPlacement.map, g.readEntry(kPlacement.entry, QString())},
        });
    }
    return out;
}

void writeActions(KConfig &config, const QVariantList &list, KConfigBase::WriteConfigFlags flags)
{
    KConfigGroup actions = config.group(kActionsGroup);
    QStringList ids;
    for (const QVariant &v : list) {
        const QVariantMap m = v.toMap();
        const QString id = m.value(kId).toString();
        if (!usableId(id) || ids.contains(id)) {
            continue;
        }
        ids.append(id);
        KConfigGroup g = actions.group(id);
        g.writeEntry(kLabel.entry, m.value(kLabel.map).toString(), flags);
        g.writeEntry(kIcon.entry, m.value(kIcon.map).toString(), flags);
        g.writeEntry(kCommand.entry, m.value(kCommand.map).toString(), flags);
        g.writeEntry(kTerminal.entry, m.value(kTerminal.map).toBool(), flags);
        g.writeEntry(kPlacement.entry, m.value(kPlacement.map).toString(), flags);
    }
    const QStringList stored = actions.groupList();
    for (const QString &id : stored) {
        if (!ids.contains(id)) {
            actions.group(id).deleteGroup(flags);
        }
    }
    KConfigGroup general = config.group(kGroup);
    if (ids.isEmpty()) {
        general.deleteEntry(kKey, flags);
    } else {
        general.writeEntry(kKey, ids, flags);
    }
}

// The item: reads and writes the groups above; everything else (default,
// dirty, swap) is the generic item's.
class CustomHeaderActionsItem : public KConfigSkeletonGenericItem<QVariantList>
{
public:
    CustomHeaderActionsItem(QVariantList &reference, std::function<void()> changed)
        : KConfigSkeletonGenericItem<QVariantList>(kGroup, kKey, reference, {})
        , m_changed(std::move(changed))
    {
    }

    void readConfig(KConfig *config) override
    {
        const QVariantList next = readActions(*config);
        mLoadedValue = next;
        if (next != mReference) {
            mReference = next;
            m_changed();
        }
    }

    void writeConfig(KConfig *config) override
    {
        if (mReference != mLoadedValue) {
            writeActions(*config, mReference, writeFlags());
            mLoadedValue = mReference;
        }
    }

    void setProperty(const QVariant &p) override
    {
        if (p.toList() != mReference) {
            mReference = p.toList();
            m_changed();
        }
    }

    bool isEqual(const QVariant &p) const override
    {
        return p.toList() == mReference;
    }

    QVariant property() const override
    {
        return mReference;
    }

private:
    std::function<void()> m_changed;
};
}

AppGridConfigBase::AppGridConfigBase(const QString &configName, QObject *parent)
    : KConfigSkeleton(configName, parent)
{
    // Before the item reads it: the item knows only groups.
    migrateCustomHeaderActions(*config());
    auto *actions = new CustomHeaderActionsItem(m_customHeaderActions, [this]() {
        Q_EMIT customHeaderActionsChanged();
    });
    // A save says so, as the generated settings' do (Notifiers=true).
    actions->setWriteFlags(KConfigBase::Notify);
    addItem(actions, kKey);
}

void AppGridConfigBase::setCustomHeaderActions(const QVariantList &actions)
{
    findItem(kKey)->setProperty(actions);
}

void AppGridConfigBase::migrateCustomHeaderActions(KConfig &config)
{
    const QStringList list = config.group(kGroup).readEntry(kKey, QStringList());
    if (std::none_of(list.cbegin(), list.cend(), [](const QString &s) {
            return s.startsWith(QLatin1Char('{'));
        })) {
        return;
    }
    QVariantList actions;
    for (const QString &s : list) {
        const QJsonObject o = QJsonDocument::fromJson(s.toUtf8()).object();
        if (!o.isEmpty()) {
            actions.append(o.toVariantMap());
        }
    }
    writeActions(config, actions, KConfigBase::Persistent);
    ConfigSync::now(config);
}
