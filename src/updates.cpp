#include "updates.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QPushButton>
#include <QUrl>

namespace {
const char *kLatest = "https://api.github.com/repos/Amariless/Inkling-releases/releases/latest";
}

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
        v = v.trimmed();
        if (v.startsWith(u'v') || v.startsWith(u'V'))
            v.remove(0, 1);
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

void Updates::fetch(const std::function<void(const QString &, const QString &, const QString &)> &done)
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
            done({}, {}, reply->errorString());
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        const QString tag = o.value(u"tag_name").toString();
        if (tag.isEmpty()) {
            done({}, {}, tr("The answer from GitHub could not be read."));
            return;
        }
        const QString url = o.value(u"html_url").toString();
        done(tag, url.isEmpty() ? downloadsPage() : url, {});
    });
}

void Updates::check()
{
    fetch([this](const QString &version, const QString &url, const QString &error) {
        if (!error.isEmpty() || !isNewer(version, QCoreApplication::applicationVersion()))
            return;
        m_latest = version.startsWith(u'v') ? version.mid(1) : version;
        m_url = url;
        Q_EMIT available();
    });
}

void Updates::checkNow(QWidget *parent)
{
    QPointer<QWidget> guard(parent);
    fetch([this, guard](const QString &version, const QString &url, const QString &error) {
        QWidget *p = guard.data();
        const QString current = QCoreApplication::applicationVersion();
        if (!error.isEmpty()) {
            QMessageBox::warning(p, tr("Check for updates"), tr("Could not check for updates.") + u"\n\n" + error);
            return;
        }
        if (!isNewer(version, current)) {
            QMessageBox::information(p, tr("Check for updates"), tr("You have the latest version of Inkling (%1).").arg(current));
            return;
        }
        m_latest = version.startsWith(u'v') ? version.mid(1) : version;
        m_url = url;
        Q_EMIT available();
        QMessageBox box(QMessageBox::Information, tr("Check for updates"),
                        tr("Inkling %1 is available. You have %2.").arg(m_latest, current), QMessageBox::NoButton, p);
        QPushButton *open = box.addButton(tr("Open the download page"), QMessageBox::AcceptRole);
        box.addButton(tr("Later"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == open)
            QDesktopServices::openUrl(QUrl(m_url));
    });
}
