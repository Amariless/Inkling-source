#include "updates.h"
#include "app.h"
#include "settings.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <cstdio>
#include <memory>

namespace {
const char *kLatest = "https://api.github.com/repos/Amariless/Inkling-releases/releases/latest";

QString plainVersion(const QString &tag)
{
    return tag.startsWith(u'v') || tag.startsWith(u'V') ? tag.mid(1) : tag;
}

QByteArray sha256Of(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash h(QCryptographicHash::Sha256);
    h.addData(&f);
    return h.result().toHex();
}
} // namespace

Updates::Updates(QObject *parent)
    : QObject(parent)
{
}

QString Updates::downloadsPage()
{
    return QStringLiteral("https://github.com/Amariless/Inkling-releases/releases/latest");
}

bool Updates::isNewer(const QString &remote, const QString &local)
{
    auto parts = [](QString v) {
        v = plainVersion(v.trimmed());
        v = v.section(u'-', 0, 0); // pre-release suffixes are ignored
        QList<int> n;
        for (const QString &p : v.split(u'.'))
            n << p.toInt();
        while (n.size() < 3)
            n << 0;
        return n;
    };
    const QList<int> r = parts(remote), l = parts(local);
    for (int i = 0; i < qMin(r.size(), l.size()); ++i)
        if (r[i] != l[i])
            return r[i] > l[i];
    return r.size() > l.size();
}

Updates::Kind Updates::kind()
{
#ifdef Q_OS_WIN
    // Installed by the setup program (the portable zip has no uninstaller).
    const QDir dir(QCoreApplication::applicationDirPath());
    if (!Settings::portable() && dir.exists(QStringLiteral("unins000.exe")))
        return Kind::WindowsInstaller;
#elif defined(Q_OS_LINUX)
    const QString appImage = qEnvironmentVariable("APPIMAGE");
    if (!appImage.isEmpty() && QFileInfo(QFileInfo(appImage).absolutePath()).isWritable())
        return Kind::AppImage;
    const QByteArray forced = qgetenv("INKLING_UPDATE_TEST_KIND"); // tests
    if (forced == "deb")
        return Kind::Deb;
    if (forced == "rpm")
        return Kind::Rpm;
    // Installed from our .deb or .rpm: the package manager replaces it, with
    // the system's password prompt (pkexec).
    static const Kind package = [] {
        // /proc works before the application object exists too (--version).
        const QString exe = QFileInfo(QStringLiteral("/proc/self/exe")).canonicalFilePath();
        if (!exe.startsWith(QStringLiteral("/usr/")) || !qEnvironmentVariableIsEmpty("FLATPAK_ID")
            || QStandardPaths::findExecutable(QStringLiteral("pkexec")).isEmpty())
            return Kind::Page;
        QFile list(QStringLiteral("/var/lib/dpkg/info/inkling.list"));
        if (list.open(QIODevice::ReadOnly) && list.readAll().contains(QByteArray(QFile::encodeName(exe) + '\n'))
            && !QStandardPaths::findExecutable(QStringLiteral("apt-get")).isEmpty())
            return Kind::Deb;
        const QString rpm = QStandardPaths::findExecutable(QStringLiteral("rpm"));
        if (!rpm.isEmpty() && !QStandardPaths::findExecutable(QStringLiteral("dnf")).isEmpty()) {
            QProcess q;
            q.start(rpm, {QStringLiteral("-qf"), QStringLiteral("--qf"), QStringLiteral("%{NAME}"), exe});
            if (q.waitForFinished(3000) && q.exitCode() == 0 && q.readAllStandardOutput().trimmed() == "inkling")
                return Kind::Rpm;
        }
        return Kind::Page;
    }();
    return package;
#endif
    return Kind::Page;
}

QString Updates::assetName(Kind kind, const QString &version)
{
    switch (kind) {
    case Kind::WindowsInstaller:
        return QStringLiteral("Inkling-%1-Windows-Setup.exe").arg(version);
    case Kind::AppImage:
        return QStringLiteral("Inkling-%1-Linux-x86_64.AppImage").arg(version);
    case Kind::Deb:
        return QStringLiteral("Inkling-%1-Debian-Ubuntu-amd64.deb").arg(version);
    case Kind::Rpm:
        return QStringLiteral("Inkling-%1-Fedora-x86_64.rpm").arg(version);
    case Kind::Page:
        break;
    }
    return {};
}

