// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Flameshot Contributors

#pragma once

#include <QString>

// Settings for uploading captures to an FTP/FTPS/SFTP server.
// Stored in the [RemoteUpload] group of flameshot.ini; the password is kept
// in the system keychain (Secret Service / GNOME Keyring) via QtKeychain.
struct RemoteUploadConfig
{
    enum Protocol
    {
        FTP = 0,
        FTPS_EXPLICIT = 1,
        FTPS_IMPLICIT = 2,
        SFTP = 3,
    };

    bool autoUpload = false;
    Protocol protocol = SFTP;
    QString host;
    int port = 0; // 0 = protocol default
    QString user;
    QString remoteDir;
    QString publicUrl;
    bool allowInsecure = false;

    static RemoteUploadConfig load();
    void save() const;

    static int defaultPort(Protocol protocol);
    int effectivePort() const;
    bool isComplete() const;

    // Builds the curl URL of the uploaded file (without credentials).
    QString uploadUrl(const QString& fileName) const;
    // Server-side command (curl QUOTE syntax) that deletes the uploaded file.
    QString removeCommand(const QString& fileName) const;
    // Builds the public URL that is put in the clipboard.
    QString publicFileUrl(const QString& fileName) const;
};
