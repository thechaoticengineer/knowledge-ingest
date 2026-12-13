#pragma once

#include <QVariantMap>

#include "filepicker.h"

class QDBusPendingCallWatcher;
class QDBusMessage;

class PortalFilePicker final : public FilePicker {
    Q_OBJECT

public:
    using FilePicker::FilePicker;
    ~PortalFilePicker() override;
    void openRecording() override;

private slots:
    void handleResponse(uint response, const QVariantMap &results, const QDBusMessage &message);

private:
    bool connectRequest(const QString &path);
    void clearRequest();
    void closeRequest();

    QString m_requestPath;
    QDBusPendingCallWatcher *m_watcher = nullptr;
};
