// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Flameshot Contributors

#include "remoteuploader.h"
#include "remotepassword.h"
#include "utils/confighandler.h"
#include "utils/filenamehandler.h"

#include <QBuffer>
#include <QDir>
#include <QPixmap>
#include <QThread>
#include <curl/curl.h>
#include <memory>
#include <mutex>

namespace {

struct UploadJob
{
    RemoteUploadConfig config;
    QByteArray url;
    QByteArray user;
    QByteArray password;
    QByteArray knownHosts;
    QByteArray data;
    QByteArray postQuote; // command run after upload (connection test)
    qint64 offset = 0;
    bool ok = false;
    QString error;
};

size_t readCallback(char* buffer, size_t size, size_t nitems, void* userdata)
{
    auto* job = static_cast<UploadJob*>(userdata);
    qint64 left = job->data.size() - job->offset;
    qint64 n = qMin<qint64>(left, static_cast<qint64>(size * nitems));
    memcpy(buffer, job->data.constData() + job->offset, n);
    job->offset += n;
    return static_cast<size_t>(n);
}

// Used with "allow untrusted": accept unknown or changed SSH host keys
// without writing them to known_hosts.
int acceptAnyHostKey(CURL*,
                     const struct curl_khkey*,
                     const struct curl_khkey*,
                     enum curl_khmatch,
                     void*)
{
    return CURLKHSTAT_FINE;
}

void runUpload(UploadJob* job)
{
    static std::once_flag initFlag;
    std::call_once(initFlag, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });

    CURL* curl = curl_easy_init();
    if (!curl) {
        job->error = QStringLiteral("curl_easy_init failed");
        return;
    }
    char errbuf[CURL_ERROR_SIZE] = { 0 };
    const auto& c = job->config;

    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errbuf);
    curl_easy_setopt(curl, CURLOPT_URL, job->url.constData());
    curl_easy_setopt(curl, CURLOPT_USERNAME, job->user.constData());
    curl_easy_setopt(curl, CURLOPT_PASSWORD, job->password.constData());
    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, readCallback);
    curl_easy_setopt(curl, CURLOPT_READDATA, job);
    curl_easy_setopt(curl,
                     CURLOPT_INFILESIZE_LARGE,
                     static_cast<curl_off_t>(job->data.size()));
    curl_easy_setopt(curl,
                     CURLOPT_FTP_CREATE_MISSING_DIRS,
                     static_cast<long>(CURLFTP_CREATE_DIR));
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);

    if (c.protocol == RemoteUploadConfig::FTPS_EXPLICIT) {
        curl_easy_setopt(
          curl, CURLOPT_USE_SSL, static_cast<long>(CURLUSESSL_ALL));
    }
    if (c.protocol == RemoteUploadConfig::FTPS_EXPLICIT ||
        c.protocol == RemoteUploadConfig::FTPS_IMPLICIT) {
        if (c.allowInsecure) {
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        }
    }
    if (c.protocol == RemoteUploadConfig::SFTP) {
        curl_easy_setopt(curl,
                         CURLOPT_SSH_AUTH_TYPES,
                         static_cast<long>(CURLSSH_AUTH_PASSWORD));
        curl_easy_setopt(
          curl, CURLOPT_SSH_KNOWNHOSTS, job->knownHosts.constData());
        if (c.allowInsecure) {
            curl_easy_setopt(curl, CURLOPT_SSH_KEYFUNCTION, acceptAnyHostKey);
        }
    }

    struct curl_slist* quote = nullptr;
    if (!job->postQuote.isEmpty()) {
        quote = curl_slist_append(quote, job->postQuote.constData());
        curl_easy_setopt(curl, CURLOPT_POSTQUOTE, quote);
    }

    CURLcode res = curl_easy_perform(curl);
    if (res == CURLE_OK) {
        job->ok = true;
    } else {
        job->error =
          QString::fromUtf8(*errbuf ? errbuf : curl_easy_strerror(res));
        if (res == CURLE_PEER_FAILED_VERIFICATION &&
            c.protocol == RemoteUploadConfig::SFTP) {
            job->error +=
              QObject::tr(" (host key not in ~/.ssh/known_hosts - connect once "
                          "with ssh or allow untrusted servers)");
        }
    }
    curl_easy_cleanup(curl);
    curl_slist_free_all(quote);
}

} // namespace

RemoteUploader::RemoteUploader(QObject* parent)
  : QObject(parent)
{}

void RemoteUploader::uploadCapture(const QPixmap& capture)
{
    RemoteUploadConfig config = RemoteUploadConfig::load();
    if (!config.isComplete()) {
        fail(tr("Remote upload is not configured (server, login and public "
                "URL are required)."));
        return;
    }

    ConfigHandler cfg;
    QString ext = cfg.saveAsFileExtension().toLower();
    if (ext.isEmpty()) {
        ext = QStringLiteral("png");
    }
    if (ext.startsWith('.')) {
        ext.remove(0, 1);
    }
    QString fileName = FileNameHandler().parsedPattern() + '.' + ext;
    // the pattern may contain directory separators; keep only the name
    fileName = fileName.section('/', -1);

    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    bool encoded = (ext == "jpg" || ext == "jpeg")
                     ? capture.save(&buffer, "JPG", cfg.jpegQuality())
                     : capture.save(&buffer, ext.toUpper().toLatin1());
    if (!encoded) {
        fail(tr("Could not encode the screenshot as %1.").arg(ext));
        return;
    }

    RemotePassword::read(
      this,
      [this, config, fileName, data](
        bool ok, const QString& password, const QString& error) {
          if (!ok) {
              fail(tr("Could not read the password from the keychain: %1")
                     .arg(error));
              return;
          }
          upload(config, password, fileName, data);
      });
}

void RemoteUploader::upload(const RemoteUploadConfig& config,
                            const QString& password,
                            const QString& fileName,
                            const QByteArray& data,
                            bool removeAfterUpload)
{
    auto job = std::make_shared<UploadJob>();
    job->config = config;
    job->url = config.uploadUrl(fileName).toUtf8();
    job->user = config.user.toUtf8();
    job->password = password.toUtf8();
    job->knownHosts =
      QDir::home().filePath(QStringLiteral(".ssh/known_hosts")).toLocal8Bit();
    job->data = data;
    if (removeAfterUpload) {
        job->postQuote = config.removeCommand(fileName).toUtf8();
    }
    QString publicUrl = config.publicFileUrl(fileName);

    QThread* thread = QThread::create([job] { runUpload(job.get()); });
    connect(thread, &QThread::finished, this, [this, thread, job, publicUrl] {
        thread->deleteLater();
        if (job->ok) {
            emit finished(true, publicUrl);
        } else {
            emit finished(false, tr("Upload failed: %1").arg(job->error));
        }
        deleteLater();
    });
    thread->start();
}

void RemoteUploader::fail(const QString& message)
{
    emit finished(false, message);
    deleteLater();
}
