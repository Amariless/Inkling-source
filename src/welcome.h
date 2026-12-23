// The first-run welcome: the few choices that change how Inkling looks and
// behaves from the first note (theme, kind of new notes, language, text
// size, default app), each applied the moment it is picked. Shown once, and
// again from Help ▸ Welcome.
#pragma once

#include "framedialog.h"

class QScrollArea;

class WelcomeDialog : public FramedDialog
{
    Q_OBJECT
public:
    explicit WelcomeDialog(QWidget *parent);

protected:
    void changeEvent(QEvent *e) override;

private:
    void build();

    QScrollArea *m_scroll = nullptr;
    bool m_rebuildQueued = false;
    bool m_madeDefault = false;
};
