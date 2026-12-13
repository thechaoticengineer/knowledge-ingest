#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QUrl>

class FilePicker;
class QJsonObject;
class QNetworkReply;
class QWindow;

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString sourceLabel READ sourceLabel NOTIFY changed)
    Q_PROPERTY(QString selectedFileName READ selectedFileName NOTIFY fileSelectionChanged)
    Q_PROPERTY(QString transcript READ transcript NOTIFY changed)
    Q_PROPERTY(QString language READ language NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canRetry READ canRetry NOTIFY changed)
    Q_PROPERTY(bool copied READ copied NOTIFY changed)

public:
    explicit Backend(const QUrl &transcriptionsUrl = QUrl("http://127.0.0.1:8080/transcriptions"),
                     int pollIntervalMs = 3000);

    QString status() const { return m_status; }
    QString sourceLabel() const { return m_sourceLabel; }
    QString selectedFileName() const { return m_selectedFile.fileName(); }
    QString transcript() const { return m_transcript; }
    QString language() const { return m_language; }
    QString error() const;
    bool busy() const { return m_status == "uploading" || m_status == "submitting" || m_status == "processing"; }
    bool canRetry() const { return m_status == "processing" && m_problem != Problem::None; }
    bool copied() const { return m_copied; }

    void followWindowVisibility(QWindow &window);
    void useFilePicker(FilePicker &picker);
    Q_INVOKABLE void chooseFile();
    Q_INVOKABLE void clearSelectedFile();
    Q_INVOKABLE void submit(const QString &url);
    Q_INVOKABLE void retryStatus();
    Q_INVOKABLE void copyTranscript();

signals:
    void changed();
    void fileSelectionChanged();

private:
    enum class Problem { None, Connection, Timeout, InvalidResponse, Request, Job };

    bool eventFilter(QObject *watched, QEvent *event) override;
    void updatePollingVisibility(const QWindow &window);
    void submitFile();
    void beginSubmission(const QString &sourceLabel, const QString &status);
    void watchSubmission(QNetworkReply *reply);
    void poll();
    void schedulePoll();
    void receive(QNetworkReply *reply, bool submission);
    void fail(Problem problem, const QJsonObject &body, bool retry);

    const QUrl m_transcriptionsUrl;
    QTimer m_poll;
    QString m_jobId;
    QString m_status = "idle";
    FilePicker *m_filePicker = nullptr;
    QUrl m_selectedFile;
    QString m_sourceLabel;
    QString m_transcript;
    QString m_language;
    QString m_error;
    QString m_errorCode;
    Problem m_problem = Problem::None;
    bool m_pollingEnabled = true;
    bool m_pollInFlight = false;
    bool m_copied = false;
    QNetworkAccessManager m_network;
};
