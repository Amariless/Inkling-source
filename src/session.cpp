#include "session.h"
#include "document.h"
#include "settings.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>

namespace {
qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Saved versions are named after their moment; 0 for any other file.
qint64 snapshotTime(const QString &file)
{
    bool ok = false;
    const qint64 ms = QFileInfo(file).completeBaseName().toLongLong(&ok);
    return ok ? ms : 0;
}
} // namespace

// ============================================================================
// AsyncWriter

AsyncWriter::AsyncWriter()
    : m_thread([this] { run(); })
{
}

AsyncWriter::~AsyncWriter()
{
    {
        std::lock_guard<std::mutex> lk(m_mutex);
        m_stop = true;
    }
    m_cv.notify_all();
    m_thread.join();
}

void AsyncWriter::push(Job j)
{
    {
        std::lock_guard<std::mutex> lk(m_mutex);
        // A newer write for the same file replaces a pending one.
        if (j.kind == Job::Write) {
            for (auto it = m_queue.rbegin(); it != m_queue.rend(); ++it) {
                if (it->path == j.path) {
                    if (it->kind == Job::Write) {
                        it->data = std::move(j.data);
                        return;
                    }
                    break;
                }
            }
        }
        m_queue.push_back(std::move(j));
    }
    m_cv.notify_one();
}

void AsyncWriter::write(const QString &path, QByteArray data) { push({Job::Write, path, std::move(data)}); }
void AsyncWriter::remove(const QString &path, const QString &unlessFailed) { push({Job::Remove, path, {}, 0, unlessFailed}); }
void AsyncWriter::removeTree(const QString &dir) { push({Job::RemoveTree, dir, {}}); }
void AsyncWriter::prune(const QString &dir, int keep) { push({Job::Prune, dir, {}, keep}); }

void AsyncWriter::setResultHandler(ResultHandler f)
{
    std::lock_guard<std::mutex> lk(m_mutex);
    m_onResult = std::move(f);
}

bool AsyncWriter::allWritten(const QString &folder)
{
    std::lock_guard<std::mutex> lk(m_mutex);
    return std::none_of(m_unwritten.cbegin(), m_unwritten.cend(), [&](const QString &p) { return p.startsWith(folder); });
}

void AsyncWriter::flush()
{
    std::unique_lock<std::mutex> lk(m_mutex);
    m_idle.wait(lk, [this] { return m_queue.empty() && !m_busy; });
}

void AsyncWriter::run()
{
    for (;;) {
        Job job;
        {
            std::unique_lock<std::mutex> lk(m_mutex);
            m_cv.wait(lk, [this] { return m_stop || !m_queue.empty(); });
            if (m_queue.empty() && m_stop)
                return;
            job = std::move(m_queue.front());
            m_queue.pop_front();
            m_busy = true;
        }
        switch (job.kind) {
        case Job::Write: {
            QDir().mkpath(QFileInfo(job.path).absolutePath());
            QString error;
            const bool ok = Document::writeFile(job.path, job.data, &error);
            if (ok)
                m_unwritten.remove(job.path);
            else
                m_unwritten.insert(job.path);
            ResultHandler report;
            {
                std::lock_guard<std::mutex> lk(m_mutex);
                report = m_onResult;
            }
            if (report)
                report(job.path, ok, error);
            break;
        }
        case Job::Remove: {
            // The only copy left stays when the one replacing it was not written.
            if (job.unlessFailed.isEmpty() || !m_unwritten.contains(job.unlessFailed))
                QFile::remove(job.path);
            m_unwritten.remove(job.path);
            ResultHandler report;
            {
                std::lock_guard<std::mutex> lk(m_mutex);
                report = m_onResult;
            }
            if (report)
                report(job.path, true, QString());
            break;
        }
        case Job::RemoveTree:
            QDir(job.path).removeRecursively();
            break;
        case Job::Prune: {
            QDir d(job.path);
            int n = 0;
            for (const QString &f : d.entryList(QDir::Files, QDir::Name | QDir::Reversed))
                if (snapshotTime(f) > 0 && ++n > job.keep)
                    d.remove(f);
            break;
        }
        }
        {
            std::lock_guard<std::mutex> lk(m_mutex);
            m_busy = false;
            if (m_queue.empty())
                m_idle.notify_all();
        }
    }
}

// ============================================================================
// Session

