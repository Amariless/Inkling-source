#include "document.h"
#include "images.h"
#include "settings.h"
#include "syntax.h"
#include "textops.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QPlainTextDocumentLayout>
#include <QSaveFile>
#include <QStringDecoder>
#include <QStringEncoder>
#include <QAbstractTextDocumentLayout>
#include <QTextBlock>
#include <QElapsedTimer>
#include <QTimer>

#ifdef Q_OS_UNIX
#include <sys/stat.h>
#include <unistd.h>
#endif

Document::Document(const QString &id, QObject *parent)
    : QObject(parent)
    , m_id(id)
{
}

bool Document::isModified() const
{
    return m_doc ? m_doc->isModified() : restoredModified;
}

bool Document::isEmpty() const
{
    return m_doc ? m_doc->isEmpty() : !contentHint;
}

QString Document::fileName() const
{
    return QFileInfo(path).fileName();
}

QString Document::displayName() const
{
    if (!customTitle.isEmpty())
        return customTitle;
    if (!path.isEmpty())
        return fileName();
    if (!autoTitle.isEmpty())
        return autoTitle;
    return QCoreApplication::translate("Inkling", "Untitled");
}

QString Document::suggestedFileName() const
{
    QString base = customTitle;
    if (base.isEmpty() && m_doc) {
        // The full first line, not the shortened tab title with its "…".
        for (QTextBlock b = m_doc->firstBlock(); b.isValid() && base.isEmpty(); b = b.next())
            base = b.text().simplified();
    }
    if (base.isEmpty())
        base = autoTitle;
    if (base.endsWith(QStringLiteral("…")))
        base.chop(1);
    static const QString bad = QStringLiteral("\\/:*?\"<>|#");
    for (QChar &c : base)
        if (bad.contains(c) || c.unicode() < 32)
            c = u' ';
    base = base.simplified();
    if (base.size() > 60) {
        // Cut at a word boundary and never leave dots before the extension.
        base = base.left(60);
        const int sp = int(base.lastIndexOf(u' '));
        if (sp > 30)
            base = base.left(sp);
    }
    while (base.endsWith(u'.') || base.endsWith(u' '))
        base.chop(1);
    if (base.isEmpty())
        base = QCoreApplication::translate("Inkling", "Untitled");
    if (!customTitle.isEmpty() && isCodePath(base))
        return base; // a tab called "script.py"
    return base + (mode == Mode::Rich ? QStringLiteral(".md") : QStringLiteral(".txt"));
}

namespace {
void prepare(QTextDocument *d, bool plain)
{
    d->setUndoRedoEnabled(false);
    if (plain)
        d->setDocumentLayout(new QPlainTextDocumentLayout(d));
    d->setDocumentMargin(plain ? 16 : 22);
    d->setIndentWidth(26);
}

QByteArray hashOf(const QByteArray &raw)
{
    return QCryptographicHash::hash(raw, QCryptographicHash::Sha1);
}

// A line of a file and the break that ends it: "", "\n", "\r\n", "\r" or
// U+2029, which Qt's documents cannot hold inside a line either.
struct SourceLine
{
    QString text;
    QString brk;
};

QList<SourceLine> sourceLines(const QString &s)
{
    QList<SourceLine> out;
    qsizetype from = 0;
    for (qsizetype i = 0; i < s.size(); ++i) {
        const QChar c = s[i];
        if (c != u'\n' && c != u'\r' && c != QChar::ParagraphSeparator)
            continue;
        const qsizetype len = c == u'\r' && i + 1 < s.size() && s[i + 1] == u'\n' ? 2 : 1;
        out.append({s.mid(from, i - from), s.mid(i, len)});
        i += len - 1;
        from = i + 1;
    }
    out.append({s.mid(from), QString()});
    return out;
}

QString breakOf(Document::Eol e)
{
    return e == Document::Eol::CRLF ? QStringLiteral("\r\n") : e == Document::Eol::CR ? QStringLiteral("\r") : QStringLiteral("\n");
}

bool hasOtherBreaks(const QString &s, Document::Eol eol)
{
    for (qsizetype i = 0; i < s.size(); ++i) {
        const QChar c = s[i];
        if (c == u'\r') {
            const bool pair = i + 1 < s.size() && s[i + 1] == u'\n';
            if (eol != (pair ? Document::Eol::CRLF : Document::Eol::CR))
                return true;
            i += pair;
        } else if (c == QChar::ParagraphSeparator || (c == u'\n' && eol != Document::Eol::LF)) {
            return true;
        }
    }
    return false;
}
} // namespace

