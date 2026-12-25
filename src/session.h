// Crash-proof persistence. Every note is written to the session folder a few
// hundred milliseconds after the last keystroke, atomically and off the UI
// thread, so closing the app or losing power never loses text.
#pragma once

#include <QHash>
#include <QSet>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

class Document;

class AsyncWriter
{
public:
    AsyncWriter();
    ~AsyncWriter();
    void write(const QString &path, QByteArray data);
    // unlessFailed: not when the last write of that other file did not work.
    void remove(const QString &path, const QString &unlessFailed = {});
    void removeTree(const QString &dir);
    void prune(const QString &dir, int keep);
    void flush();
    // After flush(): whether the last write of every file in there worked.
    bool allWritten(const QString &folder);
    // Called from the writer thread after every file written or removed:
    // the path, whether it worked and the error.
    using ResultHandler = std::function<void(const QString &, bool, const QString &)>;
    void setResultHandler(ResultHandler f);

private:
    struct Job {
        enum Kind { Write, Remove, RemoveTree, Prune } kind;
        QString path;
        QByteArray data;
        int keep = 0;
        QString unlessFailed;
    };
    void run();
    void push(Job j);

    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::condition_variable m_idle;
    std::deque<Job> m_queue;
    bool m_stop = false;
    bool m_busy = false;
    QSet<QString> m_unwritten; // only touched by the thread while it is busy
    ResultHandler m_onResult;
    std::thread m_thread;
};

class Session : public QObject
{
    Q_OBJECT
public:
    struct Closed {
        QString id;
        QString title;
        QString path;
        QString mode;
        int enc = 0;
        bool bom = false;
        int eol = 0;
        bool modified = false;
        bool hasContent = false;
        qint64 closedAt = 0;
        int cursor = 0;
        qint64 mtime = 0;   // of its file, as it was
        qint64 size = -1;
    };
    struct Snapshot {
        qint64 ms;
        QString file;
        qint64 size;
    };

    explicit Session(QObject *parent);
    ~Session() override;

    void setLayoutProvider(std::function<QJsonObject()> f) { m_layout = std::move(f); }
    QJsonObject load();
    QStringList orphanIds(const QJsonObject &root) const;
    QString contentPath(const QString &id) const;
    bool hasContent(const QString &id) const;
    QString readContent(const QString &id) const;

    void touch(Document *d);
    void metaChanged();
    void flushNow(bool wait);
    void forget(const QString &id, bool keepHistory, const QString &unlessFailed = {});
    // Whether everything written so far is on the disk (waits for it).
    bool allWritten();

    void pushClosed(Document *d);
    QList<Closed> closed() const { return m_closed; }
    // Off the list; its text stays on the disk until closedTaken() says which
    // note has it now (none: it is not needed).
    bool takeClosed(int index, Closed *out, QString *content);
    void closedTaken(const Closed &c, Document *d);
    void purgeClosed();

    void snapshot(Document *d, const QString &text);
    QList<Snapshot> history(const QString &id) const;
    QString readSnapshot(const QString &id, const Snapshot &s) const;

    static QJsonObject docMeta(const Document *d, bool storedContent);
    static void applyMeta(Document *d, const QJsonObject &o);

    QString root() const { return m_root; }
    // Once the final save on exit is done, nothing may overwrite the index
    // with a half-closed layout.
    void setFrozen(bool f) { m_frozen = f; }
    // Empty when the last write worked.
    QString storageError() const { return m_storageError; }

Q_SIGNALS:
    // The notes can (no longer) be written to disk: full disk, no permission…
    void storageErrorChanged(const QString &error);

private:
    void flushDocs();
    void writeMeta();
    void writeClosed();
    QString closedPath(const QString &id) const;
    void dropClosed(const QString &id, const QString &unlessFailed = {});
    bool trimClosed();
    int delayFor(const Document *d) const;

    QString m_root;
    AsyncWriter m_writer;
    QTimer m_docTimer;
    QTimer m_metaTimer;
    qint64 m_firstPending = 0;
    QHash<Document *, QPointer<Document>> m_pending;
    QHash<QString, bool> m_stored;
    QList<Closed> m_closed;
    QHash<QString, QString> m_closedText; // closed notes not known to be on the disk yet
    std::function<QJsonObject()> m_layout;
    bool m_frozen = false;
    QString m_storageError;
    QSet<QString> m_failing; // session files whose last write failed
    QHash<QString, QPointer<Document>> m_written; // content file -> its note
    QTimer m_retryTimer;
};
