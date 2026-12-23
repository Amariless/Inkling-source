#include "welcome.h"
#include "app.h"
#include "dialogs.h"
#include "i18n.h"
#include "mainwindow.h"
#include "platform.h"
#include "settings.h"
#include "theme.h"

#include <QAbstractButton>
#include <QApplication>
#include <QBoxLayout>
#include <QButtonGroup>
#include <QComboBox>
#include <QEvent>
#include <QFontDatabase>
#include <QGridLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QStyle>
#include <QTimer>
#include <QToolButton>

#define T(x) QApplication::translate("Inkling", x)

namespace {

QLabel *heading(const QString &text)
{
    auto *l = new QLabel(text);
    QFont f = l->font();
    f.setWeight(QFont::DemiBold);
    l->setFont(f);
    return l;
}

QLabel *hint(const QString &text)
{
    auto *l = new QLabel(text);
    l->setObjectName(QStringLiteral("Hint"));
    l->setWordWrap(true);
    return l;
}

// Keyboard focus, drawn the same way on every custom control here: a ring
// in the ink colour just outside the shape.
void focusRing(QPainter &p, const QRectF &r, qreal radius)
{
    QPen pen(theme::current().text, 1.5);
    pen.setStyle(Qt::DotLine);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(r.adjusted(-3, -3, 3, 3), radius + 3, radius + 3);
}

// A miniature window in another theme's colours: title row, a few lines of
// text and a link.
void drawMiniature(QPainter &p, const QRectF &r, const Theme &t)
{
    p.fillRect(r, t.editor);
    const qreal bar = qRound(r.height() * 0.2);
    p.fillRect(QRectF(r.left(), r.top(), r.width(), bar), t.chrome);
    p.fillRect(QRectF(r.left(), r.top() + bar, r.width(), 1), t.border);
    const qreal x = r.left() + r.width() * 0.14, h = qMax<qreal>(2.5, r.height() * 0.065);
    const qreal step = (r.height() - bar) / 4.6;
    auto line = [&](int i, qreal frac, const QColor &c) {
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(QRectF(x, r.top() + bar + step * (i + 0.8), r.width() * frac, h), h / 2, h / 2);
    };
    line(0, 0.5, t.text);
    line(1, 0.68, t.muted);
    line(2, 0.42, t.muted);
    line(3, 0.24, t.accent);
}

class ThemeTile : public QAbstractButton
{
public:
    ThemeTile(const QString &id, const QString &label, QWidget *parent)
        : QAbstractButton(parent)
        , m_id(id)
    {
        setText(label);
        setCheckable(true);
        setFocusPolicy(Qt::StrongFocus);
        if (id == u"system")
            setToolTip(T("Light or dark, following the desktop"));
        else if (id == u"desktop")
            setToolTip(T("The colours of your desktop"));
    }
    QString id() const { return m_id; }
    // Room for a name on two lines, so two similar names never end in the
    // same "…".
    QSize sizeHint() const override { return {88, 60 + 2 * fontMetrics().height()}; }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const Theme &cur = theme::current();
        const QRectF thumb(5.5, 5.5, width() - 11, 50);
        if (underMouse() && !isChecked()) {
            p.setPen(Qt::NoPen);
            p.setBrush(cur.hover());
            p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 8, 8);
        }
        QPainterPath clip;
        clip.addRoundedRect(thumb, 6, 6);
        p.save();
        p.setClipPath(clip);
        if (m_id == u"system") {
            drawMiniature(p, thumb, theme::byId(cfg().themeLight));
            QPainterPath half;
            half.moveTo(thumb.topRight());
            half.lineTo(thumb.bottomRight());
            half.lineTo(thumb.bottomLeft());
            half.closeSubpath();
            p.setClipPath(clip.intersected(half));
            drawMiniature(p, thumb, theme::byId(cfg().themeDark));
        } else {
            drawMiniature(p, thumb, theme::byId(m_id));
        }
        p.restore();
        p.setBrush(Qt::NoBrush);
        p.setPen(isChecked() ? QPen(cur.accent, 2.5) : QPen(cur.border, 1));
        p.drawRoundedRect(thumb, 6, 6);
        if (hasFocus())
            focusRing(p, thumb, 6);
        p.setPen(isChecked() ? cur.text : cur.muted);
        const QRect label(1, int(thumb.bottom()) + 3, width() - 2, 2 * fontMetrics().height() + 2);
        p.drawText(label, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, text());
    }
    void enterEvent(QEnterEvent *e) override
    {
        update();
        QAbstractButton::enterEvent(e);
    }
    void leaveEvent(QEvent *e) override
    {
        update();
        QAbstractButton::leaveEvent(e);
    }

