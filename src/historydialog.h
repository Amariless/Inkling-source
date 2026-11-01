#pragma once

#include "session.h"

#include "framedialog.h"

class Document;
class QListWidget;
class QTextEdit;

class HistoryDialog : public FramedDialog
{
    Q_OBJECT
public:
    HistoryDialog(Session *session, Document *doc, QWidget *parent);

Q_SIGNALS:
    void restoreRequested(const QString &text);

private:
    void showSnapshot(int row);

    Session *m_session;
    Document *m_doc;
    QList<Session::Snapshot> m_snaps;
    QListWidget *m_list;
    QTextEdit *m_preview;
    QString m_current;
};
