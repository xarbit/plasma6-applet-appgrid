/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appmodel.h"
#include "iconname.h"

#include "appmodelassembly.h"
#include "categorymapping.h"

#include <KIO/ApplicationLauncherJob>
#include <KIO/JobUiDelegateFactory>
#include <KJob>
#include <KLocalizedString>
#include <KService>
#include <KServiceGroup>
#include <KShell>
#include <KSycoca>

#include <QTimer>

#include <optional>

AppModel::AppModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // Defer the .desktop scan out of the constructor so it does not block
    // plasmashell startup. The model is empty only until the first event
    // loop pass — long before the launcher window can be opened.
    QTimer::singleShot(0, this, &AppModel::reload);
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, &AppModel::reload);
    // Icon-theme / icon-file refresh (#86, #103) is handled by
    // AppFilterModel::iconGeneration, which the delegates watch to force an
    // in-place reload — see there.
}

int AppModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_apps.size();
}

QVariant AppModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_apps.size()) {
        return {};
    }

    const auto &app = m_apps[index.row()];
    switch (role) {
    case NameRole:
        return app.name;
    case IconRole:
        return app.icon;
    case DesktopFileRole:
        return app.desktopFile;
    case CategoryRole:
        return app.categories.isEmpty() ? QString() : app.categories.first();
    case CategoriesRole:
        return app.categories;
    case GenericNameRole:
        return app.genericName;
    case StorageIdRole:
        return app.storageId;
    case KeywordsRole:
        return app.keywords;
    case CommentRole:
        return app.comment;
    case InstallSourceRole:
        return app.installSource;
    case OutsideMenuRole:
        return app.outsideMenu;
    default:
        return {};
    }
}

QHash<int, QByteArray> AppModel::roleNames() const
{
    return {
        {NameRole, "name"},
        {IconRole, "iconName"},
        {DesktopFileRole, "desktopFile"},
        {CategoryRole, "category"},
        {CategoriesRole, "categories"},
        {GenericNameRole, "genericName"},
        {StorageIdRole, "storageId"},
        {KeywordsRole, "keywords"},
        {CommentRole, "comment"},
        {InstallSourceRole, "installSource"},
        {OutsideMenuRole, "outsideMenu"},
    };
}

static QString translateCategory(const QString &name)
{
    // Each string must appear literally for xgettext extraction
    if (name == QLatin1String("Utilities")) {
        return i18n("Utilities");
    }
    if (name == QLatin1String("Development")) {
        return i18n("Development");
    }
    if (name == QLatin1String("Graphics")) {
        return i18n("Graphics");
    }
    if (name == QLatin1String("Internet")) {
        return i18n("Internet");
    }
    if (name == QLatin1String("Multimedia")) {
        return i18n("Multimedia");
    }
    if (name == QLatin1String("Office")) {
        return i18n("Office");
    }
    if (name == QLatin1String("Games")) {
        return i18n("Games");
    }
    if (name == QLatin1String("Education")) {
        return i18n("Education");
    }
    if (name == QLatin1String("System")) {
        return i18n("System");
    }
    if (name == QLatin1String("Other")) {
        return i18n("Other");
    }
    return name;
}

QStringList AppModel::mapCategories(const QStringList &categories)
{
    QSet<QString> keys;
    for (const auto &cat : categories) {
        const auto bucket = mapCategoryToken(cat);
        if (!bucket.isEmpty()) {
            keys.insert(bucket);
        }
    }
    if (keys.isEmpty()) {
        keys.insert(QStringLiteral("Other"));
    }
    // Sorted: the first bucket is the app's CategoryRole (the chip in search
    // results, the By Category sort key), and QSet's order follows the
    // per-process hash seed, so it changed between plasmashell runs. By the
    // English key, not the translated label, which made the category follow
    // the UI language (port of main cddea40).
    QStringList sorted = keys.values();
    sorted.sort();
    QStringList buckets;
    for (const QString &key : std::as_const(sorted)) {
        buckets.append(translateCategory(key));
    }
    return buckets;
}