bool Updates::canInstall() const
{
    const Asset a = m_assets.value(assetName(kind(), m_latest));
    return !a.url.isEmpty() && a.sha256.size() == 64;
}

void Updates::fetch(const std::function<void(const Release &, const QString &)> &done)
{
    if (!m_net)
        m_net = new QNetworkAccessManager(this);
    QNetworkRequest req{QUrl(QLatin1String(kLatest))};
    req.setHeader(QNetworkRequest::UserAgentHeader, QString(QStringLiteral("Inkling/") + QCoreApplication::applicationVersion()));
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setTransferTimeout(15000);
    QNetworkReply *reply = m_net->get(req);
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            done({}, reply->errorString());
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        Release r;
        r.version = plainVersion(o.value(u"tag_name").toString());
        if (r.version.isEmpty()) {
            done({}, tr("The answer from GitHub could not be read."));
            return;
        }
        r.url = o.value(u"html_url").toString();
        if (r.url.isEmpty())
            r.url = downloadsPage();
        for (const QJsonValue &v : o.value(u"assets").toArray()) {
            const QJsonObject a = v.toObject();
            QString digest = a.value(u"digest").toString();
            Asset asset;
            asset.url = a.value(u"browser_download_url").toString();
            if (digest.startsWith(u"sha256:"))
                asset.sha256 = digest.mid(7).toLatin1().toLower();
            r.assets.insert(a.value(u"name").toString(), asset);
        }
        done(r, {});
    });
}

void Updates::remember(const Release &r)
{
    m_latest = r.version;
    m_url = r.url;
    m_assets = r.assets;
    Q_EMIT available();
}

void Updates::check()
{
    fetch([this](const Release &r, const QString &error) {
        if (error.isEmpty() && isNewer(r.version, QCoreApplication::applicationVersion()))
            remember(r);
    });
}

void Updates::checkNow(QWidget *parent)
{
    QPointer<QWidget> guard(parent);
    fetch([this, guard](const Release &r, const QString &error) {
        QWidget *p = guard.data();
        const QString current = QCoreApplication::applicationVersion();
        if (!error.isEmpty()) {
            QMessageBox::warning(p, tr("Check for updates"), tr("Could not check for updates.") + u"\n\n" + error);
            return;
        }
        if (!isNewer(r.version, current)) {
            QMessageBox::information(p, tr("Check for updates"), tr("You have the latest version of Inkling (%1).").arg(current));
            return;
        }
        remember(r);
        offer(p);
    });
}

void Updates::offer(QWidget *parent)
{
    if (!hasUpdate())
        return;
    const bool installable = canInstall();
    QMessageBox box(QMessageBox::Information, tr("Check for updates"),
                    tr("Inkling %1 is available. You have %2.").arg(m_latest, QCoreApplication::applicationVersion()),
                    QMessageBox::NoButton, parent);
    if (installable)
        box.setInformativeText(kind() == Kind::Deb || kind() == Kind::Rpm
                                   ? tr("Your notes stay as they are. Your system asks for your password to install it; "
                                        "then Inkling closes for a moment and opens again.")
                                   : tr("Your notes stay as they are. Inkling closes for a moment and opens again."));
    QPushButton *install = installable ? box.addButton(tr("Update now"), QMessageBox::AcceptRole) : nullptr;
    QPushButton *page = box.addButton(installable ? tr("What's new") : tr("Open the download page"),
                                      installable ? QMessageBox::HelpRole : QMessageBox::AcceptRole);
    box.addButton(tr("Later"), QMessageBox::RejectRole);
    box.setDefaultButton(install ? install : page);
    box.exec();
    if (install && box.clickedButton() == install)
        this->install(parent);
    else if (box.clickedButton() == page)
        QDesktopServices::openUrl(QUrl(m_url));
}

