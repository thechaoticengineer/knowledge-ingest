#include "backend.h"

#include <QClipboard>
#include <QEvent>
#include <QGuiApplication>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QWindow>

namespace {

QNetworkRequest apiRequest(const QUrl &url) {
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(35000);
    return request;
}

} // namespace

Backend::Backend(const QUrl &transcriptionsUrl, int pollIntervalMs)
    : m_transcriptionsUrl(transcriptionsUrl) {
    m_network.setProxy(QNetworkProxy::NoProxy);
    m_poll.setSingleShot(true);
    m_poll.setInterval(pollIntervalMs);
    connect(&m_poll, &QTimer::timeout, this, &Backend::poll);

    auto *clipboard = QGuiApplication::clipboard();
    connect(clipboard, &QClipboard::dataChanged, this, [this, clipboard] {
        if (m_copied && clipboard->text() != m_transcript) {
            m_copied = false;
            emit changed();
        }
    });
}

QString Backend::error() const {
    if (!m_errorCode.isEmpty()) {
        static const QHash<QString, const char *> messages{
            {"invalid_source", QT_TR_NOOP("Provide a public YouTube URL.")},
            {"transcription_not_found", QT_TR_NOOP("The API no longer has this job.")},
            {"gemini_not_configured", QT_TR_NOOP("Set GEMINI_API_KEY on the API to use Gemini.")},
            {"gemini_billing_required", QT_TR_NOOP("Check billing and the prepaid balance for the Gemini project.")},
            {"gemini_access_denied", QT_TR_NOOP("Check the Gemini API key and the project's model permissions.")},
            {"gemini_rate_limited", QT_TR_NOOP("Gemini's rate limit or usage quota was reached.")},
            {"gemini_timeout", QT_TR_NOOP("Gemini did not respond in time.")},
            {"gemini_job_not_found", QT_TR_NOOP("Gemini no longer has this transcription job.")},
            {"gemini_request_rejected", QT_TR_NOOP("Gemini declined the request. Check the video and the configured model.")},
            {"gemini_upstream_error", QT_TR_NOOP("Gemini returned an unexpected HTTP status.")},
            {"gemini_connection_failed", QT_TR_NOOP("The API could not connect to Gemini.")},
            {"gemini_invalid_response", QT_TR_NOOP("Gemini returned a response the API could not read.")},
            {"gemini_cancelled", QT_TR_NOOP("Gemini cancelled transcription.")},
            {"gemini_incomplete_transcript", QT_TR_NOOP("Gemini returned an incomplete transcript.")},
            {"gemini_action_required", QT_TR_NOOP("Gemini requires an action this API does not handle.")},
            {"gemini_empty_transcript", QT_TR_NOOP("Gemini returned no transcript.")},
            {"gemini_transcription_failed", QT_TR_NOOP("Gemini could not transcribe this video.")},
        };
        if (const char *source = messages.value(m_errorCode))
            return QCoreApplication::translate("Backend", source);
    }
    if (!m_error.isEmpty())
        return m_error;

    switch (m_problem) {
    case Problem::Connection: return tr("Could not reach the local API. Start it and try again.");
    case Problem::Timeout: return tr("The local API did not respond in time.");
    case Problem::InvalidResponse: return tr("The local API returned an unreadable response.");
    case Problem::Request: return tr("The local API rejected the request.");
    case Problem::Job: return tr("The transcription ended without a transcript.");
    case Problem::None: return {};
    }
    return {};
}

void Backend::submit(const QString &url) {
    const QString videoUrl = url.trimmed();
    if (busy() || videoUrl.isEmpty())
        return;

    m_jobId.clear();
    m_sourceUrl = videoUrl;
    m_transcript.clear();
    m_language.clear();
    m_error.clear();
    m_errorCode.clear();
    m_problem = Problem::None;
    m_copied = false;
    m_status = "submitting";

    QNetworkRequest request = apiRequest(m_transcriptionsUrl);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    const QJsonObject body{{"source", QJsonObject{{"type", "youtube"}, {"url", videoUrl}}}};
    auto *reply = m_network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply] { receive(reply, true); });
    emit changed();
}

