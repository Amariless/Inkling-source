// End-to-end checks of the application layer: persistence, closing and
// reopening tabs, moving tabs between windows and external file changes.
#include "app.h"
#include "docpage.h"
#include "document.h"
#include "editor.h"
#include "mainwindow.h"
#include "session.h"
#include "settings.h"
#include "tabbar.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QSyntaxHighlighter>
#include <QTest>
#include <QAction>
#include <QScrollBar>

static QString readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

static void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

class TestApp : public QObject
{
    Q_OBJECT
public:
    QString dir;

private:
    MainWindow *win() const { return inkApp()->lastActiveWindow(); }

private Q_SLOTS:
    void initTestCase()
    {
        cfg().confirmClose = false;
        QVERIFY(win());
    }

    void typingIsPersisted()
    {
        MainWindow *w = win();
        QCOMPARE(w->tabCount(), 1);
        Editor *e = w->currentEditor();
        QVERIFY(e);
        QTest::keyClicks(e->widget(), QStringLiteral("# Hola mundo"));
        Session *s = inkApp()->session();
        s->flushNow(true);
        const QString id = w->currentDoc()->id();
        QCOMPARE(readFile(s->contentPath(id)), QStringLiteral("# Hola mundo"));
        const QJsonObject root = QJsonDocument::fromJson(readFile(s->root() + QStringLiteral("/session/session.json")).toUtf8()).object();
        QVERIFY(root.value(QStringLiteral("docs")).toObject().contains(id));
        QCOMPARE(w->currentDoc()->displayName(), QStringLiteral("Hola mundo"));
    }

    void closeAndReopen()
    {
        MainWindow *w = win();
        w->newTab();
        QCOMPARE(w->tabCount(), 2);
        QTest::keyClicks(w->currentEditor()->widget(), QStringLiteral("segunda nota"));
        const int closedBefore = int(inkApp()->session()->closed().size());
        QVERIFY(w->closeTab(1));
        QCOMPARE(w->tabCount(), 1);
        QCOMPARE(inkApp()->session()->closed().size(), closedBefore + 1);
        inkApp()->reopenClosed(w, 0);
        QCOMPARE(w->tabCount(), 2);
        QVERIFY(w->currentEditor());
        QCOMPARE(w->currentEditor()->document()->toPlainText(), QStringLiteral("segunda nota"));
    }

    void tearOffAndMerge()
    {
        MainWindow *w = win();
        QCOMPARE(w->tabCount(), 2);
        Document *d = w->currentDoc();
        const QString text = w->currentEditor()->document()->toPlainText();
        inkApp()->detachToNewWindow(d, w, QPoint(200, 200));
        QCOMPARE(inkApp()->windows().size(), 2);
        QCOMPARE(w->tabCount(), 1);
        MainWindow *w2 = inkApp()->windowOf(d);
        QVERIFY(w2 && w2 != w);
        QCOMPARE(w2->currentEditor()->document()->toPlainText(), text);
        inkApp()->moveDocument(d, w, -1);
        QCOMPARE(w->tabCount(), 2);
        QTRY_COMPARE(inkApp()->windows().size(), 1);
        QCOMPARE(w->currentEditor()->document()->toPlainText(), text);
    }

    void undoSurvivesMove()
    {
        MainWindow *w = win();
        Document *d = w->currentDoc();
        QTest::keyClicks(w->currentEditor()->widget(), QStringLiteral(" extra"));
        inkApp()->detachToNewWindow(d, w, QPoint(10, 10));
        MainWindow *w2 = inkApp()->windowOf(d);
        w2->currentEditor()->undo();
        QCOMPARE(d->text()->toPlainText(), QStringLiteral("segunda nota"));
        inkApp()->moveDocument(d, w, -1);
        QTRY_COMPARE(inkApp()->windows().size(), 1);
    }

    void savedFileTracksChanges()
    {
        MainWindow *w = win();
        Document *d = w->currentDoc();
        const QString path = dir + QStringLiteral("/nota.md");
        QString err;
        QVERIFY(d->saveToFile(path, &err));
        inkApp()->watch(d);
        QCOMPARE(readFile(path), d->contentText());
        QVERIFY(!d->isModified());
        QTest::keyClicks(w->currentEditor()->widget(), QStringLiteral("!"));
        QVERIFY(d->isModified());
        Session *s = inkApp()->session();
        s->flushNow(true);
        QVERIFY(QFile::exists(s->contentPath(d->id()))); // unsaved edits of a file are kept too
        d->setModified(false);
        s->touch(d);
        s->flushNow(true);
        QVERIFY(!QFile::exists(s->contentPath(d->id())));
    }

