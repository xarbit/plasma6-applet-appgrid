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
    // Browser", "visualstudio" "Visual Studio Code" - ranked as keywords:
    // the join drops a word gap, so no better.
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
        QCOMPARE(AppSearch::relevance(falkon, query("webbrowser")), SearchRanking::TierKeyword);
        QVERIFY(query("visualstudio").matches(AppSearch::haystack(code)));
        QCOMPARE(AppSearch::relevance(code, query("visualstudio")), SearchRanking::TierKeyword);
        // And the completion offers them run together, from where the
        // typing crosses a word's end; not inside the first word.
        QCOMPARE(AppSearch::completion(model, QStringLiteral("webbro"), 25), QStringLiteral("WebBrowser"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("visuals"), 25), QStringLiteral("VisualStudio"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("we"), 25), QStringLiteral("Web"));
    }

    // A word cut short in front is no match: "printer" is not "Internet",
    // nor "update" "Date". (Review 2026-12-27 of the synonyms.)
    void aWordCutShortIsNoMatch()
    {
        StubAppModel model;
        model.setApps({{QStringLiteral("Falkon"), {}, {}, {QStringLiteral("Internet")}, QStringLiteral("Web Browser"), QStringLiteral("f"), {}, {}, {}}});
        QVERIFY(!AppSearch::Query::of(QStringLiteral("printer")).matches(AppSearch::haystack(model.index(0, 0))));
        QCOMPARE(AppSearch::relevance(model.index(0, 0), AppSearch::Query::of(QStringLiteral("printer"))), SearchRanking::TierNoMatch);
    }

    // A plural is no name prefix: "files" finds "File Shredder" by its
    // singular, ranked no better than a generic name.
    void aRunTogetherHitIsNoBetterThanAKeyword()
    {
        StubAppModel model;
        model.setApps({{QStringLiteral("File Shredder"), {}, {}, {}, {}, QStringLiteral("r"), {}, {}, {}}});
        QCOMPARE(AppSearch::relevance(model.index(0, 0), AppSearch::Query::of(QStringLiteral("files"))), SearchRanking::TierGeneric);
    }

    // A space after the last word says it is whole: "file " is "File
    // Manager", and "Filelight", only starting with it, ranks mid-word.
    void aSpaceAfterTheWordMeansTheWholeWord()
    {
        StubAppModel model;
        model.setApps({
            {QStringLiteral("Filelight"), {}, {}, {}, QStringLiteral("Disk Usage Statistics"), QStringLiteral("f"), {}, {}, {}},
            {QStringLiteral("Dolphin"), {}, {}, {}, QStringLiteral("File Manager"), QStringLiteral("d"), {}, {}, {}},
            {QStringLiteral("Kate"), {}, {}, {}, QStringLiteral("Text Editor"), QStringLiteral("k"), {}, {}, {}},
            {QStringLiteral("KFind"), {}, {}, {}, QStringLiteral("Find Files/Folders"), QStringLiteral("kf"), {}, {}, {}},
        });
        const auto tier = [&](int row, const char *text) {
            return AppSearch::relevance(model.index(row, 0), AppSearch::Query::of(QString::fromLatin1(text)));
        };
        QCOMPARE(tier(0, "file"), SearchRanking::TierNamePrefix);
        QCOMPARE(tier(0, "file "), SearchRanking::TierNameMidword);
        QCOMPARE(tier(1, "file "), SearchRanking::TierGeneric);
        QCOMPARE(tier(2, "kate "), SearchRanking::TierNamePrefix);
        QCOMPARE(tier(3, "files "), SearchRanking::TierGeneric);
    }

    // The whole word is found as written, without hyphens and run together,
    // in a script without spaces too; a borrowed part of a word is no whole
    // word either.
    void aSpaceAfterTheWordFindsEveryFormOfIt()
    {
        StubAppModel model;
        StubApp borrower{QStringLiteral("Packer"), {}, {}, {}, {}, QStringLiteral("p"), {}, {}, {}};
        borrower.relatedTerms = {QStringLiteral("filesystem")};
        model.setApps({
            {QStringLiteral("Thunderbird"), {}, {}, {}, QStringLiteral("E-Mail-Programm"), QStringLiteral("t"), {}, {}, {}},
            {QStringLiteral("Falkon"), {}, {}, {}, QStringLiteral("Web Browser"), QStringLiteral("f"), {}, {}, {}},
            {QStringLiteral("网易云音乐"), {}, {}, {}, {}, QStringLiteral("n"), {}, {}, {}},
            borrower,
        });
        const auto tier = [&](int row, const QString &text) {
            return AppSearch::relevance(model.index(row, 0), AppSearch::Query::of(text));
        };
        QVERIFY(tier(0, QStringLiteral("e-mail ")) < SearchRanking::TierNameMidword);
        QVERIFY(tier(0, QStringLiteral("mail ")) < SearchRanking::TierNameMidword);
        QVERIFY(tier(1, QStringLiteral("webbrowser ")) < SearchRanking::TierNameMidword);
        QCOMPARE(tier(2, QStringLiteral("音乐 ")), SearchRanking::TierNameWordBoundary);
        QCOMPARE(tier(3, QStringLiteral("file ")), SearchRanking::TierNameMidword);
    }

    // A kind's word mid-word ranks mid-word, as the filter shows it.
    void aKindWordMidWordRanksMidWord()
    {
        StubAppModel model;
        StubApp ghostty{QStringLiteral("Ghostty"), {}, {}, {}, {}, QStringLiteral("g"), {}, {}, {}};
        ghostty.kindTerms = {QStringLiteral("Terminal Emulator")};
        model.setApps({ghostty});
        const auto ulator = AppSearch::Query::of(QStringLiteral("ulator"));
        QVERIFY(ulator.matches(AppSearch::haystack(model.index(0, 0))));
        QCOMPARE(AppSearch::relevance(model.index(0, 0), ulator), SearchRanking::TierNameMidword);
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
        // Typed on to the space, the top row's own words come first ("Web
        // pages", Writer leads); into the second word only the term fits.
        QCOMPARE(AppSearch::completion(model, QStringLiteral("web "), 2), QStringLiteral("Web pages"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("web br"), 2), QStringLiteral("Web Browser"));
        QVERIFY(AppSearch::completion(model, QStringLiteral("web browser"), 2).isEmpty());
        QVERIFY(AppSearch::completion(model, QStringLiteral("web  "), 2).isEmpty());
        QVERIFY(AppSearch::completion(model, QStringLiteral("web"), 1).isEmpty());
    }

    // The top row's word first - what Enter starts: "te" is Ghostty's
    // "Terminal" when Ghostty leads, not the "Text" of the editors below.
    void completionFollowsTheTopRow()
    {
        StubAppModel model;
        StubApp ghostty{QStringLiteral("Ghostty"), {}, {}, {}, {}, QStringLiteral("g"), {}, QStringLiteral("A terminal emulator"), {}};
        model.setApps({
            ghostty,
            {QStringLiteral("Zed"), {}, {}, {}, QStringLiteral("Text Editor"), QStringLiteral("z"), {}, {}, {}},
            {QStringLiteral("Kate"), {}, {}, {}, QStringLiteral("Text Editor"), QStringLiteral("k"), {}, {}, {}},
            {QStringLiteral("KWrite"), {}, {}, {}, QStringLiteral("Text Editor"), QStringLiteral("w"), {}, {}, {}},
        });
        QCOMPARE(AppSearch::completion(model, QStringLiteral("te"), 25), QStringLiteral("terminal"));
    }

    // A top row with nothing of its own to offer - found by a word it only
    // borrows - leaves it to the rows together: the word most of them share,
    // wherever a search finds it, a better row counting more.
    void completionFallsBackToTheWordTheRowsShare()
    {
        const QStringList internet{QStringLiteral("Internet")};
        StubAppModel model;
        StubApp borrower{QStringLiteral("Zed"), {}, {}, {}, {}, QStringLiteral("z"), {}, {}, {}};
        borrower.relatedTerms = {QStringLiteral("interstellar")};
        model.setApps({
            borrower,
            {QStringLiteral("Updater"), {}, {}, {}, {}, QStringLiteral("u"), {}, QStringLiteral("An interactive updater"), {}},
            {QStringLiteral("Falkon"), {}, {}, internet, {}, QStringLiteral("f"), {}, {}, {}},
            {QStringLiteral("KMail"), {}, {}, internet, {}, QStringLiteral("k"), {}, {}, {}},
            {QStringLiteral("Ecosia"), {}, {}, {}, {}, QStringLiteral("e"), {}, QStringLiteral("Access the Internet"), {}},
            {QStringLiteral("Steam"), {}, {}, internet, {}, QStringLiteral("s"), {}, {}, {}},
        });
        QCOMPARE(AppSearch::completion(model, QStringLiteral("inter"), 25), QStringLiteral("Internet"));
        QCOMPARE(AppSearch::completion(model, QStringLiteral("inter"), 2), QStringLiteral("interactive"));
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
