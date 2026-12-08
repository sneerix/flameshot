// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Flameshot Contributors

#pragma once

#include "remoteuploadconfig.h"

#include <QByteArray>
#include <QObject>

class QPixmap;

// Uploads one file to an FTP/FTPS/SFTP server with libcurl in a worker
// thread. Deletes itself after emitting finished().
class RemoteUploader : public QObject
{
    Q_OBJECT
public:
    explicit RemoteUploader(QObject* parent = nullptr);

    // Encodes the capture using the configured file extension and the
    // filename pattern, then uploads it with the saved configuration.
    void uploadCapture(const QPixmap& capture);

    // Uploads data with an explicit configuration and password. With
    // removeAfterUpload the file is deleted right away (connection test).
    void upload(const RemoteUploadConfig& config,
                const QString& password,
                const QString& fileName,
                const QByteArray& data,
                bool removeAfterUpload = false);

signals:
    // On success `message` is the public URL, otherwise an error message.
    void finished(bool ok, const QString& message);

private:
    void fail(const QString& message);
};