// Every line break as "\n", which is how the text is handled inside.
QString Document::normalized(QString text)
{
    if (text.contains(u'\r')) {
        text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        text.replace(u'\r', u'\n');
    }
    text.replace(QChar::ParagraphSeparator, u'\n');
    return text;
}

namespace {
// Everything in the file, or an error: a file cut short by a network drive
// that went away must never pass for the whole of it.
bool readWhole(const QString &path, QByteArray *raw, QString *error)
{
    const QFileInfo fi(path);
    if (fi.exists() && !fi.isFile()) {
        // A pipe or a device: reading it could wait or go on forever.
        *error = QCoreApplication::translate("Inkling", "it is not a regular file");
        return false;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        *error = f.errorString();
        return false;
    }
    *raw = f.readAll();
    if (f.error() != QFileDevice::NoError) {
        *error = f.errorString();
        return false;
    }
    return true;
}

// Over the file itself, for when no other can take its place. If it does not
// fit, what was there is put back.
bool writeOver(const QString &path, const QByteArray &data, QString *error)
{
    QByteArray old;
    QFile f(path);
    if (!f.open(QIODevice::ReadWrite)) {
        *error = f.errorString();
        return false;
    }
    old = f.readAll();
    auto put = [&f](const QByteArray &bytes) {
        return f.seek(0) && f.write(bytes) == bytes.size() && f.flush() && f.resize(bytes.size());
    };
    if (f.error() == QFileDevice::NoError && put(data)) {
#ifdef Q_OS_UNIX
        ::fsync(f.handle());
#endif
        return true;
    }
    *error = f.errorString();
    f.unsetError();
    if (f.size() != old.size() || (f.seek(0) && f.readAll() != old)) {
        // Opened again: this one may still hold what could not be written.
        f.close();
        if (f.open(QIODevice::ReadWrite | QIODevice::Unbuffered))
            put(old);
    }
    return false;
}
} // namespace

QTextDocument *Document::makeDoc(Mode m)
{
    auto *d = new QTextDocument(this);
    prepare(d, m == Mode::Plain);
    if (m == Mode::Rich)
        images::install(d, [this] { return path.isEmpty() ? QString() : QFileInfo(path).absolutePath(); });
    return d;
}

Document::Loaded Document::readPlain(const QString &path, Eol fallback)
{
    Loaded l;
    const QFileInfo fi(path);
    l.mtime = fi.lastModified();
    l.size = fi.size();
    QByteArray raw;
    if (!readWhole(path, &raw, &l.error))
        return l;
    if (looksBinary(raw)) {
        l.error = QStringLiteral("binary");
        return l;
    }
    l.hash = hashOf(raw);
    QString text = decode(raw, &l.enc, &l.bom);
    raw = QByteArray(); // a big file is in memory three times otherwise
    l.eol = detectEol(text, fallback);
    if (hasOtherBreaks(text, l.eol))
        l.source = text;
    text = normalized(std::move(text));
    l.doc = new QTextDocument;
    prepare(l.doc, true);
    // The first screens are built here; the rest is appended in slices on
    // the GUI thread. Building it all first kept the window empty for
    // seconds, and the layout Qt makes for a whole document at once costs
    // more memory than one that grows.
    constexpr qsizetype kHead = 256 * 1024;
    const qsizetype cut = text.size() > kHead ? text.indexOf(u'\n', kHead) : -1;
    if (cut < 0) {
        l.doc->setPlainText(text);
    } else {
        l.doc->setPlainText(text.left(cut));
        l.rest = std::move(text);
        l.restPos = cut;
    }
    return l;
}

