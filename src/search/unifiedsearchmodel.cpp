/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "search/unifiedsearchmodel.h"

#include "core/iconname.h"

#include "apps/appmodel.h"
#include "favorites/favoriteid.h"
#include "search/runnerresults.h"

#include <KLocalizedString>
#include <KRunner/Action>

#include <QUrl>

namespace
{
// Single-digit launch shortcuts: the first 9 results map to Alt+1 .. Alt+9.
constexpr int kMaxShortcutNumber = 9;
}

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
        // An app model row is somewhere in the apps or the favourites (they
        // are split, #243): that whole part changed. A runner row is after
        // both.
        const bool runner = model == static_cast<QAbstractItemModel *>(m_runnerModel);
        const int first = runner ? m_appCount + topLeft.row() : 0;
        const int last = runner ? m_appCount + bottomRight.row() : m_appCount - 1;
        if (first < 0 || last >= rowCount() || first > last) {
            return;
        }
        Q_EMIT dataChanged(index(first), index(last));
    });
}

void UnifiedSearchModel::setDescribeByGenericName(bool enabled)
{
    if (m_describeByGenericName == enabled) {
        return;
    }
    m_describeByGenericName = enabled;
    if (m_appCount > 0) {
        Q_EMIT dataChanged(index(0, 0), index(m_appCount - 1, 0), {SubtextRole});
    }
}

void UnifiedSearchModel::setAppModel(AppFilterModel *model)
{
    // Replace, not stack, the old source's connections (the same model set
    // again is reconnected once).
    if (m_appModel) {
        disconnect(m_appModel, nullptr, this, nullptr);
    }
    beginResetModel();
    m_appModel = model;
    splitAppRows();
    endResetModel();
    Q_EMIT resultCountsChanged();
    if (model) {
        connectSourceSignals(model);
    }
}

void UnifiedSearchModel::setRunnerModel(RunnerFilterModel *model)
{
    if (m_runnerModel) {
        disconnect(m_runnerModel, nullptr, this, nullptr);
    }
    beginResetModel();
    m_runnerModel = model;
    m_runnerCount = model ? model->rowCount() : 0;
    endResetModel();
    Q_EMIT resultCountsChanged();
    if (!model) {
        return;
    }
    connectSourceSignals(model);
    // KRunner's results come and go (RunnerService makes them for a query
    // and lets them go unused): their roles are read again each time - read
    // once, before the first query, they were none, and a runner row lost
    // its subtext, category, urls and actions.
    connect(model, &QAbstractProxyModel::sourceModelChanged, this, &UnifiedSearchModel::readRunnerRoles);
    readRunnerRoles();
}

void UnifiedSearchModel::readRunnerRoles()
{
    const auto roles = m_runnerModel ? m_runnerModel->roleNames() : QHash<int, QByteArray>();
    m_runnerSubtextRole = roles.key(QByteArrayLiteral("subtext"), -1);
    m_runnerCategoryRole = roles.key(QByteArrayLiteral("category"), -1);
    m_runnerUrlsRole = roles.key(QByteArrayLiteral("urls"), -1);
    m_runnerActionsRole = roles.key(QByteArrayLiteral("actions"), -1);
    m_runnerMultiLineRole = roles.key(QByteArrayLiteral("multiLine"), -1);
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
    Q_EMIT aboutToRebuild();
    beginResetModel();
    splitAppRows();
    m_runnerCount = m_runnerModel ? m_runnerModel->rowCount() : 0;
    endResetModel();
    Q_EMIT resultCountsChanged();
    Q_EMIT rebuilt();
}

void UnifiedSearchModel::splitAppRows()
{
    // The app model ranks apps and favourites together; the favourites that
    // are no app get their own section, in the same order (#243).
    m_appRows.clear();
    m_favoriteRows.clear();
    for (int row = 0, rows = m_appModel ? m_appModel->rowCount() : 0; row < rows; ++row) {
        const QModelIndex idx = m_appModel->index(row, 0);
        const bool favorite = idx.data(AppModel::OutsideMenuRole).toBool() && FavoriteId::isNoApp(idx.data(AppModel::StorageIdRole).toString());
        (favorite ? m_favoriteRows : m_appRows).append(row);
    }
    m_appCount = int(m_appRows.size()) + int(m_favoriteRows.size());
}

int UnifiedSearchModel::appResultCount() const
{
    return int(m_appRows.size());
}

int UnifiedSearchModel::favoriteResultCount() const
{
    return int(m_favoriteRows.size());
}

int UnifiedSearchModel::appModelRow(int row) const
{
    if (row < 0) {
        return -1;
    }
    if (row < m_appRows.size()) {
        return m_appRows.at(row);
    }
    const int favorite = row - int(m_appRows.size());
    return favorite < m_favoriteRows.size() ? m_favoriteRows.at(favorite) : -1;
}

int UnifiedSearchModel::runnerResultCount() const
{
    return m_runnerCount;
}

int UnifiedSearchModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_appCount + runnerResultCount();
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
    // The app model's rows (apps and favourites), then the runners'.
    const int ac = m_appCount;
    const bool isApp = row < ac;
    const bool isFavorite = isApp && row >= appResultCount();

    switch (role) {
    case ResultTypeRole:
        return isApp ? QStringLiteral("app") : QStringLiteral("runner");
    case ShortcutNumberRole:
        return (row < kMaxShortcutNumber) ? row + 1 : 0;
    case SourceIndexRole:
        return isApp ? appModelRow(row) : (row - ac);
    case RunnerActionsCountRole:
        return isApp ? 0 : runnerActionsCount(index.row());
    case IsRunnerActionRole:
        return isApp ? false : m_runnerModel->rowIsAction(row - ac);
    case MultiLineRole:
        return (isApp || m_runnerMultiLineRole < 0) ? false : m_runnerModel->index(row - ac, 0).data(m_runnerMultiLineRole);
    default:
        break;
    }

    if (isApp) {
        const auto srcIdx = m_appModel->index(appModelRow(row), 0);
        switch (role) {
        case NameRole:
            return srcIdx.data(AppModel::NameRole);
        case IconRole:
            return srcIdx.data(AppModel::IconRole);
        case SubtextRole: {
            const QString name = srcIdx.data(AppModel::NameRole).toString();
            const QString comment = srcIdx.data(AppModel::CommentRole).toString();
            QString genericName = srcIdx.data(AppModel::GenericNameRole).toString();
            if (genericName == name) {
                genericName.clear(); // says nothing the name does not
            }
            const QString &first = m_describeByGenericName ? genericName : comment;
            return first.isEmpty() ? (m_describeByGenericName ? comment : genericName) : first;
        }
        case CategoryRole:
            return QString();
        case SectionRole:
            return isFavorite ? favoritesSectionLabel() : sectionLabel(true, QString());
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
            // A runner (a D-Bus plugin of any app) names its icon: no URL,
            // which Kirigami.Icon would fetch (review 2026-12-14, F13-MI; the
            // class f280d99 closed for the apps' Icon=).
            const QVariant icon = srcIdx.data(Qt::DecorationRole);
            return icon.typeId() == QMetaType::QString ? QVariant(IconName::safe(icon.toString())) : icon;
        }
        case SubtextRole:
            return m_runnerSubtextRole >= 0 ? srcIdx.data(m_runnerSubtextRole) : QVariant();
        case CategoryRole:
            return m_runnerCategoryRole >= 0 ? srcIdx.data(m_runnerCategoryRole).toString() : QString();
        case SectionRole:
            return sectionLabel(false, m_runnerCategoryRole >= 0 ? srcIdx.data(m_runnerCategoryRole).toString() : QString());
        case StorageIdRole:
        case DesktopFileRole: {
            if (m_runnerUrlsRole < 0) {
                return QString();
            }
            const QVariant urls = srcIdx.data(m_runnerUrlsRole);
            return role == StorageIdRole ? RunnerResults::runnerStorageId(urls) : RunnerResults::desktopPathFromRunnerUrls(urls);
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
        {SectionRole, "section"},
        {StorageIdRole, "storageId"},
        {DesktopFileRole, "desktopFile"},
        {IsNewRole, "isNew"},
        {IsHiddenRole, "isHidden"},
        {ShortcutNumberRole, "shortcutNumber"},
        {SourceIndexRole, "sourceIndex"},
        {InstallSourceRole, "installSource"},
        {RunnerActionsCountRole, "runnerActionsCount"},
        {IsRunnerActionRole, "isRunnerAction"},
        {MultiLineRole, "multiLine"},
    };
    return kRoleNames;
}

QVariantList UnifiedSearchModel::rawRunnerActions(int row) const
{
    if (!m_runnerModel || m_runnerActionsRole < 0) {
        return {};
    }
    const int ac = m_appCount;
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

QString UnifiedSearchModel::sectionLabel(bool isApp, const QString &runnerCategory)
{
    if (isApp) {
        return i18n("Applications");
    }
    if (runnerCategory.isEmpty()) {
        return i18n("Plasma Plugins");
    }
    // A word joiner (U+2060) after every "<": the header reads markup, and a
    // runner's category is a D-Bus plugin's text - shown as typed, an <img>
    // never fetched (review 2026-12-13, B4-DS; RichText.neutralize in QML).
    // No context on these: they keep the translations they had in QML.
    QString text = runnerCategory;
    text.replace(QLatin1Char('<'), QStringLiteral("<\u2060"));
    return i18n("Plasma Plugins (%1)", text);
}

QString UnifiedSearchModel::favoritesSectionLabel()
{
    return i18n("Favorites");
}

QString UnifiedSearchModel::iconNameAt(int row) const
{
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    return data(index(row, 0), IconRole).toString();
}
