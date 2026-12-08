// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Flameshot Contributors

#include "remoteuploadtool.h"

RemoteUploadTool::RemoteUploadTool(QObject* parent)
  : AbstractActionTool(parent)
{}

bool RemoteUploadTool::closeOnButtonPressed() const
{
    return true;
}

QIcon RemoteUploadTool::icon(const QColor& background, bool inEditor) const
{
    Q_UNUSED(inEditor)
    return QIcon(iconPath(background) + "cloud-upload.svg");
}

QString RemoteUploadTool::name() const
{
    return tr("Upload to Server");
}

CaptureTool::Type RemoteUploadTool::type() const
{
    return CaptureTool::TYPE_REMOTE_UPLOAD;
}

QString RemoteUploadTool::description() const
{
    return tr("Upload the selection to the FTP/SFTP server");
}

CaptureTool* RemoteUploadTool::copy(QObject* parent)
{
    return new RemoteUploadTool(parent);
}

void RemoteUploadTool::pressed(CaptureContext& context)
{
    emit requestAction(REQ_CLEAR_SELECTION);
    emit requestAction(REQ_CAPTURE_DONE_OK);
    context.request.addTask(CaptureRequest::REMOTE_UPLOAD);
    emit requestAction(REQ_CLOSE_GUI);
}
