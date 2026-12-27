#include "docpage.h"
#include "app.h"
#include "document.h"
#include "editor.h"
#include "icons.h"
#include "platform.h"
#include "theme.h"

#include <QBoxLayout>
#include <QCoreApplication>
#include <QFileInfo>
#include <QLocale>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextBlock>
#include <QTimer>
#include <QToolButton>

DocPage::DocPage(Document *doc, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);

    m_banner = new QWidget(this);
    m_banner->setObjectName(QStringLiteral("Banner"));
    m_banner->setAttribute(Qt::WA_StyledBackground);
    auto *bl = new QHBoxLayout(m_banner);
    bl->setContentsMargins(14, 6, 8, 6);
    bl->setSpacing(8);
    m_bannerText = new QLabel(m_banner);
    m_bannerText->setWordWrap(true);
    bl->addWidget(m_bannerText, 1);
    m_bannerButtons = new QHBoxLayout;
    m_bannerButtons->setSpacing(6);
    bl->addLayout(m_bannerButtons);
    auto *close = new QToolButton(m_banner);
    close->setIcon(icons::get(Icon::Close, theme::current().text));
    close->setAutoRaise(true);
    close->setToolTip(QCoreApplication::translate("Inkling", "Close"));
    connect(close, &QToolButton::clicked, this, &DocPage::hideBanner);
    bl->addWidget(close);
    m_banner->hide();
    m_layout->addWidget(m_banner);

    connect(doc, &Document::documentReplaced, this, [this] {
        if (!m_editor)
            return;
        saveViewState();
        delete m_editor;
        m_editor = nullptr;
        createEditor();
    });
    // Saved or renamed with another ending: from a text to code, or the reverse.
    auto named = [this] {
        if (!m_editor || m_editor->isRich())
            return;
        const EditorConfig &now = m_editor->config();
        if (now.language == m_doc->codeLanguage() && (now.language < 0 || now.path == m_doc->path))
            return;
        m_editor->applyConfig(inkApp()->editorConfig(m_doc));
        Q_EMIT languageChanged();
    };
    connect(doc, &Document::titleChanged, this, named);
    connect(doc, &Document::metaChanged, this, named);
}

DocPage::~DocPage()
{
    saveViewState();
}

Editor *DocPage::ensureEditor()
{
    if (m_editor || !m_doc)
        return m_editor;
    if (m_waiting)
        return nullptr;
    if (!m_backgroundTried && inkApp()->loadsInBackground(m_doc)) {
        startBackgroundLoad();
        return nullptr;
    }
    if (!inkApp()->ensureLoaded(m_doc, this))
        return nullptr;
    if (!m_editor)
        createEditor();
    return m_editor;
}

#define T(x) QCoreApplication::translate("Inkling", x)

void DocPage::startBackgroundLoad()
{
    const qint64 size = QFileInfo(m_doc->path).size();
    const QLocale loc;
    auto bytes = [&loc](qint64 n) { return loc.formattedDataSize(n, 1, QLocale::DataSizeTraditionalFormat); };
    const QString name = m_doc->fileName();
    // What a plain-text file takes once it is open: the text twice over
    // (UTF-16) plus Qt's bookkeeping for every line, about 11 times its size.
    const qint64 needs = size * 11, total = platform::totalMemory();
    if (size >= 1024LL * 1024 * 1024) {
        // Past what a QTextDocument can address.
        showWaiting(QStringLiteral("<b>%1</b><br>%2")
                        .arg(T("“%1” is too large for Inkling (%2).").arg(name.toHtmlEscaped(), bytes(size)),
                             T("Open it with a program made for very large files.")),
                    {{T("Close tab"), [this] { Q_EMIT closeRequested(); }}});
        return;
    }
    if (!m_hugeAccepted && (size > 256LL * 1024 * 1024 || (total > 0 && needs > total / 3))) {
        const QString what = total > 0
            ? T("Opening it takes about %1 of memory, and this computer has %2 in all. Everything may slow down while it is open.")
                  .arg(bytes(needs), bytes(total))
            : T("Opening it takes about %1 of memory. Everything may slow down while it is open.").arg(bytes(needs));
        showWaiting(QStringLiteral("<b>%1</b><br>%2")
                        .arg(T("“%1” is a very large file (%2).").arg(name.toHtmlEscaped(), bytes(size)), what.toHtmlEscaped()),
                    {{T("Open anyway"), [this] {
                          m_hugeAccepted = true;
                          delete m_waiting;
                          m_waiting = nullptr;
                          ensureEditor();
                      }},
                     {T("Close tab"), [this] { Q_EMIT closeRequested(); }}});
        return;
    }
    showWaiting(T("Opening “%1” (%2)…").arg(name.toHtmlEscaped(), bytes(size)), {});
    const QString id = m_doc->id();
    auto *conn = new QMetaObject::Connection;
    *conn = connect(inkApp(), &App::backgroundLoadDone, this, [this, id, conn](const QString &done) {
        if (done != id)
            return;
        disconnect(*conn);
        delete conn;
        delete m_waiting;
        m_waiting = nullptr;
        m_backgroundTried = true;   // a failure falls back to the normal path, which explains it
        ensureEditor();
    });
    inkApp()->loadInBackground(m_doc);
}

void DocPage::askAboutBinary()
{
    showWaiting(QStringLiteral("<b>%1</b>").arg(T("“%1” looks like a binary file. Open it anyway?").arg(m_doc->fileName().toHtmlEscaped())),
                {{T("Open"), [this] {
                      m_doc->allowBinary = true;
                      delete m_waiting;
                      m_waiting = nullptr;
                      ensureEditor();
                  }},
                 {T("Close tab"), [this] { Q_EMIT closeRequested(); }}});
}

