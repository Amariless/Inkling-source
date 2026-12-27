// One open note: its text, the file it belongs to (if any) and the metadata
// the session needs to bring it back exactly as it was.
#pragma once

#include "mdcodec.h"

#include <QDateTime>
#include <QObject>
#include <QPointer>
#include <QTextDocument>

class Document : public QObject
{
    Q_OBJECT
public:
    enum class Mode { Rich, Plain };
    enum class Eol { LF, CRLF, CR };
    enum class Enc { Utf8, Utf16LE, Utf16BE, Latin1, System };

    Document(const QString &id, QObject *parent);

    const QString &id() const { return m_id; }

    // --- metadata (persisted in the session) ---
    QString path;
    QString customTitle;
    QString autoTitle;
    bool pinned = false;
    Mode mode = Mode::Rich;
    Enc enc = Enc::Utf8;
    bool bom = false;
    Eol eol = Eol::LF;
    int cursorPos = 0;
    int anchorPos = 0;
    int scrollPos = 0;
    int zoom = 100;
    bool restoredModified = false;   // modified state of a not-yet-loaded document
    bool contentHint = false;        // whether a not-yet-loaded document has text
    int wordsAtStart = -1;           // words when first shown since Inkling started
    QDateTime diskMtime;
    qint64 diskSize = -1;
    bool allowBinary = false;        // opened knowing that it does not look like text
    bool unreadable = false;         // the file is there but could not be read: what shows is not its text

    // --- change tracking for the session writer ---
    quint64 serial = 1;
    quint64 sessionSerial = 0;
    quint64 snapshotSerial = 0;
    qint64 lastSnapshotMs = 0;

    QTextDocument *text() const { return m_doc; }
    bool isLoaded() const { return m_doc; }
    bool isUntitled() const { return path.isEmpty(); }
    bool isModified() const;
    bool isEmpty() const;
    bool needsSaveConfirmation() const { return isUntitled() ? !isEmpty() : isModified(); }
    QString displayName() const;
    QString fileName() const;
    QString suggestedFileName() const;

    // --- content ---
    void setContent(const QString &text, Mode m, const md::Style &st, bool modified);
    bool loadFile(const md::Style &st, QString *error, bool allowBinary = false);
    // Reads the file again as another encoding.
    bool reopenAs(Enc e, bool withBom, const md::Style &st, QString *error);
    QString contentText() const;
    // What saving writes: like contentText(), with the lines nobody edited
    // as they are in the file. breaks: the same with its line breaks.
    QString fileText(QString *breaks = nullptr) const;
    void readSource();
    bool saveToFile(const QString &target, QString *error);
    void switchMode(Mode m, const md::Style &st);
    void setModified(bool m);
    void refreshDiskStamp();
    bool diskChangedSinceStamp() const;
    // The same, but a file whose content did not change does not count.
    bool fileChanged();
    static bool writeFile(const QString &target, const QByteArray &data, QString *error);

    static QString decode(const QByteArray &raw, Enc *enc, bool *bom);
    static QByteArray encode(const QString &text, Enc enc, bool bom);
    // False when some character would be lost (turned into "?") in this encoding.
    static bool canEncode(const QString &text, Enc enc);
    static Eol detectEol(const QString &text, Eol fallback);
    static QString normalized(QString text);
    static Eol defaultEol();
    // The same path with the extension that matches the mode: notes.txt in
    // Markdown becomes notes.md and the reverse. Other extensions stay.
    static QString pathForMode(const QString &path, Mode mode);
    static Mode modeForPath(const QString &path, qint64 size);
    // The syntax:: language of a file of code, by its name and how it starts;
    // -1 for notes. Code is always plain text.
    int codeLanguage() const;
    static bool isCodePath(const QString &path);
    static QString encName(Enc e, bool bom);
    static QString eolName(Eol e);
    static bool looksBinary(const QByteArray &raw);

    // Large plain-text files are read on a worker thread so the window
    // shows at once: readPlain() builds an unparented document there (error
    // "binary" when the file looks like one) and adopt() takes it over on
    // the GUI thread.
    struct Loaded {
        QTextDocument *doc = nullptr;
        Enc enc = Enc::Utf8;
        bool bom = false;
        Eol eol = Eol::LF;
        QDateTime mtime;
        qint64 size = -1;
        QString error;
        QString source;   // only when its line breaks are mixed
        QByteArray hash;
        // The text past what doc holds: adopt() appends it a slice at a
        // time, so the start shows (and scrolls) at once.
        QString rest;
        qsizetype restPos = 0;
    };
    static Loaded readPlain(const QString &path, Eol fallback);
    void adopt(Loaded &loaded);
    // Still appending the rest of a big file. Read-only meanwhile.
    bool isFilling() const { return !m_rest.isEmpty(); }
    int fillPercent() const;
    // Appends what is left at once (before saving, printing, converting).
    void finishFilling();

Q_SIGNALS:
    void filling(int percent);
    void filled();
    void contentChanged();
    void modifiedChanged(bool modified);
    void titleChanged();
    void documentReplaced(QTextDocument *old);
    void metaChanged();

private:
    QTextDocument *makeDoc(Mode m);
    void install(QTextDocument *d);
    void updateAutoTitle();
    void take(const QByteArray &raw, const QString &source, Mode m, const md::Style &st);
    void setSource(const QString &text, Eol sourceEol);

    QString m_id;
    QTextDocument *m_doc = nullptr;
    int m_lastUndoSteps = -1;
    QString m_source;          // the file as it was read or written, when saving needs it
    mutable QString m_base;    // m_source as contentText() gives it
    Eol m_sourceEol = Eol::LF;
    QByteArray m_diskHash;
    QString m_rest;
    qsizetype m_restPos = 0;
    bool m_appending = false;
    int m_lastPercent = -1;
    mutable QString m_languageOf;   // the name m_language was worked out for
    mutable int m_language = -1;
    class QTimer *m_fillTimer = nullptr;
    void fillSome(qint64 budgetMs);
};
