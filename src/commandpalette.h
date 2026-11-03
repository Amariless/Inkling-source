// Ctrl+Shift+P: fuzzy search over every command.
#pragma once

#include <QFrame>
#include <QList>
#include <QPointer>

class QAction;
class QLineEdit;
class QListWidget;

class CommandPalette : public QFrame
{
    Q_OBJECT
public:
    explicit CommandPalette(QWidget *parent);
    void open(const QList<QAction *> &actions);
    void retranslate();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void filter(const QString &text);
    void trigger();
    void reposition();

    QLineEdit *m_edit;
    QListWidget *m_list;
    QList<QPointer<QAction>> m_actions;
};