Session::Session(QObject *parent)
    : QObject(parent)
    , m_root(Settings::dataDir())
{
    QDir().mkpath(m_root + QStringLiteral("/session/docs"));
    m_writer.setResultHandler([this](const QString &path, bool ok, const QString &error) {
        QMetaObject::invokeMethod(this, [this, path, ok, error] {
            // Only the session (notes and their index) and the closed notes
            // count; the warning stays until every file that failed has been
            // written.
            const bool closed = path.startsWith(m_root + QStringLiteral("/closed/"));
            if (!closed && !path.startsWith(m_root + QStringLiteral("/session/")))
                return;
            if (closed && ok)
                m_closedText.remove(QFileInfo(path).completeBaseName());
            if (ok)
                m_failing.remove(path);
            else
                m_failing.insert(path);
            if (!m_failing.isEmpty() && !m_retryTimer.isActive())
                m_retryTimer.start();
            const bool failing = !m_failing.isEmpty();
            if (failing == !m_storageError.isEmpty())
                return;
            m_storageError = failing ? (error.isEmpty() ? QStringLiteral("?") : error) : QString();
            Q_EMIT storageErrorChanged(m_storageError);
        }, Qt::QueuedConnection);
    });
    // Writes that failed are tried again until they work.
    m_retryTimer.setSingleShot(true);
    m_retryTimer.setInterval(5000);
    connect(&m_retryTimer, &QTimer::timeout, this, [this] {
        for (const QString &path : std::as_const(m_failing))
            if (Document *d = m_written.value(path))
                m_pending.insert(d, d);
        for (auto it = m_closedText.cbegin(); it != m_closedText.cend(); ++it) {
            m_writer.write(closedPath(it.key()), it.value().toUtf8());
            m_writer.remove(contentPath(it.key()), closedPath(it.key()));
        }
        if (m_failing.contains(m_root + QStringLiteral("/closed/closed.json")))
            writeClosed();
        flushDocs(); // also rewrites the index
    });
    m_docTimer.setSingleShot(true);
    m_metaTimer.setSingleShot(true);
    connect(&m_docTimer, &QTimer::timeout, this, &Session::flushDocs);
    connect(&m_metaTimer, &QTimer::timeout, this, &Session::writeMeta);
}

Session::~Session()
{
    m_writer.setResultHandler({});
    m_writer.flush();
}

QString Session::contentPath(const QString &id) const
{
    return m_root + QStringLiteral("/session/docs/") + id + QStringLiteral(".txt");
}

QString Session::closedPath(const QString &id) const
{
    return m_root + QStringLiteral("/closed/") + id + QStringLiteral(".txt");
}

bool Session::hasContent(const QString &id) const
{
    return QFile::exists(contentPath(id));
}

QString Session::readContent(const QString &id) const
{
    return QString::fromUtf8(readAll(contentPath(id)));
}

QJsonObject Session::load()
{
    QJsonObject root = QJsonDocument::fromJson(readAll(m_root + QStringLiteral("/session/session.json"))).object();
    const QJsonObject docs = root.value(QStringLiteral("docs")).toObject();
    for (auto it = docs.begin(); it != docs.end(); ++it)
        m_stored.insert(it.key(), it.value().toObject().value(QStringLiteral("content")).toBool() && hasContent(it.key()));

    const QJsonArray closed = QJsonDocument::fromJson(readAll(m_root + QStringLiteral("/closed/closed.json"))).array();
    for (const QJsonValue &v : closed) {
        const QJsonObject o = v.toObject();
        Closed c;
        c.id = o.value(QStringLiteral("id")).toString();
        c.title = o.value(QStringLiteral("title")).toString();
        c.path = o.value(QStringLiteral("path")).toString();
        c.mode = o.value(QStringLiteral("mode")).toString();
        c.enc = o.value(QStringLiteral("enc")).toInt();
        c.bom = o.value(QStringLiteral("bom")).toBool();
        c.eol = o.value(QStringLiteral("eol")).toInt();
        c.modified = o.value(QStringLiteral("modified")).toBool();
        c.hasContent = o.value(QStringLiteral("hasContent")).toBool();
        c.closedAt = qint64(o.value(QStringLiteral("closedAt")).toDouble());
        c.cursor = o.value(QStringLiteral("cursor")).toInt();
        c.mtime = qint64(o.value(QStringLiteral("mtime")).toDouble());
        c.size = qint64(o.value(QStringLiteral("size")).toDouble(-1));
        if (!c.id.isEmpty())
            m_closed.append(c);
    }
    // Text that is there without being on the list (a crash in between, a
    // damaged list): back on it as notes.
    QSet<QString> listed;
    for (const Closed &c : std::as_const(m_closed))
        listed.insert(c.id);
    const QDir closedDir(m_root + QStringLiteral("/closed"));
    for (const QFileInfo &fi : closedDir.entryInfoList({QStringLiteral("*.txt")}, QDir::Files)) {
        const QString id = fi.completeBaseName();
        if (listed.contains(id) || docs.contains(id) || fi.size() == 0)
            continue;
        Closed c;
        c.id = id;
        const QString text = QString::fromUtf8(readAll(fi.filePath())).trimmed();
        c.title = text.left(text.indexOf(u'\n')).simplified().left(40);
        c.mode = QStringLiteral("rich");
        c.eol = int(Document::defaultEol());
        c.hasContent = true;
        c.closedAt = fi.lastModified().toMSecsSinceEpoch();
        m_closed.append(c);
    }
    std::stable_sort(m_closed.begin(), m_closed.end(), [](const Closed &a, const Closed &b) { return a.closedAt > b.closedAt; });
    return root;
}