void Document::adopt(Loaded &l)
{
    QTextDocument *d = l.doc;
    l.doc = nullptr;
    mode = Mode::Plain;
    enc = l.enc;
    bom = l.bom;
    eol = l.eol;
    d->setParent(this);
    d->documentLayout();
    d->setModified(false);
    install(d);
    m_source = l.source;
    m_sourceEol = l.eol;
    m_base = QString();
    m_diskHash = l.hash;
    unreadable = false;
    diskMtime = l.mtime;
    diskSize = l.size;
    if (l.restPos > 0 && l.restPos < l.rest.size()) {
        m_rest = std::move(l.rest);
        m_restPos = l.restPos;
        // So the editor sizes things (spelling) for the whole file.
        d->setProperty("fullLength", qint64(m_rest.size()));
        if (!m_fillTimer) {
            m_fillTimer = new QTimer(this);
            m_fillTimer->setInterval(0);
            connect(m_fillTimer, &QTimer::timeout, this, [this] { fillSome(40); });
        }
        m_fillTimer->start();
    } else {
        d->setUndoRedoEnabled(true);
    }
}

int Document::fillPercent() const
{
    return m_rest.isEmpty() ? 100 : int(m_restPos * 100 / m_rest.size());
}

void Document::finishFilling()
{
    if (isFilling())
        fillSome(-1);
}

void Document::fillSome(qint64 budgetMs)
{
    if (!m_doc || m_rest.isEmpty())
        return;
    QElapsedTimer t;
    t.start();
    QTextCursor c(m_doc);
    m_appending = true;
    while (m_restPos < m_rest.size()) {
        // Whole lines, about 128 K characters at a time; each slice starts
        // with the line break that ends the text before it.
        qsizetype end = budgetMs < 0 ? -1 : m_rest.indexOf(u'\n', qMin(m_rest.size(), m_restPos + 128 * 1024));
        if (end < 0)
            end = m_rest.size();
        c.movePosition(QTextCursor::End);
        c.insertText(QStringView(m_rest).mid(m_restPos, end - m_restPos).toString());
        m_doc->setModified(false); // appending what is on disk is no change
        m_restPos = end;
        if (budgetMs >= 0 && t.elapsed() >= budgetMs)
            break;
    }
    m_appending = false;
    if (m_restPos < m_rest.size()) {
        if (fillPercent() != m_lastPercent)
            Q_EMIT filling(m_lastPercent = fillPercent());
        return;
    }
    m_rest = QString();
    m_restPos = 0;
    m_fillTimer->stop();
    m_doc->setProperty("fullLength", QVariant());
    m_doc->setUndoRedoEnabled(true);
    m_doc->setModified(false);
    m_lastUndoSteps = m_doc->availableUndoSteps() + m_doc->availableRedoSteps() * 100000;
    Q_EMIT filled();
}

void Document::install(QTextDocument *d)
{
    QTextDocument *old = m_doc;
    m_doc = d;
    m_languageOf.clear();
    m_lastUndoSteps = d->availableUndoSteps() + d->availableRedoSteps() * 100000;
    connect(d, &QTextDocument::contentsChange, this, [this](int, int removed, int added) {
        // Spell checking re-lays out text as (pos, n, n) without editing it.
        // Real edits change the length or touch the undo stack.
        if (!m_doc || m_appending)
            return;
        const int steps = m_doc->availableUndoSteps() + m_doc->availableRedoSteps() * 100000;
        if (removed == added && steps == m_lastUndoSteps)
            return;
        m_lastUndoSteps = steps;
        ++serial;
        if (isUntitled())
            updateAutoTitle();
        Q_EMIT contentChanged();
    });
    connect(d, &QTextDocument::modificationChanged, this, [this](bool m) {
        if (!m_appending)
            Q_EMIT modifiedChanged(m);
    });
    if (isUntitled())
        updateAutoTitle();
    if (old) {
        // Replaced (reloaded, converted) before the rest was appended.
        if (old != d && !m_rest.isEmpty()) {
            m_rest = QString();
            m_restPos = 0;
            if (m_fillTimer)
                m_fillTimer->stop();
        }
        Q_EMIT documentReplaced(old);
        old->deleteLater();
    }
}

