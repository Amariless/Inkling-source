#include "desktopcolors.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHash>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>

#ifdef INKLING_DBUS
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#endif

namespace desktop {

namespace {

QColor g_portalAccent;

#ifndef Q_OS_WIN
QString configDir()
{
    const QString x = qEnvironmentVariable("XDG_CONFIG_HOME");
    return x.isEmpty() ? QDir::homePath() + QStringLiteral("/.config") : x;
}

bool onKde()
{
    return qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(QLatin1String("KDE"), Qt::CaseInsensitive);
}

QStringList gtkCssFiles()
{
    return {configDir() + QStringLiteral("/gtk-4.0/gtk.css"), configDir() + QStringLiteral("/gtk-3.0/gtk.css")};
}

QByteArray readSmall(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 1024 * 1024)
        return {};
    return f.readAll();
}

#endif

// "239,240,241" (KDE) or "rgb(…)", "#rrggbb", a colour name (CSS).
QColor parseColor(QString v)
{
    v = v.trimmed();
    if (v.isEmpty())
        return {};
    static const QRegularExpression triple(QStringLiteral("^(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)(?:\\s*,\\s*(\\d+))?$"));
    static const QRegularExpression func(
        QStringLiteral("^rgba?\\(\\s*([\\d.]+)\\s*,\\s*([\\d.]+)\\s*,\\s*([\\d.]+)(?:\\s*,\\s*([\\d.]+))?\\s*\\)$"));
    QRegularExpressionMatch m = triple.match(v);
    if (!m.hasMatch())
        m = func.match(v);
    if (m.hasMatch()) {
        QColor c(qBound(0, int(m.captured(1).toDouble()), 255), qBound(0, int(m.captured(2).toDouble()), 255),
                 qBound(0, int(m.captured(3).toDouble()), 255));
        return c;
    }
    const QColor c = QColor::fromString(v);
    return c.isValid() ? QColor(c.rgb()) : QColor();
}

} // namespace

Colors fromKdeGlobals(const QByteArray &ini)
{
    // [Group] then key=value; groups such as "Colors:Window".
    QHash<QString, QString> v;
    QString group;
    for (const QByteArray &raw : ini.split('\n')) {
        const QString line = QString::fromUtf8(raw).trimmed();
        if (line.startsWith(u'[') && line.endsWith(u']')) {
            group = line.mid(1, line.size() - 2);
            continue;
        }
        const qsizetype eq = line.indexOf(u'=');
        if (eq > 0 && !line.startsWith(u'#'))
            v.insert(group + u'/' + line.left(eq).trimmed(), line.mid(eq + 1));
    }
    Colors c;
    c.window = parseColor(v.value(QStringLiteral("Colors:Window/BackgroundNormal")));
    c.windowText = parseColor(v.value(QStringLiteral("Colors:Window/ForegroundNormal")));
    c.view = parseColor(v.value(QStringLiteral("Colors:View/BackgroundNormal")));
    c.viewText = parseColor(v.value(QStringLiteral("Colors:View/ForegroundNormal")));
    c.muted = parseColor(v.value(QStringLiteral("Colors:View/ForegroundInactive")));
    c.button = parseColor(v.value(QStringLiteral("Colors:Button/BackgroundNormal")));
    c.accent = parseColor(v.value(QStringLiteral("General/AccentColor")));
    if (!c.accent.isValid())
        c.accent = parseColor(v.value(QStringLiteral("Colors:Selection/BackgroundNormal")));
    if (c.view.isValid() || c.accent.isValid())
        c.source = QStringLiteral("KDE");
    return c;
}

Colors fromGtkCss(const QByteArray &css)
{
    // @define-color name value; values that refer to another name are followed.
    QHash<QString, QString> defs;
    static const QRegularExpression re(QStringLiteral("@define-color\\s+([\\w-]+)\\s+([^;]+);"));
    const QString text = QString::fromUtf8(css);
    for (auto it = re.globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        defs.insert(m.captured(1), m.captured(2).trimmed());
    }
    auto get = [&](std::initializer_list<const char *> names) {
        for (const char *n : names) {
            QString v = defs.value(QLatin1String(n));
            for (int depth = 0; depth < 5 && v.startsWith(u'@'); ++depth)
                v = defs.value(v.mid(1));
            const QColor c = parseColor(v);
            if (c.isValid())
                return c;
        }
        return QColor();
    };
    Colors c;
    // libadwaita names first, then the GTK 3 theme names.
    c.window = get({"headerbar_bg_color", "window_bg_color", "theme_bg_color"});
    c.windowText = get({"headerbar_fg_color", "window_fg_color", "theme_fg_color"});
    c.view = get({"view_bg_color", "theme_base_color"});
    c.viewText = get({"view_fg_color", "theme_text_color"});
    c.button = get({"popover_bg_color", "card_bg_color", "theme_bg_color"});
    c.muted = get({"insensitive_fg_color", "unfocused_fg_color"});
    c.accent = get({"accent_bg_color", "accent_color", "theme_selected_bg_color"});
    if (c.view.isValid() || c.window.isValid() || c.accent.isValid())
        c.source = QStringLiteral("GTK");
    return c;
}

