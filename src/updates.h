// Asks GitHub for the newest published release of Inkling and, where Inkling
// can replace itself (the Windows installer, the AppImage, the .deb and .rpm
// packages), installs it.
#pragma once

#include <QHash>
#include <QObject>
#include <QString>

#include <functional>

class QNetworkAccessManager;
class QProcessEnvironment;
class QWidget;

class Updates : public QObject
{
    Q_OBJECT
public:
    explicit Updates(QObject *parent);

    // A quiet check: only a newer version is reported, through available().
    void check();
    // Asks and answers with a dialog over parent.
    void checkNow(QWidget *parent);
    // The dialog offering the known newer version.
    void offer(QWidget *parent);

    QString latest() const { return m_latest; }
    QString url() const { return m_url; }
    bool hasUpdate() const { return !m_latest.isEmpty(); }

    // How this copy was installed decides how it is updated.
    enum class Kind { Page, WindowsInstaller, AppImage, Deb, Rpm };
    static Kind kind();
    // Name of the release file for this kind, given the version ("1.2.0").
    static QString assetName(Kind kind, const QString &version);
    bool canInstall() const;
    // Downloads, checks and hands over the newer version (see canInstall()).
    void install(QWidget *parent);

    // "v1.2.0" against "1.1.9" and the like.
    static bool isNewer(const QString &remote, const QString &local);
    static QString downloadsPage();

Q_SIGNALS:
    void available();

private:
    struct Asset {
        QString url;
        QByteArray sha256;   // hex, from the release's digest
    };
    struct Release {
        QString version, url;
        QHash<QString, Asset> assets;
    };
    void fetch(const std::function<void(const Release &release, const QString &error)> &done);
    void remember(const Release &r);
    bool finish(const QString &file, QWidget *parent, QString *error);
    bool installPackage(const QString &file, QWidget *parent, QString *error);
    void restart(const QString &program, const QProcessEnvironment &env);

    QNetworkAccessManager *m_net = nullptr;
    QString m_latest, m_url;
    QHash<QString, Asset> m_assets;
};
