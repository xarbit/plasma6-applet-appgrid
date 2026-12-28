/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/updatechecker.h"

#include "appgrid_debug.h"
#include "system/applauncher.h"

#include <QAuthenticator>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSslConfiguration>
#include <QStandardPaths>
#include <QUrl>

#include <utility>

namespace
{
// Static JSON manifest, served from GitHub Pages — no GitHub API rate
// limit. Updated automatically by the website on each AppGrid release.
constexpr auto kManifestUrl = QLatin1StringView("https://appgrid.xarbit.dev/api/latest.json");

// Jitter the cadence so the endpoint can't fingerprint users by always
// seeing the same wall-clock minute every day.
constexpr int kPeriodicCheckMs = 24 * 60 * 60 * 1000;
constexpr int kJitterCheckMs = 2 * 60 * 60 * 1000;

// Rotate the saved ETag every N saves so it can't act as a long-term
// per-user identifier across IP rotations.
constexpr int kEtagResetEvery = 7;

constexpr qint64 kMaxResponseBytes = qint64{16} * 1024;
constexpr int kRequestTimeoutMs = 10 * 1000;

// HTTP statuses we branch on: 304 means our ETag still matches (nothing to
// re-parse), 200 is the only success we read a manifest from.
constexpr int kHttpNotModified = 304;
constexpr int kHttpOk = 200;

// Two checkers share the cache: the daemon's and the Panel widget's (the
// center widget builds no controller). If either wrote it within this
// window, skip the network and reload from disk so startup double-fire
// collapses to one request.
constexpr qint64 kFreshenWindowMs = qint64{60} * 1000;

// Bump whenever the parsing logic changes in a way that older cached
// state could cause the new code to miss data on the next 304 short-circuit
// (e.g. when a new field starts contributing to m_latestVersion). loadState
// discards a cached ETag from any older schema → next periodic check is a
// full 200 + re-parse, so the new logic can populate its fields.
//
// Schema log:
//   1 — original (pre-1.8.0; not written into the cache, so missing/0 ⇒ 1)
//   2 — 1.8.0+ : handleReply also reads "prerelease" block
constexpr int kCacheSchema = 2;

class NoCookieJar : public QNetworkCookieJar
{
public:
    using QNetworkCookieJar::QNetworkCookieJar;
    bool setCookiesFromUrl(const QList<QNetworkCookie> &, const QUrl &) override
    {
        return false;
    }
    QList<QNetworkCookie> cookiesForUrl(const QUrl &) const override
    {
        return {};
    }
};

// Compare two dot-separated pre-release tags by SemVer precedence (§11):
// identifier by identifier, numeric ones as numbers and below alphanumeric
// ones, and a tag that is a prefix of the other ranks lower. Alphanumeric
// identifiers that share a prefix and end in a number ("rc9" / "rc10", the
// dot-less tags older releases used) compare that number numerically too.
// Returns <0, 0 or >0.
int comparePrerelease(const QString &a, const QString &b)
{
    static const QRegularExpression trailingNumber(QStringLiteral("^(\\D*)(\\d+)$"));
    const QStringList ia = a.split(QLatin1Char('.'));
    const QStringList ib = b.split(QLatin1Char('.'));
    for (int i = 0; i < qMin(ia.size(), ib.size()); ++i) {
        bool aNumeric = false;
        bool bNumeric = false;
        const qulonglong na = ia.at(i).toULongLong(&aNumeric);
        const qulonglong nb = ib.at(i).toULongLong(&bNumeric);
        if (aNumeric && bNumeric) {
            if (na != nb) {
                return na < nb ? -1 : 1;
            }
            continue;
        }
        if (aNumeric != bNumeric) {
            return aNumeric ? -1 : 1;
        }
        const auto ma = trailingNumber.match(ia.at(i));
        const auto mb = trailingNumber.match(ib.at(i));
        if (ma.hasMatch() && mb.hasMatch() && ma.captured(1) == mb.captured(1)) {
            const qulonglong ta = ma.captured(2).toULongLong();
            const qulonglong tb = mb.captured(2).toULongLong();
            if (ta != tb) {
                return ta < tb ? -1 : 1;
            }
            continue;
        }
        if (const int c = QString::compare(ia.at(i), ib.at(i)); c != 0) {
            return c;
        }
    }
    return ia.size() == ib.size() ? 0 : (ia.size() < ib.size() ? -1 : 1);
}
} // namespace

