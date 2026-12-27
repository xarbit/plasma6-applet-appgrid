/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standalone/credits.h"

#include <KAboutData>
#include <KLocalizedString>

namespace Credits
{
void addTo(KAboutData &about)
{
    // Their GitHub profiles, no mail. In the order of their names.
    const auto credit = [&about](const QString &name, const QString &task, const QString &github) {
        about.addCredit(name, task, QString(), QStringLiteral("https://github.com/") + github);
    };
    credit(QStringLiteral("Frédéric Rousseau"), i18nc("@info:credit", "Code, testing"), QStringLiteral("Caelestis94"));
    credit(QStringLiteral("coteyka1209"), i18nc("@info:credit", "Russian translation"), QStringLiteral("coteyka1209"));
    credit(QStringLiteral("dcog989"), i18nc("@info:credit", "Code, documentation"), QStringLiteral("dcog989"));
    credit(QStringLiteral("DeN-AlB"), i18nc("@info:credit", "German translation, testing"), QStringLiteral("DeN-AlB"));
    credit(QStringLiteral("ds1s1s1"), i18nc("@info:credit", "Arabic translation"), QStringLiteral("ds1s1s1"));
    credit(QStringLiteral("Ekaterine Papava"), i18nc("@info:credit", "Georgian translation"), QStringLiteral("EkaterinePapava"));
    credit(QStringLiteral("HurricanePootis"), i18nc("@info:credit", "Packaging"), QStringLiteral("HurricanePootis"));
    credit(QStringLiteral("Kayra5138"), i18nc("@info:credit", "Code"), QStringLiteral("Kayra5138"));
    credit(QStringLiteral("Kingproone"), i18nc("@info:credit", "Hungarian translation, documentation, testing"), QStringLiteral("Kingproone"));
    credit(QStringLiteral("orange-seele"), i18nc("@info:credit", "Traditional Chinese translation"), QStringLiteral("orange-seele"));
}
}
