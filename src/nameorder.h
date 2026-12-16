/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>
#include <QStringView>

namespace NameOrder
{
// The run of digits or of other characters starting at @p from.
inline qsizetype runEnd(const QString &s, qsizetype from)
{
    const bool digits = s.at(from).isDigit();
    qsizetype end = from;
    while (end < s.size() && s.at(end).isDigit() == digits) {
        ++end;
    }
    return end;
}

// Two runs of digits by their value.
inline int compareNumbers(QStringView a, QStringView b)
{
    const auto stripped = [](QStringView n) {
        qsizetype i = 0;
        while (i + 1 < n.size() && n.at(i) == QLatin1Char('0')) {
            ++i;
        }
        return n.mid(i);
    };
    a = stripped(a);
    b = stripped(b);
    if (a.size() != b.size()) {
        return a.size() < b.size() ? -1 : 1;
    }
    return a.compare(b);
}

/** Names in the user's order, never by case: localeAwareCompare() compares
 *  code points under the C/POSIX locale, where "Banana" sorted before
 *  "apple". Folded first; the plain compare only orders names that differ
 *  by case alone (port of main 9e38c29). Numbers by their value: "App 2"
 *  before "App 10" (port of main 6f78a28) - by hand, as QCollator's numeric
 *  mode is not there under C. The one name order of every list (review
 *  2026-12-15, A11-SO: the app list had its own, with QCollator). */
inline int compareNames(const QString &l, const QString &r)
{
    const QString a = l.toCaseFolded();
    const QString b = r.toCaseFolded();
    qsizetype i = 0;
    qsizetype j = 0;
    while (i < a.size() && j < b.size()) {
        const qsizetype ie = runEnd(a, i);
        const qsizetype je = runEnd(b, j);
        const bool numbers = a.at(i).isDigit() && b.at(j).isDigit();
        const int order = numbers ? compareNumbers(QStringView(a).mid(i, ie - i), QStringView(b).mid(j, je - j))
                                  : QString::localeAwareCompare(a.mid(i, ie - i), b.mid(j, je - j));
        if (order != 0) {
            return order;
        }
        i = ie;
        j = je;
    }
    if (i < a.size() || j < b.size()) {
        return i < a.size() ? 1 : -1;
    }
    return QString::localeAwareCompare(l, r);
}
}
