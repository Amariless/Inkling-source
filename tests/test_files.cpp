// Nothing written may be lost: full disks, files that cannot be read, changes
// made by other programs, encodings, line endings, links and permissions.
#include "app.h"
#include "docpage.h"
#include "document.h"
#include "editor.h"
#include "historydialog.h"
#include "mainwindow.h"
#include "session.h"
#include "settings.h"

#include <QAction>
#include <QDateTime>
#include <QDir>
#include <QAbstractTextDocumentLayout>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScopeGuard>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextEdit>
#include <QTimer>

#ifdef Q_OS_UNIX
#include <atomic>
#include <csignal>
#include <fcntl.h>
#include <grp.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#endif

static QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

static void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QCOMPARE(f.write(data), data.size());
}

// Answers every question that comes up with the button of that number and
// remembers what was asked.
class Answer : public QObject
{
public:
    explicit Answer(int button)
    {
        m_timer.setInterval(20);
        connect(&m_timer, &QTimer::timeout, this, [this, button] {
            QWidget *w = QApplication::activeModalWidget();
            if (!w)
                return;
            QStringList text;
            for (const QLabel *l : w->findChildren<QLabel *>())
                text << l->text();
            asked << text.join(u'\n');
            QList<QPushButton *> row;
            for (QPushButton *b : w->findChildren<QPushButton *>())
                if (!b->text().isEmpty())
                    row << b;
            if (button < row.size())
                row[button]->click();
            else if (auto *d = qobject_cast<QDialog *>(w))
                d->reject();
        });
        m_timer.start();
    }
    QStringList asked;

private:
    QTimer m_timer;
};

#ifdef Q_OS_UNIX
// Like a full disk: no file may grow past this many bytes while it exists.
class FullDisk
{
public:
    explicit FullDisk(rlim_t bytes = 0)
    {
        std::signal(SIGXFSZ, SIG_IGN);
        getrlimit(RLIMIT_FSIZE, &m_old);
        rlimit now = m_old;
        now.rlim_cur = bytes;
        setrlimit(RLIMIT_FSIZE, &now);
    }
    ~FullDisk() { setrlimit(RLIMIT_FSIZE, &m_old); }

private:
    rlimit m_old;
};
#endif

class TestFiles : public QObject
{
    Q_OBJECT
public:
    QString dir;

private:
    MainWindow *win() const { return inkApp()->lastActiveWindow(); }
    Session *session() const { return inkApp()->session(); }
    QString path(const char *name) const { return dir + u'/' + QLatin1String(name); }
    Document *open(const QString &file)
    {
        inkApp()->openFiles({file}, win());
        return win()->currentDoc();
    }
    void append(const QString &text)
    {
        QTextCursor c = win()->currentEditor()->textCursor();
        c.movePosition(QTextCursor::End);
        c.insertText(text);
    }
    // Everything the session keeps on disk, wherever it is.
    bool onDisk(const QByteArray &text) const
    {
        for (const char *sub : {"/session/docs", "/closed"}) {
            const QDir d(session()->root() + QLatin1String(sub));
            for (const QString &f : d.entryList({QStringLiteral("*.txt")}, QDir::Files))
                if (readFile(d.filePath(f)).contains(text))
                    return true;
        }
        return false;
    }

private Q_SLOTS:
    void initTestCase()
    {
        // In the folder of this run and not in the one of an installed Inkling.
        QVERIFY(QFileInfo::exists(dir + QStringLiteral("/data/Inkling/instance.lock")));
        cfg().confirmClose = false;
        cfg().historyEnabled = true;
        QVERIFY(win());
    }

    void cleanup()
    {
        cfg().watchFiles = true;
        win()->newTab();
        for (Document *d : win()->documents())
            if (d != win()->currentDoc())
                win()->closeTab(win()->documents().indexOf(d));
    }

    void closedNotesWithoutTheirList()
    {
        const QList<Session::Closed> closed = session()->closed();
        QCOMPARE(closed.size(), 1);
        QCOMPARE(closed.first().title, QStringLiteral("Nota cerrada"));
        inkApp()->reopenClosed(win(), 0);
        QCOMPARE(win()->currentDoc()->contentText(), QStringLiteral("Nota cerrada\ncon su texto"));
    }