QString AppModel::detectInstallSource(const QString &exec, const QString &entryPath)
{
    // A web app may itself run in a Flatpak browser; it is still a web app.
    if (exec.contains(QLatin1String("--app=")) || exec.contains(QLatin1String("--app-id="))) {
        return QStringLiteral("Web App");
    }
    // Whole path segments only: a name merely containing "snap" (snapper,
    // Snapshot, Discover's snap helper) or "flatpak" is a system app. The
    // X-Flatpak key is no proof either: distro packages ship upstream's
    // .desktop file with it (Podman Desktop).
    if (entryPath.contains(QLatin1String("/flatpak/exports/")) || exec.contains(QLatin1String("flatpak run"))) {
        return QStringLiteral("Flatpak");
    }
    if (entryPath.contains(QLatin1String("/snapd/desktop/")) || exec.contains(QLatin1String("/snap/"))) {
        return QStringLiteral("Snap");
    }
    // An AppImage runs a file named *.AppImage; "appimage" anywhere in the
    // line also took AppImageLauncher itself (port of main 4ee554e).
    // Split as the Exec line's quoting says: a quoted path with a space is
    // one argument (port of main aa5d9bf).
    const QStringList words = KShell::splitArgs(exec);
    for (const QString &file : words) {
        if (file.endsWith(QLatin1String(".appimage"), Qt::CaseInsensitive)) {
            return QStringLiteral("AppImage");
        }
    }
    return QStringLiteral("System");
}

QString AppModel::installSourceOf(const QExplicitlySharedDataPointer<KService> &service)
{
    if (!service) {
        return {};
    }
    // entryPath() is the absolute .desktop path KService resolved.
    return detectInstallSource(service->exec(), service->entryPath());
}

bool AppModel::useSystemCategories() const
{
    return m_useSystemCategories;
}

void AppModel::setUseSystemCategories(bool enabled)
{
    if (m_useSystemCategories == enabled) {
        return;
    }
    m_useSystemCategories = enabled;
    Q_EMIT useSystemCategoriesChanged();
    reload();
}

void AppModel::loadApplications()
{
    // Traverse the XDG menu hierarchy via KServiceGroup, emitting one AppEntry
    // per service *occurrence* (an app reachable from several menu groups
    // yields several). The dedup/merge/sort/category-collect is pure — see
    // AppModelAssembly::assemble — so the walk only does KService extraction.
    // In system mode: top-level group captions define categories (respects kmenuedit).
    // In simple mode: the hardcoded mapping table maps desktop categories to clean groups.
    const bool systemMode = m_useSystemCategories;
    QVector<AppEntry> occurrences;

    const auto entryFor = [systemMode](const KService::Ptr &service, const QString &category) -> std::optional<AppEntry> {
        if (!service->isApplication()) {
            return std::nullopt;
        }
        if (service->noDisplay()) {
            return std::nullopt;
        }
        // Exec is optional for a D-Bus activatable entry (Desktop Entry Spec);
        // KIO::ApplicationLauncherJob activates it over D-Bus.
        if (service->exec().isEmpty() && !service->property<bool>(QStringLiteral("DBusActivatable"))) {
            return std::nullopt;
        }

        const QString storageId = service->storageId();
        if (storageId.isEmpty()) {
            return std::nullopt;
        }

        AppEntry appEntry;
        appEntry.name = service->name();
        appEntry.icon = IconName::safe(service->icon());
        appEntry.desktopFile = service->entryPath();
        appEntry.genericName = service->genericName();
        appEntry.storageId = storageId;
        appEntry.keywords = service->keywords();
        appEntry.comment = service->comment();

        appEntry.installSource = installSourceOf(service);

        if (systemMode) {
            appEntry.categories.append(category.isEmpty() ? QStringLiteral("Other") : category);
        } else {
            appEntry.categories = mapCategories(service->categories());
        }

        return appEntry;
    };

    std::function<void(KServiceGroup::Ptr, const QString &)> walkGroup;
    walkGroup = [&](KServiceGroup::Ptr group, const QString &category) {
        if (!group || !group->isValid()) {
            return;
        }

        const auto entries = group->entries(true /* sorted */, true /* excludeNoDisplay */, false /* allowSeparators */, true /* sortByGenericName */);

        for (const auto &entry : entries) {
            if (entry->isType(KST_KServiceGroup)) {
                auto subGroup = KServiceGroup::Ptr(static_cast<KServiceGroup *>(entry.data()));
                if (!subGroup || !subGroup->isValid() || subGroup->noDisplay()) {
                    continue;
                }

                QString subCategory = category;
                if (systemMode && subCategory.isEmpty()) {
                    subCategory = subGroup->caption();
                    if (subCategory.isEmpty()) {
                        subCategory = subGroup->name();
                    }
                    // Store menu path for kmenuedit (e.g. "Education/")
                    QString relPath = subGroup->relPath();
                    if (relPath.endsWith(QLatin1Char('/'))) {
                        relPath.chop(1);
                    }
                    m_categoryMenuPaths[subCategory] = relPath;
                    // The menu group's own .directory icon is the authoritative
                    // KDE icon for this category; the bar uses it directly.
                    m_categoryIcons[subCategory] = IconName::safe(subGroup->icon());
                }
                walkGroup(subGroup, subCategory);
                continue;
            }

            if (!entry->isType(KST_KService)) {
                continue;
            }

            if (auto appEntry = entryFor(KService::Ptr(static_cast<KService *>(entry.data())), category)) {
                m_placed.insert(appEntry->storageId);
                occurrences.append(*appEntry);
            }
        }
    };

    walkGroup(KServiceGroup::root(), QString());

    auto assembled = AppModelAssembly::assemble(occurrences, systemMode);
    m_apps = std::move(assembled.apps);
    m_categories = std::move(assembled.categories);

    // Favourites the menu leaves out: listed after the menu's apps, and kept
    // out of m_categories so no category shows for an app the grid hides.
    m_outsideMenu = favoritesOutsideMenu();
    for (const QString &storageId : std::as_const(m_outsideMenu)) {
        if (auto appEntry = entryFor(KService::serviceByStorageId(storageId), QString())) {
            appEntry->outsideMenu = true;
            m_apps.append(*appEntry);
        }
    }
    m_loaded = true;

    // Simple mode: the bar shows translated bucket names, so key the icon
    // lookup by the same translated label. (System mode already captured each
    // group's .directory icon during the walk above.)
    if (!systemMode) {
        const auto &iconMap = bucketIconMap();
        for (auto it = iconMap.cbegin(); it != iconMap.cend(); ++it) {
            m_categoryIcons.insert(translateCategory(it.key()), it.value());
        }
    }
}