    void externalChangeReloads()
    {
        MainWindow *w = win();
        Document *d = w->currentDoc();
        QVERIFY(!d->isModified());
        QTest::qWait(1100); // make sure the modification time moves
        writeFile(d->path, "cambiado fuera\n");
        QTRY_COMPARE_WITH_TIMEOUT(d->text()->toPlainText(), QStringLiteral("cambiado fuera\n"), 4000);
        QVERIFY(!d->isModified());
    }

    void openReplacesPristineTab()
    {
        MainWindow *w = win();
        w->newTab();
        const int before = w->tabCount();
        const QString path = dir + QStringLiteral("/otra.txt");
        writeFile(path, "linea 1\r\nlinea 2\r\n");
        inkApp()->openFiles({path}, w);
        QCOMPARE(w->tabCount(), before); // the empty tab was replaced
        Document *d = w->currentDoc();
        QCOMPARE(d->mode, Document::Mode::Plain);
        QCOMPARE(d->eol, Document::Eol::CRLF);
        QCOMPARE(d->text()->toPlainText(), QStringLiteral("linea 1\nlinea 2\n"));
        QString err;
        QVERIFY(d->saveToFile(path, &err));
        QCOMPARE(readFile(path), QStringLiteral("linea 1\r\nlinea 2\r\n"));
        // Opening the same file again only focuses it.
        inkApp()->openFiles({path}, w);
        QCOMPARE(w->tabCount(), before);
    }

