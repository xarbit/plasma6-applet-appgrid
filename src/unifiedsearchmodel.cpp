/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "unifiedsearchmodel.h"

#include "appmodel.h"
#include "iconname.h"
#include "pluginhelpers.h"

#include <KRunner/Action>

#include <QFileInfo>
#include <QList>
#include <QUrl>

UnifiedSearchModel::UnifiedSearchModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void UnifiedSearchModel::connectSourceSignals(QAbstractItemModel *model)
{
    connect(model, &QAbstractItemModel::modelReset, this, &UnifiedSearchModel::onSourceChanged);
    connect(model, &QAbstractItemModel::layoutChanged, this, &UnifiedSearchModel::onSourceChanged);
    connect(model, &QAbstractItemModel::rowsInserted, this, &UnifiedSearchModel::onSourceChanged);
    connect(model, &QAbstractItemModel::rowsRemoved, this, &UnifiedSearchModel::onSourceChanged);
    // In-place updates: KRunner replaces a category's matches without a reset
    // when a runner re-delivers the same number of results. Map them onto
    // the combined rows, or the list keeps showing the old text while the
    // row already launches the new match. A pending reset refreshes all.
    connect(model, &QAbstractItemModel::dataChanged, this, [this, model](const QModelIndex &topLeft, const QModelIndex &bottomRight) {
        if (m_resetPending) {
            return;
        }
        const int offset = model == static_cast<QAbstractItemModel *>(m_runnerModel) ? appResultCount() : 0;
        const int first = offset + topLeft.row();
        const int last = offset + bottomRight.row();
        if (first < 0 || last >= rowCount() || first > last) {
            return;
        }
        Q_EMIT dataChanged(index(first), index(last));
    });
}

void UnifiedSearchModel::setAppModel(AppFilterModel *model)
{
    // Replace, not stack, the old source's connections (the same model set
    // again is reconnected once).
    if (m_appModel) {
        disconnect(m_appModel, nullptr, this, nullptr);
    }
    m_appModel = model;
    if (model) {
        connectSourceSignals(model);
    }
}

void UnifiedSearchModel::setRunnerModel(RunnerFilterModel *model)
{
    if (m_runnerModel) {
        disconnect(m_runnerModel, nullptr, this, nullptr);
    }
    m_runnerModel = model;
    if (!model) {
        return;
    }
    connectSourceSignals(model);

    const auto roles = model->roleNames();
    for (auto it = roles.begin(); it != roles.end(); ++it) {
        if (it.value() == QByteArrayLiteral("subtext")) {
            m_runnerSubtextRole = it.key();
        }
        if (it.value() == QByteArrayLiteral("category")) {
            m_runnerCategoryRole = it.key();
        }
        if (it.value() == QByteArrayLiteral("urls")) {
            m_runnerUrlsRole = it.key();
        }
        if (it.value() == QByteArrayLiteral("actions")) {
            m_runnerActionsRole = it.key();
        }
    }
}

void UnifiedSearchModel::onSourceChanged()
{
    if (!m_resetPending) {
        m_resetPending = true;
        QMetaObject::invokeMethod(this, &UnifiedSearchModel::sync, Qt::QueuedConnection);
    }
}

void UnifiedSearchModel::sync()
{
    if (m_resetPending) {
        doReset();
    }
}

void UnifiedSearchModel::doReset()
{
    m_resetPending = false;
    beginResetModel();
    endResetModel();
    Q_EMIT resultCountsChanged();
}

int UnifiedSearchModel::appResultCount() const
{
    return m_appModel ? m_appModel->rowCount() : 0;
}

int UnifiedSearchModel::runnerResultCount() const
{
    return m_runnerModel ? m_runnerModel->rowCount() : 0;
}

int UnifiedSearchModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return appResultCount() + runnerResultCount();
}