bool AppModel::launch(int index)
{
    if (index < 0 || index >= m_apps.size()) {
        return false;
    }

    const auto &app = m_apps[index];
    // Resolve by menu id first, like Kickoff; the entry path is the fallback.
    auto service = KService::serviceByStorageId(app.storageId);
    if (!service) {
        service = KService::serviceByDesktopPath(app.desktopFile);
    }
    if (!service) {
        service = KService::serviceByDesktopName(app.desktopFile);
    }
    if (!service) {
        qWarning() << "AppGrid: no service found to launch" << app.storageId << app.desktopFile;
        return false;
    }

    auto *job = new KIO::ApplicationLauncherJob(service);
    // Without a UI delegate KIO can't ask to trust a non-executable .desktop
    // file or report a failed exec, so the launch fails silently (#226).
    job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, nullptr));
    job->setAutoDelete(true);
    connect(job, &KJob::finished, this, [](KJob *j) {
        if (j->error()) {
            qWarning() << "AppGrid: failed to launch application:" << j->errorString();
        }
    });
    job->start();
    return true;
}

QStringList AppModel::categories() const
{
    return m_categories;
}

void AppModel::reload()
{
    // reload() is for app-list changes (KSycoca databaseChanged). Icon-theme /
    // icon-file refresh lives in AppFilterModel::iconGeneration.
    beginResetModel();
    m_apps.clear();
    m_categories.clear();
    m_categoryMenuPaths.clear();
    m_categoryIcons.clear();
    m_placed.clear();
    loadApplications();
    endResetModel();
}

void AppModel::setFavoriteApps(const QStringList &storageIds)
{
    if (m_favoriteApps == storageIds) {
        return;
    }
    m_favoriteApps = storageIds;
    // Nearly every favourite is a menu app already listed; reload only when
    // the favourites the menu leaves out change. Before the first load there
    // is nothing to update: that load reads the list.
    if (m_loaded && favoritesOutsideMenu() != m_outsideMenu) {
        reload();
    }
}

QStringList AppModel::favoritesOutsideMenu() const
{
    QStringList ids;
    for (const QString &storageId : m_favoriteApps) {
        // A file favourite (a path or URL) is no app; KService would read the file itself as a
        // desktop entry (a PDF, parsed line by line, on every favourites change).
        if (storageId.startsWith(QLatin1Char('/')) || storageId.contains(QStringLiteral("://"))) {
            continue;
        }
        // By the app it names, not the stored string: KService takes an app
        // by its menu id or its desktop name, and a favourite stored by
        // another name was a second row of a listed app (review 2026-12-15,
        // A6-SO).
        const KService::Ptr service = KService::serviceByStorageId(storageId);
        if (!service) {
            continue;
        }
        const QString id = service->storageId();
        if (!m_placed.contains(id) && !ids.contains(id)) {
            ids.append(id);
        }
    }
    return ids;
}

QString AppModel::categoryMenuPath(const QString &category) const
{
    return m_categoryMenuPaths.value(category);
}

QString AppModel::categoryIcon(const QString &category) const
{
    // A menu group may carry no .directory icon, so guard the empty value too
    // (QHash::value's default only covers an absent key).
    const QString icon = m_categoryIcons.value(category);
    return icon.isEmpty() ? QStringLiteral("applications-other-symbolic") : icon;
}

// AppFilterModel is in appfiltermodel.cpp