private:
    QString m_id;
};

// "Formatted text" or "Plain text", each shown with the same three lines as
// they would look while writing.
class ModeCard : public QAbstractButton
{
public:
    ModeCard(bool rich, QWidget *parent)
        : QAbstractButton(parent)
        , m_rich(rich)
    {
        setText(rich ? T("Formatted text") : T("Plain text"));
        setCheckable(true);
        setFocusPolicy(Qt::StrongFocus);
        m_caption = rich ? T("The symbols turn into formatting as you type. Saved as Markdown (.md).")
                         : T("Exactly what you type, nothing more. Saved as .txt.");
        setAccessibleDescription(m_caption);
    }
    bool rich() const { return m_rich; }
    QSize sizeHint() const override
    {
        const int line = fontMetrics().height();
        return {320, 28 + line + 12 + int(line * 1.45) * 3 + 10 + line * 2 + 6};
    }
    QSize minimumSizeHint() const override { return {240, sizeHint().height()}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const Theme &t = theme::current();
        const QRectF card = QRectF(rect()).adjusted(4.5, 4.5, -4.5, -4.5);
        p.setBrush(underMouse() && !isChecked() ? theme::mix(t.editor, t.text, 0.03) : t.editor);
        p.setPen(isChecked() ? QPen(t.accent, 2.5) : QPen(t.border, 1));
        p.drawRoundedRect(card, 8, 8);
        if (hasFocus())
            focusRing(p, card, 8);

        const QFontMetrics fm = fontMetrics();
        const int pad = 14, line = fm.height();
        const QRect inner = card.toRect().adjusted(pad, 10, -pad, -10);
        QFont bold = font();
        bold.setWeight(QFont::DemiBold);
        p.setFont(bold);
        p.setPen(t.text);
        p.drawText(QRect(inner.left(), inner.top(), inner.width(), line + 2), Qt::AlignLeft | Qt::AlignVCenter, text());

        // The sample.
        const int rowH = int(line * 1.45);
        int y = inner.top() + line + 12;
        const QString title = T("Weekend"), item = T("Buy bread"), task = T("Call the bank");
        if (m_rich) {
            QFont h = bold;
            h.setPointSizeF(font().pointSizeF() * 1.3);
            h.setWeight(QFont::Bold);
            p.setFont(h);
            p.drawText(QRect(inner.left(), y, inner.width(), rowH), Qt::AlignLeft | Qt::AlignVCenter, title);
            y += rowH;
            p.setFont(bold);
            p.setBrush(t.text);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(inner.left() + 4, y + rowH / 2.0), 2.4, 2.4);
            p.setPen(t.text);
            p.drawText(QRect(inner.left() + 16, y, inner.width() - 16, rowH), Qt::AlignLeft | Qt::AlignVCenter, item);
            y += rowH;
            p.setFont(font());
            const qreal box = qMax(9, line * 2 / 3);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(t.muted, 1.2));
            p.drawRoundedRect(QRectF(inner.left(), y + (rowH - box) / 2.0, box, box), 2.5, 2.5);
            p.setPen(t.text);
            p.drawText(QRect(inner.left() + 16, y, inner.width() - 16, rowH), Qt::AlignLeft | Qt::AlignVCenter, task);
            y += rowH;
        } else {
            QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
            mono.setPointSizeF(font().pointSizeF());
            p.setFont(mono);
            p.setPen(t.text);
            const QStringList rows = {QStringLiteral("# ") + title, QStringLiteral("- **") + item + QStringLiteral("**"),
                                      QStringLiteral("- [ ] ") + task};
            for (const QString &r : rows) {
                p.drawText(QRect(inner.left(), y, inner.width(), rowH), Qt::AlignLeft | Qt::AlignVCenter,
                           QFontMetrics(mono).elidedText(r, Qt::ElideRight, inner.width()));
                y += rowH;
            }
        }
        p.setFont(font());
        p.setPen(t.muted);
        p.drawText(QRect(inner.left(), y + 8, inner.width(), inner.bottom() - y - 8), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                   m_caption);
    }
    void enterEvent(QEnterEvent *e) override
    {
        update();
        QAbstractButton::enterEvent(e);
    }
    void leaveEvent(QEvent *e) override
    {
        update();
        QAbstractButton::leaveEvent(e);
    }