void Updates::install(QWidget *parent)
{
    const Kind k = kind();
    const QString name = assetName(k, m_latest);
    const Asset asset = m_assets.value(name);
    // The download goes next to the AppImage (so it can replace it in one
    // step) or to the temporary folder (the installer).
    const QString dir = k == Kind::AppImage ? QFileInfo(qEnvironmentVariable("APPIMAGE")).absolutePath()
                                            : QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    const QString target = dir + (k == Kind::AppImage ? QStringLiteral("/.") : QStringLiteral("/")) + name + QStringLiteral(".part");

    auto file = std::make_shared<QFile>(target);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(parent, tr("Update"), tr("Could not save the update in %1.").arg(QDir::toNativeSeparators(dir)));
        return;
    }
    if (!m_net)
        m_net = new QNetworkAccessManager(this);
    QNetworkRequest req{QUrl(asset.url)};
    req.setHeader(QNetworkRequest::UserAgentHeader, QString(QStringLiteral("Inkling/") + QCoreApplication::applicationVersion()));
    req.setTransferTimeout(30000);
    QNetworkReply *reply = m_net->get(req);

    auto *progress = new QProgressDialog(tr("Downloading Inkling %1…").arg(m_latest), tr("Cancel"), 0, 0, parent);
    progress->setWindowTitle(tr("Update"));
    progress->setMinimumDuration(0);
    progress->setAttribute(Qt::WA_DeleteOnClose);
    progress->show();
    connect(progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::downloadProgress, progress, [progress](qint64 got, qint64 total) {
        if (total > 0) {
            progress->setMaximum(int(total / 1024));
            progress->setValue(int(got / 1024));
        }
    });
    connect(reply, &QNetworkReply::readyRead, this, [reply, file] { file->write(reply->readAll()); });
    QPointer<QWidget> guard(parent);
    const QByteArray expected = asset.sha256;
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, progress, guard, expected, target] {
        reply->deleteLater();
        file->write(reply->readAll());
        file->close();
        const bool cancelled = progress->wasCanceled();
        progress->close();
        QString error;
        if (reply->error() != QNetworkReply::NoError)
            error = reply->errorString();
        else if (sha256Of(target) != expected)
            error = tr("The downloaded file is damaged (its checksum does not match).");
        if (!error.isEmpty() || cancelled) {
            QFile::remove(target);
            if (!cancelled)
                QMessageBox::warning(guard, tr("Update"), tr("The update could not be downloaded.") + u"\n\n" + error);
            return;
        }
        if (!finish(target, guard, &error)) {
            QFile::remove(target);
            QMessageBox::warning(guard, tr("Update"), tr("The update could not be installed.") + u"\n\n" + error);
        }
    });
}

// Hands the verified download over and closes Inkling (the session is saved
// as on any quit); the new version opens by itself.
bool Updates::finish(const QString &file, QWidget *parent, QString *error)
{
    const QString exe = QCoreApplication::applicationFilePath();
    if (kind() == Kind::Deb || kind() == Kind::Rpm)
        return installPackage(file, parent, error);
    if (kind() == Kind::WindowsInstaller) {
        const QString programFiles = qEnvironmentVariable("ProgramFiles");
        const bool allUsers = !programFiles.isEmpty()
            && QDir::fromNativeSeparators(exe).startsWith(QDir::fromNativeSeparators(programFiles) + u'/', Qt::CaseInsensitive);
        // /update makes the installer start Inkling again when it is done.
        const QStringList args = {QStringLiteral("/SILENT"), QStringLiteral("/SP-"), QStringLiteral("/NOCANCEL"),
                                  QStringLiteral("/CLOSEAPPLICATIONS"), QStringLiteral("/update=1"),
                                  allUsers ? QStringLiteral("/ALLUSERS") : QStringLiteral("/CURRENTUSER")};
        if (qEnvironmentVariableIsSet("INKLING_UPDATE_TEST"))
            return true;
        if (!QProcess::startDetached(file, args)) {
            *error = tr("The installer could not be started.");
            return false;
        }
        inkApp()->quitApp();
        return true;
    }
    // AppImage: the running one stays usable until Inkling closes, so the new
    // file can take its place at once.
    const QString appImage = qEnvironmentVariable("APPIMAGE");
    QFile::setPermissions(file, QFile::permissions(appImage) | QFileDevice::ExeOwner | QFileDevice::ExeUser);
    if (std::rename(QFile::encodeName(file).constData(), QFile::encodeName(appImage).constData()) != 0) {
        *error = tr("Could not replace %1.").arg(appImage);
        return false;
    }
    if (qEnvironmentVariableIsSet("INKLING_UPDATE_TEST"))
        return true; // tests stop before restarting
    // Started after this instance has gone, or it would just hand over to it,
    // and without the variables pointing into this AppImage's mount.
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QString mount = env.value(QStringLiteral("APPDIR"));
    for (const QString &key : env.keys())
        if (!mount.isEmpty() && env.value(key).contains(mount))
            env.remove(key);
    for (const char *key : {"APPDIR", "APPIMAGE", "ARGV0", "OWD"})
        env.remove(QString::fromLatin1(key));
    restart(appImage, env);
    return true;
}

