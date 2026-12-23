// What Inkling tells the desktop about itself: recent files, the taskbar
// jump list, coming back after a restart and the "New document" template.
#pragma once

#include <QString>
#include <QStringList>

namespace platform {

// Started by the system after a restart (see reopenAfterRestart).
inline constexpr const char *kRestoreArg = "--restore-session";

// Windows: asks to be started again after an update restart. Linux: removes
// the one-shot autostart entry left by rememberForNextLogin().
void startup(bool reopenAfterRestart);

// Linux: the session is ending with Inkling open; start it once at the next login.
void rememberForNextLogin();

// The desktop's list of recent documents (Windows Recent, GTK/KDE recently-used.xbel).
void addRecentDocument(const QString &path);

// Windows taskbar jump list: recent files plus a "New window" task.
struct JumpListTexts {
    QString recent;
    QString newWindow;
};
void updateJumpList(const QStringList &recentFiles, const JumpListTexts &texts);

// Linux: an empty "<name>.md" in the user's Templates folder, so file
// managers offer it under "Create new". Only once; a deleted one stays deleted.
bool installTemplate(const QString &baseName);

// Copies the folder from into to, if to is missing or empty; files already
// there are kept. For data left under an earlier name (the Flatpak was
// dev.inkling.Inkling until 1.2, and Flatpak keeps each name's data apart).
bool adoptData(const QString &from, const QString &to);

// Whether setDefaultApp() has any chance of doing something on this system.
// There is no single portable way to become the default app for a file
// type, so this reflects what the current platform actually supports
// (Flatpak already gets the right "Open with" entry from its desktop file,
// with no extra step needed).
bool canOfferDefaultApp();

// Windows: opens the system's own "Default apps" page so the user can pick
// Inkling (Windows has not allowed an application to set itself as the
// default silently since Windows 8). Linux: asks xdg-mime to make Inkling
// the default for plain text and Markdown files. Returns whether it could
// even be attempted; a Linux failure usually means xdg-mime is missing.
bool setDefaultApp();

// Whether the desktop asks apps for high contrast (Windows' contrast
// themes; on Linux, what Qt 6.10+ reads from the desktop portal).
bool highContrast();
// The desktop asks for dark colours. Qt 6.4 (Ubuntu 24.04) has no colour
// scheme hint: there it is read once from the palette Qt started with.
bool systemDark();

// Physical memory in bytes, or 0 when unknown.
qint64 totalMemory();

} // namespace platform