// The release URL comes from the network: treat it as untrusted on every
// code path. https only, so the opener is never sent to file://,
// mailto:, javascript:, ..., and only the project's own pages - its GitHub
// repository or its site - so a compromised endpoint cannot open a lookalike
// page in the user's browser.
bool UpdateChecker::isAllowedReleaseUrl(const QUrl &url)
{
    if (!url.isValid() || url.scheme().toLower() != QLatin1String("https") || !url.userInfo().isEmpty() || url.port(443) != 443) {
        return false;
    }
    // A dot segment - "..", or "%2e%2e", which path() decodes - is resolved
    // by the browser: the prefix below held on the raw path, and
    // ".../plasma6-applet-appgrid/../../evil/x" opened another account's
    // page. The project's pages have none.
    const QStringList segments = url.path().split(QLatin1Char('/'));
    if (segments.contains(QLatin1String(".")) || segments.contains(QLatin1String(".."))) {
        return false;
    }
    const QString host = url.host().toLower();
    if (host == QLatin1String("appgrid.xarbit.dev")) {
        return true;
    }
    if (host != QLatin1String("github.com")) {
        return false;
    }
    // The repository is renamed to plasma-appgrid with 2.0; GitHub keeps
    // the old name working, so both are the project's. Its pages, not its
    // files: a release asset under /releases/download/ is a download the
    // browser starts, not release notes to read.
    const QString path = url.path();
    for (const auto repository : {QLatin1StringView("/xarbit/plasma-appgrid/"), QLatin1StringView("/xarbit/plasma6-applet-appgrid/")}) {
        if (path.startsWith(repository)) {
            return !path.startsWith(repository + QLatin1StringView("releases/download/"));
        }
    }
    return false;
}

// Semver-ish: optional v prefix, 1-4 numeric segments, optional
// `-prerelease` and `+build` tails. Accepts "1.8.0-dev.42+g1a2b3c4".
bool UpdateChecker::isValidVersionString(const QString &v)
{
    if (v.isEmpty() || v.size() > 64) {
        return false;
    }
    // Anchored over the whole string: a plain "$" also matches before a
    // final newline.
    static const QRegularExpression re(QRegularExpression::anchoredPattern(QStringLiteral("v?\\d+(\\.\\d+){0,3}(-[0-9A-Za-z.\\-]+)?(\\+[0-9A-Za-z.\\-]+)?")));
    return re.match(v).hasMatch();
}

// Every process that checks - the applets in plasmashell, the appgrid daemon
// - shares this one cache file: a check by any satisfies the rest via
// runCheck()'s freshen window. Hence the generic cache directory: the
// per-application one (CacheLocation) is ~/.cache/<process name>, a file
// of its own for each process.
static QString stateFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/appgrid/update-checker.json");
}

// How long ago the cache was written, in ms; -1 for none.
static qint64 cacheAgeMs()
{
    const QFileInfo cache(stateFilePath());
    return cache.exists() ? cache.lastModified().msecsTo(QDateTime::currentDateTime()) : -1;
}

static int nextPeriodicInterval()
{
    const int jitter = QRandomGenerator::global()->bounded(-kJitterCheckMs, kJitterCheckMs + 1);
    return kPeriodicCheckMs + jitter;
}

UpdateChecker::UpdateChecker(const QString &currentVersion, QObject *parent)
    : QObject(parent)
    , m_currentVersion(currentVersion)
{
    loadState();
    m_periodicTimer.setSingleShot(true);
    connect(&m_periodicTimer, &QTimer::timeout, this, [this]() {
        runCheck(/*force=*/false);
        if (m_enabled) {
            m_periodicTimer.start(nextPeriodicInterval());
        }
    });
}

UpdateChecker::~UpdateChecker() = default;

void UpdateChecker::setEnabled(bool enable)
{
    if (m_enabled == enable) {
        return;
    }
    m_enabled = enable;
    Q_EMIT enabledChanged();
    if (enable) {
        // About one request a day, as promised: turned on - each daemon
        // start, each Panel widget's first open - with a check from the last
        // day cached (loaded in the constructor), nothing is asked until a
        // day after it. Each start made a forced full request (review
        // 2026-12-15, D2-SO). "Check now" still forces.
        const qint64 ageMs = cacheAgeMs();
        if (ageMs >= 0 && ageMs < kPeriodicCheckMs) {
            m_periodicTimer.start(int(kPeriodicCheckMs - ageMs));
            return;
        }
        runCheck(/*force=*/false);
        m_periodicTimer.start(nextPeriodicInterval());
    } else {
        m_periodicTimer.stop();
    }
}

