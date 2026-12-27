#include "editor.h"
#include "mdcodec.h"
#include "textops.h"
#include "spell.h"
#include "syntax.h"
#include "codeedit.h"

#include <QTemporaryDir>
#include <QFile>
#include <QSignalSpy>
#include <QTextLayout>
#include <QTextDocumentFragment>

#include <QTest>
#include <QRandomGenerator>
#include <QScrollBar>
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QTextBlock>
#include <QAbstractTextDocumentLayout>
#include <QTextTable>
#include <QTextList>
#include <QPlainTextDocumentLayout>
#include <QElapsedTimer>
#include <typeinfo>
#include <QTextTable>
#include <QFile>

using namespace Qt::StringLiterals;

class TestInkling : public QObject
{
    Q_OBJECT

    md::Style style;
    EditorConfig cfg;

    QTextDocument *newDoc(const QString &md = {})
    {
        auto *d = new QTextDocument(this);
        d->setDocumentMargin(20);
        md::load(d, md, style);
        return d;
    }
    RichEditor *newEditor(QTextDocument *d)
    {
        auto *e = new RichEditor(d);
        e->applyConfig(cfg);
        e->resize(500, 400);
        e->show();
        e->setFocus();
        return e;
    }
    static void type(QWidget *w, const QString &s) { QTest::keyClicks(w, s); }
    static void key(QWidget *w, Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) { QTest::keyClick(w, k, m); }

private Q_SLOTS:
    void initTestCase()
    {
        style.monoFamilies = {QStringLiteral("monospace")};
        cfg.style = style;
        cfg.font = QFont(QStringLiteral("Sans"), 11);
    }

    void pastingAListOnAListItem_data()
    {
        QTest::addColumn<QString>("doc");
        QTest::addColumn<bool>("atStart");
        QTest::addColumn<QString>("mime");
        QTest::addColumn<QString>("clip");
        QTest::addColumn<QString>("result");
        QTest::newRow("from Inkling") << "- uno\n- " << false << "text/markdown" << "- a\n- b" << "- uno\n- a\n- b";
        QTest::newRow("plain text") << "- uno\n- " << false << "text/plain" << "- a\n- b" << "- uno\n- a\n- b";
        QTest::newRow("blank line first") << "- uno\n- " << false << "text/plain" << "\n- a\n- b\n" << "- uno\n- a\n- b";
        QTest::newRow("numbered on a bullet") << "- uno\n- " << false << "text/plain" << "1. a\n2. b" << "- uno\n1. a\n2. b";
        QTest::newRow("web list") << "- uno\n- " << false << "text/html" << "<ul><li>a</li><li>b</li></ul>" << "- uno\n- a\n- b";
        QTest::newRow("after an item's text") << "- uno\n- dos" << false << "text/markdown" << "- a\n- b" << "- uno\n- dosa\n- b";
        QTest::newRow("inside a sentence") << "hola mundo" << true << "text/plain" << "- a" << "\\- ahola mundo";
        QTest::newRow("no markdown") << "hola" << false << "text/plain" << "5 * 3 = 15" << "hola5 * 3 = 15";
    }

    void pastingAListOnAListItem()
    {
        QFETCH(QString, doc);
        QFETCH(bool, atStart);
        QFETCH(QString, mime);
        QFETCH(QString, clip);
        QFETCH(QString, result);
        auto *d = newDoc(doc);
        auto *e = newEditor(d);
        QTextCursor c(d->lastBlock());
        if (!atStart)
            c.movePosition(QTextCursor::EndOfBlock);
        e->setTextCursor(c);
        auto *m = new QMimeData;
        if (mime == u"text/html") {
            m->setHtml(clip);
        } else {
            m->setText(clip);
            if (mime == u"text/markdown")
                m->setData(mime, clip.toUtf8());
        }
        QGuiApplication::clipboard()->setMimeData(m);
        e->paste();
        QCOMPARE(md::save(d), result);
        if (!atStart && doc.endsWith(u' ')) // the caret ends after what was pasted
            QCOMPARE(e->textCursor().position(), d->characterCount() - 1);
        delete e;
    }

    void tablesRoundTrip_data()
    {
        QTest::addColumn<QString>("source");
        QTest::addColumn<QString>("expected");
        QTest::newRow("padded") << QStringLiteral("| a | b |\n|---|---|\n| 1 | 2 |")
                                << QStringLiteral("| a   | b   |\n| --- | --- |\n| 1   | 2   |");
        QTest::newRow("alignment") << QStringLiteral("| x | y | z |\n|:--|:-:|--:|\n| 1 | 2 | 3 |")
                                   << QStringLiteral("| x   | y   | z   |\n| :-- | :-: | --: |\n| 1   | 2   | 3   |");
        QTest::newRow("escaped pipe") << QStringLiteral("| a \\| b | c |\n| --- | --- |\n| 1 | 2 |")
                                      << QStringLiteral("| a \\| b | c   |\n| ------ | --- |\n| 1      | 2   |");
        QTest::newRow("between text") << QStringLiteral("hola\n\n| a |\n| --- |\n| 1 |\n\nadios")
                                      << QStringLiteral("hola\n\n| a   |\n| --- |\n| 1   |\n\nadios");
    }

    void tablesRoundTrip()
    {
        QFETCH(QString, source);
        QFETCH(QString, expected);
        auto *d = newDoc(source);
        QVERIFY(md::tableAt(d->findBlockByNumber(1)) || md::tableAt(d->findBlockByNumber(3)));
        QCOMPARE(md::save(d), expected);
        QCOMPARE(md::save(newDoc(expected)), expected);
    }

    void tableKeys()
    {
        auto *d = newDoc(QStringLiteral("| a | b |\n|---|---|\n| 1 | 2 |"));
        auto *e = newEditor(d);
        e->setTextCursor(md::tableAt(d->findBlockByNumber(1))->cellAt(0, 0).lastCursorPosition());
        for (int i = 0; i < 4; ++i)
            key(e, Qt::Key_Tab); // the last Tab adds a row
        QTextTable *t = e->textCursor().currentTable();
        QVERIFY(t);
        QCOMPARE(t->rows(), 3);
        QCOMPARE(t->cellAt(e->textCursor()).row(), 2);
        type(e, QStringLiteral("x"));
        key(e, Qt::Key_Return);
        type(e, QStringLiteral("- y")); // no list inside a cell
        QCOMPARE(md::save(d), QStringLiteral("| a   | b   |\n| --- | --- |\n| 1   | 2   |\n| x   |     |\n| - y |     |"));
        key(e, Qt::Key_Return, Qt::ControlModifier);
        type(e, QStringLiteral("fuera"));
        QVERIFY(!e->textCursor().currentTable());
        QVERIFY(md::save(d).endsWith(QStringLiteral("|\nfuera")) || md::save(d).endsWith(QStringLiteral("|\n\nfuera")));
        delete e;
    }

