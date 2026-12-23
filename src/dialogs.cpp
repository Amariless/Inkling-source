#include "dialogs.h"
#include "app.h"
#include "framedialog.h"
#include "icons.h"
#include "settings.h"
#include "theme.h"

#include <QApplication>
#include <QBoxLayout>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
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
    if (text.contains(QLatin1String("<a href"))) {
        // A link someone has to follow (an installer page): it opens in the
        // browser, from the mouse or with Tab and Enter.
        main->setTextFormat(Qt::RichText);
        main->setOpenExternalLinks(true);
        main->setTextInteractionFlags(Qt::TextBrowserInteraction);
    }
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
                                  .arg(QStringLiteral("https://github.com/Amariless/Inkling/tree/main/source"))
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

} // namespace dialogs
