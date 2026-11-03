// Asks GitHub for the newest published release of Inkling.
#pragma once

#include <QObject>
#include <QString>

#include <functional>

class QNetworkAccessManager;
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

    QString latest() const { return m_latest; }
    QString url() const { return m_url; }
    bool hasUpdate() const { return !m_latest.isEmpty(); }

    // "v1.2.0" against "1.1.9" and the like.
    static bool isNewer(const QString &remote, const QString &local);
    static QString downloadsPage();

Q_SIGNALS:
    void available();

private:
    void fetch(const std::function<void(const QString &version, const QString &url, const QString &error)> &done);

    QNetworkAccessManager *m_net = nullptr;
    QString m_latest, m_url;
};
