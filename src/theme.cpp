#include "theme.h"
#include "desktopcolors.h"

#include <QApplication>
#include <QFont>
#include <QStyle>

#include <algorithm>
#include <cmath>

namespace theme {

namespace {
Theme g_current;
Theme g_desktop;
}

QColor mix(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

double contrast(const QColor &a, const QColor &b)
{
    const auto lum = [](const QColor &c) {
        const auto ch = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * ch(c.redF()) + 0.7152 * ch(c.greenF()) + 0.0722 * ch(c.blueF());
    };
    const double la = lum(a), lb = lum(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

QColor readable(const QColor &ink, const QColor &on, double ratio)
{
    // Keeps the hue and moves the lightness away from the background, a
    // little at a time, until the text can be read on it.
    const bool darken = on.lightnessF() > 0.5;
    QColor c = ink.toHsl();
    c.setAlpha(255);
    for (int i = 0; i < 40 && contrast(c, on) < ratio; ++i) {
        const double l = c.lightnessF() + (darken ? -0.025 : 0.025);
        c.setHslF(c.hslHueF(), c.hslSaturationF(), qBound(0.0, l, 1.0));
    }
    return c.toRgb();
}

QString css(const QColor &c)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}

const QList<Theme> &all()
{
    static const QList<Theme> t = {
        {QStringLiteral("light"), QT_TRANSLATE_NOOP("Inkling", "Light"), false,
         QColor(QRgb(0xf3f3f5)), QColor(QRgb(0xffffff)), QColor(QRgb(0xfbfbfc)), QColor(QRgb(0x1d1d1f)), QColor(QRgb(0x6e6e73)), QColor(QRgb(0xe2e2e6)), QColor(QRgb(0x2f6fed))},
        {QStringLiteral("dark"), QT_TRANSLATE_NOOP("Inkling", "Dark"), true,
         QColor(QRgb(0x1c1c1e)), QColor(QRgb(0x252528)), QColor(QRgb(0x2c2c30)), QColor(QRgb(0xe8e8ea)), QColor(QRgb(0x9a9aa0)), QColor(QRgb(0x36363b)), QColor(QRgb(0x5b8cff))},
        {QStringLiteral("paper"), QT_TRANSLATE_NOOP("Inkling", "Paper"), false,
         QColor(QRgb(0xece4d4)), QColor(QRgb(0xf8f3e8)), QColor(QRgb(0xf6f0e3)), QColor(QRgb(0x3b3226)), QColor(QRgb(0x6b5e4b)), QColor(QRgb(0xdcd1bc)), QColor(QRgb(0xb8652a))},
        {QStringLiteral("solarized"), QT_TRANSLATE_NOOP("Inkling", "Solarized"), false,
         QColor(QRgb(0xeee8d5)), QColor(QRgb(0xfdf6e3)), QColor(QRgb(0xf7f0dc)), QColor(QRgb(0x4b5d63)), QColor(QRgb(0x57696d)), QColor(QRgb(0xe0d9c3)), QColor(QRgb(0x268bd2))},
        {QStringLiteral("mint"), QT_TRANSLATE_NOOP("Inkling", "Mint"), false,
         QColor(QRgb(0xe8f1ed)), QColor(QRgb(0xf8fcfa)), QColor(QRgb(0xf2f8f5)), QColor(QRgb(0x1f2d27)), QColor(QRgb(0x55695f)), QColor(QRgb(0xd3e3db)), QColor(QRgb(0x15936b))},
        {QStringLiteral("nord"), QT_TRANSLATE_NOOP("Inkling", "Nord"), true,
         QColor(QRgb(0x2a303b)), QColor(QRgb(0x323946)), QColor(QRgb(0x3a4250)), QColor(QRgb(0xe5e9f0)), QColor(QRgb(0xa7b1c2)), QColor(QRgb(0x434c5e)), QColor(QRgb(0x88c0d0))},
        {QStringLiteral("dusk"), QT_TRANSLATE_NOOP("Inkling", "Dusk"), true,
         QColor(QRgb(0x191724)), QColor(QRgb(0x1f1d2e)), QColor(QRgb(0x26233a)), QColor(QRgb(0xe0def4)), QColor(QRgb(0x908caa)), QColor(QRgb(0x393552)), QColor(QRgb(0xc4a7e7))},
        {QStringLiteral("midnight"), QT_TRANSLATE_NOOP("Inkling", "Midnight"), true,
         QColor(QRgb(0x000000)), QColor(QRgb(0x0b0b0d)), QColor(QRgb(0x151518)), QColor(QRgb(0xd6d6da)), QColor(QRgb(0x8a8a92)), QColor(QRgb(0x232328)), QColor(QRgb(0x7aa2f7))},
        // For low vision, and what "Automatic" becomes when the desktop asks
        // for high contrast: pure black and white, strong rules, every
        // secondary text at 7:1 or more.
        {QStringLiteral("contrast-light"), QT_TRANSLATE_NOOP("Inkling", "High contrast light"), false,
         QColor(QRgb(0xffffff)), QColor(QRgb(0xffffff)), QColor(QRgb(0xf6f6f6)), QColor(QRgb(0x000000)), QColor(QRgb(0x2b2b2b)), QColor(QRgb(0x4a4a4a)), QColor(QRgb(0x0039b5))},
        {QStringLiteral("contrast-dark"), QT_TRANSLATE_NOOP("Inkling", "High contrast dark"), true,
         QColor(QRgb(0x000000)), QColor(QRgb(0x000000)), QColor(QRgb(0x101010)), QColor(QRgb(0xffffff)), QColor(QRgb(0xd8d8d8)), QColor(QRgb(0xbdbdbd)), QColor(QRgb(0xffd400))},
    };
    return t;
}

const Theme &byId(const QString &id)
{
    if (id == u"desktop") {
        if (g_desktop.id.isEmpty()) {
            g_desktop = all().first();
            g_desktop.id = QStringLiteral("desktop");
            g_desktop.name = QT_TRANSLATE_NOOP("Inkling", "System");
        }
        return g_desktop;
    }
    for (const Theme &t : all())
        if (t.id == id)
            return t;
    return all().first();
}

const Theme &current()
{
    if (g_current.id.isEmpty())
        g_current = all().first();
    return g_current;
}

QColor systemAccent()
{
    // Read once, before the first apply() replaces the application palette.
    static const QColor c = [] {
        const QPalette p = QGuiApplication::palette();
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        const QColor a = p.color(QPalette::Accent);
        if (a.isValid())
            return a;
#endif
        return p.color(QPalette::Highlight);
    }();
    return c;
}

Theme resolve(const QString &id, const QString &light, const QString &dark, const QString &accent, bool systemDark,
              bool systemHighContrast)
{
    Theme t = id != u"system"      ? byId(id)
            : systemHighContrast ? byId(systemDark ? QStringLiteral("contrast-dark") : QStringLiteral("contrast-light"))
                                 : byId(systemDark ? dark : light);
    // A chosen accent would undo what the high-contrast themes are for.
    const QColor a = accent == u"system" ? systemAccent() : QColor(accent);
    if (!accent.isEmpty() && a.isValid() && !t.id.startsWith(u"contrast"))
        t.accent = a;
    return t;
}

Theme fromDesktop(const desktop::Colors &c, const Theme &lightBase, const Theme &darkBase, bool systemDark)
{
    const QColor ground = c.view.isValid() ? c.view : c.window;
    const bool dark = ground.isValid() ? ground.lightnessF() < 0.5 : systemDark;
    Theme t = dark ? darkBase : lightBase;
    t.id = QStringLiteral("desktop");
    t.name = QT_TRANSLATE_NOOP("Inkling", "System");
    t.dark = dark;
    // Colours of the other lightness would leave a light window with dark
    // menus (or the reverse): only the ones that match are taken.
    auto fits = [dark](const QColor &x) { return x.isValid() && (x.lightnessF() < 0.5) == dark; };
    if (fits(c.view))
        t.editor = c.view;
    if (fits(c.window))
        t.chrome = c.window;
    else if (fits(c.view))
        t.chrome = mix(t.editor, QColor(Qt::black), dark ? 0.25 : 0.05);
    if (fits(c.button))
        t.surface = c.button;
    else if (fits(c.view))
        t.surface = mix(t.editor, t.chrome, 0.5);
    const QColor ink = c.viewText.isValid() ? c.viewText : c.windowText;
    if (ink.isValid() && (ink.lightnessF() < 0.5) != dark)
        t.text = ink;
    t.muted = c.muted.isValid() && (c.muted.lightnessF() < 0.5) != dark ? c.muted : mix(t.text, t.editor, 0.4);
    t.border = mix(t.chrome, t.text, dark ? 0.16 : 0.12);
    if (c.accent.isValid())
        t.accent = QColor(c.accent.rgb());
    // Readable everywhere it is drawn: on the text area, the bars and menus.
    const QColor grounds[] = {t.editor, t.chrome, t.surface};
    auto worst = [&](const QColor &ink) {
        QColor w = grounds[0];
        for (const QColor &g : grounds)
            if (contrast(ink, g) < contrast(ink, w))
                w = g;
        return w;
    };
    for (int i = 0; i < 3; ++i) {
        t.text = readable(t.text, worst(t.text), 4.5);
        t.muted = readable(t.muted, worst(t.muted), 4.5);
    }
    return t;
}

void setDesktop(const Theme &t)
{
    g_desktop = t;
}

void apply(const Theme &t, int uiFontSize)
{
    g_current = t;
    QPalette p;
    const QColor sel = t.selection();
    for (QPalette::ColorGroup g : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        p.setColor(g, QPalette::Window, t.surface);
        p.setColor(g, QPalette::WindowText, t.text);
        p.setColor(g, QPalette::Base, t.editor);
        p.setColor(g, QPalette::AlternateBase, t.chrome);
        p.setColor(g, QPalette::Text, t.text);
        p.setColor(g, QPalette::Button, t.surface);
        p.setColor(g, QPalette::ButtonText, t.text);
        p.setColor(g, QPalette::BrightText, t.accentText());
        p.setColor(g, QPalette::ToolTipBase, t.surface);
        p.setColor(g, QPalette::ToolTipText, t.text);
        p.setColor(g, QPalette::PlaceholderText, t.muted);
        p.setColor(g, QPalette::Highlight, sel);
        p.setColor(g, QPalette::HighlightedText, t.text);
        p.setColor(g, QPalette::Link, t.link());
        p.setColor(g, QPalette::LinkVisited, t.link());
        p.setColor(g, QPalette::Light, mix(t.surface, Qt::white, 0.15));
        p.setColor(g, QPalette::Midlight, mix(t.surface, t.border, 0.5));
        p.setColor(g, QPalette::Mid, t.border);
        p.setColor(g, QPalette::Dark, mix(t.border, t.text, 0.25));
        p.setColor(g, QPalette::Shadow, QColor(0, 0, 0, 80));
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        p.setColor(g, QPalette::Accent, t.accent);
#endif
    }
    for (QPalette::ColorRole r : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, r, t.muted);
    QApplication::setPalette(p);

    if (uiFontSize > 0) {
        QFont f = QApplication::font();
        f.setPointSize(uiFontSize);
        QApplication::setFont(f);
    }

    const QString text = css(t.text), muted = css(t.muted), border = css(t.border), accent = css(t.accent);
    const QString surface = css(t.surface), editor = css(t.editor), chrome = css(t.chrome), hover = css(t.hover());
    QColor handle = t.text;
    handle.setAlphaF(0.22f);
    QColor handleHover = t.text;
    handleHover.setAlphaF(0.4f);

    QString s = QStringLiteral(R"(
QToolTip { background: %surface; color: %text; border: 1px solid %border; border-radius: 6px; padding: 4px 8px; }
QMenuBar { background: transparent; color: %text; border: none; spacing: 0px; }
QMenuBar::item { padding: 5px 9px; border-radius: 6px; background: transparent; }
QMenuBar::item:selected, QMenuBar::item:pressed { background: %hover; }
QMenu { background: %surface; color: %text; border: 1px solid %border; border-radius: 9px; padding: 5px; }
QMenu::item { padding: 6px 26px 6px 28px; border-radius: 6px; background: transparent; }
QMenu::item:selected { background: %hover; }
QMenu::item:disabled { color: %muted; }
QMenu::separator { height: 1px; background: %border; margin: 5px 8px; }
QMenu::indicator { width: 14px; height: 14px; left: 8px; }
QMenu::right-arrow { right: 8px; }
QScrollBar:vertical { background: transparent; width: 14px; margin: 0; }
QScrollBar:horizontal { background: transparent; height: 14px; margin: 0; }
QScrollBar::handle:vertical { background: %handle; min-height: 36px; border-radius: 2px; margin: 3px 3px 3px 7px; }
QScrollBar::handle:horizontal { background: %handle; min-width: 36px; border-radius: 2px; margin: 7px 3px 3px 3px; }
QScrollBar::handle:vertical:hover { background: %handleHover; border-radius: 4px; margin: 3px 3px 3px 3px; }
QScrollBar::handle:horizontal:hover { background: %handleHover; border-radius: 4px; margin: 3px 3px 3px 3px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; border: none; background: none; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
QSplitter#Split::handle { background: %border; }
QAbstractScrollArea::corner { background: transparent; }
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit#Field, QKeySequenceEdit {
    background: %editor; color: %text; border: 1px solid %border; border-radius: 6px; padding: 4px 8px;
    selection-background-color: %selection; selection-color: %text; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus { border: 1px solid %accent; }
QComboBox::drop-down { border: none; width: 22px; }
QSpinBox::up-button, QSpinBox::down-button, QDoubleSpinBox::up-button, QDoubleSpinBox::down-button { width: 0; border: none; }
QComboBox QAbstractItemView { background: %surface; color: %text; border: 1px solid %border; selection-background-color: %hover; selection-color: %text; outline: 0; }
QPushButton { background: %surface; color: %text; border: 1px solid %border; border-radius: 6px; padding: 5px 14px; min-height: 18px; }
QPushButton:hover { background: %hover; }
QPushButton:pressed { background: %pressed; }
QPushButton:default { background: %accentFill; color: %accentText; border: 1px solid %accentFill; }
QPushButton:focus { border: 1px solid %accent; }
QPushButton:default:focus { border: 1px solid %text; }
QPushButton:disabled { color: %muted; }
QToolButton { background: transparent; color: %text; border: none; border-radius: 6px; padding: 4px; }
QToolButton:hover { background: %hover; }
QToolButton:pressed, QToolButton:checked { background: %pressed; }
QToolButton:focus { border: 1px solid %accent; }
QToolButton::menu-indicator { image: none; width: 0; }
QListWidget, QTreeWidget, QTableWidget, QListView, QTreeView {
    background: %editor; color: %text; border: 1px solid %border; border-radius: 8px; outline: 0; }
QListWidget::item, QTreeWidget::item, QListView::item { padding: 5px 8px; border-radius: 5px; }
QListWidget::item:selected, QTreeWidget::item:selected, QListView::item:selected, QTableWidget::item:selected { background: %hover; color: %text; }
QListWidget::item:hover, QTreeWidget::item:hover { background: %hoverSoft; }
QHeaderView::section { background: %surface; color: %muted; border: none; border-bottom: 1px solid %border; padding: 5px 8px; }
QTableWidget { gridline-color: transparent; }
QDialog, QMessageBox, QInputDialog { background: %surface; }
QGroupBox { border: 1px solid %border; border-radius: 8px; margin-top: 14px; padding: 10px 8px 8px 8px; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: %muted; }
QCheckBox, QRadioButton { color: %text; spacing: 8px; }
QCheckBox:focus, QRadioButton:focus { background: %selection; border-radius: 5px; }
QSlider::groove:horizontal { height: 4px; background: %border; border-radius: 2px; }
QSlider::handle:horizontal { width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; background: %accent; }
#Header { background: %chrome; }
#UpdateNotice { color: %link; padding: 3px 9px; border: 1px solid %link; border-radius: 11px; font-weight: 600; }
#UpdateNotice:hover { background: %hover; }
#FormatBar { background: %editor; border-bottom: 1px solid %border; }
#StatusBar { background: %chrome; border-top: 1px solid %border; }
#StatusBar QToolButton { color: %muted; padding: 2px 8px; border-radius: 5px; }
#StatusBar QToolButton:disabled { color: %muted; background: transparent; }
#StatusBar QToolButton:hover { color: %text; background: %hover; }
#Outline { background: %editor; border: none; border-left: 1px solid %border; border-radius: 0; }
#Outline::item { padding: 4px 10px; }
#FindBar, #Palette { background: %surface; border: 1px solid %border; border-radius: 10px; }
#FindBar QLineEdit, #Palette QLineEdit { background: %editor; }
#Palette QListWidget { border: none; background: transparent; }
#Suggest { background: %surface; border: 1px solid %border; border-radius: 8px; padding: 4px; }
#Suggest::item { padding: 3px 5px; border-radius: 5px; }
#Suggest::item:selected { background: %pressed; }
#Banner { background: %bannerBg; border-bottom: 1px solid %border; }
#Banner QLabel { color: %text; }
#PrefsNav { background: %chrome; border: none; border-right: 1px solid %border; border-radius: 0; padding: 6px; }
#PrefsNav::item { padding: 8px 12px; margin: 1px 0; }
#PrefsNav::item:selected { background: %hover; color: %text; }
#Hint { color: %muted; }
QTabBar QToolButton { background: %chrome; border-radius: 4px; }
)");
    QColor hoverSoft = t.hover();
    hoverSoft.setAlphaF(hoverSoft.alphaF() * 0.6);
    QColor banner = mix(t.editor, t.accent, 0.12);
    if (t.id.startsWith(u"contrast")) // a shade of grey alone is not enough here
        s += QStringLiteral("QToolButton:checked { border: 1px solid %text; }\n");
    s.replace(QStringLiteral("%surface"), surface)
        .replace(QStringLiteral("%selection"), css(sel))
        .replace(QStringLiteral("%text"), text)
        .replace(QStringLiteral("%muted"), muted)
        .replace(QStringLiteral("%border"), border)
        .replace(QStringLiteral("%pressed"), css(t.pressed()))
        .replace(QStringLiteral("%accentText"), css(t.accentText()))
        .replace(QStringLiteral("%accentFill"), css(t.accentFill()))
        .replace(QStringLiteral("%link"), css(t.link()))
        .replace(QStringLiteral("%accent"), accent)
        .replace(QStringLiteral("%editor"), editor)
        .replace(QStringLiteral("%chrome"), chrome)
        .replace(QStringLiteral("%hoverSoft"), css(hoverSoft))
        .replace(QStringLiteral("%hover"), hover)
        .replace(QStringLiteral("%handleHover"), css(handleHover))
        .replace(QStringLiteral("%handle"), css(handle))
        .replace(QStringLiteral("%bannerBg"), css(banner));
    qApp->setStyleSheet(s);
}

} // namespace theme

QColor Theme::hover() const
{
    QColor c = dark ? QColor(255, 255, 255) : QColor(0, 0, 0);
    c.setAlphaF(dark ? 0.08f : 0.06f);
    return c;
}

QColor Theme::selection() const
{
    return theme::mix(editor, accent, dark ? 0.38 : 0.26);
}

QColor Theme::currentLine() const
{
    QColor c = dark ? QColor(255, 255, 255) : QColor(0, 0, 0);
    c.setAlphaF(dark ? 0.035f : 0.03f);
    return c;
}

QColor Theme::match() const
{
    QColor c(0xf5, 0xc2, 0x2e);
    c.setAlphaF(dark ? 0.35f : 0.45f);
    return c;
}

QColor Theme::matchCurrent() const
{
    QColor c(0xff, 0x8c, 0x1a);
    c.setAlphaF(dark ? 0.7f : 0.75f);
    return c;
}

QColor Theme::pressed() const
{
    // The high-contrast themes' rules are too close to the text to sit under it.
    return id.startsWith(u"contrast") ? theme::mix(surface, text, 0.25) : border;
}

QColor Theme::accentText() const
{
    const QColor black(0x10, 0x10, 0x14), white(Qt::white);
    return theme::contrast(black, accent) > theme::contrast(white, accent) ? black : white;
}

QColor Theme::link() const
{
    // Readable on the page and on the chrome (the title row shows links too).
    return theme::readable(theme::readable(accent, editor), chrome);
}

QColor Theme::code() const
{
    const QColor red = dark ? QColor(0xff, 0x7b, 0x72) : QColor(0xc7, 0x25, 0x4e);
    return theme::readable(red, theme::mix(editor, text, dark ? 0.12 : 0.075));
}

QColor Theme::math() const
{
    return theme::readable(dark ? QColor(0xc2, 0x9b, 0xf2) : QColor(0x86, 0x4c, 0xc9), editor);
}

QColor Theme::danger() const
{
    return theme::readable(dark ? QColor(0xff, 0x6b, 0x6b) : QColor(0xd1, 0x24, 0x2f), surface);
}

QColor Theme::accentFill() const
{
    // The default button: the accent, darkened or lightened if needed so its
    // label (white or near-black, whichever reads better) has enough contrast.
    const QColor label = accentText();
    QColor c = accent.toHsl();
    const bool darken = label.lightnessF() > 0.5;
    for (int i = 0; i < 40 && theme::contrast(c, label) < 4.5; ++i) {
        const double l = c.lightnessF() + (darken ? -0.02 : 0.02);
        c.setHslF(c.hslHueF(), c.hslSaturationF(), qBound(0.0, l, 1.0));
    }
    return c.toRgb();
}
