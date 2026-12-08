// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Flameshot Contributors

#include "remoteuploadconfig.h"
#include "utils/confighandler.h"

#include <QSettings>
#include <QUrl>

namespace {
const QString GROUP = QStringLiteral("RemoteUpload");
}

RemoteUploadConfig RemoteUploadConfig::load()
{
    QSettings s(ConfigHandler().configFilePath(), QSettings::IniFormat);
    s.beginGroup(GROUP);
    RemoteUploadConfig c;
    c.autoUpload = s.value("autoUpload", false).toBool();
    int proto = s.value("protocol", static_cast<int>(SFTP)).toInt();
    c.protocol =
      (proto >= FTP && proto <= SFTP) ? static_cast<Protocol>(proto) : SFTP;
    c.host = s.value("host").toString().trimmed();
    c.port = s.value("port", 0).toInt();
    c.user = s.value("user").toString();
    c.remoteDir = s.value("remoteDir").toString().trimmed();
    c.publicUrl = s.value("publicUrl").toString().trimmed();
    c.allowInsecure = s.value("allowInsecure", false).toBool();
    return c;
}

void RemoteUploadConfig::save() const
{
    QSettings s(ConfigHandler().configFilePath(), QSettings::IniFormat);
    s.beginGroup(GROUP);
    s.setValue("autoUpload", autoUpload);
    s.setValue("protocol", static_cast<int>(protocol));
    s.setValue("host", host);
    s.setValue("port", port);
    s.setValue("user", user);
    s.setValue("remoteDir", remoteDir);
    s.setValue("publicUrl", publicUrl);
    s.setValue("allowInsecure", allowInsecure);
}

int RemoteUploadConfig::defaultPort(Protocol protocol)
{
    switch (protocol) {
        case FTPS_IMPLICIT:
            return 990;
        case SFTP:
            return 22;
        default:
            return 21;
    }
}

int RemoteUploadConfig::effectivePort() const
{
    return port > 0 ? port : defaultPort(protocol);
}

bool RemoteUploadConfig::isComplete() const
{
    return !host.isEmpty() && !user.isEmpty() && !publicUrl.isEmpty();
}

QString RemoteUploadConfig::uploadUrl(const QString& fileName) const
{
    QString scheme;
    switch (protocol) {
        case FTPS_IMPLICIT:
            scheme = QStringLiteral("ftps");
            break;
        case SFTP:
            scheme = QStringLiteral("sftp");
            break;
        default:
            scheme = QStringLiteral("ftp");
            break;
    }

    // An absolute directory ("/var/www") is taken from the filesystem root,
    // a relative one ("img") from the user's home/login directory.
    QString dir = remoteDir;
    bool absolute = dir.startsWith('/');
    QStringList segments;
    for (const QString& part : dir.split('/', Qt::SkipEmptyParts)) {
        segments << QString::fromLatin1(QUrl::toPercentEncoding(part));
    }
    segments << QString::fromLatin1(QUrl::toPercentEncoding(fileName));

    QString path;
    if (protocol == SFTP) {
        path = (absolute ? QStringLiteral("/") : QStringLiteral("/~/")) +
               segments.join('/');
    } else {
        // In FTP URLs the path is relative to the login directory; "%2F"
        // makes it absolute.
        path = (absolute ? QStringLiteral("/%2F") : QStringLiteral("/")) +
               segments.join('/');
    }

    QString hostPart = host.contains(':') ? '[' + host + ']' : host;
    return QStringLiteral("%1://%2:%3%4")
      .arg(scheme, hostPart, QString::number(effectivePort()), path);
}

QString RemoteUploadConfig::publicFileUrl(const QString& fileName) const
{
    QString base = publicUrl;
    if (!base.endsWith('/')) {
        base += '/';
    }
    return base + QString::fromLatin1(QUrl::toPercentEncoding(fileName));
}

QString RemoteUploadConfig::removeCommand(const QString& fileName) const
{
    if (protocol != SFTP) {
        // after the upload curl is in the target directory
        return QStringLiteral("DELE ") + fileName;
    }
    QStringList parts = remoteDir.split('/', Qt::SkipEmptyParts);
    parts << fileName;
    // relative SFTP paths are resolved against the home directory
    QString path =
      (remoteDir.startsWith('/') ? QStringLiteral("/") : QString()) +
      parts.join('/');
    return QStringLiteral("rm \"%1\"").arg(path);
}
