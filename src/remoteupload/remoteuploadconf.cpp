// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Flameshot Contributors

#include "remoteuploadconf.h"
#include "remotepassword.h"
#include "remoteuploader.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

RemoteUploadConf::RemoteUploadConf(QWidget* parent)
  : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout();
    layout->addLayout(form);

    m_autoUpload =
      new QCheckBox(tr("Upload every screenshot automatically (after save or "
                       "copy) and put its URL in the clipboard"),
                    this);
    form->addRow(m_autoUpload);

    m_protocol = new QComboBox(this);
    m_protocol->addItem(tr("FTP (unencrypted)"), RemoteUploadConfig::FTP);
    m_protocol->addItem(tr("FTPS (explicit TLS)"),
                        RemoteUploadConfig::FTPS_EXPLICIT);
    m_protocol->addItem(tr("FTPS (implicit TLS)"),
                        RemoteUploadConfig::FTPS_IMPLICIT);
    m_protocol->addItem(tr("SFTP (SSH)"), RemoteUploadConfig::SFTP);
    form->addRow(tr("Protocol:"), m_protocol);

    m_host = new QLineEdit(this);
    m_host->setPlaceholderText(QStringLiteral("example.com"));
    form->addRow(tr("Server:"), m_host);

    m_port = new QSpinBox(this);
    m_port->setRange(0, 65535);
    form->addRow(tr("Port:"), m_port);

    m_user = new QLineEdit(this);
    form->addRow(tr("Login:"), m_user);

    m_password = new QLineEdit(this);
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setPlaceholderText(tr("stored in the system keychain"));
    form->addRow(tr("Password:"), m_password);

    m_remoteDir = new QLineEdit(this);
    m_remoteDir->setPlaceholderText(QStringLiteral("/var/www/img"));
    m_remoteDir->setToolTip(
      tr("Directory on the server. A path starting with / is absolute, "
         "otherwise it is relative to the login directory. Missing "
         "directories are created."));
    form->addRow(tr("Remote directory:"), m_remoteDir);

    m_publicUrl = new QLineEdit(this);
    m_publicUrl->setPlaceholderText(QStringLiteral("https://example.com/img/"));
    m_publicUrl->setToolTip(
      tr("Public address of the remote directory. The file name is appended "
         "to it and the result is copied to the clipboard."));
    form->addRow(tr("Public URL:"), m_publicUrl);

    m_allowInsecure = new QCheckBox(
      tr("Accept untrusted certificates and unknown SSH host keys"), this);
    form->addRow(m_allowInsecure);

    m_testButton = new QPushButton(tr("Test connection"), this);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow(m_testButton, m_status);
    layout->addStretch();

    // load
    m_loading = true;
    RemoteUploadConfig c = RemoteUploadConfig::load();
    m_autoUpload->setChecked(c.autoUpload);
    m_protocol->setCurrentIndex(m_protocol->findData(c.protocol));
    m_host->setText(c.host);
    m_port->setValue(c.port);
    m_user->setText(c.user);
    m_remoteDir->setText(c.remoteDir);
    m_publicUrl->setText(c.publicUrl);
    m_allowInsecure->setChecked(c.allowInsecure);
    updatePortHint();
    m_loading = false;

    RemotePassword::read(
      this, [this](bool ok, const QString& password, const QString& error) {
          if (ok) {
              m_password->setText(password);
          } else {
              setStatus(tr("Keychain error: %1").arg(error), true);
          }
      });

    connect(
      m_autoUpload, &QCheckBox::toggled, this, &RemoteUploadConf::saveSettings);
    connect(m_allowInsecure,
            &QCheckBox::toggled,
            this,
            &RemoteUploadConf::saveSettings);
    connect(m_protocol, &QComboBox::currentIndexChanged, this, [this] {
        updatePortHint();
        saveSettings();
    });
    connect(
      m_port, &QSpinBox::valueChanged, this, &RemoteUploadConf::saveSettings);
    for (QLineEdit* edit : { m_host, m_user, m_remoteDir, m_publicUrl }) {
        connect(edit,
                &QLineEdit::editingFinished,
                this,
                &RemoteUploadConf::saveSettings);
    }
    connect(m_password,
            &QLineEdit::editingFinished,
            this,
            &RemoteUploadConf::savePassword);
    connect(m_testButton,
            &QPushButton::clicked,
            this,
            &RemoteUploadConf::testConnection);
}

RemoteUploadConfig RemoteUploadConf::currentConfig() const
{
    RemoteUploadConfig c;
    c.autoUpload = m_autoUpload->isChecked();
    c.protocol = static_cast<RemoteUploadConfig::Protocol>(
      m_protocol->currentData().toInt());
    c.host = m_host->text().trimmed();
    c.port = m_port->value();
    c.user = m_user->text();
    c.remoteDir = m_remoteDir->text().trimmed();
    c.publicUrl = m_publicUrl->text().trimmed();
    c.allowInsecure = m_allowInsecure->isChecked();
    return c;
}

void RemoteUploadConf::updatePortHint()
{
    auto proto = static_cast<RemoteUploadConfig::Protocol>(
      m_protocol->currentData().toInt());
    m_port->setSpecialValueText(
      tr("default (%1)").arg(RemoteUploadConfig::defaultPort(proto)));
}

void RemoteUploadConf::saveSettings()
{
    if (!m_loading) {
        currentConfig().save();
    }
}

void RemoteUploadConf::savePassword()
{
    if (!m_password->isModified()) {
        return;
    }
    m_password->setModified(false);
    RemotePassword::write(
      m_password->text(), this, [this](bool ok, const QString& error) {
          if (ok) {
              setStatus(tr("Password saved in the keychain."), false);
          } else {
              setStatus(tr("Could not save the password: %1").arg(error), true);
          }
      });
}

void RemoteUploadConf::testConnection()
{
    saveSettings();
    savePassword();
    RemoteUploadConfig c = currentConfig();
    if (!c.isComplete()) {
        setStatus(tr("Fill in server, login and public URL."), true);
        return;
    }
    m_testButton->setEnabled(false);
    setStatus(tr("Connecting..."), false);

    QString fileName =
      QStringLiteral("flameshot-test-%1.txt")
        .arg(QDateTime::currentDateTime().toString("yyyyMMddHHmmss"));
    auto* uploader = new RemoteUploader(this);
    connect(uploader,
            &RemoteUploader::finished,
            this,
            [this](bool ok, const QString& message) {
                m_testButton->setEnabled(true);
                if (ok) {
                    setStatus(tr("OK: a test file was uploaded and removed."),
                              false);
                } else {
                    setStatus(message, true);
                }
            });
    uploader->upload(c,
                     m_password->text(),
                     fileName,
                     QByteArrayLiteral("Flameshot connection test\n"),
                     true);
}

void RemoteUploadConf::setStatus(const QString& text, bool error)
{
    m_status->setStyleSheet(error ? QStringLiteral("color: #c0392b;")
                                  : QString());
    m_status->setText(text);
}