    void bytesSurviveASave_data()
    {
        QTest::addColumn<QByteArray>("raw");
        auto utf16 = [](const QString &s, bool big) {
            return Document::encode(s, big ? Document::Enc::Utf16BE : Document::Enc::Utf16LE, true);
        };
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("no break at the end") << QByteArray("uno\ndos");
        QTest::newRow("crlf") << QByteArray("uno\r\ndos\r\n");
        QTest::newRow("cr") << QByteArray("uno\rdos\r");
        QTest::newRow("bom") << QByteArray("\xEF\xBB\xBFuno\ndos\n");
        QTest::newRow("latin1") << QByteArray("ma\xf1" "ana\xa0" "caf\xe9\x85\n");
        QTest::newRow("cut in the middle of a letter") << QByteArray("uno\ncaf\xc3");
        QTest::newRow("bom, then not utf-8") << QByteArray("\xEF\xBB\xBF" "caf\xe9\n");
        QTest::newRow("no-break space") << QByteArray("10\xC2\xA0km, \xC2\xAB\xE2\x80\xAFoui\xE2\x80\xAF\xC2\xBB\n");
        QTest::newRow("line separator") << QByteArray("a\xE2\x80\xA8" "b\n");
        QTest::newRow("paragraph separator") << QByteArray("a\xE2\x80\xA9" "b\n");
        QTest::newRow("control characters") << QByteArray("a\x01\x0b\x0c\x1b[0m\x7f" "b\n");
        QTest::newRow("utf-16 le") << utf16(QStringLiteral("uno\ndos\n"), false);
        QTest::newRow("utf-16 le crlf") << utf16(QStringLiteral("uno\r\ndos\r\n"), false);
        QTest::newRow("utf-16 be crlf") << utf16(QStringLiteral("uno\r\ndos\r\n"), true);
        QTest::newRow("mixed, mostly lf") << QByteArray("a\nb\r\nc\nd\ne\r\n");
        QTest::newRow("mixed, mostly crlf") << QByteArray("a\r\nb\nc\r\nd\r\n");
        QTest::newRow("lone cr") << QByteArray("10%\r20%\r30%\nfin\n");
        QTest::newRow("late crlf") << QByteArray(QByteArray(70000, 'a') + "\nb\r\nc\n");
    }

    void bytesSurviveASave()
    {
        QFETCH(QByteArray, raw);
        const QString file = path("bytes ") + QLatin1String(QTest::currentDataTag()) + QStringLiteral(".txt");
        writeFile(file, raw);
        Document *d = open(file);
        QCOMPARE(d->path, file);
        QString err;
        QVERIFY(d->saveToFile(file, &err));
        QCOMPARE(readFile(file).toHex(' '), raw.toHex(' '));
        // And with something added at the end and taken away again.
        append(QStringLiteral("x"));
        QTextCursor c = win()->currentEditor()->textCursor();
        c.movePosition(QTextCursor::End);
        c.deletePreviousChar();
        QVERIFY(d->saveToFile(file, &err));
        QCOMPARE(readFile(file).toHex(' '), raw.toHex(' '));
    }

    // Only what was edited is written our way: the rest of the file stays
    // byte for byte as someone else wrote it.
    void untouchedMarkdownStaysAsWritten()
    {
        const QByteArray raw = "Title\n=====\n\n[![badge](https://x.org/b.svg)](https://x.org/a) [v1.3][]\n\n"
                               "* uno\n* dos\r\n   seguido\n    * dentro\n\n| a | b |\n|---|:-:|\n|1|2|\n\n"
                               "1. a\n1. b\n\n__fuerte__ y _suave_  \nfin\xC2\xA0\n\n[v1.3]: https://x.org/v\n";
        const QString file = path("ajeno.md");
        writeFile(file, raw);
        Document *d = open(file);
        QCOMPARE(d->mode, Document::Mode::Rich);
        QString err;
        QVERIFY(d->saveToFile(file, &err));
        QCOMPARE(readFile(file), raw);
        append(QStringLiteral("mas"));
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(readFile(file), raw + "mas");
        // A new item in the middle, with the marker of the others.
        QTextCursor c(d->text()->find(QStringLiteral("uno")));
        c.movePosition(QTextCursor::EndOfBlock);
        c.insertBlock();
        c.insertText(QStringLiteral("nuevo"));
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(readFile(file), QByteArray(raw + "mas").replace("* uno\n", "* uno\n* nuevo\n"));
        // And what is on the disk reads back as what is on the screen.
        const QString shown = d->contentText();
        inkApp()->reloadFromDisk(d, false, nullptr);
        QCOMPARE(d->contentText(), shown);
    }