    void typingARowMakesATable()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("| a | b |"));
        key(e, Qt::Key_Return);
        QVERIFY(e->textCursor().currentTable());
        type(e, QStringLiteral("z"));
        QCOMPARE(md::save(d), QStringLiteral("| a   | b   |\n| --- | --- |\n| z   |     |"));
        e->undo();
        e->undo();
        QCOMPARE(md::save(d), QStringLiteral("| a | b |"));
        delete e;
    }

    void tableCommands()
    {
        auto *d = newDoc(QStringLiteral("hola"));
        auto *e = newEditor(d);
        QTextCursor c(d);
        c.movePosition(QTextCursor::End);
        e->setTextCursor(c);
        e->insertTable();
        type(e, QStringLiteral("h"));
        QCOMPARE(md::save(d), QStringLiteral("hola\n| h   |     |     |\n| --- | --- | --- |\n|     |     |     |"));
        delete e;

        d = newDoc(QStringLiteral("a\n\nb"));
        e = newEditor(d);
        e->setTextCursor(QTextCursor(d->findBlockByNumber(1)));
        e->insertTable(2, 2);
        QCOMPARE(md::tableAt(d->findBlockByNumber(1))->columns(), 2);
        e->tableInsertColumn(true);
        e->tableAlignColumn(3);
        e->tableInsertRow(true);
        QCOMPARE(md::save(d), QStringLiteral("a\n|     |     |     |\n| --- | --: | --- |\n|     |     |     |\n|     |     |     |\n\nb"));
        e->setTextCursor(md::tableAt(d->findBlockByNumber(1))->cellAt(0, 0).firstCursorPosition());
        e->tableRemoveRow(); // the next row becomes the header and keeps the alignment
        QTextCursor tc = e->textCursor();
        QVERIFY(tc.currentTable() && tc.currentTable()->cellAt(tc).isValid());
        e->tableRemoveColumn();
        QCOMPARE(md::save(d), QStringLiteral("a\n|     |     |\n| --: | --- |\n|     |     |\n\nb"));
        e->tableRemove();
        QCOMPARE(md::save(d), QStringLiteral("a\nb"));
        delete e;
    }

    void roundTrip_data()
    {
        QTest::addColumn<QString>("text");
        QTest::newRow("mixed") << QStringLiteral(
            "# Título\nTexto **negrita** y *cursiva* y ~~tachado~~ y `code`.\n- uno\n- dos\n  - anidado\n"
            "1. a\n2. b\n- [ ] tarea\n- [x] hecha\n> cita\n---\n```cpp\nint x;\n\n```\nfin [link](http://a.com) http://b.com");
        QTest::newRow("escapes") << QStringLiteral("\\# no heading\n\\- no list\n1\\. no ol\na\\*b");
        QTest::newRow("nested emphasis") << QStringLiteral("***bold italic*** **a *b* c**");
        QTest::newRow("empty") << QString();
        QTest::newRow("trailing newline") << QStringLiteral("linea\n");
        QTest::newRow("ordered start") << QStringLiteral("3. tres\n4. cuatro");
        QTest::newRow("deep list") << QStringLiteral("- a\n  - b\n    - c\n- d");
        QTest::newRow("mixed nesting") << QStringLiteral("1. a\n   - b\n2. c");
        QTest::newRow("quote list") << QStringLiteral("> - a\n> - b");
        QTest::newRow("snake") << QStringLiteral("2 * 3 snake_case_name");
        QTest::newRow("code with fence") << QStringLiteral("````\n```\n````");
        QTest::newRow("image") << QStringLiteral("Un ![gato gris](img/gato.png) aquí");
        QTest::newRow("two images") << QStringLiteral("![a](x.png)![a](x.png)");
        QTest::newRow("bold image") << QStringLiteral("**![a](x.png) y texto**");
        QTest::newRow("image path with spaces") << QStringLiteral("![](<mis fotos/a b.png>)");
        QTest::newRow("image alt brackets") << QStringLiteral("![a \\[1\\]](x.png)");
        QTest::newRow("titled image") << QStringLiteral("![a](x.png \"Un título\")");
        QTest::newRow("titled link") << QStringLiteral("[a](http://x.org \"t\") y más");
        QTest::newRow("not an image") << QStringLiteral("di!\\[no](x)");
        QTest::newRow("bang before link") << QStringLiteral("hey\\![link](http://a.com)");
        QTest::newRow("image in table") << QStringLiteral("| ![a](x.png) | b                         |\n| ----------- | ------------------------- |\n| c           | ![d](https://e.org/f.svg) |");
        QTest::newRow("headings") << QStringLiteral("## Dos\n###### Seis");
        QTest::newRow("bold in heading") << QStringLiteral("## Uno **dos** tres");
        QTest::newRow("bold in header cell") << QStringLiteral("| **a** b | c   |\n| ------- | --- |\n| d       | e   |");
        QTest::newRow("link with emphasis") << QStringLiteral("[**neg** y normal](https://x.org/a_b)");
        QTest::newRow("image source with <>") << QStringLiteral("a ![](<x\\<1\\>.png>) b");
        QTest::newRow("backslash in source") << QStringLiteral("![](C:\\fotos\\a\\\\_b.png)");
        QTest::newRow("delimiter row as text") << QStringLiteral("- uno\n  | a | b |\n\\| --- | :-: |");
    }
    void roundTrip()
    {
        QFETCH(QString, text);
        QTextDocument d;
        md::load(&d, text, style);
        QCOMPARE(md::save(&d), text);
    }

    void imagesAreObjects()
    {
        QTextDocument d;
        md::load(&d, u"a ![gato](img/g.png) b\n[![x](y.png)](http://l.org)", style);
        const QTextBlock b = d.firstBlock();
        QCOMPARE(b.text(), QStringLiteral("a \uFFFC b"));
        QTextCursor c(&d);
        c.setPosition(3);
        QVERIFY(c.charFormat().isImageFormat());
        QCOMPARE(c.charFormat().toImageFormat().name(), QStringLiteral("img/g.png"));
        // An image inside link text stays text: a link has one address.
        QVERIFY(!b.next().text().contains(QChar::ObjectReplacementCharacter));
        QVERIFY(b.next().text().startsWith(u"![x]"));

        // Deleting it removes the Markdown too.
        c.setPosition(2);
        c.setPosition(3, QTextCursor::KeepAnchor);
        c.removeSelectedText();
        QVERIFY(md::save(&d).startsWith(u"a  b\n"));
    }

    void html()
    {
        const QString md = QStringLiteral(
            "# Título <x>\nTexto **negrita** y [enlace](http://a.org?a=1&b=2) ![gato](g.png)\n\n"
            "- uno\n  1. dos\n- [x] hecha\n> cita\n```cpp\nint a < b;\n```\n---\n"
            "| a | b |\n| :-: | --: |\n| 1 | 2 |");
        const QString html = md::toHtml(md::parse(md), [](const QString &src) { return QStringLiteral("data:") + src; });
        QCOMPARE(html, QStringLiteral(
            "<h1>Título &lt;x&gt;</h1>\n"
            "<p>Texto <strong>negrita</strong> y <a href=\"http://a.org?a=1&amp;b=2\">enlace</a> <img src=\"data:g.png\" alt=\"gato\"></p>\n"
            "<p class=\"empty\"></p>\n"
            "<ul><li>uno<ol><li>dos</li></ol>\n</li>\n<li class=\"task\"><input type=\"checkbox\" disabled checked> hecha</li></ul>\n"
            "<blockquote>\n<p>cita</p>\n</blockquote>\n"
            "<pre><code class=\"language-cpp\">int a &lt; b;</code></pre>\n<hr>\n"
            "<table>\n<thead><tr><th style=\"text-align:center\">a</th><th style=\"text-align:right\">b</th></tr></thead>\n<tbody>\n"
            "<tr><td style=\"text-align:center\">1</td><td style=\"text-align:right\">2</td></tr>\n</tbody></table>\n"));
    }

    void typingAfterVerbatimTextIsEscaped()
    {
        auto *d = newDoc(QStringLiteral("[a](http://x.org \"t\")"));
        auto *e = newEditor(d);
        QTextCursor c(d);
        c.movePosition(QTextCursor::End);
        e->setTextCursor(c);
        QVERIFY(!e->currentCharFormat().hasProperty(md::RawProp));
        type(e, QStringLiteral(" [b]"));
        QCOMPARE(md::save(d), QStringLiteral("[a](http://x.org \"t\") \\[b]"));
        delete e;
    }

    // Loading and saving again gives the same file and the same text.
    bool stableRoundTrip(const QString &text)
    {
        QTextDocument a;
        md::load(&a, text, style);
        const QString s1 = md::save(&a);
        QTextDocument b;
        md::load(&b, s1, style);
        const QString s2 = md::save(&b);
        if (s1 == s2 && a.toPlainText() == b.toPlainText())
            return true;
        qWarning().noquote() << "input:" << text.toUtf8().toPercentEncoding(" *_[]()!<>#-|`~\\") << "\nfirst: " << s1
                             << "\nsecond:" << s2 << "\nplain1:" << a.toPlainText() << "\nplain2:" << b.toPlainText();
        return false;
    }

    // Cases the fuzzer below once found, shrunk to their core.
    void trickyInputsAreStable_data()
    {
        QTest::addColumn<QString>("text");
        const char16_t *cases[] = {
            u"*  [mail@z.es\"t\"\n    | a | b |\n| --- | :-: |\n\t<|>) ",
            u"# ![](```<> )```cpp",
            u"\\www.y.com(\\---",
            u"\u00a0---| ",
            u"\t-\n\t#",
            u"a||\n-|-\n\\|",
            u"![[www.]](\U0001F600)",
            u"a\r ",
            u" *\n>   (",
            u"   -\n    #",
            u">```||\n-|-",
            u"    -\n\t >",
            u"~~~ ~`",
            u"# [[] ](~)",
            u"\u00a0\t",
            u"   -\n \t!",
            u" ```\n    >",
            u"a||\n-|-\n\t# http://|",
            u"|\n* |",
            u"[|![](]( )",
            u"![](<\t>)",
            u"www.`",
            u"#  \ta\t",
            u"-|-\u2029\\-|-\r-|-",
            u"-\u2029\ta||\n-|-\n-|-",
        };
        for (const char16_t *c : cases)
            QTest::newRow(QString::fromUtf16(c).toUtf8().constData()) << QString::fromUtf16(c);
    }
    void trickyInputsAreStable()
    {
        QFETCH(QString, text);
        QVERIFY(stableRoundTrip(text));
    }

    // Random Markdown-ish text: loading and saving must never crash, and the
    // second save must equal the first (nothing drifts or gets lost).
    void fuzzRoundTripIsStable()
    {
        static const QStringList pieces = {
            QStringLiteral("hola"), QStringLiteral(" "), QStringLiteral("  "), QStringLiteral("\n"), QStringLiteral("\n\n"),
            QStringLiteral("*"), QStringLiteral("**"), QStringLiteral("_"), QStringLiteral("__"), QStringLiteral("~~"), QStringLiteral("~"),
            QStringLiteral("`"), QStringLiteral("``"), QStringLiteral("```"), QStringLiteral("```cpp\n"), QStringLiteral("\\"),
            QStringLiteral("["), QStringLiteral("]"), QStringLiteral("("), QStringLiteral(")"), QStringLiteral("!["), QStringLiteral("]("),
            QStringLiteral("<"), QStringLiteral(">"), QStringLiteral("> "), QStringLiteral("# "), QStringLiteral("### "),
            QStringLiteral("- "), QStringLiteral("* "), QStringLiteral("1. "), QStringLiteral("- [ ] "), QStringLiteral("- [x] "),
            QStringLiteral("    "), QStringLiteral("\t"), QStringLiteral("---"), QStringLiteral("***"), QStringLiteral("|"),
            QStringLiteral("| a | b |\n| --- | :-: |\n"), QStringLiteral("https://x.org/a_b"), QStringLiteral("www.y.com"),
            QStringLiteral("mail@z.es"), QStringLiteral("\""), QStringLiteral("é"), QStringLiteral("😀"), QStringLiteral("\r\n"),
            QStringLiteral("\u00a0"), QStringLiteral("&amp;"), QStringLiteral("x.png"), QStringLiteral("\"t\""),
            QStringLiteral("~~~"), QStringLiteral("\r"), QStringLiteral(":"), QStringLiteral("-|-"), QStringLiteral("\u2029"),
            QStringLiteral("$"), QStringLiteral("$$"), QStringLiteral("$x$"), QStringLiteral("$$\n"), QStringLiteral("[["),
            QStringLiteral("]]"), QStringLiteral("[^1]"), QStringLiteral("[^"), QStringLiteral("---\n"), QStringLiteral("..."),
        };
        // INKLING_FUZZ=<iterations>[,<seed>] runs a longer search.
        const QStringList fuzz = qEnvironmentVariable("INKLING_FUZZ").split(u',');
        const int iterations = fuzz.value(0).toInt() > 0 ? fuzz.value(0).toInt() : 4000;
        QRandomGenerator rng(fuzz.size() > 1 ? fuzz[1].toUInt() : 20261118u);
        for (int iter = 0; iter < iterations; ++iter) {
            QString text;
            const int n = int(rng.bounded(1, 40));
            for (int k = 0; k < n; ++k)
                text += pieces[int(rng.bounded(pieces.size()))];
            if (!stableRoundTrip(text))
                QFAIL("round trip is not stable");
        }
    }

    void plainTextIsLiteral()
    {
        QTextDocument d;
        md::load(&d, u"2 * 3 * 4", style);
        QCOMPARE(d.toPlainText(), QStringLiteral("2 * 3 * 4"));
    }

    void typedHeading()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("## Hola"));
        QCOMPARE(d->firstBlock().blockFormat().headingLevel(), 2);
        QCOMPARE(d->firstBlock().text(), QStringLiteral("Hola"));
        key(e, Qt::Key_Return);
        type(e, QStringLiteral("x"));
        QCOMPARE(d->lastBlock().blockFormat().headingLevel(), 0);
        QCOMPARE(md::save(d), QStringLiteral("## Hola\nx"));
        delete e;
    }

    void typedListAndExit()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("- a"));
        key(e, Qt::Key_Return);
        type(e, QStringLiteral("b"));
        key(e, Qt::Key_Return);
        key(e, Qt::Key_Return); // empty item leaves the list
        type(e, QStringLiteral("c"));
        QCOMPARE(md::save(d), QStringLiteral("- a\n- b\nc"));
        delete e;
    }

    void undoRevertsAutoFormat()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("- "));
        QVERIFY(d->firstBlock().textList());
        e->undo();
        QVERIFY(!d->firstBlock().textList());
        QCOMPARE(d->toPlainText(), QStringLiteral("- "));
        delete e;
    }

    void undoIsPerWord()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("hola mundo bonito"));
        e->undo();
        QCOMPARE(d->toPlainText(), QStringLiteral("hola mundo"));
        e->undo();
        QCOMPARE(d->toPlainText(), QStringLiteral("hola"));
        delete e;
    }

    void inlineBold()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("a **neg** b *it* `c` ~~s~~ fin"));
        QCOMPARE(md::save(d), QStringLiteral("a **neg** b *it* `c` ~~s~~ fin"));
        QCOMPARE(d->toPlainText(), QStringLiteral("a neg b it c s fin"));
        delete e;
    }

    void typedLink()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("ver [sitio](https://x.org) y https://y.org ok"));
        QCOMPARE(d->toPlainText(), QStringLiteral("ver sitio y https://y.org ok"));
        QCOMPARE(md::save(d), QStringLiteral("ver [sitio](https://x.org) y https://y.org ok"));
        delete e;
    }

    void taskList()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("[ ] comprar"));
        key(e, Qt::Key_Return);
        type(e, QStringLiteral("pan"));
        QCOMPARE(md::save(d), QStringLiteral("- [ ] comprar\n- [ ] pan"));
        delete e;
    }

    void checkboxClickTogglesOnce()
    {
        auto *d = newDoc(QStringLiteral("- [ ] tarea"));
        auto *e = newEditor(d);
        QTest::qWait(20);
        const QRect r = e->QTextEdit::cursorRect(QTextCursor(d->firstBlock()));
        QTest::mouseClick(e->viewport(), Qt::LeftButton, {}, QPoint(r.left() - r.height() / 2 - 4, r.center().y()));
        QCOMPARE(md::save(d), QStringLiteral("- [x] tarea"));
        delete e;
    }

    void tabNestsList()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("- a"));
        key(e, Qt::Key_Return);
        key(e, Qt::Key_Tab);
        type(e, QStringLiteral("b"));
        key(e, Qt::Key_Return);
        key(e, Qt::Key_Backtab);
        type(e, QStringLiteral("c"));
        QCOMPARE(md::save(d), QStringLiteral("- a\n  - b\n- c"));
        delete e;
    }

    void backspaceRemovesBullet()
    {
        auto *d = newDoc(QStringLiteral("- a"));
        auto *e = newEditor(d);
        QTextCursor c(d->firstBlock());
        e->setTextCursor(c);
        key(e, Qt::Key_Backspace);
        QCOMPARE(md::save(d), QStringLiteral("a"));
        delete e;
    }

    void orderedContinues()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("1. uno"));
        key(e, Qt::Key_Return);
        type(e, QStringLiteral("dos"));
        QCOMPARE(md::save(d), QStringLiteral("1. uno\n2. dos"));
        delete e;
    }

    void moveLinesKeepsFormat()
    {
        auto *d = newDoc(QStringLiteral("# T\n**a**\n- b"));
        QTextCursor c(d->findBlockByNumber(1));
        ops::moveLines(c, true, true, style);
        QCOMPARE(md::save(d), QStringLiteral("**a**\n# T\n- b"));
        ops::moveLines(c, false, true, style);
        ops::moveLines(c, false, true, style);
        QCOMPARE(md::save(d), QStringLiteral("# T\n- b\n**a**"));
    }

    void sortAndDuplicate()
    {
        auto *d = newDoc(QStringLiteral("c\na\nb"));
        QTextCursor c(d);
        ops::sortLines(c, ops::SortMode::Ascending, true, style);
        QCOMPARE(md::save(d), QStringLiteral("a\nb\nc"));
        QTextCursor c2(d->firstBlock());
        ops::duplicateLines(c2, true, style);
        QCOMPARE(md::save(d), QStringLiteral("a\na\nb\nc"));
        ops::deleteLines(c2, true, style);
        QCOMPARE(md::save(d), QStringLiteral("a\nb\nc"));
    }

    // Notes from Obsidian, Hugo, Jekyll, Zettlr or Pandoc come back byte for
    // byte: front matter, footnotes, wiki links, embeds and math.
    void otherAppsMarkdownSurvives()
    {
        const QString note = QStringLiteral(
            "---\ntitle: Mi nota\ntags: [a, b]\naliases:\n  - \"x_y\"\n---\n\n# Hola\n\n"
            "Texto[^1] con **[[Otra nota|alias]]**, ![[foto.png]] y $E=mc^2$ o $\\{x\\}_1$.\n\n"
            "[^1]: Una nota al pie con [[enlace]].\n\n"
            "$$\n\\frac{a_1}{b_2} \\{ x \\}\n$$\n\n```mermaid\ngraph TD; A-->B\n```\n\nCuesta $5.");
        auto *d = newDoc(note);
        QCOMPARE(md::save(d), note);
        // The front matter is a block of its own, as YAML, not two rules.
        const QTextBlockFormat fm = d->firstBlock().blockFormat();
        QVERIFY(fm.boolProperty(md::CodeBlockProp));
        QCOMPARE(fm.stringProperty(md::CodeLangProp), QStringLiteral("yaml"));
        QCOMPARE(d->firstBlock().text(), QStringLiteral("title: Mi nota"));
        // ...and it is not part of an exported page.
        const QString html = md::toHtml(md::parse(note));
        QVERIFY(!html.contains(u"title: Mi nota"));
        QVERIFY(html.contains(u"[[Otra nota|alias]]"));

        // A rule drawn at the very top is not mistaken for front matter
        // once saved.
        md::Block rule;
        rule.kind = md::Block::Rule;
        md::Block text;
        text.runs = {{QStringLiteral("texto")}};
        const QString saved0 = md::serialize({rule, text, rule});
        QCOMPARE(saved0, QStringLiteral("***\ntexto\n---"));
        QCOMPARE(md::parse(saved0).first().kind, md::Block::Rule);
        // Typed by hand, they are written as they are too.
        auto *t = newDoc();
        QTextCursor c(t);
        c.insertText(QStringLiteral("ver [[nota]] y $a_b$ y [^2]"));
        QCOMPARE(md::save(t), QStringLiteral("ver [[nota]] y $a_b$ y [^2]"));
        // Loose dollars never pair up into math.
        auto *m = newDoc();
        QTextCursor c2(m);
        c2.insertText(QStringLiteral("de $5 a $10"));
        const QString saved = md::save(m);
        QCOMPARE(md::parse(saved).first().runs.size(), 1);
        QCOMPARE(md::parse(saved).first().plainText(), QStringLiteral("de $5 a $10"));
    }

    // Sorting follows the language: in Spanish "ñ" is a letter after "n" (the
    // AppImage carries collation data only for Inkling's own languages), and
    // numbers go by value.
    void rightToLeftQuotes()
    {
        QTextDocument *d = newDoc(QStringLiteral("> مرحبا بالعالم\n\n> English"));
        const QTextBlock ar = d->firstBlock();
        QCOMPARE(ar.blockFormat().rightMargin(), 18.0);
        QCOMPARE(ar.blockFormat().leftMargin(), 0.0);
        QVERIFY(ops::quoteFromRight(ar));
        QVERIFY(!ops::quoteFromRight(d->lastBlock()));
        QCOMPARE(md::save(d), QStringLiteral("> مرحبا بالعالم\n\n> English"));
        // Typing Arabic into an empty quote moves its margin over.
        QTextDocument *d2 = newDoc(QStringLiteral("> x"));
        RichEditor *e = newEditor(d2);
        e->moveCursor(QTextCursor::End);
        key(e, Qt::Key_Backspace);
        for (const QChar ch : QStringLiteral("שלום")) { // keyClicks only knows Latin letters
            QKeyEvent press(QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, QString(ch));
            QCoreApplication::sendEvent(e, &press);
        }
        QVERIFY(ops::quoteFromRight(d2->firstBlock()));
        QCOMPARE(md::save(d2), QStringLiteral("> שלום"));
        delete e;
    }

    void focusWritingDimsTheRest()
    {
        QTextDocument *d = newDoc(QStringLiteral("Primera frase. Segunda frase. Tercera.\n\nOtro párrafo."));
        EditorConfig c = cfg;
        c.text = Qt::black;
        c.focusDim = 1;
        auto *e = new RichEditor(d);
        e->applyConfig(c);
        QTextCursor at(d);
        at.setPosition(20); // inside "Segunda frase."
        e->setTextCursor(at);
        auto dimmed = [e] {
            QStringList out;
            for (const QTextEdit::ExtraSelection &s : e->extraSelections())
                if (s.format.hasProperty(QTextFormat::ForegroundBrush))
                    out << s.cursor.selectedText();
            return out;
        };
        QCOMPARE(dimmed(), QStringList({QStringLiteral("Primera frase. "), QStringLiteral("Tercera.\u2029\u2029Otro párrafo.")}));
        c.focusDim = 2;
        e->applyConfig(c);
        QCOMPARE(dimmed(), QStringList({QStringLiteral("\u2029\u2029Otro párrafo.")}));
        c.focusDim = 0;
        e->applyConfig(c);
        QVERIFY(dimmed().isEmpty());

        // Typewriter scrolling: even the last line comes to the middle.
        QString many;
        for (int i = 0; i < 200; ++i)
            many += QStringLiteral("línea %1\n\n").arg(i);
        QTextDocument *d2 = newDoc(many);
        RichEditor *t = newEditor(d2);
        c.typewriter = true;
        t->applyConfig(c);
        t->moveCursor(QTextCursor::End);
        QTRY_VERIFY(qAbs(t->cursorRect().center().y() - t->viewport()->height() / 2) < 20);
        t->moveCursor(QTextCursor::Start);
        QTRY_COMPARE(t->verticalScrollBar()->value(), 0);
        delete t;
        delete e;
    }

    void diffFindsTheChangedLines()
    {
        using ops::DiffLine;
        auto show = [](const QList<DiffLine> &d) {
            QString out;
            for (const DiffLine &l : d)
                out += (l.kind == DiffLine::Same ? u' ' : l.kind == DiffLine::Added ? u'+' : u'-') + l.text + u'|';
            return out;
        };
        const QStringList a = QStringLiteral("uno dos tres cuatro cinco").split(u' ');
        const QStringList b = QStringLiteral("uno tres TRES cuatro seis cinco").split(u' ');
        QCOMPARE(show(ops::diffLines(a, b)), QStringLiteral(" uno|-dos| tres|+TRES| cuatro|+seis| cinco|"));
        QCOMPARE(show(ops::diffLines(QStringList(), QStringList{QStringLiteral("a")})), QStringLiteral("+a|"));
        QCOMPARE(show(ops::diffLines(QStringList{QStringLiteral("a")}, QStringList())), QStringLiteral("-a|"));
        QCOMPARE(show(ops::diffLines(a, a)).count(u'+') + show(ops::diffLines(a, a)).count(u'-'), 0);
        // Random edits: the result always rebuilds both sides.
        QRandomGenerator rng(7);
        for (int round = 0; round < 300; ++round) {
            QStringList x, y;
            for (int i = rng.bounded(40); i > 0; --i)
                x << QString::number(rng.bounded(6));
            for (const QString &l : std::as_const(x))
                if (rng.bounded(4))
                    y << (rng.bounded(5) ? l : QString::number(rng.bounded(6)));
            for (int i = rng.bounded(4); i > 0; --i)
                y.insert(rng.bounded(y.size() + 1), QString::number(rng.bounded(6)));
            QStringList rx, ry;
            for (const DiffLine &l : ops::diffLines(x, y)) {
                if (l.kind != DiffLine::Added)
                    rx << l.text;
                if (l.kind != DiffLine::Removed)
                    ry << l.text;
            }
            QCOMPARE(rx, x);
            QCOMPARE(ry, y);
        }
        // Huge rewrites stop searching and still come back whole.
        QStringList big, other;
        for (int i = 0; i < 20000; ++i) {
            big << QString::number(i);
            other << QString::number(i * 7 + 1);
        }
        QElapsedTimer t;
        t.start();
        const QList<DiffLine> d = ops::diffLines(big, other);
        QVERIFY(t.elapsed() < 3000);
        QCOMPARE(d.size(), 40000 - std::count_if(d.cbegin(), d.cend(), [](const DiffLine &l) { return l.kind == DiffLine::Same; }));
    }

    void sortFollowsTheLanguage()
    {
        const QLocale before;
        QLocale::setDefault(QLocale(QLocale::Spanish, QLocale::Spain));
        auto *d = newDoc(QStringLiteral("oso\nñandú\nnube\nÁrbol\nitem 10\nitem 2"));
        QTextCursor c(d);
        ops::sortLines(c, ops::SortMode::Ascending, false, style);
        QCOMPARE(d->toPlainText(), QStringLiteral("Árbol\nitem 2\nitem 10\nnube\nñandú\noso"));
        QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));
        auto *g = newDoc(QStringLiteral("Zebra\nÄpfel\nBirne\nApfel"));
        QTextCursor c2(g);
        ops::sortLines(c2, ops::SortMode::Ascending, false, style);
        QCOMPARE(g->toPlainText(), QStringLiteral("Apfel\nÄpfel\nBirne\nZebra"));
        QLocale::setDefault(before);
    }

    void fenceAndRule()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("```js"));
        key(e, Qt::Key_Return);
        type(e, QStringLiteral("x = 1"));
        key(e, Qt::Key_Return);
        key(e, Qt::Key_Return); // empty last line leaves the block
        type(e, QStringLiteral("---"));
        key(e, Qt::Key_Return);
        type(e, QStringLiteral("fin"));
        QCOMPARE(md::save(d), QStringLiteral("```js\nx = 1\n```\n---\nfin"));
        delete e;
    }

    void pasteHtmlIsSanitized()
    {
        QTextDocument tmp;
        tmp.setHtml(QStringLiteral("<h1 style='color:red'>Hi</h1><p><span style='font-size:30pt'><b>bold</b> text</span></p><ul><li>x</li></ul>"));
        QCOMPARE(md::serialize(md::extract(&tmp)), QStringLiteral("# Hi\n**bold** text\n- x"));
    }

    void plainListContinuation()
    {
        auto *d = new QTextDocument(this);
        d->setDocumentLayout(new QPlainTextDocumentLayout(d));
        auto *e = new PlainEditor(d);
        e->applyConfig(cfg);
        e->show();
        type(e, QStringLiteral("- a"));
        key(e, Qt::Key_Return);
        type(e, QStringLiteral("b"));
        key(e, Qt::Key_Return);
        key(e, Qt::Key_Return);
        type(e, QStringLiteral("9. x"));
        key(e, Qt::Key_Return);
        QCOMPARE(d->toPlainText(), QStringLiteral("- a\n- b\n9. x\n10. "));
        delete e;
    }

    void spellHighlighting()
    {
        if (!SpellChecker::compiledIn())
            QSKIP("built without Hunspell");
        QTemporaryDir dir;
        QFile aff(dir.filePath(QStringLiteral("xx_TEST.aff")));
        QVERIFY(aff.open(QIODevice::WriteOnly));
        aff.write("SET UTF-8\n");
        aff.close();
        QFile dic(dir.filePath(QStringLiteral("xx_TEST.dic")));
        QVERIFY(dic.open(QIODevice::WriteOnly));
        dic.write("3\nhola\nmundo\ncasa\n");
        dic.close();
        SpellChecker *sc = SpellChecker::instance();
        sc->setExtraSearchPath(dir.path());
        QVERIFY(sc->availableLanguages().contains(QStringLiteral("xx_TEST")));
        QSignalSpy ready(sc, &SpellChecker::dictionariesChanged);
        sc->setLanguages({QStringLiteral("xx_TEST")});
        QTRY_VERIFY(sc->isReady());
        QVERIFY(sc->check(QStringLiteral("hola")));
        QVERIFY(!sc->check(QStringLiteral("holq")));
        QVERIFY(sc->suggest(QStringLiteral("holq")).contains(QStringLiteral("hola")));

        auto *d = newDoc(QStringLiteral("hola mundoo `codee` https://x.org $mathh$ [[wikii]]"));
        EditorConfig c = cfg;
        c.spellcheck = true;
        auto *e = new RichEditor(d);
        e->applyConfig(c);
        e->show();
        QTest::qWait(20);
        QList<QTextLayout::FormatRange> fr = d->firstBlock().layout()->formats();
        QCOMPARE(fr.size(), 1); // only "mundoo": code, URLs, math and wiki links are skipped
        QCOMPARE(fr.first().start, 5);
        QCOMPARE(fr.first().length, 6);
        // Highlighting must not count as an edit.
        QVERIFY(!d->isModified());

        // The theme's inks colour code, links and math, and a misspelled word
        // keeps its underline under them.
        c.syntax.link = QColor(0x11, 0x22, 0x33);
        c.syntax.code = QColor(0x44, 0x55, 0x66);
        c.syntax.math = QColor(0x77, 0x88, 0x99);
        e->applyConfig(c);
        QTest::qWait(20);
        fr = d->firstBlock().layout()->formats();
        const QString text = d->firstBlock().text();
        auto inkAt = [&](const QString &word) {
            const int at = text.indexOf(word);
            for (const QTextLayout::FormatRange &r : std::as_const(fr))
                if (r.start <= at && at < r.start + r.length && r.format.hasProperty(QTextFormat::ForegroundBrush))
                    return r.format.foreground().color();
            return QColor();
        };
        QCOMPARE(inkAt(QStringLiteral("codee")), c.syntax.code);
        QCOMPARE(inkAt(QStringLiteral("mathh")), c.syntax.math);
        QCOMPARE(inkAt(QStringLiteral("wikii")), c.syntax.link);
        QVERIFY(!d->isModified());
        delete e;
    }

    void newTableHasRoom()
    {
        // An empty table from the format bar is wide enough to click into.
        auto *d = newDoc();
        auto *e = newEditor(d);
        e->resize(900, 400);
        QTest::qWait(20);
        e->insertTable(2, 3);
        QTextTable *t = e->textCursor().currentTable();
        QVERIFY(t);
        const QRectF r = d->documentLayout()->frameBoundingRect(t);
        QVERIFY2(r.width() > 0.4 * e->viewport()->width(), qPrintable(QString::number(r.width())));
        type(e, QStringLiteral("a"));
        QVERIFY2(md::save(d).contains(QStringLiteral("| a ")), qPrintable(md::save(d)));
        delete e;
    }

    void centeredColumnFollowsWidth()
    {
        auto *d = newDoc(QStringLiteral("texto"));
        EditorConfig c = cfg;
        c.maxWidth = 600;
        // Inside another widget: a window cannot be wider than the screen allows.
        QWidget host;
        host.resize(800, 400);
        auto *e = new RichEditor(d, &host);
        e->applyConfig(c);
        e->resize(800, 400);
        host.show();
        QTest::qWait(20);
        const int small = e->viewport()->width();
        e->resize(1600, 400);
        QTest::qWait(20);
        QCOMPARE(e->width(), 1600);
        // Wider window: wider column (side margins capped at 20%), still centred.
        QVERIFY(e->viewport()->width() > small);
        QVERIFY(qAbs(e->viewport()->x() - (1600 - e->viewport()->width()) / 2) < 20);
        delete e;
    }

    void shiftAndCtrlEnterInLists()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("- a"));
        key(e, Qt::Key_Return, Qt::ShiftModifier);
        type(e, QStringLiteral("b"));
        key(e, Qt::Key_Return, Qt::ControlModifier);
        type(e, QStringLiteral("c"));
        QCOMPARE(md::save(d), QStringLiteral("- a\n- b\nc"));
        delete e;
    }

    void dashesMakeARuleAndBackspaceUndoesIt()
    {
        auto *d = newDoc();
        auto *e = newEditor(d);
        type(e, QStringLiteral("----"));
        QVERIFY(ops::isRule(d->firstBlock()));
        type(e, QStringLiteral("x"));
        QCOMPARE(md::save(d), QStringLiteral("---\nx"));
        key(e, Qt::Key_Left);
        key(e, Qt::Key_Backspace);
        QCOMPARE(d->toPlainText(), QStringLiteral("---x"));
        QVERIFY(!ops::isRule(d->firstBlock()));
        delete e;
    }

    void deleteAllClearsFormatting()
    {
        auto *d = newDoc(QStringLiteral("- a\n  - b\n    - c"));
        auto *e = newEditor(d);
        e->selectAll();
        key(e, Qt::Key_Backspace);
        QCOMPARE(d->blockCount(), 1);
        QVERIFY(!d->firstBlock().textList());
        type(e, QStringLiteral("x"));
        QCOMPARE(md::save(d), QStringLiteral("x"));
        delete e;
    }

    void placeholderOnlyOnPlainLine()
    {
        auto *d = newDoc();
        EditorConfig c = cfg;
        c.placeholder = QStringLiteral("hint");
        auto *e = new RichEditor(d);
        e->applyConfig(c);
        QCOMPARE(e->placeholderText(), QStringLiteral("hint"));
        type(e, QStringLiteral("# "));
        QVERIFY(e->placeholderText().isEmpty());
        delete e;
    }

    void syntaxLanguages()
    {
        QCOMPARE(syntax::languageName(syntax::findLanguage(u"cs")), QStringLiteral("C#"));
        QCOMPARE(syntax::languageName(syntax::findLanguage(u"PY")), QStringLiteral("Python"));
        QCOMPARE(syntax::languageName(syntax::findLanguage(u"{.js}")), QStringLiteral("JavaScript"));
        QCOMPARE(syntax::languageName(syntax::findLanguage(u"python title=a.py")), QStringLiteral("Python"));
        QCOMPARE(syntax::findLanguage(u"klingon"), -1);
        QCOMPARE(syntax::displayName(u"klingon"), QStringLiteral("klingon"));
        QVERIFY(syntax::languageCount() >= 25);
    }

    void syntaxSpans()
    {
        auto spans = [](const char *lang, const QString &line, int state = 0, int *next = nullptr) {
            QList<syntax::Span> sp;
            const int r = syntax::highlightLine(syntax::findLanguage(QString::fromLatin1(lang)), line, state, &sp);
            if (next)
                *next = r;
            QHash<QString, int> m;
            for (const syntax::Span &x : sp)
                m.insert(line.mid(x.start, x.length), x.kind);
            return m;
        };
        const auto cs = spans("csharp", QStringLiteral("int x = 255; // byte"));
        QCOMPARE(cs.value(QStringLiteral("int")), int(syntax::Type));
        QCOMPARE(cs.value(QStringLiteral("255")), int(syntax::Number));
        QCOMPARE(cs.value(QStringLiteral("=")), int(syntax::Operator));
        QCOMPARE(cs.value(QStringLiteral("// byte")), int(syntax::Comment));

        const auto py = spans("python", QStringLiteral("def greet(name): return f\"hi {name}\""));
        QCOMPARE(py.value(QStringLiteral("def")), int(syntax::Keyword));
        QCOMPARE(py.value(QStringLiteral("greet")), int(syntax::Function));
        QCOMPARE(py.value(QStringLiteral("f\"hi {name}\"")), int(syntax::String));

        int st = 0;
        spans("javascript", QStringLiteral("const s = `multi"), 0, &st);
        QVERIFY(st != 0);
        const auto js = spans("javascript", QStringLiteral("line` + 1"), st, &st);
        QCOMPARE(js.value(QStringLiteral("line`")), int(syntax::String));
        QCOMPARE(st, 0);

        spans("cpp", QStringLiteral("/* open"), 0, &st);
        QCOMPARE(spans("cpp", QStringLiteral("still */ int"), st, &st).value(QStringLiteral("still */")), int(syntax::Comment));

        const auto html = spans("html", QStringLiteral("<a href=\"x\">t</a>"));
        QCOMPARE(html.value(QStringLiteral("a")), int(syntax::Tag));
        QCOMPARE(html.value(QStringLiteral("href")), int(syntax::Attribute));
        QCOMPARE(html.value(QStringLiteral("\"x\"")), int(syntax::String));

        const auto json = spans("json", QStringLiteral("{\"k\": 1, \"v\": true}"));
        QCOMPARE(json.value(QStringLiteral("\"k\"")), int(syntax::Attribute));
        QCOMPARE(json.value(QStringLiteral("1")), int(syntax::Number));
        QCOMPARE(json.value(QStringLiteral("true")), int(syntax::Constant));

        const auto css = spans("css", QStringLiteral("  color: #fff;"), 1 << 4);
        QCOMPARE(css.value(QStringLiteral("color")), int(syntax::Attribute));
        QCOMPARE(css.value(QStringLiteral("#fff")), int(syntax::Number));

        const auto yaml = spans("yaml", QStringLiteral("name: Inkling # app"));
        QCOMPARE(yaml.value(QStringLiteral("name")), int(syntax::Attribute));
        QCOMPARE(yaml.value(QStringLiteral("# app")), int(syntax::Comment));
    }

    void codeBlockLanguage()
    {
        auto *d = newDoc(QStringLiteral("```python\ndef f():\n    return 1\n```"));
        auto *h = new Highlighter(d);
        const syntax::Palette pal = syntax::palette(true);
        h->setOptions(false, pal);
        const QTextBlock b = d->findBlockByNumber(1);
        bool keyword = false;
        for (const QTextLayout::FormatRange &r : b.layout()->formats())
            keyword |= b.text().mid(r.start, r.length) == u"return" && r.format.foreground().color() == pal.colors[syntax::Keyword];
        QVERIFY(keyword); // the second line knows the language of the first

        ops::setCodeLanguage(d->firstBlock(), QStringLiteral("rust"));
        QCOMPARE(md::save(d), QStringLiteral("```rust\ndef f():\n    return 1\n```"));
        d->undo();
        QCOMPARE(md::save(d), QStringLiteral("```python\ndef f():\n    return 1\n```"));
        ops::setCodeLanguage(d->firstBlock(), QString());
        QCOMPARE(md::save(d), QStringLiteral("```\ndef f():\n    return 1\n```"));
        delete h;
    }

    void inlineCodeHasNoSquareBackground()
    {
        auto *d = newDoc(QStringLiteral("a `b` c"));
        QTextCursor c(d);
        c.setPosition(3);
        QVERIFY(c.charFormat().boolProperty(md::InlineCodeProp));
        QVERIFY(!c.charFormat().hasProperty(QTextFormat::BackgroundBrush));
    }

    void joiningAnEmptyListItemKeepsTheList()
    {
        auto *d = newDoc(QStringLiteral("- a\n- \nb"));
        auto *e = newEditor(d);
        e->setTextCursor(QTextCursor(d->findBlockByNumber(2)));
        key(e, Qt::Key_Backspace);
        QCOMPARE(md::save(d), QStringLiteral("- a\n- b"));
        QVERIFY(e->textCursor().block().textList());
        QCOMPARE(e->textCursor().positionInBlock(), 0);
        delete e;

        d = newDoc(QStringLiteral("- \nb")); // a list with one empty item
        e = newEditor(d);
        QTextCursor c(d->firstBlock());
        e->setTextCursor(c);
        key(e, Qt::Key_Delete);
        QCOMPARE(md::save(d), QStringLiteral("- b"));
        delete e;

        d = newDoc(QStringLiteral("> cita\n> \n"));
        e = newEditor(d);
        e->setTextCursor(QTextCursor(d->lastBlock()));
        key(e, Qt::Key_Backspace);
        QCOMPARE(ops::quoteLevel(e->textCursor().block()), 1);
        delete e;
    }

    void backspaceOnTheEmptyFirstLinePullsTheNextUp()
    {
        auto *d = newDoc(QStringLiteral("\n\n\n# Hola\ntexto"));
        auto *e = newEditor(d);
        e->setTextCursor(QTextCursor(d));
        for (int i = 0; i < 3; ++i)
            key(e, Qt::Key_Backspace);
        QCOMPARE(md::save(d), QStringLiteral("# Hola\ntexto"));
        key(e, Qt::Key_Backspace); // a heading at the top turns into a paragraph
        key(e, Qt::Key_Backspace); // and then nothing more happens
        QCOMPARE(md::save(d), QStringLiteral("Hola\ntexto"));
        delete e;

        auto *pd = new QTextDocument(this);
        pd->setDocumentLayout(new QPlainTextDocumentLayout(pd));
        pd->setPlainText(QStringLiteral("\n\nHola"));
        auto *pe = new PlainEditor(pd);
        pe->show();
        pe->setTextCursor(QTextCursor(pd));
        key(pe, Qt::Key_Backspace);
        key(pe, Qt::Key_Backspace);
        key(pe, Qt::Key_Backspace);
        QCOMPARE(pd->toPlainText(), QStringLiteral("Hola"));
        delete pe;
    }

    void arrowsAtTheEdgesJumpToTheEnds()
    {
        auto *d = newDoc(QStringLiteral("primera linea\nsegunda\nultima linea"));
        auto *e = newEditor(d);
        QTextCursor c(d);
        c.setPosition(5);
        e->setTextCursor(c);
        key(e, Qt::Key_Up);
        QCOMPARE(e->textCursor().position(), 0);
        c.setPosition(d->lastBlock().position() + 3);
        e->setTextCursor(c);
        key(e, Qt::Key_Down, Qt::ShiftModifier);
        QCOMPARE(e->textCursor().position(), d->characterCount() - 1);
        QCOMPARE(e->textCursor().anchor(), d->lastBlock().position() + 3);
        c.setPosition(d->findBlockByNumber(1).position() + 2);
        e->setTextCursor(c);
        key(e, Qt::Key_Up); // a normal move in the middle
        QCOMPARE(e->textCursor().block().blockNumber(), 0);
        delete e;
    }

    void wrapWidthFollowsMarginsWhileHidden()
    {
        auto *d = newDoc(QStringLiteral("palabra ").repeated(300));
        EditorConfig c = cfg;
        c.maxWidth = 600;
        auto *e = new RichEditor(d);
        e->applyConfig(c);
        e->resize(1400, 500); // margins change before the first show
        e->show();
        QTest::qWait(20);
        QCOMPARE(qRound(d->pageSize().width()), e->viewport()->width());
        delete e;
    }

    void copyPasteAddsNoLines()
    {
        struct Case { const char *doc; int from, to, at; const char *expect; };
        const Case cases[] = {
            {"hola mundo\notra linea", 0, 4, 15, "hola mundo\notrahola linea"},
            {"hola mundo\notra linea", 0, 10, 22, "hola mundo\notra lineahola mundo"},
            {"hola **mundo**\nfin", 5, 10, 14, "hola **mundo**\nfin**mundo**"},
            {"# Titulo\nfin", 2, 6, 10, "# Titulo\nfintulo"},
            {"```\ncodigo\n```\nfin", 0, 3, 10, "```\ncodigo\n```\nfincod"},
        };
        for (const Case &k : cases) {
            auto *d = newDoc(QString::fromUtf8(k.doc));
            auto *e = newEditor(d);
            QTextCursor c(d);
            c.setPosition(k.from);
            c.setPosition(k.to, QTextCursor::KeepAnchor);
            e->setTextCursor(c);
            e->copy();
            c.setPosition(qMin(k.at, d->characterCount() - 1));
            e->setTextCursor(c);
            e->paste();
            QCOMPARE(md::save(d), QString::fromUtf8(k.expect));
            delete e;
        }
    }

    void pasteDropsStrayLineBreaks()
    {
        auto pasteAt = [this](const QString &doc, int at, QMimeData *m) {
            auto *d = newDoc(doc);
            auto *e = newEditor(d);
            QTextCursor c(d);
            c.setPosition(at);
            e->setTextCursor(c);
            QGuiApplication::clipboard()->setMimeData(m);
            e->paste();
            const QString out = md::save(d);
            delete e;
            return out;
        };
        auto html = [](const char *h) {
            auto *m = new QMimeData;
            m->setHtml(QString::fromUtf8(h));
            m->setText(QStringLiteral("hola"));
            return m;
        };
        auto mdata = [](const char *t) {
            auto *m = new QMimeData;
            m->setText(QString::fromUtf8(t));
            m->setData(QStringLiteral("text/markdown"), t);
            return m;
        };
        auto plain = [](const char *t) {
            auto *m = new QMimeData;
            m->setText(QString::fromUtf8(t));
            return m;
        };
        // A copied line with its break: mid-line and on an empty line it stays inline...
        QCOMPARE(pasteAt(QStringLiteral("otra linea"), 4, mdata("hola mundo\n")), QStringLiteral("otrahola mundo linea"));
        QCOMPARE(pasteAt(QStringLiteral("a\n\nb"), 2, mdata("hola\n")), QStringLiteral("a\nhola\nb"));
        // ...and at the start of a line it is a whole line above.
        QCOMPARE(pasteAt(QStringLiteral("otra linea"), 0, mdata("hola\n")), QStringLiteral("hola\notra linea"));
        QCOMPARE(pasteAt(QStringLiteral("otra linea"), 4, plain("hola\n")), QStringLiteral("otrahola linea"));
        // Web pages wrapping the text in <br>s.
        QCOMPARE(pasteAt(QStringLiteral("otra linea"), 4, html("<br>hola<br>")), QStringLiteral("otrahola linea"));
        QCOMPARE(pasteAt(QStringLiteral("otra linea"), 4, html("<p>uno</p><p>dos</p>")), QStringLiteral("otrauno\ndos linea"));
    }

    void tripleClickSelectsOnlyTheLine()
    {
        auto *d = newDoc(QStringLiteral("hola mundo\notra linea"));
        auto *e = newEditor(d);
        const QPoint p = e->QTextEdit::cursorRect(QTextCursor(d)).center() + QPoint(20, 0);
        QTest::mouseDClick(e->viewport(), Qt::LeftButton, Qt::NoModifier, p);
        QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::NoModifier, p);
        QCOMPARE(e->textCursor().selectedText(), QStringLiteral("hola mundo"));
        QCOMPARE(e->textCursor().block().blockNumber(), 0); // the caret stays on the line
        delete e;
    }

    void rightClickAndMarginWheel()
    {
        auto *d = newDoc(QStringLiteral("linea\n").repeated(200));
        EditorConfig c = cfg;
        c.maxWidth = 300;
        auto *e = new RichEditor(d);
        e->applyConfig(c);
        e->resize(900, 300);
        e->show();
        QTest::qWait(20);
        QVERIFY(e->viewport()->x() > 50); // there are side margins
        // A right press the viewport ignores used to bounce back and forth until the stack overflowed.
        QMouseEvent press(QEvent::MouseButtonPress, QPointF(e->viewport()->width() / 2, 20), e->viewport()->mapToGlobal(QPointF(10, 20)),
                          Qt::RightButton, Qt::RightButton, Qt::NoModifier);
        QCoreApplication::sendEvent(e->viewport(), &press);
        QMouseEvent marginPress(QEvent::MouseButtonPress, QPointF(10, 20), e->mapToGlobal(QPointF(10, 20)),
                                Qt::RightButton, Qt::RightButton, Qt::NoModifier);
        QCoreApplication::sendEvent(e, &marginPress);
        // The wheel over a margin scrolls the text.
        QWheelEvent wheel(QPointF(10, 100), e->mapToGlobal(QPointF(10, 100)), QPoint(), QPoint(0, -120), Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(e, &wheel);
        QVERIFY(e->verticalScrollBar()->value() > 0);
        delete e;
    }

    void caseChange()
    {
        auto *d = newDoc(QStringLiteral("hola **mundo** feliz"));
        QTextCursor c(d);
        c.select(QTextCursor::Document);
        ops::changeCase(c, ops::CaseMode::Title);
        QCOMPARE(md::save(d), QStringLiteral("Hola **Mundo** Feliz"));
    }

    // --- code ---------------------------------------------------------------

    // Every language: any text from any state gives spans inside the line and
    // the same answer twice, and a very long line does not hang it.
    void codeScannersNeverBreak()
    {
        QRandomGenerator r(11);
        const QString letters = QStringLiteral("abxEOFR019 \t\"\"''``(){}[]<>/\\*#$%&|;:,.=+-_!?@~^\u00e9");
        const QStringList pieces = QStringLiteral("<<EOF <<< /* */ \"\"\" ''' <script> </script> <style> {% %} <?php ?> ${ #{ --[[ ]] =begin =end <!-- --> {- -} R\"x( qw( ~r/ `${ r#\" \\( {{ }} $$ \\[ | <a (* *) #| |# %[")
                                       .split(u' ');
        QVERIFY(syntax::languageCount() > 150);
        for (int l = 0; l < syntax::languageCount(); ++l) {
            int state = syntax::startState(l);
            for (int n = 0; n < 400; ++n) {
                QString s;
                for (int k = r.bounded(9); k > 0; --k) {
                    if (r.bounded(3) == 0)
                        s += pieces[r.bounded(int(pieces.size()))];
                    else
                        for (int j = r.bounded(6); j >= 0; --j)
                            s += letters[r.bounded(int(letters.size()))];
                }
                if (n % 40 == 0)
                    state = int(r.bounded(65536));
                QList<syntax::Span> a, b;
                const int next = syntax::highlightLine(l, s, state, &a);
                QCOMPARE(syntax::highlightLine(l, s, state, &b), next);
                QVERIFY(next >= 0 && next <= 0xffff);
                for (const syntax::Span &x : std::as_const(a))
                    QVERIFY2(x.start >= 0 && x.length > 0 && x.start + x.length <= s.size() && x.kind < syntax::KindCount, qPrintable(syntax::languageId(l) + s));
                state = next;
                syntax::languageAt(l, state);
            }
        }
    }

    void codeLanguageOfAFile_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("head");
        QTest::addColumn<QString>("id");
        auto row = [](const char *name, const char *head, const char *id) { QTest::newRow(name + QByteArray(" ") + id) << QString::fromUtf8(name) << QString::fromUtf8(head) << QString::fromUtf8(id); };
        row("a.py", "", "python");
        row("A.CPP", "", "cpp");
        row("a.h", "int a(void);", "c");
        row("a.h", "namespace x {", "cpp");
        row("a.tsx", "", "typescript");
        row("a.json", "", "json");
        row("Dockerfile", "", "dockerfile");
        row("Makefile", "", "makefile");
        row("CMakeLists.txt", "", "cmake");
        row(".bashrc", "", "bash");
        row("a.m", "#import <X.h>", "objective-c");
        row("a.m", "x = 1;", "matlab");
        row("a.pl", "use strict;", "perl");
        row("guion", "#!/usr/bin/env python3\n", "python");
        row("guion", "#!/bin/sh\n", "bash");
        row("a.desktop", "", "ini");
        row("a.yml", "", "yaml");
        // Notes are never code, whatever they say.
        row("nota.md", "#!/bin/sh\n", "");
        row("nota.markdown", "", "");
        row("nota.txt", "#!/bin/sh\n", "");
        row("nota", "hola", "");
        row("", "", "");
    }
    void codeLanguageOfAFile()
    {
        QFETCH(QString, name);
        QFETCH(QString, head);
        QFETCH(QString, id);
        const int lang = syntax::languageForFile(name, head);
        QCOMPARE(lang < 0 ? QString() : syntax::languageId(lang), id);
    }

    // Writing code: "|" is the caret; in the keys, \n Enter, \t Tab, \b
    // Backspace, \x01 Home, \x02 Escape, \x03 Down, \x04 comment.
    void codeTyping_data()
    {
        QTest::addColumn<QString>("lang");
        QTest::addColumn<QString>("before");
        QTest::addColumn<QString>("keys");
        QTest::addColumn<QString>("after");
        auto row = [](const char *what, const char *lang, const char *before, const char *keys, const char *after) {
            QTest::newRow(what) << QString::fromUtf8(lang) << QString::fromUtf8(before) << QString::fromUtf8(keys) << QString::fromUtf8(after);
        };
        // Enter
        row("colon", "python", "if x:|", "\ny", "if x:\n    y|");
        row("same level", "python", "    a = 1|", "\n", "    a = 1\n    |");
        row("after return", "python", "def f():\n    return 1|", "\n", "def f():\n    return 1\n|");
        row("colon in a comment", "python", "a = 1  # x:|", "\n", "a = 1  # x:\n|");
        row("else", "python", "if x:\n    y\n    |", "else:", "if x:\n    y\nelse:|");
        row("else of the inner if", "python", "for a in b:\n    if x:\n        return 1\n    |", "else:", "for a in b:\n    if x:\n        return 1\n    else:|");
        row("braces", "cpp", "int f() |", "{\n", "int f() {\n    |\n}");
        row("closing brace", "javascript", "if (x) {\n  y;\n  |", "}", "if (x) {\n  y;\n}|");
        row("brace in a string", "javascript", "a = \"{\"|", "\n", "a = \"{\"\n|");
        row("comment stars", "c", "/* uno|", "\ndos", "/* uno\n * dos|");
        row("doc comment", "java", "/**|", "\nx", "/**\n * x|\n */");
        row("ruby end", "ruby", "def f\n  x\n  |", "end\n", "def f\n  x\nend\n|");
        row("ruby inner end", "ruby", "def f\n  if x\n    y\n  end\n  |", "end\n", "def f\n  if x\n    y\n  end\nend\n|");
        row("bash", "bash", "if a; then|", "\nb\nfi\n", "if a; then\n    b\nfi\n|");
        row("lua function", "lua", "local f = function(a)|", "\n", "local f = function(a)\n    |");
        row("tags", "html", "|", "<div>\n", "<div>\n  |\n</div>");
        row("tags in JSX", "javascript", "  return |", "<b>\n", "  return <b>\n    |\n  </b>");
        row("types are not tags", "typescript", "let a: Array<number|", ">\n", "let a: Array<number>\n|");
        row("empty tags", "html", "|", "<br>", "<br>|");
        row("words split in the middle", "c", "    a; |b;", "\n", "    a; \n    |b;");
        row("empty line keeps its spaces", "c", "    |", "\n", "    \n    |");
        // Tab and Backspace
        row("tab stop", "python", "    ab|", "\t", "    ab  |");
        row("tabs of the file", "c", "if (a) {\n\tb;\n}\n|", "\t", "if (a) {\n\tb;\n}\n\t|");
        row("two spaces of the file", "python", "if a:\n  b\n|", "\t", "if a:\n  b\n  |");
        row("go uses tabs", "go", "func f() |", "{\n", "func f() {\n\t|\n}");
        row("one level back", "python", "        |", "\b", "    |");
        row("home", "python", "    abc|", "\x01x", "    x|abc");
        row("home twice", "python", "    abc|", "\x01\x01x", "x|    abc");
        // Pairs
        row("pair", "c", "f|", "(a", "f(a|)");
        row("over the closing one", "c", "f|", "(a)", "f(a)|");
        row("empty pair", "c", "f|", "(\b", "f|");
        row("quotes", "javascript", "a = |", "\"x\"", "a = \"x\"|");
        row("apostrophe", "javascript", "// don|", "'t", "// don't|");
        row("apostrophe in a string", "javascript", "a = |", "\"don't\"", "a = \"don't\"|");
        row("f-string", "python", "a = f|", "\"x", "a = f\"x|\"");
        row("triple quotes", "python", "|", "\"\"\"", "\"\"\"|");
        row("before a word", "c", "|abc", "(", "(|abc");
        row("rust lifetime", "rust", "fn f<|", "'a", "fn f<'a|");
        // Comments
        row("comment", "python", "    a|", "\x04", "    # a|");
        row("uncomment", "python", "    # a|", "\x04", "    a|");
        row("comment css", "css", "a|", "\x04", "/* a */|");
        row("uncomment html", "html", "<!-- <b> -->|", "\x04", "<b>|");
        row("json has none", "json", "[1]|", "\x04", "[1]|");
        // Suggestions
        row("suggested word", "python", "|", "ret\t", "return|");
        row("suggested name", "python", "contador = 1\n|", "cont\t", "contador = 1\ncontador|");
        row("second one", "c", "numero_uno; numero_dos;\n|", "num\x03\x03\t", "numero_uno; numero_dos;\nnumero_uno|");
        row("escape", "python", "|", "ret\x02\t", "ret |");
        row("whole word then enter", "ruby", "|", "end\n", "end\n|");
        row("not in a comment", "python", "# |", "ret\t", "# ret   |");
        row("css property", "css", "a {\n  |", "backgr\t", "a {\n  background|");
        row("html tag", "html", "|", "<butt\t", "<button|");
        // A file with no language stays as it was
        row("notes", "", "|", "f(\"", "f(\"|");
    }
    void codeTyping()
    {
        QFETCH(QString, lang);
        QFETCH(QString, before);
        QFETCH(QString, keys);
        QFETCH(QString, after);
        auto *d = new QTextDocument(this);
        d->setDocumentLayout(new QPlainTextDocumentLayout(d));
        const int at = int(before.indexOf(u'|'));
        d->setPlainText(QString(before).remove(at, 1));
        auto *e = new PlainEditor(d);
        EditorConfig c = cfg;
        c.language = lang.isEmpty() ? -1 : syntax::findLanguage(lang);
        QVERIFY(lang.isEmpty() || c.language >= 0);
        c.syntax = syntax::palette(false);
        c.bracket = Qt::yellow;
        c.smartLists = false;
        e->applyConfig(c);
        e->resize(700, 500);
        e->show();
        QTextCursor cur(d);
        cur.setPosition(at);
        e->setTextCursor(cur);
        QStringList steps{d->toPlainText()};
        for (const QChar k : std::as_const(keys)) {
            switch (k.unicode()) {
            case u'\n': key(e, Qt::Key_Return); break;
            case u'\t': key(e, Qt::Key_Tab); break;
            case u'\b': key(e, Qt::Key_Backspace); break;
            case 1: key(e, Qt::Key_Home); break;
            case 2: key(e, Qt::Key_Escape); break;
            case 3: key(e, Qt::Key_Down); break;
            case 4: e->toggleComment(); break;
            default: type(e, QString(k));
            }
        }
        QString got = d->toPlainText();
        got.insert(e->textCursor().position(), u'|');
        QCOMPARE(got, after);
        // All of it can be undone.
        while (d->isUndoAvailable())
            d->undo();
        QCOMPARE(d->toPlainText(), steps.first());
        delete e;
    }

    // The text of a JSX element is not code, also in the lines that follow.
    void codeJsxText()
    {
        const int js = syntax::findLanguage(u"jsx");
        QCOMPARE(syntax::languageId(js), QStringLiteral("javascript"));
        int state = 0;
        auto kinds = [&](const char *line) {
            QList<syntax::Span> sp;
            state = syntax::highlightLine(js, QString::fromLatin1(line), state, &sp);
            QString out(qstrlen(line), u'.');
            for (const syntax::Span &x : std::as_const(sp))
                for (int i = x.start; i < x.start + x.length; ++i)
                    out[i] = QLatin1Char(".KTSNCFMcvgaOid"[x.kind]);
            return out;
        };
        QCOMPARE(kinds("return <p>"), QStringLiteral("KKKKKK..g."));
        QCOMPARE(kinds("for Don't {a + 1} if"), QStringLiteral(".............O.N...."));
        QCOMPARE(kinds("</p>; return"), QStringLiteral("..g...KKKKKK"));
        QCOMPARE(state, 0);
        QCOMPARE(kinds("if (a < b) return"), QStringLiteral("KK....O....KKKKKK"));
    }

    void codeCommentsSeveralLines()
    {
        auto *d = new QTextDocument(this);
        d->setDocumentLayout(new QPlainTextDocumentLayout(d));
        d->setPlainText(QStringLiteral("a\n  b\n\nc\nd"));
        auto *e = new PlainEditor(d);
        EditorConfig c = cfg;
        c.language = syntax::findLanguage(u"javascript");
        e->applyConfig(c);
        QTextCursor cur(d);
        cur.setPosition(int(d->toPlainText().indexOf(u'd')), QTextCursor::KeepAnchor);
        e->setTextCursor(cur); // up to where "d" begins: not that line
        e->toggleComment();
        QCOMPARE(d->toPlainText(), QStringLiteral("// a\n//   b\n\n// c\nd"));
        e->toggleComment();
        QCOMPARE(d->toPlainText(), QStringLiteral("a\n  b\n\nc\nd"));
        d->undo();
        QCOMPARE(d->toPlainText(), QStringLiteral("// a\n//   b\n\n// c\nd"));
        delete e;
    }

    void codeColoursAndBrackets()
    {
        auto *d = new QTextDocument(this);
        d->setDocumentLayout(new QPlainTextDocumentLayout(d));
        d->setPlainText(QStringLiteral("f(\")\", /* ) */\n  [1])\n/* x\n y */ return"));
        auto *e = new PlainEditor(d);
        EditorConfig c = cfg;
        c.highlightLine = false;
        c.syntax = syntax::palette(true);
        c.language = syntax::findLanguage(u"c");
        c.bracket = Qt::yellow;
        e->applyConfig(c);
        e->show();
        const QTextBlock last = d->lastBlock();
        bool comment = false, keyword = false;
        for (const QTextLayout::FormatRange &r : last.layout()->formats()) {
            comment |= r.start == 0 && r.format.foreground().color() == c.syntax.colors[syntax::Comment];
            keyword |= last.text().mid(r.start, r.length) == u"return" && r.format.foreground().color() == c.syntax.colors[syntax::Keyword];
        }
        QVERIFY(comment && keyword);
        // The bracket at the caret goes with the real one, on the next line.
        QTextCursor cur(d);
        cur.setPosition(2);
        e->setTextCursor(cur);
        QList<int> marked;
        for (const QTextEdit::ExtraSelection &s : e->extraSelections())
            if (s.format.background().color() == QColor(Qt::yellow))
                marked << s.cursor.selectionStart();
        QCOMPARE(marked, (QList<int>{1, int(d->toPlainText().indexOf(QStringLiteral("])"))) + 1}));
        // Back to a note, nothing of that is left.
        c.language = -1;
        c.spellcheck = false;
        e->applyConfig(c);
        QVERIFY(e->extraSelections().isEmpty());
        QVERIFY(last.layout()->formats().isEmpty());
        delete e;
    }

    // A long file opens with its colours in well under a second.
    void codeLongFile()
    {
        QString text;
        for (int i = 0; i < 20000; ++i)
            text += QStringLiteral("    if (valor_%1 > 0x1F && nombre == \"hola %d\\n\") { salir(%1); } // nota\n").arg(i);
        auto *d = new QTextDocument(this);
        d->setDocumentLayout(new QPlainTextDocumentLayout(d));
        d->setPlainText(text);
        auto *e = new PlainEditor(d);
        EditorConfig c = cfg;
        c.language = syntax::findLanguage(u"cpp");
        QElapsedTimer t;
        t.start();
        e->applyConfig(c);
        const qint64 open = t.restart();
        QVERIFY(d->findBlockByNumber(19999).layout()->formats().size() > 5);
        e->resize(700, 500);
        e->show();
        QTextCursor cur(d);
        cur.setPosition(d->findBlockByNumber(10000).position());
        e->setTextCursor(cur);
        t.restart();
        type(e, QStringLiteral("valor_1"));
        const qint64 typing = t.elapsed();
        qInfo() << "1.5 MB of code: opens in" << open << "ms, 7 letters in" << typing << "ms";
        QVERIFY(open < 8000);
        QVERIFY(typing < 2000);
        delete e;
    }

    // Its colours go with the editor, and that changes the document: the signals
    // must find the whole editor, not one of which only the base is left. A
    // virtual call at that point ends the program where the compiler sees it so.
    void closingAnEditorIsQuiet_data()
    {
        QTest::addColumn<int>("kind");
        QTest::newRow("note") << 0;
        QTest::newRow("plain text") << 1;
        QTest::newRow("code") << 2;
        QTest::newRow("large code") << 3;
    }
    void closingAnEditorIsQuiet()
    {
        QFETCH(int, kind);
        QTextDocument d;
        const QString line = QStringLiteral("int uno = 1; // `dos`\n");
        if (kind)
            d.setDocumentLayout(new QPlainTextDocumentLayout(&d));
        d.setPlainText(kind == 3 ? line.repeated(3 * 1024 * 1024 / line.size()) : kind == 2 ? line : QString());
        RichEditor *rich = kind ? nullptr : new RichEditor(&d);
        PlainEditor *plain = kind ? new PlainEditor(&d) : nullptr;
        Editor *e = rich ? static_cast<Editor *>(rich) : plain;
        EditorConfig c = cfg;
        c.placeholder = QStringLiteral("Escribe");
        c.language = kind >= 2 ? syntax::findLanguage(u"cpp") : -1;
        e->applyConfig(c);
        e->widget()->resize(500, 300);
        e->widget()->show();
        QCoreApplication::processEvents();
        if (kind == 0 || kind == 2)
            QVERIFY(d.findChild<Highlighter *>());

        QTextEdit *base = rich;
        if (base)
            base->setPlaceholderText(QStringLiteral("quieto"));
        int changes = 0, halfGone = 0;
        QString shown = QStringLiteral("quieto");
        connect(&d, &QTextDocument::contentsChanged, this, [&] {
            ++changes;
            halfGone += typeid(*e) == typeid(Editor);
            if (base)
                shown = base->placeholderText();
        });
        delete e;
        QCOMPARE(halfGone, 0);
        QCOMPARE(shown, QStringLiteral("quieto")); // it did not react to its own end
        if (kind == 0 || kind == 2)
            QVERIFY(changes > 0);
        QVERIFY(!d.findChild<Highlighter *>() && !d.findChild<LargeHighlighter *>());
        QVERIFY(!d.property("largeCode").isValid());
    }

    // Only what is on screen has colours in a large file, and they are the same.
    void codeLargeFile()
    {
        const QStringList kinds = {QStringLiteral("    if (valor_%1 > 0x1F && nombre == \"hola\") { salir(%1); } // nota\n"),
                                   QStringLiteral("/* abre %1\n"), QStringLiteral("   dentro \"de\" todo %1\n"), QStringLiteral("cierra */ int x_%1 = 3;\n")};
        QString text;
        for (int i = 0; text.size() < 3 * 1024 * 1024; ++i)
            text += kinds[i % 40 < 36 ? 0 : i % 40 - 36].arg(i);
        auto *d = new QTextDocument(this);
        d->setDocumentLayout(new QPlainTextDocumentLayout(d));
        d->setPlainText(text);
        auto *e = new PlainEditor(d);
        EditorConfig c = cfg;
        const int lang = c.language = syntax::findLanguage(u"cpp");
        e->applyConfig(c);
        e->resize(700, 500);
        e->show();
        auto *large = d->findChild<LargeHighlighter *>(QString(), Qt::FindDirectChildrenOnly);
        QVERIFY(large && !d->findChild<Highlighter *>());
        auto wrong = [&]() -> int { // the first line that is not as it should
            int state = syntax::startState(lang), n = 0, coloured = 0;
            const int first = e->cursorForPosition(QPoint(0, 0)).blockNumber();
            for (QTextBlock b = d->begin(); b.isValid(); b = b.next(), ++n) {
                QList<syntax::Span> spans;
                state = syntax::highlightLine(lang, b.text(), state, &spans);
                const auto formats = b.layout()->formats();
                coloured += !formats.isEmpty();
                if (b.userState() != state)
                    return n;
                if (n < first || n > first + 15)
                    continue;
                if (formats.size() != spans.size())
                    return n;
                for (qsizetype i = 0; i < spans.size(); ++i) {
                    if (formats[i].start != spans[i].start || formats[i].length != spans[i].length
                        || formats[i].format.intProperty(syntax::KindProp) != spans[i].kind)
                        return n;
                }
            }
            return coloured < 4000 ? -1 : coloured;
        };
        QTRY_VERIFY(large->done());
        QCOMPARE(wrong(), -1);
        QScrollBar *bar = e->verticalScrollBar();
        for (const int part : {2, 1, 3}) {
            bar->setValue(bar->maximum() / part);
            QCOMPARE(wrong(), -1);
        }
        // A comment opened at the top reaches the first that closes, and back.
        QTextCursor cur(d);
        cur.insertText(QStringLiteral("/* x\n"));
        QTRY_VERIFY(large->done());
        QCOMPARE(wrong(), -1);
        bar->setValue(0);
        QCOMPARE(code::kindAt(d->findBlockByNumber(2), 6), syntax::Comment);
        d->undo();
        QTRY_VERIFY(large->done());
        QCOMPARE(wrong(), -1);
        // What reads the colours works where there are none.
        const QTextBlock far = d->findBlockByNumber(30000);
        QVERIFY(far.layout()->formats().isEmpty());
        QCOMPARE(code::kindAt(far, 5), syntax::Keyword);
        const int open = far.position() + int(far.text().indexOf(u'('));
        QCOMPARE(code::matchingBracket(d, open), far.position() + int(far.text().indexOf(u')')));
        // Small again: as any other.
        cur.select(QTextCursor::Document);
        cur.insertText(QStringLiteral("int x = 3;\n"));
        e->applyConfig(c);
        QVERIFY(d->findChild<Highlighter *>() && !d->findChild<LargeHighlighter *>());
        QCOMPARE(code::kindAt(d->begin(), 0), syntax::Type);
        delete e;
    }

    // What goes after a dot: tests/members_cases.inc
    void codeMembers_data()
    {
        static const struct { const char *lang, *text, *has, *lacks; } cases[] = {
#include "members_cases.inc"
        };
        QTest::addColumn<QString>("lang");
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("has");
        QTest::addColumn<QString>("lacks");
        int n = 0;
        for (const auto &c : cases)
            QTest::addRow("%s %d", c.lang, ++n) << QString::fromUtf8(c.lang) << QString::fromUtf8(c.text) << QString::fromUtf8(c.has) << QString::fromUtf8(c.lacks);
    }
    void codeMembers()
    {
        QFETCH(QString, lang);
        QFETCH(QString, text);
        QFETCH(QString, has);
        QFETCH(QString, lacks);
        const int at = int(text.lastIndexOf(u'|'));
        text.remove(at, 1);
        QTextDocument d;
        d.setPlainText(text);
        QTextCursor c(&d);
        c.setPosition(at);
        const int id = syntax::findLanguage(lang);
        Highlighter colours(&d);
        colours.setOptions(false, syntax::palette(false), id);
        QStringList all;
        for (const syntax::Word &w : code::suggestions(c, id, 0).words)
            all.append(w.text);
        for (const QString &w : has.split(u' ', Qt::SkipEmptyParts))
            QVERIFY2(all.contains(w), qPrintable(w + u" is not in: "_s + all.join(u' ')));
        for (const QString &w : lacks.split(u' ', Qt::SkipEmptyParts))
            QVERIFY2(!all.contains(w), qPrintable(w + u" is in: "_s + all.join(u' ')));
    }

    // The classes of the files it imports.
    void codeMembersOfOtherFiles()
    {
        QTemporaryDir dir;
        auto write = [&](const QString &name, const char *text) {
            QDir().mkpath(QFileInfo(dir.filePath(name)).absolutePath());
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(text);
        };
        write(u"modelos.py"_s, "class Coche:\n    ruedas = 4\n    def arrancar(self): pass\n\ndef crear():\n    return Coche()\n");
        write(u"lib/util.ts"_s, "export class Reloj {\n  hora = 1;\n  parar(): void {}\n}\nexport function nuevo(): Reloj { return new Reloj(); }\n");
        write(u"coche.h"_s, "#pragma once\nclass Coche {\npublic:\n    void arrancar();\n    int ruedas = 4;\n};\n");
        write(u"Rueda.java"_s, "public class Rueda {\n    int radio;\n    void girar() {}\n}\n");
        auto offered = [&](const QString &name, const QString &text) {
            QTextDocument d;
            d.setPlainText(text);
            QTextCursor c(&d);
            c.movePosition(QTextCursor::End);
            QStringList all;
            for (const syntax::Word &w : code::suggestions(c, syntax::languageForName(name), 0, dir.filePath(name)).words)
                all.append(w.text);
            return all.join(u' ');
        };
        QCOMPARE(offered(u"a.py"_s, u"from modelos import Coche\nc = Coche()\nc."_s), u"arrancar ruedas"_s);
        QCOMPARE(offered(u"a.py"_s, u"import modelos\nmodelos."_s), u"Coche crear"_s);
        QCOMPARE(offered(u"a.py"_s, u"import modelos as m\nc = m.crear()\nc."_s), u"arrancar ruedas"_s);
        QCOMPARE(offered(u"a.ts"_s, u"import { nuevo } from './lib/util';\nconst r = nuevo();\nr."_s), u"hora parar"_s);
        QCOMPARE(offered(u"a.cpp"_s, u"#include \"coche.h\"\nint main() {\n    Coche c;\n    c."_s), u"arrancar ruedas"_s);
        QVERIFY(offered(u"A.java"_s, u"class A {\n    Rueda r = new Rueda();\n    void f() {\n        r."_s).startsWith(u"girar radio"));
        // It changes: what it says now.
        write(u"modelos.py"_s, "class Coche:\n    def frenar_del_todo(self): pass\n");
        QCOMPARE(offered(u"a.py"_s, u"from modelos import Coche\nc = Coche()\nc."_s), u"frenar_del_todo"_s);
        // Also through another file, and two that import each other.
        write(u"uno.py"_s, "from dos import B\nclass A(B):\n    def a(self): pass\n");
        write(u"dos.py"_s, "from uno import A\nclass B:\n    def b(self): pass\n");
        QCOMPARE(offered(u"a.py"_s, u"from uno import A\nA()."_s), u"a b"_s);
        write(u"dos.py"_s, "from uno import A\nclass B:\n    def bastante_distinto(self): pass\n");
        QCOMPARE(offered(u"a.py"_s, u"from uno import A\nA()."_s), u"a bastante_distinto"_s);
        // Only what is asked for, and nothing without a file.
        QVERIFY(!offered(u"a.py"_s, u"c = Coche()\nc."_s).contains(u"frenar"));
    }

    // The list comes with the dot, goes on with what is written and is taken with Tab.
    void codeMembersTyping()
    {
        auto *d = new QTextDocument(this);
        d->setDocumentLayout(new QPlainTextDocumentLayout(d));
        d->setPlainText(u"nombre = 'x'\n"_s);
        auto *e = new PlainEditor(d);
        EditorConfig c = cfg;
        c.language = syntax::findLanguage(u"python");
        e->applyConfig(c);
        e->resize(700, 500);
        e->show();
        e->moveCursor(QTextCursor::End);
        type(e, u"nombre"_s);
        type(e, u"."_s);
        auto *popup = e->findChild<QListWidget *>(u"Suggest"_s);
        QVERIFY(popup && popup->isVisible());
        QCOMPARE(popup->item(0)->text(), u"capitalize"_s);
        type(e, u"upp"_s);
        QVERIFY(popup->isVisible());
        QCOMPARE(popup->item(0)->text(), u"upper"_s);
        QTest::keyClick(e, Qt::Key_Tab);
        QCOMPARE(d->toPlainText(), u"nombre = 'x'\nnombre.upper"_s);
        type(e, u"()."_s);
        QVERIFY(popup->isVisible());
        type(e, u"low"_s);
        QTest::mouseClick(popup->viewport(), Qt::LeftButton, {}, popup->visualItemRect(popup->item(0)).center());
        QVERIFY(!popup->isVisible());
        QCOMPARE(d->toPlainText(), u"nombre = 'x'\nnombre.upper().lower"_s);
        // Not after a number, in a comment nor in a text.
        for (const QString &text : {u"x = 3."_s, u"# nombre."_s, u"'nombre."_s, u"x = nombre.."_s}) {
            e->moveCursor(QTextCursor::End);
            key(e, Qt::Key_Escape);
            key(e, Qt::Key_Return);
            type(e, text);
            QVERIFY2(!popup->isVisible(), qPrintable(text));
        }
        c.suggest = false;
        e->applyConfig(c);
        key(e, Qt::Key_Return);
        type(e, u"nombre."_s);
        QVERIFY(!popup->isVisible());
        delete e;
    }

    // The help while writing code never takes away what was there, and a single
    // undo takes back each one. "|" is the caret and "«»" what is selected.
    // Keys: ^ up, v down, < Shift+Tab, @ pastes clip.
    void codeCareful_data()
    {
        QTest::addColumn<QString>("lang");
        QTest::addColumn<QString>("before");
        QTest::addColumn<QString>("keys");
        QTest::addColumn<QString>("after");
        QTest::addColumn<QString>("clip");
        auto row = [](const char *what, const char *lang, const char *before, const char *keys, const char *after, const char *clip = "") {
            QTest::newRow(what) << QString::fromUtf8(lang) << QString::fromUtf8(before) << QString::fromUtf8(keys) << QString::fromUtf8(after) << QString::fromUtf8(clip);
        };
        // The line in the middle keeps its indentation, with the caret in it.
        row("enter twice and up", "python", "def f():\n    a = 1|", "\n\n^", "def f():\n    a = 1\n    |\n    ");
        row("enter twice and up, tabs", "go", "func f() {\n\ta := 1|\n}", "\n\n^", "func f() {\n\ta := 1\n\t|\n\t\n}");
        row("enter twice after a colon", "python", "if x:|", "\n\n^", "if x:\n    |\n    ");
        row("enter twice in braces", "cpp", "int f() {|}", "\n\n^", "int f() {\n    |\n    \n}");
        row("enter three times", "python", "    a|", "\n\n\n^^", "    a\n    |\n    \n    ");
        row("enter, write above", "python", "    a|", "\n\n^b", "    a\n    b|\n    ");
        // Enter
        row("in braces", "javascript", "if (a) {\n  f({|});\n}", "\n", "if (a) {\n  f({\n    |\n  });\n}");
        row("in brackets", "python", "a = [|]", "\n", "a = [\n    |\n]");
        row("in parentheses", "python", "f(|)", "\n", "f(\n    |\n)");
        row("in braces, tabs", "c", "void f()\n{\n\tif (a) {|}\n}", "\n", "void f()\n{\n\tif (a) {\n\t\t|\n\t}\n}");
        row("at the start of a line", "python", "if a:\n|    b", "\n", "if a:\n\n|    b");
        row("before the first letter", "python", "if a:\n    |b", "\n", "if a:\n    \n    |b");
        row("inside the indentation", "python", "if a:\n  |  b", "\n", "if a:\n  \n  |  b");
        row("in the middle", "python", "    f(a, |b)", "\n", "    f(a, \n    |b)");
        row("after a colon", "python", "    if a:|", "\n", "    if a:\n        |");
        row("after a colon, tabs", "python", "if b:\n\tif a:|", "\n", "if b:\n\tif a:\n\t\t|");
        row("a colon in the middle", "python", "if a: |b", "\n", "if a: \n    |b");
        row("in a text", "python", "    a = \"\"\"uno|\"\"\"", "\n", "    a = \"\"\"uno\n    |\"\"\"");
        row("over a selection", "python", "    a«bc»|d", "\n", "    a\n    |d");
        row("over several lines", "python", "if a:\n    b«c\n    d\n  e»|f", "\n", "if a:\n    b\n    |f");
        row("over what is in braces", "c", "f() {«a;\n  b;»|}", "\n", "f() {\n  |\n}");
        row("over whole lines", "c", "{\n«    a;\n    b;»|\n}", "\n", "{\n\n|\n}");
        row("over a comment", "c", "/* uno «dos\n * tres»|", "\n", "/* uno \n * |");
        row("over a word that closes", "ruby", "def f\n  x\n  end«abc»|", "\n", "def f\n  x\nend\n|");
        // Backspace
        row("back, one level", "python", "if a:\n    if b:\n        |", "\b", "if a:\n    if b:\n    |");
        row("back, tabs", "c", "{\n\t{\n\t\t|", "\b", "{\n\t{\n\t|");
        row("back, to the stop", "python", "    a\n      |", "\b", "    a\n    |");
        row("back, before a word", "python", "    a\n        |b", "\b", "    a\n    |b");
        row("back, up to the line above", "python", "a\n|", "\b", "a|");
        row("back, after a word", "python", "    a |", "\b", "    a|");
        // Pairs
        row("closing one written", "c", "f|", "(a)", "f(a)|");
        row("closing ones written", "c", "f|", "([{}])", "f([{}])|");
        row("closing brace after enter", "c", "f() |", "{\na;\n}", "f() {\n    a;\n}|");
        row("closing brace right after enter", "javascript", "f() |", "{\n}", "f() {\n}|");
        row("closing brace, nested", "c", "|", "{\n{\n}\n}", "{\n    {\n    }\n}|");
        row("a brace that was there", "c", "{\n    |\n}", "}", "{\n}|\n}");
        row("a word that closes", "python", "if x:\n    y\n    else|", ":", "if x:\n    y\nelse:|");
        row("quote written", "python", "a = |", "'b'", "a = 'b'|");
        row("empty text", "python", "a = |", "''", "a = ''|");
        row("three quotes", "python", "a = |", "'''b'''", "a = '''b'''|");
        row("apostrophe in a comment", "python", "# |", "it's (a", "# it's (a|");
        row("apostrophe in a text", "python", "a = \"|\"", "it's (a", "a = \"it's (a|\"");
        row("apostrophe after a word", "python", "don|", "'t", "don't|");
        row("quote before a word", "python", "a = |b", "'", "a = '|b");
        row("quote after a text", "python", "a = 'b'|", "'", "a = 'b''|");
        row("around a selection", "python", "a = «bc»|", "(", "a = («bc»|)");
        // Tab
        row("tab", "python", "    |", "\t", "        |");
        row("tab in the middle", "python", "ab|c", "\t", "ab  |c");
        row("tab over a selection", "python", "a«b»|c", "\t", "a   |c");
        row("tab on a whole line", "python", "if a:\n    b\n«c»|", "\t", "if a:\n    b\n«    c»|");
        row("tab on lines", "python", "«a\n\nb»|", "\t", "«    a\n\n    b»|");
        row("tab on lines, tabs", "c", "{\n\tx\n}\n«a\nb»|", "\t", "{\n\tx\n}\n«\ta\n\tb»|");
        row("tab, the last line not reached", "python", "«a\nb\n»|c", "\t", "«    a\n    b»|\nc");
        row("back tab", "python", "    a\n        b|", "<", "    a\n    b|");
        row("back tab, less than a level", "python", "if x:\n    a\n  bc|d", "<", "if x:\n    a\nbc|d");
        row("back tab, tabs", "c", "{\n\ta|b", "<", "{\na|b");
        row("back tab on lines", "python", "«    a\n\n        b»|", "<", "«a\n\n    b»|");
        row("back tab, nothing to take", "python", "a|b", "<", "a|b");
        // Paste
        row("paste whole lines", "python", "if a:\n    |", "@", "if a:\n    b\n    if c:\n        d|", "    b\n    if c:\n        d\n");
        row("paste from the first letter", "python", "if a:\n    |", "@", "if a:\n    b\n    if c:\n        d|", "b\n    if c:\n        d");
        row("paste lines of another level", "python", "if a:\n    |", "@", "if a:\n    b\n\n    if c:\n        d|", "        b\n\n        if c:\n            d");
        row("paste lines with tabs", "c", "{\n\t|", "@", "{\n\tif (a)\n\t\tb;|", "\tif (a)\n\t\tb;\r\n");
        row("paste at the start", "python", "|", "@", "    a\n    b|", "    a\n    b");
        row("paste in a line", "python", "x = |", "@", "x =     a\n    b|", "    a\n    b");
        row("paste in a text", "python", "a = \"\"\"\n  |", "@", "a = \"\"\"\n      a\n    b|", "    a\n    b");
        // Suggestions
        row("enter picks nothing", "python", "contador = 1\n|", "cont\n", "contador = 1\ncont\n|");
        row("enter after a dot", "python", "s = ''\ns|", ".\n", "s = ''\ns.\n|");
        row("enter picks what was chosen", "python", "contador = 1\n|", "contv\n", "contador = 1\ncontador|");
        row("tab takes the first", "python", "contador = 1\n|", "cont\t", "contador = 1\ncontador|");
        // Notes and texts, as always
        row("note, enter", "", "    a|", "\n\n^", "    a\n    |\n    ");
        row("note, paste", "", "    |", "@", "        a\n    b|", "    a\n    b");
        row("note, pairs", "", "|", "({'", "({'|");
    }
    void codeCareful()
    {
        QFETCH(QString, lang);
        QFETCH(QString, before);
        QFETCH(QString, keys);
        QFETCH(QString, after);
        QFETCH(QString, clip);
        auto *d = new QTextDocument(this);
        d->setDocumentLayout(new QPlainTextDocumentLayout(d));
        int from = int(before.indexOf(u'«'));
        before.remove(u'«').remove(u'»');
        const int at = int(before.indexOf(u'|'));
        d->setPlainText(before.remove(u'|'));
        auto *e = new PlainEditor(d);
        EditorConfig c = cfg;
        c.language = lang.isEmpty() ? -1 : syntax::findLanguage(lang);
        c.useSpaces = true;
        e->applyConfig(c);
        e->resize(700, 500);
        e->show();
        QTextCursor cur(d);
        cur.setPosition(from >= 0 ? from : at);
        cur.setPosition(at, QTextCursor::KeepAnchor);
        e->setTextCursor(cur);
        QGuiApplication::clipboard()->setText(clip);
        auto shown = [&] {
            QString t = d->toPlainText();
            const QTextCursor now = e->textCursor();
            const int a = now.selectionStart(), z = now.selectionEnd(), p = now.position();
            if (!now.hasSelection())
                return t.insert(p, u'|');
            t.insert(z, u'»');
            t.insert(p == z ? z + 1 : a, u'|');
            return t.insert(p == z ? a : a + 1, u'«');
        };
        QString previous;
        for (const QChar k : std::as_const(keys)) {
            previous = d->toPlainText();
            switch (k.unicode()) {
            case u'\n': key(e, Qt::Key_Return); break;
            case u'\t': key(e, Qt::Key_Tab); break;
            case u'\b': key(e, Qt::Key_Backspace); break;
            case u'^': key(e, Qt::Key_Up); break;
            case u'v': key(e, Qt::Key_Down); break;
            case u'<': key(e, Qt::Key_Backtab, Qt::ShiftModifier); break;
            case u'@': e->paste(); break;
            default: type(e, QString(k));
            }
        }
        QCOMPARE(shown(), after);
        // One undo for the last thing that was done.
        if (QStringView(u"\n\t\b<@}):").contains(keys.back()) && d->toPlainText() != previous) {
            d->undo();
            QCOMPARE(d->toPlainText(), previous);
            d->redo();
            QCOMPARE(d->toPlainText(), QString(after).remove(u'|').remove(u'«').remove(u'»'));
        }
        while (d->isUndoAvailable())
            d->undo();
        QCOMPARE(d->toPlainText(), before);
        // The same with the keys: one Ctrl+Z after writing over a selection.
        if (from >= 0) {
            cur.setPosition(from);
            cur.setPosition(at, QTextCursor::KeepAnchor);
            e->setTextCursor(cur);
            key(e, Qt::Key_Return);
            QVERIFY(d->toPlainText() != before);
            key(e, Qt::Key_Z, Qt::ControlModifier);
            QCOMPARE(d->toPlainText(), before);
        }
        delete e;
    }

    // Several cursors get the same help as one.
    void codeSeveralCursors()
    {
        auto run = [&](const char *lang, const QString &text, const QList<int> &at, const std::function<void(PlainEditor *)> &fn) {
            auto *d = new QTextDocument(this);
            d->setDocumentLayout(new QPlainTextDocumentLayout(d));
            d->setPlainText(text);
            auto *e = new PlainEditor(d);
            EditorConfig c = cfg;
            c.language = syntax::findLanguage(QString::fromLatin1(lang));
            c.useSpaces = true;
            e->applyConfig(c);
            e->resize(700, 500);
            e->show();
            QTextCursor cur(d);
            cur.setPosition(at.first());
            e->setTextCursor(cur);
            for (qsizetype i = 1; i < at.size(); ++i)
                e->addCursorVertically(1);
            fn(e);
            const QString got = d->toPlainText();
            d->undo();
            const QString undone = d->toPlainText();
            delete e;
            return got + (undone == text ? QString() : u"\nUNDO: "_s + undone);
        };
        auto press = [](Qt::Key k) { return [k](PlainEditor *e) { key(e, k); }; };
        QCOMPARE(run("python", u"    a\n    b"_s, {5, 11}, press(Qt::Key_Return)), u"    a\n    \n    b\n    "_s);
        QCOMPARE(run("python", u"x\n    y\n        a\n        b"_s, {16, 26}, press(Qt::Key_Backspace)), u"x\n    y\n    a\n    b"_s);
        QCOMPARE(run("python", u"  a\n  b"_s, {2, 6}, press(Qt::Key_Tab)), u"    a\n    b"_s);
        QCOMPARE(run("c", u"{\n\ta\n\tb\n}"_s, {3, 6}, press(Qt::Key_Tab)), u"{\n\t\ta\n\t\tb\n}"_s);
    }
};

QTEST_MAIN(TestInkling)
#include "test_inkling.moc"