void Document::setContent(const QString &text, Mode m, const md::Style &st, bool modified)
{
    mode = m;
    m_source = m_base = QString();
    QTextDocument *d = makeDoc(m);
    if (m == Mode::Rich)
        md::load(d, text, st);
    else
        d->setPlainText(text);
    // Change notifications need a layout; creating it after loading avoids
    // re-laying out the text once per inserted run.
    d->documentLayout();
    d->setUndoRedoEnabled(true);
    d->setModified(modified);
    install(d);
}

void Document::updateAutoTitle()
{
    QString t;
    int n = 0;
    for (QTextBlock b = m_doc->firstBlock(); b.isValid() && n < 20; b = b.next(), ++n) {
        t = b.text().simplified();
        if (!t.isEmpty())
            break;
    }
    t.remove(QChar::ObjectReplacementCharacter);
    if (t.size() > 40)
        t = t.left(38).trimmed() + QStringLiteral("…");
    if (t != autoTitle) {
        autoTitle = t;
        contentHint = !t.isEmpty();
        Q_EMIT titleChanged();
    }
}

QString Document::contentText() const
{
    if (!m_doc)
        return {};
    if (mode == Mode::Rich)
        return md::save(m_doc);
    // A big file still being appended: what is shown plus what is to come,
    // so nothing that reads the text (saving, the session, history) ever
    // gets it cut short.
    // Not toPlainText(), which turns no-break spaces into ordinary ones.
    QString text = m_doc->toRawText();
    text.replace(QChar::ParagraphSeparator, u'\n');
    if (isFilling())
        text += QStringView(m_rest).mid(m_restPos);
    return text;
}

void Document::setModified(bool m)
{
    if (m_doc)
        m_doc->setModified(m);
    restoredModified = m;
}

bool Document::looksBinary(const QByteArray &raw)
{
    const qsizetype n = qMin<qsizetype>(raw.size(), 8000);
    if (raw.startsWith("\xFF\xFE") || raw.startsWith("\xFE\xFF"))
        return false;
    return QByteArrayView(raw.constData(), n).contains('\0');
}

QString Document::decode(const QByteArray &raw, Enc *enc, bool *bom)
{
    *bom = false;
    if (raw.startsWith("\xEF\xBB\xBF")) {
        QStringDecoder d(QStringConverter::Utf8, QStringConverter::Flag::Stateless);
        const QString s = d(QByteArrayView(raw).sliced(3));
        if (!d.hasError()) {
            *enc = Enc::Utf8;
            *bom = true;
            return s;
        }
    }
    if (raw.startsWith("\xFF\xFE")) {
        *enc = Enc::Utf16LE;
        *bom = true;
        QStringDecoder d(QStringConverter::Utf16LE);
        return d(QByteArrayView(raw.constData() + 2, raw.size() - 2));
    }
    if (raw.startsWith("\xFE\xFF")) {
        *enc = Enc::Utf16BE;
        *bom = true;
        QStringDecoder d(QStringConverter::Utf16BE);
        return d(QByteArrayView(raw.constData() + 2, raw.size() - 2));
    }
    QStringDecoder utf8(QStringConverter::Utf8, QStringConverter::Flag::Stateless);
    QString s = utf8(raw);
    if (!utf8.hasError()) {
        *enc = Enc::Utf8;
        return s;
    }
#ifdef Q_OS_WIN
    *enc = Enc::System;
    QStringDecoder sys(QStringConverter::System);
    return sys(raw);
#else
    *enc = Enc::Latin1;
    return QString::fromLatin1(raw);
#endif
}

static QStringConverter::Encoding converter(Document::Enc enc)
{
    switch (enc) {
    case Document::Enc::Utf8: break;
    case Document::Enc::Utf16LE: return QStringConverter::Utf16LE;
    case Document::Enc::Utf16BE: return QStringConverter::Utf16BE;
    case Document::Enc::Latin1: return QStringConverter::Latin1;
    case Document::Enc::System: return QStringConverter::System;
    }
    return QStringConverter::Utf8;
}

QByteArray Document::encode(const QString &text, Enc enc, bool bom)
{
    QStringEncoder encoder(converter(enc), bom ? QStringConverter::Flag::WriteBom : QStringConverter::Flag::Default);
    return encoder(text);
}

