// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Flameshot Contributors

#pragma once

#include "remoteuploadconfig.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

// Settings tab for FTP/FTPS/SFTP upload.
class RemoteUploadConf : public QWidget
{
    Q_OBJECT
public:
    explicit RemoteUploadConf(QWidget* parent = nullptr);

private slots:
    void saveSettings();
    void savePassword();
    void testConnection();

private:
    RemoteUploadConfig currentConfig() const;
    void updatePortHint();
    void setStatus(const QString& text, bool error);

    QCheckBox* m_autoUpload;
    QComboBox* m_protocol;
    QLineEdit* m_host;
    QSpinBox* m_port;
    QLineEdit* m_user;
    QLineEdit* m_password;
    QLineEdit* m_remoteDir;
    QLineEdit* m_publicUrl;
    QCheckBox* m_allowInsecure;
    QPushButton* m_testButton;
    QLabel* m_status;
    bool m_loading = false;
};