QStringList Session::orphanIds(const QJsonObject &root) const
{
    const QJsonObject docs = root.value(QStringLiteral("docs")).toObject();
    QStringList out;
    const QDir d(m_root + QStringLiteral("/session/docs"));
    for (const QString &f : d.entryList({QStringLiteral("*.txt")}, QDir::Files)) {
        const QString id = f.left(f.size() - 4);
        if (!docs.contains(id) && QFileInfo(d.filePath(f)).size() > 0)
            out << id;
    }
    return out;
}

int Session::delayFor(const Document *d) const
{
    const int size = d->isLoaded() ? d->text()->characterCount() : 0;
    return qMin(8000, cfg().autosaveMs + size / 2000);
}

void Session::touch(Document *d)
{
    m_pending.insert(d, d);
    const qint64 now = nowMs();
    if (!m_docTimer.isActive()) {
        m_firstPending = now;
        m_docTimer.start(delayFor(d));
    } else if (now - m_firstPending < 3000) {
        // Keep postponing while typing, but never for more than ~3 s.
        m_docTimer.start(delayFor(d));
    }
}

void Session::metaChanged()
{
    if (!m_metaTimer.isActive())
        m_metaTimer.start(1500);
}

void Session::flushDocs()
{
    const qint64 now = nowMs();
    for (auto it = m_pending.cbegin(); it != m_pending.cend(); ++it) {
        Document *d = it.value();
        if (!d || !d->isLoaded())
            continue;
        const QString id = d->id();
        const bool need = d->isUntitled() || d->isModified();
        QString text;
        if (need) {
            text = d->contentText();
            m_writer.write(contentPath(id), text.toUtf8());
            m_written.insert(contentPath(id), d);
            m_stored[id] = true;
            d->sessionSerial = d->serial;
        } else if (m_stored.value(id)) {
            m_writer.remove(contentPath(id));
            m_stored[id] = false;
        }
        if (cfg().historyEnabled && d->serial != d->snapshotSerial
            && now - d->lastSnapshotMs >= qint64(cfg().historyMinutes) * 60000) {
            if (text.isNull())
                text = d->contentText();
            if (!text.isEmpty())
                snapshot(d, text);
        }
    }
    m_pending.clear();
    writeMeta();
}

void Session::writeMeta()
{
    if (!m_layout || m_frozen)
        return;
    QJsonObject root = m_layout();
    root.insert(QStringLiteral("version"), 1);
    // Mark which documents have their text in the session folder.
    QJsonObject docs = root.value(QStringLiteral("docs")).toObject();
    for (auto it = docs.begin(); it != docs.end(); ++it) {
        QJsonObject o = it.value().toObject();
        o.insert(QStringLiteral("content"), m_stored.value(it.key()));
        it.value() = o;
    }
    root.insert(QStringLiteral("docs"), docs);
    m_writer.write(m_root + QStringLiteral("/session/session.json"), QJsonDocument(root).toJson(QJsonDocument::Compact));
}

void Session::flushNow(bool wait)
{
    m_docTimer.stop();
    flushDocs();
    m_metaTimer.stop();
    if (wait)
        m_writer.flush();
}

bool Session::allWritten()
{
    m_writer.flush();
    return m_writer.allWritten(m_root + QStringLiteral("/session/docs/")) && m_writer.allWritten(m_root + QStringLiteral("/closed/"));
}

void Session::forget(const QString &id, bool keepHistory, const QString &unlessFailed)
{
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        if (!it.value() || it.value()->id() == id)
            it = m_pending.erase(it);
        else
            ++it;
    }
    m_writer.remove(contentPath(id), unlessFailed);
    m_written.remove(contentPath(id));
    m_stored.remove(id);
    if (!keepHistory)
        m_writer.removeTree(m_root + QStringLiteral("/history/") + id);
    metaChanged();
}

