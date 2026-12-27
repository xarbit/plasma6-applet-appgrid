/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppSearch and AppRowIndex: matching a query against a row's roles, the
    inline completion, and the storage-id / haystack lookups over a model.
*/

#include "apps/approwindex.h"
#include "apps/appsearch.h"
#include "apps/searchranking.h"
#include "stubappmodel.h"

#include <QTest>

class TestAppSearch : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void queryMatchesFoldedAndSingular()
    {
        const QString hay = QStringLiteral("kate\nadvanced text editor\neditor\nutility\n\nsystem");
        QVERIFY(AppSearch::Query::of(QStringLiteral("KATE")).matches(hay));
        QVERIFY(AppSearch::Query::of(QStringLiteral("editors")).matches(hay));
        QVERIFY(!AppSearch::Query::of(QStringLiteral("browser")).matches(hay));
        QVERIFY(AppSearch::Query::of(QString()).matches(hay));
        QVERIFY(AppSearch::Query::of(QString()).isEmpty());
        QVERIFY(AppSearch::Query::of(QStringLiteral("  ")).isEmpty()); // blank is no search (B2-GLM)
    }

    // Typed queries carry spaces: a trailing one ("kate "), or words that are
    // not next to each other in any field ("kate editor"). Every word must
    // match somewhere; spacing does not.
    void queryMatchesEveryWordAnywhere()
    {
        const QString hay = QStringLiteral("kate\nadvanced text editor\neditor\nutility\n\nsystem");
        QVERIFY(AppSearch::Query::of(QStringLiteral("kate ")).matches(hay));
        QVERIFY(AppSearch::Query::of(QStringLiteral("  kate")).matches(hay));
        QVERIFY(AppSearch::Query::of(QStringLiteral("kate editor")).matches(hay));
        QVERIFY(AppSearch::Query::of(QStringLiteral("editors  kate")).matches(hay)); // singular per word
        QVERIFY(!AppSearch::Query::of(QStringLiteral("kate browser")).matches(hay));
        QVERIFY(AppSearch::Query::of(QStringLiteral("   ")).matches(hay));
    }

    void haystackFoldsEverySearchedRole()
    {
        StubAppModel model;
        model.setApps({{QStringLiteral("Kate"),
                        {},
                        {},
                        {QStringLiteral("Utility")},
                        QStringLiteral("Text Editor"),
                        QStringLiteral("org.kde.kate.desktop"),
                        {QStringLiteral("Notepad")},
                        QStringLiteral("Edit files"),
                        QStringLiteral("Flatpak")}});
        const QString hay = AppSearch::haystack(model.index(0, 0));
        for (const char *part : {"kate", "text editor", "notepad", "utility", "edit files"}) {
            QVERIFY2(hay.contains(QLatin1String(part)), part);
        }
        QVERIFY(!hay.contains(QLatin1String("org.kde")));
        // The install source is a badge, not search text: "sys" matched every
        // system app (review 2026-12-13, A3-DS).
        QVERIFY(!hay.contains(QLatin1String("flatpak")));

        // So "sys" does not find an app whose only "sys" is its source.
        StubApp plain{QStringLiteral("Kate"),
                      {},
                      {},
                      {QStringLiteral("Utility")},
                      QStringLiteral("Text Editor"),
                      QStringLiteral("org.kde.kate.desktop"),
                      {},
                      QStringLiteral("Edit files"),
                      QStringLiteral("System")};
        model.setApps({plain});
        QVERIFY(!AppSearch::Query::of(QStringLiteral("sys")).matches(AppSearch::haystack(model.index(0, 0))));
    }

    void completionPrefersANameThenAWord()
    {
        StubAppModel model;
        model.setApps({
            {QStringLiteral("Ghostty"), {}, {}, {}, QStringLiteral("Terminal emulator"), QStringLiteral("g"), {}, {}, {}},
            {QStringLiteral("Visual Studio Code"), {}, {}, {}, {}, QStringLiteral("v"), {QStringLiteral("vscode")}, {}, {}},
        });
        QCOMPARE(AppSearch::completion(model, QStringLiteral("vi"), 25), QStringLiteral("Visual Studio Code"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("te"), 25), QStringLiteral("Terminal"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("vs"), 25), QStringLiteral("vscode"));
        QVERIFY(AppSearch::completion(model, QStringLiteral("vs"), 1).isEmpty());
        QVERIFY(AppSearch::completion(model, QString(), 25).isEmpty());
    }

    // Typing on after a word completes the run of words the app says:
    // "code e" and "code " to Zed's "code editor". A word only borrowed from
    // its kind is never offered.
    void completionTakesTheNextWord()
    {
        StubAppModel model;
        StubApp zed{QStringLiteral("Zed"),
                    {},
                    {},
                    {},
                    QStringLiteral("Text Editor"),
                    QStringLiteral("z"),
                    {},
                    QStringLiteral("A high-performance, multiplayer code editor."),
                    {}};
        zed.relatedTerms = {QStringLiteral("codewright")};
        model.setApps({zed});
        QCOMPARE(AppSearch::completion(model, QStringLiteral("code e"), 25), QStringLiteral("code editor"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("code "), 25), QStringLiteral("code editor"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("multiplayer c"), 25), QStringLiteral("multiplayer code"));
        QVERIFY(AppSearch::completion(model, QStringLiteral("code editor"), 25).isEmpty());
        QVERIFY2(AppSearch::completion(model, QStringLiteral("codew"), 25).isEmpty(), "a borrowed word is not offered");
    }

    // "email" finds "E-Mail-Client", "e-mail" finds "email": hyphens do not
    // part words for the search.
    void hyphensDoNotPartWords()
    {
        StubAppModel model;
        model.setApps({
            {QStringLiteral("Thunderbird"), {}, {}, {}, QStringLiteral("E-Mail-Client"), QStringLiteral("t"), {}, {}, {}},
            {QStringLiteral("Geary"), {}, {}, {}, {}, QStringLiteral("g"), {QStringLiteral("email")}, {}, {}},
        });
        const QModelIndex thunderbird = model.index(0, 0);
        const QModelIndex geary = model.index(1, 0);
        QVERIFY(AppSearch::Query::of(QStringLiteral("email")).matches(AppSearch::haystack(thunderbird)));
        QVERIFY(AppSearch::Query::of(QStringLiteral("e-mail")).matches(AppSearch::haystack(geary)));
        QCOMPARE(AppSearch::relevance(thunderbird, AppSearch::Query::of(QStringLiteral("email"))), SearchRanking::TierGeneric);
        QCOMPARE(AppSearch::relevance(thunderbird, AppSearch::Query::of(QStringLiteral("client"))), SearchRanking::TierGeneric);
        QCOMPARE(AppSearch::relevance(geary, AppSearch::Query::of(QStringLiteral("e-mail"))), SearchRanking::TierKeyword);
    }

    // An app's own kind ("Email") ranks like its generic name: the English
    // mail clients, whose texts say only "mail", rank beside the app whose
    // generic name says "email".
    void anAppsKindRanksLikeItsGenericName()
    {
        StubAppModel model;
        StubApp app{QStringLiteral("Thunderbird"), {}, {}, {}, QStringLiteral("Mail Client"), QStringLiteral("t"), {}, {}, {}};
        model.setApps({app});
        const QModelIndex thunderbird = model.index(0, 0);
        QVERIFY(AppSearch::relevance(thunderbird, AppSearch::Query::of(QStringLiteral("email"))) > SearchRanking::TierGeneric);
        app.kindTerms = {QStringLiteral("Email")};
        model.setApps({app});
        QVERIFY(AppSearch::Query::of(QStringLiteral("email")).matches(AppSearch::haystack(thunderbird)));
        QCOMPARE(AppSearch::relevance(thunderbird, AppSearch::Query::of(QStringLiteral("email"))), SearchRanking::TierGeneric);
    }

    // Words run together find the words apart: "webbrowser" is "Web
    // Browser", ranked as the generic name it is; "visualstudio" the name.
    void runTogetherWordsFindTheWordsApart()
    {
        StubAppModel model;
        model.setApps({
            {QStringLiteral("Falkon"), {}, {}, {}, QStringLiteral("Web Browser"), QStringLiteral("f"), {}, {}, {}},
            {QStringLiteral("Visual Studio Code"), {}, {}, {}, {}, QStringLiteral("v"), {}, {}, {}},
        });
        const QModelIndex falkon = model.index(0, 0);
        const QModelIndex code = model.index(1, 0);
        const auto query = [](const char *text) {
            return AppSearch::Query::of(QString::fromLatin1(text));
        };
        QVERIFY(query("webbrowser").matches(AppSearch::haystack(falkon)));
        QCOMPARE(AppSearch::relevance(falkon, query("webbrowser")), SearchRanking::TierGeneric);
        QVERIFY(query("visualstudio").matches(AppSearch::haystack(code)));
        QCOMPARE(AppSearch::relevance(code, query("visualstudio")), SearchRanking::TierNamePrefix);
        // And the completion offers them run together, from where the
        // typing crosses a word's end; not inside the first word.
        QCOMPARE(AppSearch::completion(model, QStringLiteral("webbro"), 25), QStringLiteral("WebBrowser"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("visuals"), 25), QStringLiteral("VisualStudio"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("we"), 25), QStringLiteral("Web"));
    }

    // A letter or two more than an app's word, at its start, is a close
    // match: "email" for "Mail Client", "xterm" for "Terminal" - never more
    // than two: "spreadsheet" is no "Sheet Music".
    void aLetterOrTwoMoreIsAClosematch()
    {
        StubAppModel model;
        model.setApps({
            {QStringLiteral("Thunderbird"), {}, {}, {}, QStringLiteral("Mail Client"), QStringLiteral("t"), {}, {}, {}},
            {QStringLiteral("Ghostty"), {}, {}, {}, QStringLiteral("Terminal"), QStringLiteral("g"), {}, {}, {}},
            {QStringLiteral("MuseScore"), {}, {}, {}, QStringLiteral("Sheet Music"), QStringLiteral("m"), {}, {}, {}},
        });
        const auto query = [](const char *text) {
            return AppSearch::Query::of(QString::fromLatin1(text));
        };
        QVERIFY(query("email").matches(AppSearch::haystack(model.index(0, 0))));
        QCOMPARE(AppSearch::relevance(model.index(0, 0), query("email")), SearchRanking::TierRelated);
        QCOMPARE(AppSearch::relevance(model.index(1, 0), query("xterm")), SearchRanking::TierRelated);
        QVERIFY(!query("spreadsheet").matches(AppSearch::haystack(model.index(2, 0))));
        QVERIFY2(!query("terminalz").matches(AppSearch::haystack(model.index(1, 0))), "typing on narrows");
        QCOMPARE(AppSearch::relevance(model.index(2, 0), query("spreadsheet")), SearchRanking::TierNoMatch);
        QCOMPARE(SearchRanking::trimmedForms(QStringLiteral("email")), QStringList{QStringLiteral("mail")});
        QCOMPARE(SearchRanking::trimmedForms(QStringLiteral("kmails")), (QStringList{QStringLiteral("mails"), QStringLiteral("ails")}));
        QVERIFY(SearchRanking::trimmedForms(QStringLiteral("mail")).isEmpty());
    }

    // "web" is the first word of a kind of app: the whole term. A sentence
    // in that place is none.
    void completionTakesAWholeTerm()
    {
        StubAppModel model;
        model.setApps({
            {QStringLiteral("Writer"), {}, {}, {}, QStringLiteral("Web pages written to a USB drive"), QStringLiteral("w"), {}, {}, {}},
            {QStringLiteral("Falkon"), {}, {}, {}, QStringLiteral("Web Browser"), QStringLiteral("f"), {}, {}, {}},
        });
        QCOMPARE(AppSearch::completion(model, QStringLiteral("web"), 25), QStringLiteral("Web Browser"));
        // Typed on, it stays: at the space, and into the second word.
        QCOMPARE(AppSearch::completion(model, QStringLiteral("web "), 2), QStringLiteral("Web Browser"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("web br"), 2), QStringLiteral("Web Browser"));
        QVERIFY(AppSearch::completion(model, QStringLiteral("web browser"), 2).isEmpty());
        QVERIFY(AppSearch::completion(model, QStringLiteral("web  "), 2).isEmpty());
        QVERIFY(AppSearch::completion(model, QStringLiteral("web"), 1).isEmpty());
    }

    // The word most rows share, wherever a search finds it: the category and
    // the comment too. A better row counts more, a row once.
    void completionTakesTheWordTheRowsShare()
    {
        const QStringList internet{QStringLiteral("Internet")};
        StubAppModel model;
        model.setApps({
            {QStringLiteral("Updater"), {}, {}, {}, {}, QStringLiteral("u"), {}, QStringLiteral("An interactive updater"), {}},
            {QStringLiteral("Designer"), {}, {}, {}, QStringLiteral("Interface Designer"), QStringLiteral("d"), {QStringLiteral("interface")}, {}, {}},
            {QStringLiteral("Falkon"), {}, {}, internet, {}, QStringLiteral("f"), {}, {}, {}},
            {QStringLiteral("KMail"), {}, {}, internet, {}, QStringLiteral("k"), {}, {}, {}},
            {QStringLiteral("Ecosia"), {}, {}, {}, {}, QStringLiteral("e"), {}, QStringLiteral("Access the Internet"), {}},
            {QStringLiteral("Steam"), {}, {}, internet, {}, QStringLiteral("s"), {}, {}, {}},
            {QStringLiteral("Brave"), {}, {}, internet, {}, QStringLiteral("b"), {}, {}, {}},
        });
        QCOMPARE(AppSearch::completion(model, QStringLiteral("inter"), 25), QStringLiteral("Internet"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("inter"), 3), QStringLiteral("interactive"));
    }

    void rowIndexFollowsTheModel()
    {
        StubAppModel model;
        model.setApps({
            {QStringLiteral("A"), {}, {}, {}, {}, QStringLiteral("a.desktop"), {}, {}, {}},
            {QStringLiteral("B"), {}, {}, {}, {}, QStringLiteral("b.desktop"), {}, {}, {}},
        });
        AppRowIndex index;
        QCOMPARE(index.rowOf(QStringLiteral("a.desktop")), -1);
        index.setModel(&model);
        QCOMPARE(index.rowOf(QStringLiteral("b.desktop")), 1);
        QCOMPARE(index.rowOf(QStringLiteral("c.desktop")), -1);
        QVERIFY(index.haystack(0).startsWith(QLatin1String("a\n")));

        model.setApps({{QStringLiteral("C"), {}, {}, {}, {}, QStringLiteral("c.desktop"), {}, {}, {}}});
        QCOMPARE(index.rowOf(QStringLiteral("b.desktop")), 1);
        index.invalidate();
        QCOMPARE(index.rowOf(QStringLiteral("b.desktop")), -1);
        QCOMPARE(index.rowOf(QStringLiteral("c.desktop")), 0);
        QVERIFY(index.haystack(0).startsWith(QLatin1String("c\n")));
    }
};

QTEST_GUILESS_MAIN(TestAppSearch)

#include "test_appsearch.moc"
