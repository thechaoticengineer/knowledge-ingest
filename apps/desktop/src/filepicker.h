#pragma once

#include <QObject>
#include <QUrl>

class FilePicker : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;
    virtual void openRecording() = 0;

signals:
    void selected(const QUrl &url);
    void failed();
};