private:
    bool m_rich;
    QString m_caption;
};

const double kSizes[] = {10.0, 11.5, 13.0, 15.0};

// The row of segments at the top: one per step, filled up to the current one.
class Progress : public QWidget
{
public:
    Progress(int steps, QWidget *parent)
        : QWidget(parent)
        , m_steps(steps)
    {
        setFixedHeight(4);
        setMinimumWidth(steps * 28);
    }
    void setStep(int s)
    {
        m_step = s;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        const Theme &t = theme::current();
        const qreal gap = 6, w = (width() - gap * (m_steps - 1)) / m_steps;
        for (int i = 0; i < m_steps; ++i) {
            p.setBrush(i <= m_step ? t.accent : t.border);
            p.drawRoundedRect(QRectF(i * (w + gap), 0, w, height()), 2, 2);
        }
    }

private:
    int m_steps;
    int m_step = 0;
};


} // namespace

WelcomePage::WelcomePage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("WelcomePage"));
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setAutoFillBackground(false);
    outer->addWidget(m_scroll);
    // Alt+Left goes back; Enter is the default button; Escape (handled by
    // the window, which owns that key) skips.
    auto *back = new QShortcut(QKeySequence(Qt::ALT | Qt::Key_Left), this);
    back->setContext(Qt::WidgetWithChildrenShortcut);
    connect(back, &QShortcut::activated, this, [this] { go(m_step - 1); });
    build();
}

WelcomePage::~WelcomePage()
{
    // Closing the window halfway counts as seen: it is not shown again.
    cfg().firstRunDone = true;
}

void WelcomePage::finish()
{
    if (m_done)
        return;
    m_done = true;
    cfg().firstRunDone = true;
    inkApp()->applySettings();
    Q_EMIT finished();
}

void WelcomePage::go(int step)
{
    if (step < 0 || step >= kSteps || step == m_step)
        return;
    m_step = step;
    build();
}

void WelcomePage::paintEvent(QPaintEvent *)
{
    QPainter(this).fillRect(rect(), theme::current().editor);
}

void WelcomePage::changeEvent(QEvent *e)
{
    QWidget::changeEvent(e);
    if (e->type() == QEvent::LanguageChange && !m_rebuildQueued) {
        // Rebuilt in the new language. Deferred: the change comes from one
        // of the controls about to be replaced.
        m_rebuildQueued = true;
        QTimer::singleShot(0, this, [this] {
            m_rebuildQueued = false;
            build();
            if (auto *lang = findChild<QComboBox *>(QStringLiteral("WelcomeLanguage")))
                lang->setFocus();
        });
    }
}