bool Document::canEncode(const QString &text, Enc enc)
{
    if (enc != Enc::Latin1 && enc != Enc::System)
        return true;
    const QByteArray data = encode(text, enc, false);
    if (enc == Enc::Latin1)
        return QString::fromLatin1(data) == text;
    QStringDecoder sys(QStringConverter::System);
    return QString(sys(data)) == text;
}

Document::Eol Document::detectEol(const QString &raw, Eol fallback)
{
    const qsizetype n = raw.size();
    int crlf = 0, lf = 0, cr = 0;
    for (qsizetype i = 0; i < n; ++i) {
        if (raw[i] == u'\r') {
            if (i + 1 < raw.size() && raw[i + 1] == u'\n') {
                ++crlf;
                ++i;
            } else {
                ++cr;
            }
        } else if (raw[i] == u'\n') {
            ++lf;
        }
    }
    if (!crlf && !lf && !cr)
        return fallback;
    if (crlf >= lf && crlf >= cr)
        return Eol::CRLF;
    if (cr > lf)
        return Eol::CR;
    return Eol::LF;
}

Document::Eol Document::defaultEol()
{
    const QString &e = cfg().defaultEol;
    if (e == u"lf")
        return Eol::LF;
    if (e == u"crlf")
        return Eol::CRLF;
#ifdef Q_OS_WIN
    return Eol::CRLF;
#else
    return Eol::LF;
#endif
}

namespace {
bool isMarkdownSuffix(const QString &suffix)
{
    static const QStringList rich = {QStringLiteral("md"), QStringLiteral("markdown"), QStringLiteral("mdown"),
                                     QStringLiteral("mkd"), QStringLiteral("mkdn")};
    return rich.contains(suffix.toLower());
}
} // namespace

Document::Mode Document::modeForPath(const QString &path, qint64 size)
{
    if (size > qint64(cfg().largeFileMB) * 1024 * 1024)
        return Mode::Plain;
    if (isCodePath(path))
        return Mode::Plain;
    const auto chosen = cfg().fileModes.constFind(QFileInfo(path).absoluteFilePath());
    if (chosen != cfg().fileModes.cend())
        return *chosen == u"rich" ? Mode::Rich : Mode::Plain;
    return isMarkdownSuffix(QFileInfo(path).suffix()) ? Mode::Rich : Mode::Plain;
}

bool Document::isCodePath(const QString &path)
{
    return !path.isEmpty() && syntax::languageForName(QFileInfo(path).fileName()) >= 0;
}

int Document::codeLanguage() const
{
    if (mode != Mode::Plain)
        return -1;
    const QString name = path.isEmpty() ? customTitle : QFileInfo(path).fileName();
    if (name.isEmpty())
        return -1;
    if (!m_doc)
        return syntax::languageForName(name);
    if (name != m_languageOf) {
        QString head;
        for (QTextBlock b = m_doc->begin(); b.isValid() && b.blockNumber() < 60 && head.size() < 4000; b = b.next())
            head += b.text().left(1000) + u'\n';
        m_languageOf = name;
        m_language = syntax::languageForFile(name, head);
    }
    return m_language;
}

QString Document::pathForMode(const QString &path, Mode mode)
{
    const QFileInfo fi(path);
    const QString suffix = fi.suffix();
    QString wanted;
    if (mode == Mode::Rich && suffix.compare(u"txt", Qt::CaseInsensitive) == 0)
        wanted = QStringLiteral("md");
    else if (mode == Mode::Plain && isMarkdownSuffix(suffix))
        wanted = QStringLiteral("txt");
    if (wanted.isEmpty() || fi.completeBaseName().isEmpty())
        return path;
    return fi.dir().filePath(fi.completeBaseName() + u'.' + wanted);
}

QString Document::encName(Enc e, bool bom)
{
    switch (e) {
    case Enc::Utf8: return bom ? QStringLiteral("UTF-8 BOM") : QStringLiteral("UTF-8");
    case Enc::Utf16LE: return QStringLiteral("UTF-16 LE");
    case Enc::Utf16BE: return QStringLiteral("UTF-16 BE");
    case Enc::Latin1: return QStringLiteral("ISO-8859-1");
    case Enc::System: return QStringLiteral("ANSI");
    }
    return {};
}

