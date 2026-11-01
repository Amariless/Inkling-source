#include "historydialog.h"
#include "document.h"
#include "mdcodec.h"

#include <QBoxLayout>
#include <QClipboard>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QGuiApplication>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QSplitter>
#include <QTextEdit>

HistoryDialog::HistoryDialog(Session *session, Document *doc, QWidget *parent)
    : FramedDialog(parent, true)
    , m_session(session)
    , m_doc(doc)
{
    setWindowTitle(tr("Version history: %1").arg(doc->displayName()));
    resize(860, 560);

    m_list = new QListWidget(body());
    m_list->setMinimumWidth(220);
    m_preview = new QTextEdit(body());
    m_preview->setReadOnly(true);
    m_preview->document()->setDocumentMargin(18);

    auto *split = new QSplitter(body());
    split->addWidget(m_list);
    split->addWidget(m_preview);
    split->setStretchFactor(1, 1);

    auto *hint = new QLabel(tr("Inkling keeps a copy every few minutes while you write and every time you save. "
                               "Restoring can be undone with Ctrl+Z."), body());
    hint->setObjectName(QStringLiteral("Hint"));
    hint->setWordWrap(true);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, body());
    QPushButton *restore = buttons->addButton(tr("Restore this version"), QDialogButtonBox::AcceptRole);
    QPushButton *copy = buttons->addButton(tr("Copy"), QDialogButtonBox::ActionRole);
    restore->setDefault(true);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(restore, &QPushButton::clicked, this, [this] {
        if (!m_current.isNull()) {
            Q_EMIT restoreRequested(m_current);
            accept();
        }
    });
    connect(copy, &QPushButton::clicked, this, [this] { QGuiApplication::clipboard()->setText(m_current); });

    auto *v = new QVBoxLayout(body());
    v->setContentsMargins(14, 10, 14, 12);
    v->addWidget(hint);
    v->addWidget(split, 1);
    v->addWidget(buttons);

    m_snaps = session->history(doc->id());
    const QLocale loc;
    for (const Session::Snapshot &s : m_snaps) {
        const QDateTime dt = QDateTime::fromMSecsSinceEpoch(s.ms);
        auto *it = new QListWidgetItem(loc.toString(dt, QLocale::ShortFormat) + QStringLiteral("\n")
                                       + tr("%1 KB").arg(QString::number(s.size / 1024.0, 'f', 1)), m_list);
        it->setSizeHint(QSize(0, 46));
    }
    if (m_snaps.isEmpty()) {
        auto *it = new QListWidgetItem(tr("No saved versions yet."), m_list);
        it->setFlags(Qt::NoItemFlags);
        restore->setEnabled(false);
        copy->setEnabled(false);
    }
    connect(m_list, &QListWidget::currentRowChanged, this, &HistoryDialog::showSnapshot);
    if (!m_snaps.isEmpty())
        m_list->setCurrentRow(0);
}

void HistoryDialog::showSnapshot(int row)
{
    if (row < 0 || row >= m_snaps.size())
        return;
    m_current = m_session->readSnapshot(m_doc->id(), m_snaps[row]);
    if (m_snaps[row].file.endsWith(QStringLiteral(".md"))) {
        md::Style st;
        st.monoFamilies = {QStringLiteral("monospace")};
        md::load(m_preview->document(), m_current, st);
    } else {
        m_preview->setPlainText(m_current);
    }
}