void WelcomePage::build()
{
    // Later: this often runs from a click on one of the buttons being replaced.
    if (QWidget *old = m_scroll->takeWidget()) {
        old->hide();
        old->deleteLater();
    }
    auto *content = new QWidget;
    content->setAutoFillBackground(false);
    auto *page = new QVBoxLayout(content);
    page->setContentsMargins(28, 16, 28, 18);
    page->setSpacing(0);

    // --- top: progress, step, skip ---
    auto *top = new QHBoxLayout;
    auto *progress = new Progress(kSteps, content);
    progress->setStep(m_step);
    progress->setFixedWidth(120);
    top->addWidget(progress, 0, Qt::AlignVCenter);
    top->addSpacing(12);
    auto *crumb = hint(T("Step %1 of %2").arg(m_step + 1).arg(kSteps));
    crumb->setWordWrap(false);
    top->addWidget(crumb);
    top->addStretch(1);
    auto *skip = new QPushButton(T("Skip"));
    skip->setObjectName(QStringLiteral("WelcomeSkip"));
    skip->setFlat(true);
    skip->setAutoDefault(false);
    skip->setToolTip(T("Start writing now. This welcome is in the Help menu."));
    connect(skip, &QPushButton::clicked, this, &WelcomePage::finish);
    top->addWidget(skip);
    page->addLayout(top);

    // --- the step, centred and no wider than a comfortable column ---
    auto *middle = new QHBoxLayout;
    middle->addStretch(1);
    auto *column = new QWidget(content);
    column->setMaximumWidth(760);
    column->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *v = new QVBoxLayout(column);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    middle->addWidget(column, 100);
    middle->addStretch(1);
    page->addStretch(1);
    page->addSpacing(12);
    page->addLayout(middle);
    page->addSpacing(12);
    page->addStretch(2);

    QWidget *first = nullptr;
    auto title = [&](const QString &text, qreal scale) {
        auto *l = new QLabel(text);
        QFont tf = l->font();
        tf.setPointSizeF(tf.pointSizeF() * scale);
        tf.setWeight(QFont::Bold);
        l->setFont(tf);
        l->setWordWrap(true);
        v->addWidget(l);
    };

    if (m_step == 0) {
        auto *icon = new QLabel;
        icon->setPixmap(QApplication::windowIcon().pixmap(QSize(64, 64), devicePixelRatioF()));
        icon->setFixedSize(64, 64);
        v->addWidget(icon);
        v->addSpacing(14);
        title(T("Welcome to Inkling"), 1.7);
        v->addSpacing(6);
        v->addWidget(hint(T("Every note is saved as you type, even the ones you never save as a file. "
                            "Three short steps, and each choice applies right away.")));
        v->addSpacing(22);
        auto *langLabel = heading(T("Language"));
        v->addWidget(langLabel);
        v->addSpacing(6);
        auto *lang = new QComboBox;
        lang->setObjectName(QStringLiteral("WelcomeLanguage"));
        lang->addItem(T("Automatic (%1)").arg(i18n::automaticName()), QStringLiteral("system"));
        for (const auto &l : i18n::languages())
            lang->addItem(l.second, l.first);
        lang->setCurrentIndex(qMax(0, lang->findData(cfg().language)));
        langLabel->setBuddy(lang);
        connect(lang, &QComboBox::activated, this, [lang] {
            const QString code = lang->currentData().toString();
            if (code != cfg().language) {
                cfg().language = code;
                inkApp()->applySettings();
            }
        });
        auto *langRow = new QHBoxLayout;
        langRow->addWidget(lang);
        langRow->addStretch(1);
        v->addLayout(langRow);
    } else if (m_step == 1) {
        title(T("How it looks"), 1.3);
        v->addSpacing(16);
        v->addWidget(heading(T("Theme")));
        v->addSpacing(6);
        auto *themes = new QButtonGroup(content);
        auto *grid = new QGridLayout;
        grid->setHorizontalSpacing(4);
        grid->setVerticalSpacing(4);
        inkApp()->updateDesktopTheme();
        QList<QPair<QString, QString>> ids = {{QStringLiteral("system"), T("Automatic")}, {QStringLiteral("desktop"), T("System")}};
        for (const Theme &t : theme::all())
            ids.append({t.id, T(t.name)});
        // As many in a row as the window has room for, rows as even as they can be.
        const int room = qMin(760, qMax(width(), 400) - 56);
        const int perRow = qBound(3, room / 92, int(ids.size())); // 88 + 4 apart
        const int rows = (int(ids.size()) + perRow - 1) / perRow;
        const int columns = (int(ids.size()) + rows - 1) / rows;
        for (int i = 0; i < ids.size(); ++i) {
            auto *tile = new ThemeTile(ids[i].first, ids[i].second, content);
            tile->setChecked(cfg().theme == ids[i].first);
            if (tile->isChecked() || !first)
                first = tile;
            themes->addButton(tile);
            grid->addWidget(tile, i / columns, i % columns);
        }
        grid->setColumnStretch(columns, 1);
        v->addLayout(grid);
        connect(themes, &QButtonGroup::buttonClicked, this, [this](QAbstractButton *b) {
            cfg().theme = static_cast<ThemeTile *>(b)->id();
            inkApp()->applySettings();
            update();
        });

        v->addSpacing(18);
        v->addWidget(heading(T("Text size")));
        v->addSpacing(6);
        auto *sizes = new QButtonGroup(content);
        auto *sizeRow = new QHBoxLayout;
        sizeRow->setSpacing(4);
        const QStringList sizeNames = {T("Small"), T("Medium"), T("Large"), T("Very large")};
        int nearest = 0;
        for (int i = 1; i < 4; ++i)
            if (qAbs(kSizes[i] - cfg().fontSize) < qAbs(kSizes[nearest] - cfg().fontSize))
                nearest = i;
        for (int i = 0; i < 4; ++i) {
            auto *b = new QToolButton;
            b->setText(QStringLiteral("A"));
            QFont f = b->font();
            f.setPointSizeF(f.pointSizeF() * kSizes[i] / 11.5);
            b->setFont(f);
            b->setCheckable(true);
            b->setChecked(i == nearest);
            b->setToolTip(sizeNames[i]);
            b->setAccessibleName(sizeNames[i]);
            b->setFocusPolicy(Qt::StrongFocus);
            b->setFixedSize(34, 32);
            sizes->addButton(b, i);
            sizeRow->addWidget(b);
        }
        sizeRow->addStretch(1);
        v->addLayout(sizeRow);
        connect(sizes, &QButtonGroup::idClicked, this, [](int i) {
            cfg().fontSize = kSizes[i];
            inkApp()->applySettings();
        });
    } else {
        title(T("How you write"), 1.3);
        v->addSpacing(16);
        v->addWidget(heading(T("New notes")));
        v->addSpacing(6);
        auto *modes = new QButtonGroup(content);
        auto *cards = new QHBoxLayout;
        cards->setSpacing(8);
        for (bool rich : {true, false}) {
            auto *card = new ModeCard(rich, content);
            card->setChecked((cfg().defaultMode == u"plain") != rich);
            if (card->isChecked())
                first = card;
            modes->addButton(card);
            cards->addWidget(card, 1);
        }
        v->addLayout(cards);
        connect(modes, &QButtonGroup::buttonClicked, this, [](QAbstractButton *b) {
            const bool rich = static_cast<ModeCard *>(b)->rich();
            cfg().defaultMode = rich ? QStringLiteral("rich") : QStringLiteral("plain");
            inkApp()->applySettings();
            // The empty note the window opened with follows the choice.
            const Document::Mode mode = rich ? Document::Mode::Rich : Document::Mode::Plain;
            for (MainWindow *w : inkApp()->windows())
                if (w->currentIsPristine() && w->currentDoc()->mode != mode)
                    w->currentDoc()->switchMode(mode, inkApp()->style());
        });

        if (platform::canOfferDefaultApp()) {
            v->addSpacing(18);
            v->addWidget(heading(T("Text files")));
            v->addSpacing(6);
            if (m_madeDefault) {
                v->addWidget(hint(T("Text and Markdown files now open in Inkling.")));
            } else {
#ifdef Q_OS_WIN
                auto *b = new QPushButton(T("Choose Inkling in Windows Settings…"));
                b->setToolTip(T("Windows lets you pick the app for .txt and .md files in its Default apps page."));
#else
                auto *b = new QPushButton(T("Open them with Inkling"));
                b->setToolTip(T("Text and Markdown files you open from the file manager will open here."));
#endif
                b->setAutoDefault(false);
                connect(b, &QPushButton::clicked, this, [this] {
                    if (!platform::setDefaultApp()) {
                        dialogs::message(this, T("Default app"),
                                         T("Could not set this automatically. Open your file manager, right-click a text or "
                                           "Markdown file, and choose Inkling under “Open with”."));
                        return;
                    }
#ifndef Q_OS_WIN
                    m_madeDefault = true;
                    QTimer::singleShot(0, this, [this] { build(); });
#endif
                });
                auto *bRow = new QHBoxLayout;
                bRow->addWidget(b);
                bRow->addStretch(1);
                v->addLayout(bRow);
            }
        }
        v->addSpacing(18);
        v->addWidget(hint(T("All of this, and much more, is in Preferences. This welcome is in the Help menu.")));
    }

    // --- bottom: back and next ---
    auto *foot = new QHBoxLayout;
    if (m_step > 0) {
        auto *back = new QPushButton(T("Back"));
        back->setObjectName(QStringLiteral("WelcomeBack"));
        back->setAutoDefault(false);
        connect(back, &QPushButton::clicked, this, [this] { go(m_step - 1); });
        foot->addWidget(back);
    }
    foot->addStretch(1);
    const bool last = m_step == kSteps - 1;
    auto *next = new QPushButton(last ? T("Start writing") : T("Next"));
    next->setObjectName(QStringLiteral("WelcomeNext"));
    next->setDefault(true);
    next->setAutoDefault(true);
    connect(next, &QPushButton::clicked, this, [this, last] { last ? finish() : go(m_step + 1); });
    foot->addWidget(next);
    page->addLayout(foot);

    m_scroll->setWidget(content);
    m_scroll->setFocusProxy(nullptr);
    (first ? first : static_cast<QWidget *>(next))->setFocus();
    if (m_step == 0)
        next->setFocus();
}
