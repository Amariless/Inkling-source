// Side panel listing the headings of the current note.
#pragma once

#include <QListWidget>
#include <QPointer>
#include <QTextDocument>


class Outline : public QListWidget
{
    Q_OBJECT
public:
    explicit Outline(QWidget *parent);
    void rebuild(QTextDocument *doc);
    void highlightBlock(int blockNumber);
    // The note whose headings are listed.
    QTextDocument *document() const { return m_doc; }

private:
    QPointer<QTextDocument> m_doc;

Q_SIGNALS:
    void jump(int blockNumber);
};