QString Document::eolName(Eol e)
{
    switch (e) {
    case Eol::LF: return QStringLiteral("LF");
    case Eol::CRLF: return QStringLiteral("CRLF");
    case Eol::CR: return QStringLiteral("CR");
    }
    return {};
}

bool Document::loadFile(const md::Style &st, QString *error, bool allowBinary)
{
    QByteArray raw;
    if (!readWhole(path, &raw, error))
        return false;
    if (!allowBinary && looksBinary(raw)) {
        *error = QStringLiteral("binary");
        return false;
    }
    const QString source = decode(raw, &enc, &bom);
    take(raw, source, modeForPath(path, raw.size()), st);
    return true;
}

// The same file read as another encoding.
bool Document::reopenAs(Enc e, bool withBom, const md::Style &st, QString *error)
{
    QByteArray raw;
    if (!readWhole(path, &raw, error))
        return false;
    QStringDecoder d(converter(e));
    const QString source = d(raw);
    enc = e;
    bom = withBom;
    take(raw, source, mode, st);
    return true;
}

void Document::take(const QByteArray &raw, const QString &source, Mode m, const md::Style &st)
{
    eol = detectEol(source, defaultEol());
    setContent(normalized(source), m, st, false);
    setSource(source, eol);
    m_diskHash = hashOf(raw);
    unreadable = false;
    refreshDiskStamp();
}

// All of it or nothing: a new file takes the place of the old one in a single
// step, with its owner and permissions. A file with several names (hard
// links), one whose owner cannot be given to the new one or one in a folder
// that takes no new files is written over itself.
bool Document::writeFile(const QString &target, const QByteArray &data, QString *error)
{
    const QFileInfo fi(target);
    const bool canGoOver = fi.isFile() && fi.isWritable();
#ifdef Q_OS_UNIX
    struct stat st = {};
    const bool known = canGoOver && ::stat(QFile::encodeName(target).constData(), &st) == 0;
    if (known && st.st_nlink > 1)
        return writeOver(target, data, error);
#endif
    QSaveFile f(target);
    if (!f.open(QIODevice::WriteOnly)) {
        *error = f.errorString();
        return canGoOver && writeOver(target, data, error);
    }
#ifdef Q_OS_UNIX
    struct stat now = {};
    if (known && ::fstat(f.handle(), &now) == 0) {
        if ((now.st_uid != st.st_uid || now.st_gid != st.st_gid) && ::fchown(f.handle(), st.st_uid, st.st_gid) != 0) {
            f.cancelWriting();
            f.commit();
            return writeOver(target, data, error);
        }
        [[maybe_unused]] const int r = ::fchmod(f.handle(), st.st_mode & 07777);
    }
#endif
    if (f.write(data) != data.size() || !f.commit()) {
        *error = f.errorString();
        return false;
    }
    return true;
}