void Session::pushClosed(Document *d)
{
    QString content;
    if (d->isLoaded()) {
        if (d->isUntitled() || d->isModified() || d->text()->characterCount() < 4 * 1024 * 1024)
            content = d->contentText();
    } else if (m_stored.value(d->id()) || hasContent(d->id())) {
        m_writer.flush();
        content = readContent(d->id());
    }
    if (d->isUntitled() && content.trimmed().isEmpty()) {
        forget(d->id(), false);
        return;
    }
    Closed c;
    c.id = d->id();
    c.title = d->displayName();
    c.path = d->path;
    c.mode = d->mode == Document::Mode::Rich ? QStringLiteral("rich") : QStringLiteral("plain");
    c.enc = int(d->enc);
    c.bom = d->bom;
    c.eol = int(d->eol);
    c.modified = d->isModified();
    c.hasContent = !content.isNull();
    c.closedAt = nowMs();
    c.cursor = d->cursorPos;
    c.mtime = d->diskMtime.isValid() ? d->diskMtime.toMSecsSinceEpoch() : 0;
    c.size = d->diskSize;
    if (c.hasContent) {
        m_closedText.insert(c.id, content); // until it is known to be on the disk
        m_writer.write(closedPath(c.id), content.toUtf8());
    }
    m_closed.removeIf([&](const Closed &x) { return x.id == c.id; });
    m_closed.prepend(c);
    trimClosed();
    forget(d->id(), true, c.hasContent ? closedPath(c.id) : QString());
    writeClosed();
}

void Session::dropClosed(const QString &id, const QString &unlessFailed)
{
    m_closedText.remove(id);
    m_writer.remove(closedPath(id), unlessFailed);
}

// Past the limit the oldest go first. Notes that were never saved as a file
// stay at least a day, however many were closed at once.
bool Session::trimClosed()
{
    const qint64 today = nowMs() - 24LL * 3600 * 1000;
    bool changed = false;
    for (int i = int(m_closed.size()) - 1; i >= 0 && m_closed.size() > cfg().closedMax; --i) {
        const Closed c = m_closed[i];
        if (cfg().closedMax > 0 && c.hasContent && (c.path.isEmpty() || c.modified) && c.closedAt > today)
            continue;
        dropClosed(c.id);
        m_writer.removeTree(m_root + QStringLiteral("/history/") + c.id);
        m_closed.removeAt(i);
        changed = true;
    }
    return changed;
}

bool Session::takeClosed(int index, Closed *out, QString *content)
{
    if (index < 0 || index >= m_closed.size())
        return false;
    m_writer.flush();
    *out = m_closed.takeAt(index);
    *content = !out->hasContent ? QString()
        : m_closedText.contains(out->id) ? m_closedText.value(out->id) : QString::fromUtf8(readAll(closedPath(out->id)));
    return true;
}

void Session::closedTaken(const Closed &c, Document *d)
{
    // The closed copy goes once the note is in the session again.
    if (d) {
        m_pending.insert(d, d);
        flushDocs();
    }
    dropClosed(c.id, d ? contentPath(d->id()) : QString());
    writeClosed();
}

void Session::purgeClosed()
{
    const qint64 limit = nowMs() - qint64(cfg().closedDays) * 24 * 3600 * 1000;
    bool changed = false;
    for (int i = int(m_closed.size()) - 1; i >= 0; --i) {
        if (m_closed[i].closedAt < limit) {
            dropClosed(m_closed[i].id);
            m_writer.removeTree(m_root + QStringLiteral("/history/") + m_closed[i].id);
            m_closed.removeAt(i);
            changed = true;
        }
    }
    if (trimClosed() || changed)
        writeClosed();
}