    void encodingRoundTrip()
    {
        const QString path = dir + QStringLiteral("/latin1.txt");
        writeFile(path, QByteArray("ma\xf1" "ana caf\xe9"));
        MainWindow *w = win();
        inkApp()->openFiles({path}, w);
        Document *d = w->currentDoc();
        QCOMPARE(d->enc, Document::Enc::Latin1);
        QCOMPARE(d->text()->toPlainText(), QStringLiteral("mañana café"));
        QString err;
        QVERIFY(d->saveToFile(path, &err));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("ma\xf1" "ana caf\xe9"));
    }

    void formattingCountsAsEdit()
    {
        Document *d = inkApp()->createDocument(Document::Mode::Rich);
        QTextCursor c(d->text());
        c.insertText(QStringLiteral("hola mundo"));
        const quint64 afterTyping = d->serial;
        QVERIFY(afterTyping > 1);
        c.select(QTextCursor::Document);
        QTextCharFormat b;
        b.setFontWeight(QFont::Bold);
        c.mergeCharFormat(b);
        QVERIFY(d->serial > afterTyping);
        // A highlighter re-laying out text must not count.
        struct H : QSyntaxHighlighter {
            using QSyntaxHighlighter::QSyntaxHighlighter;
            void highlightBlock(const QString &t) override
            {
                QTextCharFormat f;
                f.setFontUnderline(true);
                setFormat(0, int(t.size()), f);
            }
        };
        const quint64 before = d->serial;
        auto *h = new H(d->text());
        h->rehighlight();
        QCOMPARE(d->serial, before);
        delete h;
        inkApp()->closeDocument(d, false);
    }

    void historySnapshot()
    {
        MainWindow *w = win();
        Document *d = w->currentDoc();
        Session *s = inkApp()->session();
        s->snapshot(d, QStringLiteral("versión A"));
        s->flushNow(true);
        const QList<Session::Snapshot> h = s->history(d->id());
        QVERIFY(!h.isEmpty());
        QCOMPARE(s->readSnapshot(d->id(), h.first()), QStringLiteral("versión A"));
    }

    void suggestedNameHasNoEllipsis()
    {
        Document *d = inkApp()->createDocument(Document::Mode::Rich);
        QTextCursor(d->text()).insertText(QStringLiteral("Una primera linea bastante larga que sigue y sigue mas alla de cuarenta caracteres"));
        const QString name = d->suggestedFileName();
        QVERIFY(name.endsWith(QStringLiteral(".md")));
        QVERIFY(!name.contains(QStringLiteral("…")));
        QVERIFY(!name.contains(QStringLiteral("..")));
        inkApp()->closeDocument(d, false);
    }

    void fileModeIsRemembered()
    {
        const QString path = dir + QStringLiteral("/marcado.txt");
        writeFile(path, "hola");
        QCOMPARE(Document::modeForPath(path, 4), Document::Mode::Plain);
        inkApp()->rememberFileMode(path, Document::Mode::Rich);
        QCOMPARE(Document::modeForPath(path, 4), Document::Mode::Rich);
    }

    void duplicateTab()
    {
        MainWindow *w = win();
        const int before = w->tabCount();
        const QString text = w->currentEditor()->document()->toPlainText();
        QVERIFY(w->findChild<QAction *>(QStringLiteral("file.duplicate")));
        w->findChild<QAction *>(QStringLiteral("file.duplicate"))->trigger();
        QCOMPARE(w->tabCount(), before + 1);
        QVERIFY(w->currentDoc()->isUntitled());
        QCOMPARE(w->currentEditor()->document()->toPlainText(), text);
    }

    void missingFileComesBack()
    {
        MainWindow *w = win();
        const QString path = dir + QStringLiteral("/vuelve.txt");
        writeFile(path, "contenido");
        inkApp()->openFiles({path}, w);
        Document *d = w->currentDoc();
        QCOMPARE(d->path, path);
        QFile::rename(path, path + QStringLiteral(".bak"));
        QTRY_VERIFY_WITH_TIMEOUT(d->isModified(), 4000); // noticed the file is gone
        QFile::rename(path + QStringLiteral(".bak"), path);
        QTRY_VERIFY_WITH_TIMEOUT(!d->isModified(), 4000); // same content back: linked again
        QCOMPARE(d->path, path);
    }

    void manyTabsShareTheRoom()
    {
        MainWindow *w = win();
        w->resize(900, 600);
        const int before = w->tabCount();
        const QStringList names = {QStringLiteral("Hoy"), QStringLiteral("Un nombre de nota bastante largo que no cabe"),
                                   QStringLiteral("Ideas"), QStringLiteral("Otra nota con un nombre muy largo tambien")};
        for (int round = 0; round < 3; ++round)
            for (const QString &n : names) {
                w->newTab();
                QTest::keyClicks(w->currentEditor()->widget(), n);
            }
        QCoreApplication::processEvents();
        auto *bar = w->findChild<TabBar *>();
        QVERIFY(bar);
        const QFontMetrics fm(bar->font());
        int shortWidth = 0, longWidth = 0;
        for (int i = before; i < bar->count(); ++i) {
            const int width = bar->tabRect(i).width();
            if (bar->tabText(i).size() <= 5) {
                // Short names are never squeezed out of sight...
                QVERIFY2(width >= fm.horizontalAdvance(bar->tabText(i)) + 50, qPrintable(bar->tabText(i)));
                shortWidth = width;
            } else {
                // ...while the long ones share what is left evenly.
                if (longWidth)
                    QCOMPARE(width, longWidth);
                longWidth = width;
            }
        }
        QVERIFY(longWidth >= 96);
        QVERIFY(longWidth < fm.horizontalAdvance(names[1]));
        QVERIFY(shortWidth < longWidth + 1);
        while (w->tabCount() > before)
            w->closeTab(w->tabCount() - 1);
    }

    void zzLeaveTwoWindows()
    {
        // Runs last: quitting with two windows must keep both in the session.
        MainWindow *w = win();
        QVERIFY(w->tabCount() >= 2);
        inkApp()->detachToNewWindow(w->currentDoc(), w, QPoint(50, 50));
        QCOMPARE(inkApp()->windows().size(), 2);
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir tmp;
    // INKLING_TEST_DIR keeps the session around so a real launch can be checked afterwards.
    const QString base = qEnvironmentVariableIsSet("INKLING_TEST_DIR") ? qEnvironmentVariable("INKLING_TEST_DIR") : tmp.path();
    qputenv("XDG_DATA_HOME", (base + QStringLiteral("/data")).toUtf8());
    qputenv("XDG_CONFIG_HOME", (base + QStringLiteral("/config")).toUtf8());
    qputenv("INKLING_SKIP_WELCOME", "1");
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    App app(argc, argv);
    if (!app.start({}, false))
        return 1;
    TestApp t;
    t.dir = base;
    const int r = QTest::qExec(&t, argc, argv);
    app.quitApp();
    return r;
}

#include "test_app.moc"
