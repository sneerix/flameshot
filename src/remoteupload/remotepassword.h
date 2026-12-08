// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Flameshot Contributors

#pragma once

#include <QObject>
#include <functional>

// Asynchronous access to the upload password stored in the system keychain.
namespace RemotePassword {
// callback(ok, password, errorMessage); a missing entry is ok with "".
void read(
  QObject* context,
  const std::function<void(bool, const QString&, const QString&)>& callback);
void write(const QString& password,
           QObject* context = nullptr,
           const std::function<void(bool, const QString&)>& callback = {});
}
