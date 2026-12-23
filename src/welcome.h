// The first-run welcome, shown inside the main window in place of the
// editor: three short steps (language; theme and text size; kind of new notes
// and default app), each choice applied the moment it is picked. The title
// bar stays usable throughout. Shown once, and again from Help > Welcome.
#pragma once

#include <QWidget>

class QScrollArea;

class WelcomePage : public QWidget
{
    Q_OBJECT
public:
    explicit WelcomePage(QWidget *parent);
    ~WelcomePage() override;
    int step() const { return m_step; }
    void go(int step);
    // Ends it (Skip, Escape, Start writing): marks it seen and emits finished().
    void finish();

    static constexpr int kSteps = 3;

Q_SIGNALS:
    void finished();

protected:
    void changeEvent(QEvent *e) override;
    void paintEvent(QPaintEvent *) override;

private:
    void build();

    QScrollArea *m_scroll = nullptr;
    int m_step = 0;
    bool m_rebuildQueued = false;
    bool m_madeDefault = false;
    bool m_done = false;
};