// Opens program once this instance has gone (or it would just hand over to
// it) and closes Inkling; the session is saved as on any quit.
void Updates::restart(const QString &program, const QProcessEnvironment &env)
{
    QProcess p;
    p.setProgram(QStringLiteral("/bin/sh"));
    p.setArguments({QStringLiteral("-c"), QStringLiteral("sleep 1; exec \"$0\""), program});
    p.setProcessEnvironment(env);
    p.startDetached();
    inkApp()->quitApp();
}

// .deb / .rpm: the package manager installs the verified file as root, after
// the system asks for the password. Inkling stays open (and usable) meanwhile.
bool Updates::installPackage(const QString &part, QWidget *parent, QString *error)
{
    // The package managers go by the extension: drop ".part".
    QString file = part;
    file.chop(5);
    QFile::remove(file);
    if (!QFile::rename(part, file)) {
        *error = tr("Could not save the update in %1.").arg(QFileInfo(file).absolutePath());
        return false;
    }
    QFile::setPermissions(file, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther);
    const bool deb = kind() == Kind::Deb;
    const QString manager = QStandardPaths::findExecutable(deb ? QStringLiteral("apt-get") : QStringLiteral("dnf"));
    const QStringList args = {manager, QStringLiteral("install"), QStringLiteral("-y"), file};
    if (qEnvironmentVariableIsSet("INKLING_UPDATE_TEST"))
        return true; // tests stop before asking for the password

    auto *proc = new QProcess(this);
    auto *progress = new QProgressDialog(tr("Installing Inkling %1…").arg(m_latest), QString(), 0, 0, parent);
    progress->setWindowTitle(tr("Update"));
    progress->setMinimumDuration(0);
    progress->setAttribute(Qt::WA_DeleteOnClose);
    progress->show();
    QPointer<QWidget> guard(parent);
    connect(proc, &QProcess::finished, this, [this, proc, progress, guard, file](int code, QProcess::ExitStatus status) {
        progress->close();
        const QString output = QString::fromLocal8Bit(proc->readAll()).trimmed();
        proc->deleteLater();
        QFile::remove(file);
        if (status == QProcess::NormalExit && code == 0) {
            restart(QCoreApplication::applicationFilePath(), QProcessEnvironment::systemEnvironment());
            return;
        }
        // pkexec: 126 = the password dialog was dismissed, 127 = not allowed.
        if (status == QProcess::NormalExit && (code == 126 || code == 127))
            return;
        QMessageBox box(QMessageBox::Warning, tr("Update"), tr("The update could not be installed."), QMessageBox::Ok, guard);
        if (!output.isEmpty())
            box.setDetailedText(output.right(4000));
        box.exec();
    });
    connect(proc, &QProcess::errorOccurred, this, [proc, progress, guard, file](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        progress->close();
        proc->deleteLater();
        QFile::remove(file);
        QMessageBox::warning(guard, tr("Update"), tr("The update could not be installed.") + u"\n\n" + proc->errorString());
    });
    proc->setProcessChannelMode(QProcess::MergedChannels);
    proc->start(QStringLiteral("pkexec"), args);
    return true;
}