void UpdateChecker::checkNow()
{
    runCheck(/*force=*/true);
}

void UpdateChecker::openReleasePage()
{
    if (m_releaseUrl.isEmpty()) {
        return;
    }
    const QUrl url(m_releaseUrl);
    if (!isAllowedReleaseUrl(url)) {
        qCWarning(APPGRID, "update check: refusing release URL %s", qPrintable(url.toDisplayString()));
        return;
    }
    // Through KIO like every other open: its error dialog, the activation
    // token, the startup notification.
    AppLauncher::open(url);
}

void UpdateChecker::runCheck(bool force)
{
    if (!force && !m_enabled) {
        return;
    }
    // Already checking — let the in-flight reply finish before rebuilding
    // the QNAM. Avoids parenting a fresh request to a QNAM that's about to
    // delete a still-pending reply.
    if (m_replyInFlight) {
        return;
    }

    // Sibling-plasmoid de-dup: cache freshly written by the other variant
    // means we can just reload + emit instead of hitting the network.
    if (const qint64 ageMs = cacheAgeMs(); ageMs >= 0 && ageMs < kFreshenWindowMs) {
        const bool wasAvailable = m_hasUpdate;
        const QString prevVersion = m_latestVersion;
        const QString prevUrl = m_releaseUrl;
        loadState();
        if (m_latestVersion != prevVersion) {
            Q_EMIT latestVersionChanged();
        }
        if (m_releaseUrl != prevUrl) {
            Q_EMIT releaseUrlChanged();
        }
        if (m_hasUpdate != wasAvailable) {
            Q_EMIT hasUpdateChanged();
        }
        Q_EMIT checkFinished(true);
        return;
    }

    // Rebuild the QNAM each check so TLS session tickets don't act as a
    // cross-session/cross-IP fingerprint. One handshake per ~24h is invisible.
    if (m_network) {
        m_network->deleteLater();
        m_network = nullptr;
    }
    m_network = new QNetworkAccessManager(this);
    m_network->setCookieJar(new NoCookieJar(m_network));
    // Hostile proxy would otherwise pop a system password prompt.
    connect(m_network, &QNetworkAccessManager::proxyAuthenticationRequired, this, [](const QNetworkProxy &, QAuthenticator *) { });

    QNetworkRequest req{QUrl(kManifestUrl)};
    // Minimal headers: no version-in-UA, no language leak, hint that
    // intermediaries shouldn't cache, no socket reuse across checks.
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("AppGrid"));
    req.setRawHeader("Accept-Language", QByteArray());
    req.setRawHeader("Cache-Control", "no-store");
    req.setRawHeader("Connection", "close");

    if (!force && !m_etag.isEmpty()) {
        req.setRawHeader("If-None-Match", m_etag.toUtf8());
    }

    req.setTransferTimeout(kRequestTimeoutMs);

    // No redirects: endpoint is hardcoded HTTPS to a domain we own. Any 3xx
    // is either misconfig or a downgrade attempt; handleReply rejects it.
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);

    QSslConfiguration tls = QSslConfiguration::defaultConfiguration();
    tls.setProtocol(QSsl::TlsV1_2OrLater);
    req.setSslConfiguration(tls);

    QNetworkReply *reply = m_network->get(req);
    m_replyInFlight = true;
    // Size cap: catch over-large Content-Length up front AND a server that
    // streams more than it advertised.
    connect(reply, &QNetworkReply::metaDataChanged, this, [reply]() {
        const auto cl = reply->header(QNetworkRequest::ContentLengthHeader);
        if (cl.isValid() && cl.toLongLong() > kMaxResponseBytes) {
            qCWarning(APPGRID, "update check: Content-Length %lld exceeds cap, aborting", cl.toLongLong());
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [reply](qint64 bytesReceived, qint64 /*bytesTotal*/) {
        if (bytesReceived > kMaxResponseBytes) {
            qCWarning(APPGRID, "update check: response exceeded %lld bytes, aborting", static_cast<long long>(kMaxResponseBytes));
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        const bool ok = handleReply(reply);
        m_replyInFlight = false;
        Q_EMIT checkFinished(ok);
    });
}

UpdateChecker::ChosenRelease UpdateChecker::chooseRelease(const QString &currentVersion, const ManifestResult &manifest)
{
    ChosenRelease chosen{manifest.stableVersion, manifest.stableUrl};
    // Stable users (no "-") never see a prerelease; pre-release users take the
    // prerelease only when it is strictly newer than stable.
    const bool currentIsPrerelease = currentVersion.contains(QChar(u'-'));
    if (currentIsPrerelease && !manifest.prereleaseVersion.isEmpty() && isNewer(manifest.prereleaseVersion, manifest.stableVersion)) {
        chosen.version = manifest.prereleaseVersion;
        chosen.url = manifest.prereleaseUrl;
    }
    return chosen;
}

UpdateChecker::ManifestResult UpdateChecker::parseManifest(const QByteArray &bytes)
{
    ManifestResult result;

    QJsonParseError err{};
    const auto doc = QJsonDocument::fromJson(bytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        qCWarning(APPGRID, "update check: malformed JSON");
        return result;
    }

    const auto obj = doc.object();

    // Top-level "version" / "release_notes_url" fields are the stable
    // release (legacy + back-compat target for AppGrid <= 1.8.0-rc.1).
    const auto stableVersion = obj.value(QStringLiteral("version")).toString();
    const auto stableUrl = obj.value(QStringLiteral("release_notes_url")).toString();

    if (!isValidVersionString(stableVersion)) {
        qCWarning(APPGRID, "update check: rejecting malformed version string");
        return result;
    }
    if (!stableUrl.isEmpty() && !isAllowedReleaseUrl(QUrl(stableUrl))) {
        qCWarning(APPGRID, "update check: rejecting release URL with disallowed scheme");
        return result;
    }

    result.stableVersion = stableVersion;
    result.stableUrl = stableUrl;

    // Optional "prerelease" block carries the latest -rc / -beta / -alpha
    // (added in 1.8.0). Pre-release fields are optional; either piece may
    // be cleared independently if validation fails so the stable side of
    // the result still surfaces.
    const auto prereleaseValue = obj.value(QStringLiteral("prerelease"));
    if (prereleaseValue.isObject()) {
        const auto pre = prereleaseValue.toObject();
        QString preVersion = pre.value(QStringLiteral("version")).toString();
        QString preUrl = pre.value(QStringLiteral("release_notes_url")).toString();
        if (!preVersion.isEmpty() && !isValidVersionString(preVersion)) {
            qCWarning(APPGRID, "update check: rejecting malformed prerelease version");
            preVersion.clear();
            preUrl.clear();
        }
        if (!preUrl.isEmpty() && !isAllowedReleaseUrl(QUrl(preUrl))) {
            qCWarning(APPGRID, "update check: rejecting prerelease URL with disallowed scheme");
            preVersion.clear();
            preUrl.clear();
        }
        result.prereleaseVersion = std::move(preVersion);
        result.prereleaseUrl = std::move(preUrl);
    }

    result.valid = true;
    return result;
}

bool UpdateChecker::handleReply(QNetworkReply *reply)
{
    reply->deleteLater();

    // Capture ETag even on errors — server may have set one.
    const QByteArray etag = reply->rawHeader("ETag");
    if (!etag.isEmpty()) {
        m_etag = QString::fromLatin1(etag);
    }

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (status == kHttpNotModified) {
        saveState();
        return true;
    }

    // A failed check leaves the cache as it was: saving it freshened the
    // file, and the sibling de-dup in runCheck() then answered the next
    // "Check for updates" within a minute from that cache - "up to date",
    // without asking.
    if (reply->error() != QNetworkReply::NoError || status != kHttpOk) {
        qCWarning(APPGRID, "update check: %s (HTTP %d)", qPrintable(reply->errorString()), status);
        return false;
    }

    const auto manifest = parseManifest(reply->readAll());
    if (!manifest.valid) {
        return false;
    }

    // Pick which advertised version to surface to the user (see chooseRelease).
    const auto chosen = chooseRelease(m_currentVersion, manifest);

    const bool wasAvailable = m_hasUpdate;
    const QString prevVersion = m_latestVersion;
    const QString prevUrl = m_releaseUrl;

    m_latestVersion = chosen.version;
    m_releaseUrl = chosen.url;
    m_hasUpdate = isNewer(chosen.version, m_currentVersion);

    if (m_latestVersion != prevVersion) {
        Q_EMIT latestVersionChanged();
    }
    if (m_releaseUrl != prevUrl) {
        Q_EMIT releaseUrlChanged();
    }
    if (m_hasUpdate != wasAvailable) {
        Q_EMIT hasUpdateChanged();
    }

    saveState();
    return true;
}

void UpdateChecker::loadState()
{
    QFile f(stateFilePath());
    if (!f.open(QIODevice::ReadOnly)) {
        return;
    }
    // Treat the cache as untrusted — could have been tampered with.
    const auto bytes = f.read(kMaxResponseBytes);
    const auto doc = QJsonDocument::fromJson(bytes);
    if (!doc.isObject()) {
        return;
    }
    const auto obj = doc.object();

    const QString version = obj.value(QStringLiteral("latestVersion")).toString();
    if (isValidVersionString(version)) {
        m_latestVersion = version;
    }

    const QString rel = obj.value(QStringLiteral("releaseUrl")).toString();
    if (!rel.isEmpty() && isAllowedReleaseUrl(QUrl(rel))) {
        m_releaseUrl = rel;
    }

    // Schema-aware ETag load: a cache from an older parser version may
    // not have populated all current fields. Holding onto that ETag would
    // make the server keep responding 304 → handleReply skips re-parse →
    // new fields stay empty forever. Drop the ETag so the next check is a
    // full fetch + fresh parse under the current schema.
    const int cachedSchema = obj.value(QStringLiteral("schema")).toInt();
    if (cachedSchema < kCacheSchema) {
        m_etag.clear();
        m_etagAge = 0;
    } else {
        m_etag = obj.value(QStringLiteral("etag")).toString();
        const int etagAge = obj.value(QStringLiteral("etagAge")).toInt();
        if (etagAge >= 0 && etagAge < kEtagResetEvery) {
            m_etagAge = etagAge;
        }
    }

    m_hasUpdate = !m_latestVersion.isEmpty() && isNewer(m_latestVersion, m_currentVersion);
}

void UpdateChecker::saveState()
{
    if (++m_etagAge >= kEtagResetEvery) {
        m_etag.clear();
        m_etagAge = 0;
    }

    // QSaveFile writes a temporary file and renames it over the old one, so a
    // reader never sees a half-written file when both plasmoid variants race a
    // save.
    const QString path = stateFilePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        return;
    }
    QJsonObject obj{
        {QStringLiteral("schema"), kCacheSchema},
        {QStringLiteral("latestVersion"), m_latestVersion},
        {QStringLiteral("releaseUrl"), m_releaseUrl},
        {QStringLiteral("etag"), m_etag},
        {QStringLiteral("etagAge"), m_etagAge},
    };
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    f.commit();
}

bool UpdateChecker::isNewer(const QString &candidate, const QString &current)
{
    auto strip = [](const QString &s) {
        return s.startsWith(QLatin1Char('v')) ? s.mid(1) : s;
    };
    // Split into <core>, <pre-release>, <build>. Per semver, build is
    // ignored for ordering and pre-release ranks below the matching core.
    auto split = [](const QString &s) -> std::tuple<QString, QString, QString> {
        const int plus = s.indexOf(QLatin1Char('+'));
        const QString head = (plus < 0) ? s : s.left(plus);
        const QString build = (plus < 0) ? QString() : s.mid(plus + 1);
        const int dash = head.indexOf(QLatin1Char('-'));
        const QString core = (dash < 0) ? head : head.left(dash);
        const QString pre = (dash < 0) ? QString() : head.mid(dash + 1);
        return {core, pre, build};
    };
    const auto [aCore, aPre, aBuild] = split(strip(candidate));
    const auto [bCore, bPre, bBuild] = split(strip(current));
    Q_UNUSED(aBuild)
    Q_UNUSED(bBuild)

    const auto pa = aCore.split(QLatin1Char('.'));
    const auto pb = bCore.split(QLatin1Char('.'));
    const int n = qMax(pa.size(), pb.size());
    for (int i = 0; i < n; ++i) {
        const int ia = i < pa.size() ? pa[i].toInt() : 0;
        const int ib = i < pb.size() ? pb[i].toInt() : 0;
        if (ia != ib) {
            return ia > ib;
        }
    }
    if (aPre.isEmpty() && !bPre.isEmpty()) {
        return true;
    }
    if (!aPre.isEmpty() && bPre.isEmpty()) {
        return false;
    }
    return comparePrerelease(aPre, bPre) > 0;
}