QVariant UnifiedSearchModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }
    if (!m_appModel || !m_runnerModel) {
        return {};
    }

    const int row = index.row();
    const int ac = appResultCount();
    const bool isApp = row < ac;

    switch (role) {
    case ResultTypeRole:
        return isApp ? QStringLiteral("app") : QStringLiteral("runner");
    case IsSectionBoundaryRole:
        return !isApp && row == ac && ac > 0;
    case ShortcutNumberRole:
        return (row < 9) ? row + 1 : 0;
    case SourceIndexRole:
        return isApp ? row : (row - ac);
    case RunnerActionsCountRole:
        return isApp ? 0 : runnerActionsCount(index.row());
    default:
        break;
    }

    if (isApp) {
        const auto srcIdx = m_appModel->index(row, 0);
        switch (role) {
        case NameRole:
            return srcIdx.data(AppModel::NameRole);
        case IconRole:
            return srcIdx.data(AppModel::IconRole);
        case SubtextRole: {
            auto comment = srcIdx.data(AppModel::CommentRole).toString();
            return comment.isEmpty() ? srcIdx.data(AppModel::GenericNameRole) : comment;
        }
        case CategoryRole:
            return srcIdx.data(AppModel::CategoryRole);
        case StorageIdRole:
            return srcIdx.data(AppModel::StorageIdRole);
        case DesktopFileRole:
            return srcIdx.data(AppModel::DesktopFileRole);
        case IsNewRole:
            return m_appModel->isNewApp(srcIdx.data(AppModel::StorageIdRole).toString());
        case IsHiddenRole:
            return m_appModel->isHidden(srcIdx.data(AppModel::StorageIdRole).toString());
        case InstallSourceRole:
            return srcIdx.data(AppModel::InstallSourceRole);
        default:
            return {};
        }
    } else {
        const int runnerRow = row - ac;
        const auto srcIdx = m_runnerModel->index(runnerRow, 0);
        switch (role) {
        case NameRole:
            return srcIdx.data(Qt::DisplayRole);
        case IconRole: {
            // A runner names its icon: no URL, which Kirigami.Icon would
            // fetch (port of main 87c1e94).
            const QVariant icon = srcIdx.data(Qt::DecorationRole);
            return icon.typeId() == QMetaType::QString ? QVariant(IconName::safe(icon.toString())) : icon;
        }
        case SubtextRole:
            return m_runnerSubtextRole >= 0 ? srcIdx.data(m_runnerSubtextRole) : QVariant();
        case CategoryRole:
            return m_runnerCategoryRole >= 0 ? srcIdx.data(m_runnerCategoryRole) : QVariant();
        case StorageIdRole:
        case DesktopFileRole: {
            if (m_runnerUrlsRole < 0) {
                return QString();
            }
            const QString path = PluginHelpers::desktopPathFromRunnerUrls(srcIdx.data(m_runnerUrlsRole));
            if (path.isEmpty()) {
                return QString();
            }
            return role == StorageIdRole ? PluginHelpers::desktopFileId(path) : path;
        }
        case IsNewRole:
        case IsHiddenRole:
            return false;
        case InstallSourceRole:
            return QString();
        default:
            return {};
        }
    }
}

QHash<int, QByteArray> UnifiedSearchModel::roleNames() const
{
    // Qt calls roleNames() once per delegate role read from QML — across a
    // 20-row search-results view that's ~120 calls per keystroke. Hand back
    // a reference to a static map so we don't allocate a fresh QHash each
    // time. Roles are compile-time constant so the table never changes.
    static const QHash<int, QByteArray> kRoleNames = {
        {ResultTypeRole, "resultType"},
        {NameRole, "name"},
        {IconRole, "iconName"},
        {SubtextRole, "subtext"},
        {CategoryRole, "category"},
        {StorageIdRole, "storageId"},
        {DesktopFileRole, "desktopFile"},
        {IsNewRole, "isNew"},
        {IsHiddenRole, "isHidden"},
        {ShortcutNumberRole, "shortcutNumber"},
        {IsSectionBoundaryRole, "isSectionBoundary"},
        {SourceIndexRole, "sourceIndex"},
        {InstallSourceRole, "installSource"},
        {RunnerActionsCountRole, "runnerActionsCount"},
    };
    return kRoleNames;
}

QVariantList UnifiedSearchModel::rawRunnerActions(int row) const
{
    if (!m_runnerModel || m_runnerActionsRole < 0) {
        return {};
    }
    const int ac = appResultCount();
    if (row < ac || row >= rowCount()) {
        return {};
    }
    // ResultsModel exposes ActionsRole as a QVariantList of QVariant-wrapped
    // KRunner::Action — *not* as a typed QList<KRunner::Action>. The caller
    // unwraps each element individually rather than .value<KRunner::Actions>(),
    // which silently returns empty on the type mismatch.
    return m_runnerModel->index(row - ac, 0).data(m_runnerActionsRole).toList();
}

QVariantList UnifiedSearchModel::runnerActions(int row) const
{
    const auto rawList = rawRunnerActions(row);
    QVariantList result;
    result.reserve(rawList.size());
    for (int index = 0; index < rawList.size(); ++index) {
        const auto action = rawList.at(index).value<KRunner::Action>();
        if (action.id().isEmpty() && action.text().isEmpty()) {
            continue;
        }
        QVariantMap map;
        map[QStringLiteral("id")] = action.id();
        map[QStringLiteral("icon")] = action.iconSource();
        map[QStringLiteral("text")] = action.text();
        // KRunner's own index, which runAction() takes: empty actions are
        // skipped here, so the position in this list is not it.
        map[QStringLiteral("index")] = index;
        result.append(map);
    }
    return result;
}

int UnifiedSearchModel::runnerActionsCount(int row) const
{
    const auto rawList = rawRunnerActions(row);
    int count = 0;
    for (const auto &item : rawList) {
        const auto action = item.value<KRunner::Action>();
        if (!action.id().isEmpty() || !action.text().isEmpty()) {
            ++count;
        }
    }
    return count;
}

QVariantMap UnifiedSearchModel::get(int row) const
{
    QVariantMap map;
    if (row < 0 || row >= rowCount()) {
        return map;
    }
    const auto idx = index(row, 0);
    const auto roles = roleNames();
    for (auto it = roles.begin(); it != roles.end(); ++it) {
        map[QString::fromLatin1(it.value())] = data(idx, it.key());
    }
    return map;
}

QString UnifiedSearchModel::iconNameAt(int row) const
{
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    return data(index(row, 0), IconRole).toString();
}