    void mixedBreaksStayWhereTheyWere()
    {
        const QString file = path("mezcla.txt");
        writeFile(file, "uno\r\ndos\ntres\r\ncuatro\r\n");
        Document *d = open(file);
        QCOMPARE(d->eol, Document::Eol::CRLF);
        QTextCursor c(d->text()->findBlockByNumber(2));
        c.insertText(QStringLiteral("nueva\n"));
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(readFile(file), QByteArray("uno\r\ndos\nnueva\r\ntres\r\ncuatro\r\n"));
        // Chosen by hand: all of them.
        d->eol = Document::Eol::LF;
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(readFile(file), QByteArray("uno\ndos\nnueva\ntres\ncuatro\n"));
    }

    // Code: the indentation of an empty line is saved as it is seen, and the
    // breaks stay as they were.
    void codeKeepsItsSpacesAndBreaks()
    {
        const QString file = path("sangria.py");
        writeFile(file, "def f():\r\n    a = 1\r\n  \r\nb = 2\r\n");
        Document *d = open(file);
        QVERIFY(d->codeLanguage() >= 0);
        Editor *e = win()->currentPage()->ensureEditor();
        QTRY_VERIFY(e->widget()->isVisible());
        QTextCursor c(d->text()->findBlockByNumber(1));
        c.movePosition(QTextCursor::EndOfBlock);
        e->setTextCursor(c);
        for (const Qt::Key k : {Qt::Key_Return, Qt::Key_Return, Qt::Key_Up})
            QTest::keyClick(e->widget(), k);
        QCOMPARE(e->textCursor().positionInBlock(), 4);
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(readFile(file), QByteArray("def f():\r\n    a = 1\r\n    \r\n    \r\n  \r\nb = 2\r\n"));
    }

