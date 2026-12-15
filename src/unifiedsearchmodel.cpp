/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "unifiedsearchmodel.h"

#include "iconname.h"

#include "appmodel.h"
#include "runnerresults.h"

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
        const int offset = model == static_cast<QAbstractItemModel *>(m_runnerModel) ? appResultCount() : 0;
        const int first = offset + topLeft.row();
        const int last = offset + bottomRight.row();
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
    m_appCount = model ? model->rowCount() : 0;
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

    const auto roles = model->roleNames();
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
    m_appCount = m_appModel ? m_appModel->rowCount() : 0;
    m_runnerCount = m_runnerModel ? m_runnerModel->rowCount() : 0;
    endResetModel();
    Q_EMIT resultCountsChanged();
    Q_EMIT rebuilt();
}

int UnifiedSearchModel::appResultCount() const
{
    return m_appCount;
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
    case ShortcutNumberRole:
        return (row < kMaxShortcutNumber) ? row + 1 : 0;
    case SourceIndexRole:
        return isApp ? row : (row - ac);
    case RunnerActionsCountRole:
        return isApp ? 0 : runnerActionsCount(index.row());
    case IsRunnerActionRole:
        return isApp ? false : m_runnerModel->rowIsAction(index.row() - appResultCount());
    case MultiLineRole:
        return (isApp || m_runnerMultiLineRole < 0) ? false : m_runnerModel->index(row - ac, 0).data(m_runnerMultiLineRole);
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
            return sectionLabel(true, QString());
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

QString UnifiedSearchModel::resultKeyAt(int row) const
{
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    const auto idx = index(row, 0);
    const QString storageId = data(idx, StorageIdRole).toString();
    if (!storageId.isEmpty()) {
        return QStringLiteral("app:") + storageId;
    }
    return QStringLiteral("run:") + data(idx, CategoryRole).toString() + QLatin1Char('\n') + data(idx, NameRole).toString() + QLatin1Char('\n')
        + data(idx, SubtextRole).toString();
}

QString UnifiedSearchModel::iconNameAt(int row) const
{
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    return data(index(row, 0), IconRole).toString();
}