void DocPage::showWaiting(const QString &text, const QList<Action> &actions)
{
    delete m_waiting;
    m_waiting = new QWidget(this);
    auto *v = new QVBoxLayout(m_waiting);
    v->setContentsMargins(48, 32, 48, 32);
    v->setSpacing(14);
    v->addStretch(2);
    auto *label = new QLabel(text, m_waiting);
    label->setWordWrap(true);
    label->setAlignment(Qt::AlignCenter);
    label->setTextFormat(Qt::RichText);
    if (actions.isEmpty())
        label->setObjectName(QStringLiteral("Hint"));
    v->addWidget(label);
    if (!actions.isEmpty()) {
        auto *row = new QHBoxLayout;
        row->addStretch(1);
        bool first = true;
        for (const Action &a : actions) {
            auto *b = new QPushButton(a.first, m_waiting);
            b->setDefault(first);
            first = false;
            const auto fn = a.second;
            // Queued: the answer may delete this button (and the whole page).
            connect(b, &QPushButton::clicked, this, [fn] { fn(); }, Qt::QueuedConnection);
            row->addWidget(b);
        }
        row->addStretch(1);
        v->addLayout(row);
    }
    v->addStretch(3);
    m_layout->addWidget(m_waiting, 1);
    m_waiting->show();
}

void DocPage::createEditor()
{
    QTextDocument *td = m_doc->text();
    if (!td)
        return;
    // Font, tabs, colours and margins would each lay the whole note out again,
    // seconds every time when it is one huge paragraph: once, when all is set
    // and the editor is in its place. (Shown before it has its font, Qt would
    // give it back the window's when it moves to the side.)
    const bool rich = m_doc->mode == Document::Mode::Rich;
    td->setLayoutEnabled(!rich); // plain text is laid out line by line as needed
    Editor *e = rich ? static_cast<Editor *>(new RichEditor(td, this)) : static_cast<Editor *>(new PlainEditor(td, this));
    m_editor = e;
    e->applyConfig(inkApp()->editorConfig(m_doc));
    e->setZoom(m_doc->zoom);
    m_layout->addWidget(e->widget(), 1);
    if (rich && isVisible()) {
        m_layout->activate();
        e->widget()->show();
    }
    e->layOut();
    restoreViewState();
    if (m_doc->isFilling())
        followFilling();
    Q_EMIT editorCreated(e);
}

void DocPage::followFilling()
{
    auto *edit = qobject_cast<QPlainTextEdit *>(m_editor->widget());
    if (edit)
        edit->setReadOnly(true);
    const QString name = m_doc->fileName().toHtmlEscaped();
    auto text = [name](int percent) {
        return T("Loading “%1”: %2%. You can read and scroll already; editing starts when it is complete.").arg(name).arg(percent);
    };
    showBanner(text(m_doc->fillPercent()), {});
    m_fillBanner = true;
    connect(m_doc, &Document::filling, this, [this, text](int percent) {
        if (m_fillBanner)
            m_bannerText->setText(text(percent));
    });
    connect(m_doc, &Document::filled, this, [this, edit] {
        if (edit && edit == (m_editor ? m_editor->widget() : nullptr))
            edit->setReadOnly(false);
        if (m_fillBanner)
            hideBanner();
        m_fillBanner = false;
    });
}

void DocPage::restoreViewState()
{
    QTextDocument *td = m_doc->text();
    const int max = td->characterCount() - 1;
    if (m_doc->isFilling() && (m_doc->cursorPos > max || m_doc->scrollPos >= td->blockCount())) {
        // Further down than what is there yet: once all of it is.
        QPointer<DocPage> self(this);
        auto *conn = new QMetaObject::Connection;
        *conn = connect(m_doc, &Document::filled, this, [self, conn] {
            QObject::disconnect(*conn);
            delete conn;
            if (self && self->m_editor)
                self->restoreViewState();
        });
    }
    QTextCursor c(td);
    c.setPosition(qBound(0, m_doc->anchorPos, max));
    c.setPosition(qBound(0, m_doc->cursorPos, max), QTextCursor::KeepAnchor);
    m_editor->setTextCursor(c);
    const int scroll = m_doc->scrollPos;
    QPointer<DocPage> self(this);
    QTimer::singleShot(0, this, [self, scroll] {
        if (self && self->m_editor) {
            if (scroll > 0)
                self->m_editor->setScrollValue(scroll);
            else
                self->m_editor->ensureCursorVisible();
        }
    });
}

void DocPage::saveViewState()
{
    if (!m_editor || !m_doc)
        return;
    const QTextCursor c = m_editor->textCursor();
    m_doc->cursorPos = c.position();
    m_doc->anchorPos = c.anchor();
    m_doc->scrollPos = m_editor->scrollValue();
    m_doc->zoom = m_editor->zoom();
}

void DocPage::showBanner(const QString &text, const QList<Action> &actions)
{
    m_fillBanner = false;
    m_bannerText->setText(text);
    while (QLayoutItem *it = m_bannerButtons->takeAt(0)) {
        delete it->widget();
        delete it;
    }
    for (const Action &a : actions) {
        auto *b = new QPushButton(a.first, m_banner);
        const auto fn = a.second;
        connect(b, &QPushButton::clicked, this, [this, fn] {
            hideBanner();
            fn();
        });
        m_bannerButtons->addWidget(b);
    }
    m_banner->show();
}

void DocPage::hideBanner()
{
    m_banner->hide();
}

bool DocPage::bannerVisible() const
{
    return m_banner->isVisible();
}