    void touchedFileIsNotAChange()
    {
        const QString file = path("tocado.txt");
        writeFile(file, "igual\n");
        Document *d = open(file);
        append(QStringLiteral("mio"));
        QFile f(file);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(100), QFileDevice::FileModificationTime));
        f.close();
        Answer none(2);
        QVERIFY(win()->saveDocument(d, false));
        QVERIFY(none.asked.isEmpty());
    }

    void manyNotesClosedAtOnce()
    {
        const int before = cfg().closedMax;
        cfg().closedMax = 3;
        for (int i = 0; i < 6; ++i) {
            win()->newTab();
            append(QStringLiteral("cerrada número %1").arg(i));
            QVERIFY(win()->closeTab(win()->currentIndex()));
        }
        session()->purgeClosed();
        session()->flushNow(true);
        for (int i = 0; i < 6; ++i)
            QVERIFY(onDisk(QStringLiteral("cerrada número %1").arg(i).toUtf8()));
        cfg().closedMax = before;
        inkApp()->clearClosedTabs();
        session()->flushNow(true);
        QVERIFY(!onDisk("cerrada número"));
    }

    void shiftEnterIsALineBreak()
    {
        const QString file = path("salto.txt");
        writeFile(file, "a");
        Document *d = open(file);
        append(QString());
        QTest::keyClick(win()->currentEditor()->widget(), Qt::Key_End);
        QTest::keyClick(win()->currentEditor()->widget(), Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClicks(win()->currentEditor()->widget(), QStringLiteral("b"));
        QCOMPARE(d->contentText(), QStringLiteral("a\nb"));
    }

    void readErrorIsNotAnEmptyFile()
    {
#ifndef Q_OS_LINUX
        QSKIP("Uses /proc");
#endif
        // Opens fine and fails on the first read, like a network drive that went away.
        Document d(QStringLiteral("x"), nullptr);
        d.path = QStringLiteral("/proc/self/mem");
        QString err;
        QVERIFY(!d.loadFile(inkApp()->style(), &err));
        QVERIFY(!err.isEmpty());
        QVERIFY(!Document::readPlain(d.path, Document::Eol::LF).error.isEmpty());
    }

    void savingOverSomeoneElsesChangeAsks()
    {
        cfg().watchFiles = false; // or a network folder, which tells nothing
        const QString file = path("compartido.txt");
        writeFile(file, "original\n");
        Document *d = open(file);
        append(QStringLiteral("mio"));
        writeFile(file, "algo escrito por otra persona\n");
        {
            Answer cancel(2);
            QVERIFY(!win()->saveDocument(d, false));
            QCOMPARE(cancel.asked.size(), 1);
        }
        QCOMPARE(readFile(file), QByteArray("algo escrito por otra persona\n"));
        QVERIFY(d->isModified());
        {
            Answer anyway(0);
            QVERIFY(win()->saveDocument(d, false));
        }
        QCOMPARE(readFile(file), QByteArray("original\nmio"));
        // Asked once: from here on it is our own version.
        append(QStringLiteral("!"));
        Answer none(2);
        QVERIFY(win()->saveDocument(d, false));
        QVERIFY(none.asked.isEmpty());
    }

    void unreadableFileIsNotOverwritten()
    {
#ifdef Q_OS_UNIX
        if (::geteuid() == 0)
            QSKIP("root reads everything");
        const QString file = path("sin-permiso.txt");
        writeFile(file, "secreto\n");
        ::chmod(QFile::encodeName(file).constData(), 0200);
        Document *d = open(file);
        QVERIFY(d->isLoaded());
        {
            // Coming back to the window neither complains again nor empties it.
            Answer none(0);
            inkApp()->checkExternalChanges(win());
            inkApp()->checkExternalChanges(win());
            QVERIFY2(none.asked.isEmpty(), qPrintable(none.asked.join(u'|')));
        }
        append(QStringLiteral("nuevo"));
        {
            Answer cancel(2);
            QVERIFY(!win()->saveDocument(d, false));
            QCOMPARE(cancel.asked.size(), 1);
        }
        ::chmod(QFile::encodeName(file).constData(), 0600);
        QCOMPARE(readFile(file), QByteArray("secreto\n"));
#endif
    }

    void binaryFilesAskFirst()
    {
        const QString file = path("foto.dat");
        const QByteArray raw("\x00\x01\x02PNG\x00\xff", 8);
        writeFile(file, raw);
        Answer none(0); // no dialog: one while starting stops everything else
        Document *d = open(file);
        QVERIFY(!d->isLoaded());
        QVERIFY(!win()->currentEditor());
        // Neither coming back to the window opens it nor can anything be
        // written over it.
        inkApp()->checkExternalChanges(win());
        QVERIFY(!win()->saveDocument(d, false));
        QVERIFY(!d->isLoaded());
        QCOMPARE(readFile(file), raw);
        QVERIFY(none.asked.isEmpty());
        for (QPushButton *b : win()->pageFor(d)->findChildren<QPushButton *>())
            if (b->isDefault())
                b->click();
        QTRY_VERIFY(win()->currentEditor());
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(readFile(file), raw);
    }

    // One line of 300 KB with many pieces took minutes. It still takes a while
    // on a slow machine: only never minutes again.
    void hugeMarkdownLineOpens()
    {
        const QString line = path("linea.md");
        writeFile(line, QByteArray("[1,2] http://a.b/c `x` ").repeated(8000) + QByteArray("[").repeated(100000));
        QElapsedTimer t;
        t.start();
        open(line);
        QVERIFY2(t.elapsed() < 60000, qPrintable(QString::number(t.elapsed())));
        qInfo("%lld ms", t.elapsed());
    }

    // The same line was laid out again for the font, the tabs, the colours,
    // the scroll bar and the margins, each time from the first letter. Compared
    // with one layout on this machine, so that a slow one makes no difference.
    void hugeLineIsLaidOutOnce()
    {
        const QByteArray raw = QByteArray("[1,2] http://a.b/c `x` ").repeated(4000) + QByteArray("[").repeated(50000);
        const QString file = path("parrafo.md");
        writeFile(file, raw);
        QElapsedTimer t;
        t.start();
        Document *d = open(file);
        const qint64 opening = t.restart();
        QCOMPARE(d->mode, Document::Mode::Rich);
        auto *e = qobject_cast<QTextEdit *>(win()->currentEditor()->widget());
        QVERIFY(e);
        QTextDocument *td = e->document();
        // It is laid out, in the width it is shown in, and later changes too.
        QVERIFY(td->isLayoutEnabled());
        const int width = e->viewport()->width();
        const int length = e->verticalScrollBar()->maximum();
        QTest::qWait(300);
        t.restart();
        td->setPageSize(td->pageSize());
        const qint64 once = qMax<qint64>(1, t.elapsed());
        qInfo("%lld ms, one layout %lld ms", opening, once);
        QVERIFY2(opening < once * 9 + 500, qPrintable(QStringLiteral("%1 %2").arg(opening).arg(once)));
        QCOMPARE(e->viewport()->width(), width);
        QCOMPARE(int(td->pageSize().width()), width);
        QCOMPARE(e->verticalScrollBar()->maximum(), length);
        QVERIFY(length > 1000);
        QCOMPARE(e->verticalScrollBarPolicy(), Qt::ScrollBarAsNeeded);
        const QFont font = e->font();
        // Side by side it is not laid out in the few pixels the side starts with.
        t.restart();
        win()->showBeside(d);
        QTest::qWait(1);
        const qint64 beside = t.elapsed();
        qInfo("beside %lld ms", beside);
        QCOMPARE(win()->besideDoc(), d);
        QVERIFY2(beside < once * 25 + 1000, qPrintable(QStringLiteral("%1 %2").arg(beside).arg(once)));
        QVERIFY(e->width() > win()->width() / 3);
        QCOMPARE(e->font(), font);
        win()->closeSplit();
        win()->activateDocument(d);
        // And nothing is lost.
        append(QStringLiteral("fin"));
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(readFile(file).trimmed().replace("\\", ""), raw + "fin"); // an edited [ is escaped
    }

    // Many lines took minutes too.
    void longMarkdownOpensAtOnce()
    {
        const QString lines = path("larga.md");
        writeFile(lines, QByteArray("# Uno\n\nUn **texto** con [enlace](http://a.b) y `algo`.\n\n- uno\n- dos\n\n").repeated(6000));
        QElapsedTimer t;
        t.start();
        open(lines);
        QVERIFY2(t.elapsed() < 20000, qPrintable(QString::number(t.elapsed())));
        qInfo("%lld ms", t.elapsed());
        QCOMPARE(win()->currentDoc()->mode, Document::Mode::Rich);
        // New colours do not lose the place.
        Editor *e = win()->currentEditor();
        QTest::qWait(300);
        e->document()->documentLayout()->blockBoundingRect(e->document()->lastBlock());
        e->setScrollValue(5000);
        QCOMPARE(e->scrollValue(), 5000);
        EditorConfig c = inkApp()->editorConfig();
        c.syntax.link = QColor(1, 2, 3);
        e->applyConfig(c);
        QCOMPARE(e->scrollValue(), 5000);
    }

    void pipesDoNotHang()
    {
#ifdef Q_OS_UNIX
        const QString pipe = path("tuberia");
        QCOMPARE(::mkfifo(QFile::encodeName(pipe).constData(), 0600), 0);
        // Without the fix opening waits for a writer: this one frees the test.
        std::atomic<bool> hung{false}, done{false};
        std::thread helper([&] {
            for (int i = 0; i < 30 && !done; ++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            if (!done) {
                hung = true;
                const int fd = ::open(QFile::encodeName(pipe).constData(), O_WRONLY | O_NONBLOCK);
                if (fd >= 0)
                    ::close(fd);
            }
        });
        open(pipe);
        done = true;
        helper.join();
        QVERIFY(!hung);
#endif
    }

    void bigMarkdownKeepsItsName()
    {
        const QString file = path("enorme.md");
        QByteArray raw;
        while (raw.size() < 4 * 1024 * 1024)
            raw += "una linea de una nota enorme\n";
        writeFile(file, raw);
        Document *d = open(file);
        QCOMPARE(d->mode, Document::Mode::Plain);
        QTRY_VERIFY_WITH_TIMEOUT(d->isLoaded() && !d->isFilling(), 20000);
        append(QStringLiteral("fin"));
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(d->path, file);
        QVERIFY(QFileInfo::exists(file));
        QVERIFY(readFile(file) == raw + "fin");
        QVERIFY(!cfg().fileModes.contains(file)); // a smaller one is Markdown again
    }

#ifdef Q_OS_UNIX
    void fullDiskKeepsTheOldFile()
    {
        const QString file = path("lleno.txt");
        writeFile(file, "lo de antes\n");
        Document *d = open(file);
        append(QStringLiteral("mas"));
        {
            Answer cancel(1);
            FullDisk full(4);
            QVERIFY(!win()->saveDocument(d, false));
            QCOMPARE(cancel.asked.size(), 1);
        }
        QCOMPARE(readFile(file), QByteArray("lo de antes\n"));
        QVERIFY(d->isModified());
        QCOMPARE(d->contentText(), QStringLiteral("lo de antes\nmas"));
    }

    // The folder takes no new files, so the note is written over itself.
    void fullDiskInAReadOnlyFolder()
    {
        if (::geteuid() == 0)
            QSKIP("root writes into read-only folders");
        QDir().mkpath(path("fija"));
        const QString file = path("fija/lleno.txt");
        writeFile(file, "lo de antes\n");
        ::chmod(QFile::encodeName(path("fija")).constData(), 0500);
        const auto back = qScopeGuard([&] { ::chmod(QFile::encodeName(path("fija")).constData(), 0700); });
        Document *d = open(file);
        append(QStringLiteral("mas"));
        {
            Answer cancel(1);
            FullDisk full(4);
            QVERIFY(!win()->saveDocument(d, false));
        }
        QCOMPARE(readFile(file), QByteArray("lo de antes\n"));
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(readFile(file), QByteArray("lo de antes\nmas"));
    }

    void failedSaveDoesNotRename()
    {
        const QString txt = path("cambia.txt"), md = path("cambia.md");
        writeFile(txt, "uno\n");
        Document *d = open(txt);
        win()->findChild<QAction *>(QStringLiteral("format.richMode"))->trigger();
        QCOMPARE(d->mode, Document::Mode::Rich);
        {
            Answer cancel(1);
            FullDisk full(1);
            QVERIFY(!win()->saveDocument(d, false));
        }
        QCOMPARE(d->path, txt);
        QCOMPARE(readFile(txt), QByteArray("uno\n"));
        QVERIFY(!QFileInfo::exists(md));
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(d->path, md);
        QVERIFY(!QFileInfo::exists(txt));
    }

    void linksOwnerAndPermissionsStay()
    {
        const QString real = path("real.txt"), soft = path("blando.txt"), hard = path("duro.txt");
        writeFile(real, "uno\n");
        ::chmod(QFile::encodeName(real).constData(), 0640);
        gid_t other = ::getegid();
        gid_t groups[64];
        const int n = ::getgroups(64, groups);
        for (int i = 0; i < n; ++i)
            if (groups[i] != ::getegid() && ::chown(QFile::encodeName(real).constData(), uid_t(-1), groups[i]) == 0) {
                other = groups[i];
                break;
            }
        QVERIFY(QFile::link(real, soft));
        Document *d = open(soft);
        append(QStringLiteral("dos"));
        QVERIFY(win()->saveDocument(d, false));
        QVERIFY(QFileInfo(soft).isSymLink());
        QCOMPARE(readFile(real), QByteArray("uno\ndos"));
        struct stat st;
        QCOMPARE(::stat(QFile::encodeName(real).constData(), &st), 0);
        QCOMPARE(int(st.st_mode & 07777), 0640);
        QCOMPARE(st.st_gid, other);

        // The other name of the same file sees the change too.
        QCOMPARE(::link(QFile::encodeName(real).constData(), QFile::encodeName(hard).constData()), 0);
        append(QStringLiteral("tres"));
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(readFile(hard), QByteArray("uno\ndostres"));
        QCOMPARE(::stat(QFile::encodeName(real).constData(), &st), 0);
        QCOMPARE(int(st.st_nlink), 2);
        // Shorter than before: nothing of the old end stays behind.
        win()->currentEditor()->selectAll();
        QTextCursor c = win()->currentEditor()->textCursor();
        c.insertText(QStringLiteral("x"));
        QVERIFY(win()->saveDocument(d, false));
        QCOMPARE(readFile(hard), QByteArray("x"));
        // And a full disk leaves it as it was.
        append(QStringLiteral(" y bastante mas texto"));
        {
            Answer cancel(1);
            FullDisk full(3);
            QVERIFY(!win()->saveDocument(d, false));
        }
        QCOMPARE(readFile(hard), QByteArray("x"));
    }

    void pdfThatDoesNotFitSaysSo()
    {
        win()->newTab();
        append(QStringLiteral("una nota para imprimir"));
        const QString pdf = path("nota.pdf");
        Answer ok(0);
        QVERIFY(win()->exportPdf(pdf));
        QVERIFY(readFile(pdf).startsWith("%PDF"));
        QVERIFY(ok.asked.isEmpty());
        QVERIFY(!win()->exportPdf(path("no existe/nota.pdf")));
        QCOMPARE(ok.asked.size(), 1);
        const QByteArray before = readFile(pdf);
        {
            FullDisk full(200);
            QVERIFY(!win()->exportPdf(pdf));
        }
        QCOMPARE(ok.asked.size(), 2);
        QCOMPARE(readFile(pdf), before);
    }

    void folderThatIsGone()
    {
        QDir().mkpath(path("temporal"));
        const QString file = path("temporal/nota.txt");
        writeFile(file, "uno\n");
        Document *d = open(file);
        append(QStringLiteral("dos"));
        QVERIFY(QDir(path("temporal")).removeRecursively());
        Answer cancel(1);
        QVERIFY(!win()->saveDocument(d, false));
        QCOMPARE(cancel.asked.size(), 1);
        QCOMPARE(d->contentText(), QStringLiteral("uno\ndos"));
        QVERIFY(d->isModified());
    }

    // Deleted with its folder, saved again there and edited further: it is
    // still our file, not another one that turned up in its place.
    void savedAgainAfterItWasDeleted()
    {
        QDir().mkpath(path("ida"));
        const QString file = path("ida/nota.txt");
        writeFile(file, "uno\n");
        Document *d = open(file);
        QVERIFY(QDir(path("ida")).removeRecursively());
        inkApp()->checkExternalChanges(win());
        QVERIFY(d->isModified());
        QDir().mkpath(path("ida"));
        QVERIFY(win()->saveDocument(d, false));
        append(QStringLiteral("dos"));
        inkApp()->checkExternalChanges(win());
        QCOMPARE(d->path, file);
        QCOMPARE(d->contentText(), QStringLiteral("uno\ndos"));
    }

    void closingWithAFullDiskKeepsTheNote()
    {
        win()->newTab();
        append(QStringLiteral("nota que no cabe en ninguna parte"));
        session()->flushNow(true);
        QVERIFY(onDisk("nota que no cabe"));
        {
            FullDisk full(4);
            QVERIFY(win()->closeTab(win()->currentIndex()));
            QTest::qWait(200);
        }
        QVERIFY(onDisk("nota que no cabe"));
        // Still there to reopen, all of it.
        inkApp()->reopenClosed(win(), 0);
        QCOMPARE(win()->currentDoc()->contentText(), QStringLiteral("nota que no cabe en ninguna parte"));
    }
#endif

    void reopenedNoteIsNeverOnlyInMemory()
    {
        win()->newTab();
        append(QStringLiteral("cerrada y vuelta a abrir"));
        QVERIFY(win()->closeTab(win()->currentIndex()));
        session()->flushNow(true);
        QVERIFY(onDisk("cerrada y vuelta a abrir"));
        inkApp()->reopenClosed(win(), 0);
        // Before the usual pause for writing: a power cut here loses nothing.
        QTest::qWait(100);
        QVERIFY(onDisk("cerrada y vuelta a abrir"));
    }

    void reopeningAFileThatIsOpenKeepsTheClosedText()
    {
        const QString file = path("abierto.txt");
        writeFile(file, "del disco\n");
        open(file);
        append(QStringLiteral("sin guardar"));
        QVERIFY(win()->closeTab(win()->currentIndex()));
        Document *again = open(file);
        QCOMPARE(again->contentText(), QStringLiteral("del disco\n"));
        inkApp()->reopenClosed(win(), 0);
        QStringList texts;
        for (Document *d : win()->documents())
            texts << d->contentText();
        QVERIFY(texts.contains(QStringLiteral("del disco\nsin guardar")));
        QCOMPARE(again->contentText(), QStringLiteral("del disco\n"));
    }

    void reopenedTabNoticesTheFileChanged()
    {
        const QString file = path("mientras.txt");
        writeFile(file, "uno\n");
        open(file);
        append(QStringLiteral("sin guardar"));
        QVERIFY(win()->closeTab(win()->currentIndex()));
        writeFile(file, "cambiado mientras estaba cerrada\n");
        inkApp()->reopenClosed(win(), 0);
        Document *d = win()->currentDoc();
        QCOMPARE(d->contentText(), QStringLiteral("uno\nsin guardar"));
        Answer cancel(2);
        QVERIFY(!win()->saveDocument(d, false));
        QCOMPARE(readFile(file), QByteArray("cambiado mientras estaba cerrada\n"));
    }

    void damagedHistoryIsHarmless()
    {
        win()->newTab();
        append(QStringLiteral("con historial"));
        Document *d = win()->currentDoc();
        const QString folder = session()->root() + QStringLiteral("/history/") + d->id();
        QDir().mkpath(folder);
        writeFile(folder + QStringLiteral("/basura.txt"), QByteArray("\xff\xfe\x00\xd8\x00", 5));
        writeFile(folder + QStringLiteral("/1700000000000.md"), "");
        writeFile(folder + QStringLiteral("/1700000000001.md"), QByteArray("\xc3\x28\x00\xff|||\n---\n```", 16));
        session()->snapshot(d, QStringLiteral("versión buena"));
        session()->flushNow(true);
        HistoryDialog dlg(session(), d, win());
        auto *list = dlg.findChild<QListWidget *>();
        QVERIFY(list);
        for (int i = 0; i < list->count(); ++i)
            list->setCurrentRow(i);
        list->setCurrentRow(0); // the newest first, whatever else is in there
        QCOMPARE(dlg.findChild<QTextEdit *>()->toPlainText(), QStringLiteral("versión buena"));
    }

    void twoTabsOnTheSameFile()
    {
        const QString a = path("a.txt"), b = path("b.txt");
        writeFile(a, "texto a\n");
        writeFile(b, "texto b\n");
        open(b);
        append(QStringLiteral("sin guardar"));
        Document *db = win()->currentDoc();
        Document *da = open(a);
        QString err;
        QVERIFY(da->saveToFile(b, &err)); // "Save as" over the file of the other tab
        inkApp()->checkExternalChanges(win());
        QCOMPARE(db->contentText(), QStringLiteral("texto b\nsin guardar"));
        QCOMPARE(readFile(b), QByteArray("texto a\n"));
    }

    void zzQuittingWithAFullDiskAsks()
    {
#ifdef Q_OS_UNIX
        win()->newTab();
        append(QStringLiteral("no cabe y quiero salir"));
        {
            Answer cancel(0);
            FullDisk full(4);
            win()->close();
            QTest::qWait(50);
            QCOMPARE(cancel.asked.size(), 1);
        }
        QVERIFY(!inkApp()->isQuitting());
        QVERIFY(win()->isVisible());
        QCOMPARE(win()->currentDoc()->contentText(), QStringLiteral("no cabe y quiero salir"));
#endif
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir tmp;
    qputenv("TMPDIR", tmp.path().toUtf8()); // its socket apart from any other Inkling
    qputenv("XDG_DATA_HOME", (tmp.path() + QStringLiteral("/data")).toUtf8());
    qputenv("XDG_CONFIG_HOME", (tmp.path() + QStringLiteral("/config")).toUtf8());
    Settings::setFolder(tmp.path()); // Windows does not look at those variables
    qputenv("INKLING_SKIP_WELCOME", "1");
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    // The system's own have no fields that a test can fill in.
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    App app(argc, argv);
    // What a crash or a damaged disk may leave: closed notes without their list.
    const QString closed = Settings::dataDir() + QStringLiteral("/closed");
    QDir().mkpath(closed);
    {
        QFile f(closed + QStringLiteral("/0123456789abcdef.txt"));
        if (f.open(QIODevice::WriteOnly))
            f.write("Nota cerrada\ncon su texto");
        QFile list(closed + QStringLiteral("/closed.json"));
        if (list.open(QIODevice::WriteOnly))
            list.write("[{\"id\":\"012345");
    }
    if (!app.start({}, false))
        return 1;
    TestFiles t;
    t.dir = QFileInfo(tmp.path()).canonicalFilePath();
    const int r = QTest::qExec(&t, argc, argv);
    app.quitApp();
    // While it ends no other launch may hand its files over to it.
    if (!QDir::temp().entryList({QStringLiteral("inkling-*")}, QDir::System).isEmpty()) {
        fprintf(stderr, "FAIL!  : still listening after quitting\n");
        return 1;
    }
    return r;
}

#include "test_files.moc"