void Backend::followWindowVisibility(QWindow &window) {
    window.installEventFilter(this);
    connect(&window, &QWindow::visibilityChanged, this, [this, &window] {
        updatePollingVisibility(window);
    });
    updatePollingVisibility(window);
}

bool Backend::eventFilter(QObject *watched, QEvent *event) {
    // Wayland can suspend a window through an expose event while its visibility stays Windowed.
    if (event->type() == QEvent::Expose) {
        if (const auto *window = qobject_cast<QWindow *>(watched))
            updatePollingVisibility(*window);
    }
    return QObject::eventFilter(watched, event);
}

void Backend::updatePollingVisibility(const QWindow &window) {
    m_pollingEnabled = window.isVisible() && window.isExposed() && window.visibility() != QWindow::Minimized;
    if (m_pollingEnabled)
        schedulePoll();
    else
        m_poll.stop();
}

void Backend::retryStatus() {
    if (!canRetry())
        return;

    m_error.clear();
    m_errorCode.clear();
    m_problem = Problem::None;
    poll();
    emit changed();
}

void Backend::copyTranscript() {
    if (m_transcript.isEmpty())
        return;

    QGuiApplication::clipboard()->setText(m_transcript);
    m_copied = true;
    emit changed();
}

void Backend::poll() {
    m_pollInFlight = true;
    QUrl jobUrl = m_transcriptionsUrl;
    jobUrl.setPath(jobUrl.path() + '/' + m_jobId);
    auto *reply = m_network.get(apiRequest(jobUrl));
    connect(reply, &QNetworkReply::finished, this, [this, reply] { receive(reply, false); });
}

void Backend::schedulePoll() {
    if (m_pollingEnabled && m_status == "processing" && !m_pollInFlight && !canRetry() && !m_poll.isActive())
        m_poll.start();
}

void Backend::receive(QNetworkReply *reply, bool submission) {
    reply->deleteLater();
    if (!submission)
        m_pollInFlight = false;

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonObject body = QJsonDocument::fromJson(reply->readAll()).object();
    if (httpStatus >= 300) {
        fail(Problem::Request, body, !submission && httpStatus != 404);
        return;
    }
    if (reply->error() != QNetworkReply::NoError) {
        const bool timedOut = reply->error() == QNetworkReply::TimeoutError
            || reply->error() == QNetworkReply::OperationCanceledError;
        fail(timedOut ? Problem::Timeout : Problem::Connection, {}, !submission);
        return;
    }

    const QString jobId = body.value("id").toString();
    const QString status = body.value("status").toString();
    const QJsonObject transcript = body.value("transcript").toObject();
    static const QRegularExpression idPattern("\\A[0-9a-f]{32}\\z");
    if (httpStatus != (submission ? 202 : 200)
        || (submission ? !idPattern.match(jobId).hasMatch() : jobId != m_jobId)
        || (status != "processing" && status != "completed" && status != "failed" && status != "cancelled")
        || (status == "completed" && transcript.value("text").toString().trimmed().isEmpty())) {
        fail(Problem::InvalidResponse, {}, !submission);
        return;
    }

    m_jobId = jobId;
    m_status = status;
    const QString returnedUrl = body.value("source").toObject().value("url").toString();
    if (!returnedUrl.isEmpty())
        m_sourceUrl = returnedUrl;
    if (status == "completed") {
        m_transcript = transcript.value("text").toString();
        m_language = transcript.value("language").toString();
    } else if (status == "failed" || status == "cancelled") {
        m_problem = Problem::Job;
        m_error = body.value("error").toString();
        m_errorCode = body.value("errorCode").toString();
    }
    schedulePoll();
    emit changed();
}

void Backend::fail(Problem problem, const QJsonObject &body, bool retry) {
    m_problem = problem;
    m_error = body.value("error").toString();
    m_errorCode = body.value("errorCode").toString();
    if (!retry)
        m_status = "failed";
    emit changed();
}
