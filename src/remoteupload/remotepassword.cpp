// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Flameshot Contributors

#include "remotepassword.h"

#include <qt6keychain/keychain.h>

namespace {
const QString SERVICE = QStringLiteral("flameshot");
const QString KEY = QStringLiteral("remote-upload-password");
}

void RemotePassword::read(
  QObject* context,
  const std::function<void(bool, const QString&, const QString&)>& callback)
{
    auto* job = new QKeychain::ReadPasswordJob(SERVICE);
    job->setKey(KEY);
    job->setAutoDelete(true);
    QObject::connect(
      job, &QKeychain::Job::finished, context, [callback](QKeychain::Job* j) {
          auto* rj = static_cast<QKeychain::ReadPasswordJob*>(j);
          if (rj->error() == QKeychain::NoError) {
              callback(true, rj->textData(), QString());
          } else if (rj->error() == QKeychain::EntryNotFound) {
              callback(true, QString(), QString());
          } else {
              callback(false, QString(), rj->errorString());
          }
      });
    job->start();
}

void RemotePassword::write(
  const QString& password,
  QObject* context,
  const std::function<void(bool, const QString&)>& callback)
{
    QKeychain::Job* job = nullptr;
    if (password.isEmpty()) {
        job = new QKeychain::DeletePasswordJob(SERVICE);
    } else {
        auto* wj = new QKeychain::WritePasswordJob(SERVICE);
        wj->setTextData(password);
        job = wj;
    }
    job->setKey(KEY);
    job->setAutoDelete(true);
    if (callback) {
        QObject::connect(job,
                         &QKeychain::Job::finished,
                         context ? context : job,
                         [callback](QKeychain::Job* j) {
                             bool ok = j->error() == QKeychain::NoError ||
                                       j->error() == QKeychain::EntryNotFound;
                             callback(ok, ok ? QString() : j->errorString());
                         });
    }
    job->start();
}
