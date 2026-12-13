// Adapted from Omacut's portal file picker, MIT, David Heinemeier Hansson.
#include "portalfilepicker.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QUuid>

namespace {

const QString Service = "org.freedesktop.portal.Desktop";
const QString DesktopPath = "/org/freedesktop/portal/desktop";
const QString RequestInterface = "org.freedesktop.portal.Request";

struct FilterRule {
    uint type;
    QString pattern;
};

struct FileFilter {
    QString name;
    QList<FilterRule> rules;
};

QDBusArgument &operator<<(QDBusArgument &argument, const FilterRule &rule) {
    argument.beginStructure();
    argument << rule.type << rule.pattern;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, FilterRule &rule) {
    argument.beginStructure();
    argument >> rule.type >> rule.pattern;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const FileFilter &filter) {
    argument.beginStructure();
    argument << filter.name << filter.rules;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, FileFilter &filter) {
    argument.beginStructure();
    argument >> filter.name >> filter.rules;
    argument.endStructure();
    return argument;
}

} // namespace

PortalFilePicker::~PortalFilePicker() {
    closeRequest();
}

void PortalFilePicker::openRecording() {
    closeRequest();
    clearRequest();

    static const auto filterType = qDBusRegisterMetaType<FilterRule>();
    static const auto rulesType = qDBusRegisterMetaType<QList<FilterRule>>();
    static const auto itemType = qDBusRegisterMetaType<FileFilter>();
    static const auto filtersType = qDBusRegisterMetaType<QList<FileFilter>>();
    Q_UNUSED(filterType);
    Q_UNUSED(rulesType);
    Q_UNUSED(itemType);
    Q_UNUSED(filtersType);

    const QList<FileFilter> filters{{tr("Audio and video files"), {
        {0, "*.[mM][pP]3"}, {0, "*.[mM]4[aA]"}, {0, "*.[wW][aA][vV]"}, {0, "*.[fF][lL][aA][cC]"},
        {0, "*.[mM][pP]4"}, {0, "*.[mM][oO][vV]"}, {0, "*.[wW][eE][bB][mM]"}
    }}};
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        emit failed();
        return;
    }

    // Subscribe before calling OpenFile so an immediate response is received.
    const QString token = "recording_" + QUuid::createUuid().toString(QUuid::Id128);
    QString sender = bus.baseService().mid(1);
    sender.replace('.', '_');
    if (!connectRequest(DesktopPath + "/request/" + sender + '/' + token)) {
        clearRequest();
        emit failed();
        return;
    }

    const QVariantMap options{{"handle_token", token}, {"modal", true}, {"multiple", false},
                              {"filters", QVariant::fromValue(filters)}};
    auto call = QDBusMessage::createMethodCall(Service, DesktopPath, "org.freedesktop.portal.FileChooser", "OpenFile");
    call << QString() << tr("Choose a recording") << options;
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
    m_watcher = watcher;
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (m_watcher != watcher)
            return;
        m_watcher = nullptr;
        if (reply.isError()) {
            clearRequest();
            emit failed();
            return;
        }
        // Older portals can reply with a path different from the predicted path.
        const QString path = reply.value().path();
        if (path != m_requestPath) {
            clearRequest();
            if (!connectRequest(path)) {
                closeRequest();
                clearRequest();
                emit failed();
            }
        }
    });
}

bool PortalFilePicker::connectRequest(const QString &path) {
    m_requestPath = path;
    return QDBusConnection::sessionBus().connect(Service, path, RequestInterface, "Response",
                                                  this, SLOT(handleResponse(uint,QVariantMap,QDBusMessage)));
}

void PortalFilePicker::closeRequest() {
    if (!m_requestPath.isEmpty())
        QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(Service, m_requestPath, RequestInterface, "Close"));
}

void PortalFilePicker::clearRequest() {
    if (m_watcher) {
        m_watcher->deleteLater();
        m_watcher = nullptr;
    }
    if (!m_requestPath.isEmpty()) {
        QDBusConnection::sessionBus().disconnect(Service, m_requestPath, RequestInterface, "Response",
                                                   this, SLOT(handleResponse(uint,QVariantMap,QDBusMessage)));
        m_requestPath.clear();
    }
}

void PortalFilePicker::handleResponse(uint response, const QVariantMap &results, const QDBusMessage &message) {
    if (message.path() != m_requestPath)
        return;
    clearRequest();
    if (response == 1)
        return;
    const auto uris = results.value("uris").toStringList();
    if (response != 0 || uris.size() != 1 || !QUrl(uris.first()).isLocalFile()) {
        emit failed();
        return;
    }
    emit selected(QUrl(uris.first()));
}
