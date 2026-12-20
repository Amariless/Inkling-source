#include "dialogs.h"
#include "app.h"
#include "framedialog.h"
#include "icons.h"
#include "platform.h"
#include "settings.h"
#include "theme.h"

#include <QApplication>
#include <QBoxLayout>
#include <QButtonGroup>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSpinBox>

#define T(x) QApplication::translate("Inkling", x)

namespace dialogs {

namespace {

QVBoxLayout *bodyLayout(FramedDialog &d, int margin = 20)
{
    auto *v = new QVBoxLayout(d.body());
    v->setContentsMargins(margin, margin - 4, margin, margin - 6);
    v->setSpacing(12);
    return v;
}

QDialogButtonBox *buttons(FramedDialog &d, QDialogButtonBox::StandardButtons std)
{
    auto *b = new QDialogButtonBox(std, d.body());
    QObject::connect(b, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(b, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    return b;
}

QLabel *hint(const QString &text)
{
    auto *l = new QLabel(text);
    l->setObjectName(QStringLiteral("Hint"));
    l->setWordWrap(true);
    return l;
}

// A small "i" that explains its neighbour on hover.
QLabel *infoBadge(const QString &tip)
{
    auto *l = new QLabel;
    l->setPixmap(icons::get(Icon::Info, theme::current().muted).pixmap(16, 16));
    l->setToolTip(tip);
    l->setCursor(Qt::WhatsThisCursor);
    return l;
}

} // namespace

int ask(QWidget *parent, const QString &title, const QString &text, const QString &info,
        const QStringList &labels, int destructive)
{
    FramedDialog d(parent);
    d.setWindowTitle(title);
    d.setMinimumWidth(440);
    QVBoxLayout *v = bodyLayout(d);
    auto *main = new QLabel(text);
    main->setWordWrap(true);
    QFont f = main->font();
    f.setPointSizeF(f.pointSizeF() * 1.08);
    f.setWeight(QFont::DemiBold);
    main->setFont(f);
    v->addWidget(main);
    if (!info.isEmpty())
        v->addWidget(hint(info));
    auto *row = new QHBoxLayout;
    row->addStretch(1);
    int result = -1;
    for (int i = labels.size() - 1; i >= 0; --i) {
        auto *b = new QPushButton(labels[i]);
        if (i == 0) {
            b->setDefault(true);
            b->setAutoDefault(true);
        }
        if (i == destructive)
            b->setStyleSheet(QStringLiteral("color: %1;").arg(theme::current().danger().name()));
        QObject::connect(b, &QPushButton::clicked, &d, [&d, &result, i] {
            result = i;
            d.accept();
        });
        row->insertWidget(1, b);
    }
    v->addSpacing(4);
    v->addLayout(row);
    d.exec();
    return result;
}

bool confirm(QWidget *parent, const QString &title, const QString &text, const QString &yes)
{
    return ask(parent, title, text, QString(), {yes, T("Cancel")}) == 0;
}

void message(QWidget *parent, const QString &title, const QString &text)
{
    ask(parent, title, text, QString(), {T("OK")});
}

QString getText(QWidget *parent, const QString &title, const QString &label, const QString &value, bool *ok)
{
    FramedDialog d(parent);
    d.setWindowTitle(title);
    d.setMinimumWidth(420);
    QVBoxLayout *v = bodyLayout(d);
    v->addWidget(new QLabel(label));
    auto *edit = new QLineEdit(value);
    edit->selectAll();
    v->addWidget(edit);
    v->addWidget(buttons(d, QDialogButtonBox::Ok | QDialogButtonBox::Cancel));
    edit->setFocus();
    *ok = d.exec() == QDialog::Accepted;
    return edit->text();
}

int getInt(QWidget *parent, const QString &title, const QString &label, int value, int min, int max, bool *ok)
{
    FramedDialog d(parent);
    d.setWindowTitle(title);
    d.setMinimumWidth(320);
    QVBoxLayout *v = bodyLayout(d);
    v->addWidget(new QLabel(label));
    auto *spin = new QSpinBox;
    spin->setRange(min, max);
    spin->setValue(value);
    spin->selectAll();
    v->addWidget(spin);
    v->addWidget(buttons(d, QDialogButtonBox::Ok | QDialogButtonBox::Cancel));
    spin->setFocus();
    *ok = d.exec() == QDialog::Accepted;
    return spin->value();
}

QColor getColor(QWidget *parent, const QColor &initial, const QString &title)
{
    FramedDialog d(parent);
    d.setWindowTitle(title);
    QVBoxLayout *v = bodyLayout(d, 12);
    auto *picker = new QColorDialog(initial);
    picker->setWindowFlags(Qt::Widget);
    picker->setOptions(QColorDialog::DontUseNativeDialog | QColorDialog::NoButtons);
    v->addWidget(picker);
    v->addWidget(buttons(d, QDialogButtonBox::Ok | QDialogButtonBox::Cancel));
    return d.exec() == QDialog::Accepted ? picker->currentColor() : QColor();
}

LinkResult editLink(QWidget *parent, QString *text, QString *url, bool existing)
{
    FramedDialog d(parent);
    d.setWindowTitle(existing ? T("Edit link") : T("Insert link"));
    d.setMinimumWidth(440);
    QVBoxLayout *v = bodyLayout(d);
    auto *form = new QFormLayout;
    form->setHorizontalSpacing(14);
    auto *t = new QLineEdit(*text);
    auto *u = new QLineEdit(*url);
    u->setPlaceholderText(QStringLiteral("https://"));
    form->addRow(T("Text"), t);
    form->addRow(T("Address"), u);
    v->addLayout(form);
    QDialogButtonBox *box = buttons(d, QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bool remove = false;
    if (existing) {
        QPushButton *rm = box->addButton(T("Remove link"), QDialogButtonBox::DestructiveRole);
        QObject::connect(rm, &QPushButton::clicked, &d, [&] {
            remove = true;
            d.accept();
        });
    }
    v->addWidget(box);
    (url->isEmpty() ? u : t)->setFocus();
    if (d.exec() != QDialog::Accepted)
        return LinkResult::Cancel;
    if (remove)
        return LinkResult::Remove;
    *text = t->text();
    *url = u->text().trimmed();
    return url->isEmpty() ? LinkResult::Cancel : LinkResult::Apply;
}

void about(QWidget *parent)
{
    FramedDialog d(parent);
    d.setWindowTitle(T("About Inkling"));
    QVBoxLayout *v = bodyLayout(d, 28);
    auto *icon = new QLabel;
    icon->setPixmap(icons::appIcon().pixmap(80, 80));
    icon->setAlignment(Qt::AlignCenter);
    auto *title = new QLabel(QStringLiteral("<h2 style='margin:0'>Inkling</h2>"));
    title->setAlignment(Qt::AlignCenter);
    auto *body = new QLabel(T("Version %1<br>A fast, tabbed notepad that never loses what you write.<br><br>Built with Qt %2.")
                                .arg(QStringLiteral(INKLING_VERSION), QString::fromLatin1(qVersion())));
    body->setAlignment(Qt::AlignCenter);
    body->setWordWrap(true);
    auto *credit = new QLabel(T("Free software under the MIT license. <a href=\"%1\">Source code</a>")
                                  .arg(QStringLiteral("https://github.com/Amariless/Inkling-source"))
                              + QStringLiteral("<br>")
                              + T("App icon by <a href=\"https://www.flaticon.com/authors/smashicons\">Smashicons</a> (Flaticon)."));
    credit->setObjectName(QStringLiteral("Hint"));
    credit->setAlignment(Qt::AlignCenter);
    credit->setOpenExternalLinks(true);
    v->addWidget(icon);
    v->addWidget(title);
    v->addWidget(body);
    v->addWidget(credit);
    v->addWidget(buttons(d, QDialogButtonBox::Close));
    d.exec();
}

void firstRun(QWidget *parent)
{
    FramedDialog d(parent, true);
    d.setWindowTitle(T("Welcome to Inkling"));
    d.setMinimumSize(520, 380);
    d.resize(600, qBound(380, parent ? parent->height() - 60 : 720, 720));

    auto *outer = new QVBoxLayout(d.body());
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto *scroll = new QScrollArea(d.body());
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll);
    auto *inner = new QWidget;
    scroll->setWidget(inner);
    QVBoxLayout *v = new QVBoxLayout(inner);
    v->setContentsMargins(26, 20, 26, 14);
    v->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("<h3 style='margin:0'>%1</h3>").arg(T("Welcome to Inkling")));
    v->addWidget(title);

    auto *bullets = new QLabel(
        QStringLiteral("<p style='margin:2px 0 0 0; line-height:150%'>%1</p>")
            .arg(QStringList{
                     T("Tabs and windows remember every note, saved or not, even after a restart or a crash."),
                     T("Markdown formatting (headings, bold, lists, tables) appears while you type."),
                     T("A version history keeps old text around, so nothing written is ever truly lost."),
                     T("The command palette (Ctrl+Shift+P) reaches every action and setting by its name."),
                 }
                     .join(QStringLiteral("<br>&bull;&nbsp; "))
                     .prepend(QStringLiteral("&bull;&nbsp; "))));
    bullets->setWordWrap(true);
    v->addWidget(bullets);

    v->addWidget(hint(T("Everything below can be changed later in Preferences. Hover over an option to see what it means.")));

    v->addSpacing(2);
    v->addWidget(new QLabel(QStringLiteral("<b>%1</b>").arg(T("How should new notes be created?"))));

    auto *group = new QButtonGroup(&d);
    auto *rich = new QRadioButton(T("Formatted text (Markdown, .md)"));
    rich->setToolTip(T("Headings, bold, lists and checkboxes are shown formatted while you type. "
                       "It is saved as Markdown: plain text with a few symbols that any program can open."));
    auto *plain = new QRadioButton(T("Plain text (.txt)"));
    plain->setToolTip(T("Only text, without formatting. Best for quick notes, code or configuration files."));
    group->addButton(rich);
    group->addButton(plain);
    (cfg().defaultMode == u"plain" ? plain : rich)->setChecked(true);
    auto *formatBox = new QVBoxLayout;
    formatBox->setSpacing(6);
    for (QRadioButton *r : {rich, plain}) {
        auto *row = new QHBoxLayout;
        row->addWidget(r);
        row->addWidget(infoBadge(r->toolTip()));
        row->addStretch(1);
        formatBox->addLayout(row);
    }
    v->addLayout(formatBox);

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(14);
    auto *enc = new QComboBox;
    const QString encTip = T("Encoding is how letters are stored as bytes. UTF-8 is today's standard and supports every "
                             "language and emoji; pick another one only if an old program needs it.");
    enc->addItem(T("UTF-8 (recommended)"), QStringLiteral("UTF-8"));
    enc->setItemData(0, encTip, Qt::ToolTipRole);
    enc->addItem(T("UTF-8 with BOM"), QStringLiteral("UTF-8 BOM"));
    enc->setItemData(1, T("UTF-8 plus an invisible mark at the start. Some old Windows programs (such as Excel) need it to "
                          "detect UTF-8 correctly."), Qt::ToolTipRole);
    enc->addItem(QStringLiteral("UTF-16 LE"), QStringLiteral("UTF-16 LE"));
    enc->setItemData(2, T("Two bytes per character. Only for tools that require it."), Qt::ToolTipRole);
    enc->setCurrentIndex(qMax(0, enc->findData(cfg().defaultEncoding)));
    enc->setToolTip(encTip);
    auto *eol = new QComboBox;
    const QString eolTip = T("Line ending is the invisible character that marks each line break. Windows uses CRLF; Linux "
                             "and macOS use LF. Almost every program understands both; it only matters for some developer tools.");
    eol->addItem(T("System default (recommended)"), QStringLiteral("system"));
    eol->addItem(QStringLiteral("LF (Linux, macOS)"), QStringLiteral("lf"));
    eol->addItem(QStringLiteral("CRLF (Windows)"), QStringLiteral("crlf"));
    for (int i = 0; i < eol->count(); ++i)
        eol->setItemData(i, eolTip, Qt::ToolTipRole);
    eol->setCurrentIndex(qMax(0, eol->findData(cfg().defaultEol)));
    eol->setToolTip(eolTip);
    auto labelWithInfo = [](const QString &text, const QString &tip) {
        auto *w = new QWidget;
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(new QLabel(text));
        h->addWidget(infoBadge(tip));
        return w;
    };
    form->addRow(labelWithInfo(T("Encoding"), encTip), enc);
    form->addRow(labelWithInfo(T("Line endings"), eolTip), eol);
    v->addSpacing(6);
    v->addLayout(form);

    v->addSpacing(6);
    v->addWidget(new QLabel(QStringLiteral("<b>%1</b>").arg(T("Appearance"))));
    auto *themeCombo = new QComboBox;
    themeCombo->addItem(T("Automatic (follow system)"), QStringLiteral("system"));
    for (const Theme &th : theme::all())
        themeCombo->addItem(T(th.name), th.id);
    themeCombo->setCurrentIndex(qMax(0, themeCombo->findData(cfg().theme)));
    QObject::connect(themeCombo, &QComboBox::currentIndexChanged, &d, [themeCombo] {
        cfg().theme = themeCombo->currentData().toString();
        inkApp()->applySettings();
    });
    auto *themeRow = new QHBoxLayout;
    themeRow->addWidget(new QLabel(T("Theme")));
    themeRow->addWidget(themeCombo, 1);
    v->addLayout(themeRow);
    v->addWidget(hint(T("Shown here right away, so you can see it before deciding. More themes and an accent colour are in Preferences ▸ Appearance.")));

    if (platform::canOfferDefaultApp()) {
        v->addSpacing(6);
        v->addWidget(new QLabel(QStringLiteral("<b>%1</b>").arg(T("Default app"))));
        auto *defBtn = new QPushButton(
#ifdef Q_OS_WIN
            T("Choose default apps…")
#else
            T("Make Inkling my default text editor")
#endif
        );
        QObject::connect(defBtn, &QPushButton::clicked, &d, [dlg = &d] {
            if (!platform::setDefaultApp())
                message(dlg, T("Default app"),
                        T("Could not set this automatically. Open your file manager, right-click a text or "
                          "Markdown file, and choose Inkling under “Open with”."));
        });
        auto *defRow = new QHBoxLayout;
        defRow->addWidget(defBtn);
        defRow->addStretch(1);
        v->addLayout(defRow);
    }

    auto *start = new QPushButton(T("Start writing"));
    start->setDefault(true);
    QObject::connect(start, &QPushButton::clicked, &d, &QDialog::accept);
    auto *row = new QHBoxLayout;
    row->addStretch(1);
    row->addWidget(start);
    v->addSpacing(6);
    v->addLayout(row);

    d.exec();
    Settings &s = cfg();
    s.defaultMode = plain->isChecked() ? QStringLiteral("plain") : QStringLiteral("rich");
    s.defaultEncoding = enc->currentData().toString();
    s.defaultEol = eol->currentData().toString();
    s.firstRunDone = true;
    inkApp()->applySettings();
}

} // namespace dialogs