// The text as it goes into the file. Markdown can be written in several ways
// ("*" or "-" for a list) and a file can mix line breaks: the lines nobody
// touched stay exactly as they were, and only the others are written our way.
QString Document::fileText(QString *breaks) const
{
    const QString now = contentText();
    const QString brk = breakOf(eol);
    const auto plainWay = [&] {
        if (breaks)
            *breaks = eol == Eol::LF ? now : QString(now).replace(u'\n', brk);
        return now;
    };
    if (m_source.isNull())
        return plainWay();

    const auto asSaved = [this](const QString &text) {
        if (mode == Mode::Plain)
            return text;
        QTextDocument d;
        d.setUndoRedoEnabled(false);
        md::load(&d, text, md::Style());
        return md::save(&d);
    };
    if (m_base.isNull())
        m_base = asSaved(normalized(m_source));
    if (now == m_base && eol == m_sourceEol) {
        if (breaks)
            *breaks = m_source;
        return normalized(m_source);
    }
    const QList<SourceLine> src = sourceLines(m_source);
    const QStringList base = m_base.split(u'\n');
    if (src.size() != base.size())
        return plainWay();

    // New list items get the marker the file already uses.
    static const QRegularExpression ours(QStringLiteral("^((?:> )*\\s*)-(?= |$)")), theirs(QStringLiteral("^[>\\s]*([*+])(?= |$)"));
    QString marker;
    if (mode == Mode::Rich)
        for (qsizetype i = 0; i < src.size() && marker.isEmpty(); ++i)
            if (src[i].text != base[i] && ours.match(base[i]).hasMatch())
                marker = theirs.match(src[i].text).captured(1);

    const bool keepBreaks = eol == m_sourceEol;
    const QList<ops::DiffLine> diff = ops::diffLines(base, now.split(u'\n'));
    QStringList lines, ends;
    qsizetype i = 0;
    for (const ops::DiffLine &d : diff) {
        if (d.kind == ops::DiffLine::Removed) {
            ++i;
            continue;
        }
        if (d.kind == ops::DiffLine::Same) {
            lines << src[i].text;
            ends << (keepBreaks && !src[i].brk.isEmpty() ? src[i].brk : brk);
            ++i;
        } else {
            QString t = d.text;
            if (!marker.isEmpty())
                t.replace(ours, QStringLiteral("\\1") + marker);
            lines << t;
            ends << brk;
        }
    }
    const QString text = lines.join(u'\n');
    // Out of its place a line may mean something else: then all of it our way.
    if (mode == Mode::Rich && asSaved(text) != now)
        return plainWay();
    if (breaks) {
        breaks->clear();
        for (qsizetype k = 0; k < lines.size(); ++k) {
            *breaks += lines[k];
            if (k + 1 < lines.size())
                *breaks += ends[k];
        }
    }
    return text;
}

void Document::setSource(const QString &text, Eol sourceEol)
{
    const bool needed = mode == Mode::Rich || hasOtherBreaks(text, sourceEol);
    m_source = needed ? (text.isNull() ? QStringLiteral("") : text) : QString();
    m_sourceEol = sourceEol;
    m_base = QString();
}

// For a note brought back with unsaved changes: how its file writes the rest.
void Document::readSource()
{
    QByteArray raw;
    QString error;
    if (path.isEmpty() || diskChangedSinceStamp() || !readWhole(path, &raw, &error))
        return;
    m_diskHash = hashOf(raw);
    Enc e;
    bool b;
    const QString text = decode(raw, &e, &b);
    setSource(text, detectEol(text, eol));
}

bool Document::saveToFile(const QString &target, QString *error)
{
    // Never a file cut short: whatever path leads here, all of it first.
    finishFilling();
    QString text;
    fileText(&text);
    const QByteArray data = encode(text, enc, bom);
    if (!writeFile(target, data, error))
        return false;
    setSource(text, eol);
    if (!m_source.isNull())
        m_base = contentText();
    m_diskHash = hashOf(data);
    unreadable = false;
    const bool renamed = path != target;
    path = target;
    customTitle.clear();
    setModified(false);
    refreshDiskStamp();
    if (renamed)
        Q_EMIT titleChanged();
    Q_EMIT metaChanged();
    return true;
}

void Document::switchMode(Mode m, const md::Style &st)
{
    if (m == mode || !m_doc)
        return;
    QString breaks;
    const QString text = fileText(&breaks);
    const bool mod = m_doc->isModified();
    setContent(text, m, st, mod);
    setSource(breaks, eol);
    ++serial;
    Q_EMIT metaChanged();
}

void Document::refreshDiskStamp()
{
    const QFileInfo fi(path);
    diskMtime = fi.exists() ? fi.lastModified() : QDateTime();
    diskSize = fi.exists() ? fi.size() : -1;
}

bool Document::diskChangedSinceStamp() const
{
    if (path.isEmpty())
        return false;
    const QFileInfo fi(path);
    if (!fi.exists())
        return diskSize >= 0;
    return fi.lastModified() != diskMtime || fi.size() != diskSize;
}

// Really different, not just touched or given another date by the server.
bool Document::fileChanged()
{
    if (!diskChangedSinceStamp())
        return false;
    QByteArray raw;
    QString error;
    if (m_diskHash.isEmpty() || QFileInfo(path).size() != diskSize || !readWhole(path, &raw, &error) || hashOf(raw) != m_diskHash)
        return true;
    refreshDiskStamp();
    return false;
}
