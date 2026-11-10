#include "app.h"
#include "platform.h"

#include <QElapsedTimer>
#include <QAction>
#include <QKeyEvent>
#include <QTimer>
#include <QWidget>

int main(int argc, char *argv[])
{
    QElapsedTimer startup;
    startup.start();
#if QT_VERSION < QT_VERSION_CHECK(6, 7, 0)
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif
    App app(argc, argv);

    QStringList files;
    bool newWindow = false, bench = false, restoring = false;
    const QStringList args = QCoreApplication::arguments();
    for (int i = 1; i < args.size(); ++i) {
        const QString &a = args[i];
        if (a == u"--new-window" || a == u"-n")
            newWindow = true;
        else if (a == QLatin1String(platform::kRestoreArg))
            restoring = true;
        else if (a == u"--bench")
            bench = true;
        else if (a == u"--version" || a == u"-v") {
            fprintf(stdout, "Inkling %s\n", INKLING_VERSION);
            return 0;
        } else if (a == u"--help" || a == u"-h") {
            fprintf(stdout, "Usage: inkling [--new-window] [files...]\n");
            return 0;
        } else if (!a.startsWith(u'-') || a == u"-")
            files << a;
    }

    if (!app.start(files, newWindow, restoring))
        return 0; // handed over to the running instance
    // Developer aid: INKLING_SCREENSHOT=out.png renders the front window to a
    // file; INKLING_SCREENSHOT_ACTION and INKLING_SCREENSHOT_TYPE drive it first.
    if (const QString shot = qEnvironmentVariable("INKLING_SCREENSHOT"); !shot.isEmpty()) {
        const int delay = qEnvironmentVariableIntValue("INKLING_SCREENSHOT_DELAY");
        QTimer::singleShot(300, &app, [] {
            QWidget *main = nullptr;
            for (QWidget *t : QApplication::topLevelWidgets())
                if (t->isVisible() && t->inherits("MainWindow"))
                    main = t;
            if (!main)
                return;
            for (const QString &id : qEnvironmentVariable("INKLING_SCREENSHOT_ACTION").split(u',', Qt::SkipEmptyParts))
                if (auto *a = main->findChild<QAction *>(id))
                    a->trigger();
            const QString text = qEnvironmentVariable("INKLING_SCREENSHOT_TYPE");
            for (QChar c : text) {
                QWidget *f = QApplication::focusWidget() ? QApplication::focusWidget() : main;
                QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
                QKeyEvent release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(c));
                QCoreApplication::sendEvent(f, &press);
                QCoreApplication::sendEvent(f, &release);
            }
        });
        QTimer::singleShot(delay > 0 ? delay : 900, &app, [shot] {
            QWidget *w = nullptr;
            for (QWidget *t : QApplication::topLevelWidgets())
                if (t->isVisible() && (t->inherits("QDialog") || (!w && t->inherits("MainWindow"))))
                    w = t;
            if (w)
                w->grab().save(shot);
            QCoreApplication::exit(0);
        });
    }
    if (bench) {
        fprintf(stderr, "startup to window: %lld ms\n", startup.elapsed());
        app.bench();
    }
    return app.exec();
}
