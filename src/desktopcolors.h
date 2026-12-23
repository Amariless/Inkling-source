// The desktop's own colours, for the "System" theme: the full colour set
// from KDE's kdeglobals, the colours a GTK theme or the user defines in
// gtk.css (GNOME, Cinnamon, XFCE and others), and the accent from the
// freedesktop portal or Windows. Whatever is missing stays invalid and is
// filled from Inkling's own light or dark theme.
#pragma once

#include <QColor>
#include <QObject>
#include <QStringList>

class QFileSystemWatcher;
#ifdef INKLING_DBUS
class QDBusMessage;
#endif

namespace desktop {

struct Colors {
    QColor window, windowText; // title bars, toolbars
    QColor view, viewText;     // text areas
    QColor muted;              // secondary text
    QColor button;             // menus, buttons
    QColor accent;
    QString source;            // "KDE", "GTK", "portal", "Windows" (joined with "+")
};

// Reads what is there now; quick (two small files at most).
Colors read();
// Parsers, public for the tests.
Colors fromKdeGlobals(const QByteArray &ini);
Colors fromGtkCss(const QByteArray &css);

// Tells when any of it changes: the files are watched and the portal's
// SettingChanged signal is followed; nothing is polled.
class Watcher : public QObject
{
    Q_OBJECT
public:
    explicit Watcher(QObject *parent);

Q_SIGNALS:
    void changed();

#ifdef INKLING_DBUS
private Q_SLOTS:
    void portalSignal(const QDBusMessage &msg);
#endif

private:
    void watchFiles();
    QFileSystemWatcher *m_files = nullptr;
    QColor m_portalAccent;
};

// The portal accent last received by a Watcher (invalid before).
QColor portalAccent();

} // namespace desktop