void Session::writeClosed()
{
    QJsonArray arr;
    for (const Closed &c : m_closed) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), c.id);
        o.insert(QStringLiteral("title"), c.title);
        o.insert(QStringLiteral("path"), c.path);
        o.insert(QStringLiteral("mode"), c.mode);
        o.insert(QStringLiteral("enc"), c.enc);
        o.insert(QStringLiteral("bom"), c.bom);
        o.insert(QStringLiteral("eol"), c.eol);
        o.insert(QStringLiteral("modified"), c.modified);
        o.insert(QStringLiteral("hasContent"), c.hasContent);
        o.insert(QStringLiteral("closedAt"), double(c.closedAt));
        o.insert(QStringLiteral("cursor"), c.cursor);
        o.insert(QStringLiteral("mtime"), double(c.mtime));
        o.insert(QStringLiteral("size"), double(c.size));
        arr.append(o);
    }
    m_writer.write(m_root + QStringLiteral("/closed/closed.json"), QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

void Session::snapshot(Document *d, const QString &text)
{
    const qint64 now = qMax(nowMs(), d->lastSnapshotMs + 1); // never over the one before
    const QString dir = m_root + QStringLiteral("/history/") + d->id();
    const QString ext = d->mode == Document::Mode::Rich ? QStringLiteral(".md") : QStringLiteral(".txt");
    m_writer.write(dir + u'/' + QString::number(now) + ext, text.toUtf8());
    m_writer.prune(dir, cfg().historyMax);
    d->snapshotSerial = d->serial;
    d->lastSnapshotMs = now;
}

QList<Session::Snapshot> Session::history(const QString &id) const
{
    QList<Snapshot> out;
    const QDir d(m_root + QStringLiteral("/history/") + id);
    for (const QFileInfo &fi : d.entryInfoList(QDir::Files, QDir::Name | QDir::Reversed))
        if (const qint64 ms = snapshotTime(fi.fileName()); ms > 0)
            out.append({ms, fi.fileName(), fi.size()});
    return out;
}

QString Session::readSnapshot(const QString &id, const Snapshot &s) const
{
    return QString::fromUtf8(readAll(m_root + QStringLiteral("/history/") + id + u'/' + s.file));
}

QJsonObject Session::docMeta(const Document *d, bool storedContent)
{
    QJsonObject o;
    if (!d->path.isEmpty())
        o.insert(QStringLiteral("path"), d->path);
    if (!d->customTitle.isEmpty())
        o.insert(QStringLiteral("title"), d->customTitle);
    if (!d->autoTitle.isEmpty())
        o.insert(QStringLiteral("auto"), d->autoTitle);
    o.insert(QStringLiteral("pinned"), d->pinned);
    o.insert(QStringLiteral("mode"), d->mode == Document::Mode::Rich ? QStringLiteral("rich") : QStringLiteral("plain"));
    o.insert(QStringLiteral("enc"), int(d->enc));
    o.insert(QStringLiteral("bom"), d->bom);
    o.insert(QStringLiteral("eol"), int(d->eol));
    o.insert(QStringLiteral("cursor"), d->cursorPos);
    o.insert(QStringLiteral("anchor"), d->anchorPos);
    o.insert(QStringLiteral("scroll"), d->scrollPos);
    o.insert(QStringLiteral("zoom"), d->zoom);
    o.insert(QStringLiteral("modified"), d->isModified());
    o.insert(QStringLiteral("hint"), !d->isEmpty());
    o.insert(QStringLiteral("content"), storedContent);
    if (d->diskMtime.isValid())
        o.insert(QStringLiteral("mtime"), double(d->diskMtime.toMSecsSinceEpoch()));
    o.insert(QStringLiteral("size"), double(d->diskSize));
    return o;
}

void Session::applyMeta(Document *d, const QJsonObject &o)
{
    d->path = o.value(QStringLiteral("path")).toString();
    d->customTitle = o.value(QStringLiteral("title")).toString();
    d->autoTitle = o.value(QStringLiteral("auto")).toString();
    d->pinned = o.value(QStringLiteral("pinned")).toBool();
    d->mode = o.value(QStringLiteral("mode")).toString() == u"plain" ? Document::Mode::Plain : Document::Mode::Rich;
    if (Document::isCodePath(d->path)) // from before code had its own colours
        d->mode = Document::Mode::Plain;
    d->enc = Document::Enc(qBound(0, o.value(QStringLiteral("enc")).toInt(), 4));
    d->bom = o.value(QStringLiteral("bom")).toBool();
    d->eol = Document::Eol(qBound(0, o.value(QStringLiteral("eol")).toInt(), 2));
    d->cursorPos = o.value(QStringLiteral("cursor")).toInt();
    d->anchorPos = o.value(QStringLiteral("anchor")).toInt(d->cursorPos);
    d->scrollPos = o.value(QStringLiteral("scroll")).toInt();
    d->zoom = qBound(30, o.value(QStringLiteral("zoom")).toInt(100), 400);
    d->restoredModified = o.value(QStringLiteral("modified")).toBool();
    d->contentHint = o.value(QStringLiteral("hint")).toBool();
    if (o.contains(QStringLiteral("mtime")))
        d->diskMtime = QDateTime::fromMSecsSinceEpoch(qint64(o.value(QStringLiteral("mtime")).toDouble()));
    d->diskSize = qint64(o.value(QStringLiteral("size")).toDouble(-1));
}