Colors read()
{
    Colors c;
#ifndef Q_OS_WIN
    if (onKde())
        c = fromKdeGlobals(readSmall(configDir() + QStringLiteral("/kdeglobals")));
    if (c.source.isEmpty()) {
        for (const QString &f : gtkCssFiles()) {
            c = fromGtkCss(readSmall(f));
            if (!c.source.isEmpty())
                break;
        }
    }
    if (g_portalAccent.isValid() && c.source != u"KDE") {
        c.accent = g_portalAccent;
        c.source += c.source.isEmpty() ? QStringLiteral("portal") : QStringLiteral("+portal");
    }
#else
    // AccentColor is 0xAABBGGRR.
    const QSettings dwm(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\DWM"), QSettings::NativeFormat);
    bool ok = false;
    const quint32 abgr = dwm.value(QStringLiteral("AccentColor")).toUInt(&ok);
    if (ok) {
        c.accent = QColor(abgr & 0xff, (abgr >> 8) & 0xff, (abgr >> 16) & 0xff);
        c.source = QStringLiteral("Windows");
    }
#endif
    return c;
}

QColor portalAccent()
{
    return g_portalAccent;
}

Watcher::Watcher(QObject *parent)
    : QObject(parent)
{
    m_files = new QFileSystemWatcher(this);
    // Editors and settings tools replace the file instead of writing it in
    // place, so the folder is watched too; several writes come at once.
    auto *settle = new QTimer(this);
    settle->setSingleShot(true);
    settle->setInterval(150);
    connect(settle, &QTimer::timeout, this, [this] {
        watchFiles();
        Q_EMIT changed();
    });
    connect(m_files, &QFileSystemWatcher::fileChanged, settle, qOverload<>(&QTimer::start));
    connect(m_files, &QFileSystemWatcher::directoryChanged, settle, qOverload<>(&QTimer::start));
    watchFiles();

#ifdef INKLING_DBUS
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    const QString service = QStringLiteral("org.freedesktop.portal.Desktop");
    const QString path = QStringLiteral("/org/freedesktop/portal/desktop");
    const QString iface = QStringLiteral("org.freedesktop.portal.Settings");
    bus.connect(service, path, iface, QStringLiteral("SettingChanged"), this, SLOT(portalSignal(QDBusMessage)));
    QDBusMessage call = QDBusMessage::createMethodCall(service, path, iface, QStringLiteral("ReadOne"));
    call << QStringLiteral("org.freedesktop.appearance") << QStringLiteral("accent-color");
    // Only a portal that is already running: never start one for this.
    call.setAutoStartService(false);
    // Asynchronous: a missing or slow portal never delays the window.
    auto *pending = new QDBusPendingCallWatcher(bus.asyncCall(call, 2000), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusMessage reply = w->reply();
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
            return;
        QDBusMessage fake = QDBusMessage::createSignal(QStringLiteral("/"), QStringLiteral("x.y"), QStringLiteral("z"));
        fake << QStringLiteral("org.freedesktop.appearance") << QStringLiteral("accent-color") << reply.arguments().first();
        portalSignal(fake);
    });
#endif
}

void Watcher::watchFiles()
{
#ifndef Q_OS_WIN // Windows tells through Qt's theme change event
    QStringList want;
    if (onKde())
        want << configDir() + QStringLiteral("/kdeglobals");
    want << gtkCssFiles();
    for (const QString &f : std::as_const(want)) {
        if (QFileInfo::exists(f) && !m_files->files().contains(f))
            m_files->addPath(f);
        const QString dir = QFileInfo(f).absolutePath();
        if (QFileInfo::exists(dir) && !m_files->directories().contains(dir))
            m_files->addPath(dir);
    }
    // So a gtk-3.0 or gtk-4.0 folder made later is noticed too.
    if (QFileInfo::exists(configDir()) && !m_files->directories().contains(configDir()))
        m_files->addPath(configDir());
#endif
}

#ifdef INKLING_DBUS
void Watcher::portalSignal(const QDBusMessage &msg)
{
    const QList<QVariant> args = msg.arguments();
    if (args.size() < 3 || args.at(0).toString() != u"org.freedesktop.appearance" || args.at(1).toString() != u"accent-color")
        return;
    // A variant (maybe inside another) holding a (ddd) structure; values
    // outside 0..1 mean "no accent".
    QVariant v = args.at(2);
    while (v.canConvert<QDBusVariant>() && v.userType() == qMetaTypeId<QDBusVariant>())
        v = v.value<QDBusVariant>().variant();
    QColor accent;
    if (v.userType() == qMetaTypeId<QDBusArgument>()) {
        const QDBusArgument arg = v.value<QDBusArgument>();
        double r = -1, g = -1, b = -1;
        arg.beginStructure();
        arg >> r >> g >> b;
        arg.endStructure();
        if (r >= 0 && r <= 1 && g >= 0 && g <= 1 && b >= 0 && b <= 1)
            accent = QColor::fromRgbF(float(r), float(g), float(b));
    }
    if (accent == g_portalAccent)
        return;
    g_portalAccent = accent;
    Q_EMIT changed();
}
#endif

} // namespace desktop
