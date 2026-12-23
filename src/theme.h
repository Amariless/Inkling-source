// Colour themes. A theme is a handful of colours; the palette and the style
// sheet are generated from it once when it changes, so switching themes costs
// nothing while typing.
#pragma once

#include <QColor>
#include <QList>
#include <QPalette>
#include <QString>

namespace desktop {
struct Colors;
}

struct Theme {
    QString id;
    const char *name;   // translatable
    bool dark;
    QColor chrome;      // title and tab bar
    QColor editor;      // text area, active tab
    QColor surface;     // menus, popups, dialogs
    QColor text;
    QColor muted;
    QColor border;
    QColor accent;

    QColor hover() const;
    QColor selection() const;
    QColor currentLine() const;
    QColor match() const;
    QColor matchCurrent() const;
    QColor pressed() const; // under a pressed or checked button, readable under text
    QColor accentText() const;
    QColor accentFill() const; // the default button's fill, readable under accentText()
    // Coloured inks for text, each readable on what it is drawn on (4.5:1).
    QColor link() const;
    QColor code() const;  // inline code, on its chip
    QColor math() const;
    QColor danger() const; // destructive choices, on the surface
};

namespace theme {

const QList<Theme> &all();
const Theme &byId(const QString &id);
const Theme &current();
// The desktop's accent colour, as Qt read it before Inkling set its palette.
QColor systemAccent();
// Resolves "system" against the OS colour scheme and applies the accent
// (a colour, "system" for the desktop's, or empty for the theme's).
// With systemHighContrast, "system" picks one of the high-contrast themes.
Theme resolve(const QString &id, const QString &light, const QString &dark, const QString &accent, bool systemDark,
              bool systemHighContrast = false);
void apply(const Theme &t, int uiFontSize);
// The "System" theme (id "desktop"): the desktop's colours, with what is
// missing taken from the light or dark base, and every text colour moved
// until it reads at 4.5:1 on each background. byId("desktop") returns the
// one last given to setDesktop().
Theme fromDesktop(const desktop::Colors &c, const Theme &lightBase, const Theme &darkBase, bool systemDark);
void setDesktop(const Theme &t);
QString css(const QColor &c);
// WCAG contrast ratio between two colours (1 to 21).
double contrast(const QColor &a, const QColor &b);
// ink with its lightness moved until it reaches `ratio` against `on`.
QColor readable(const QColor &ink, const QColor &on, double ratio = 4.5);
QColor mix(const QColor &a, const QColor &b, qreal t);

} // namespace theme
