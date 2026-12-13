#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QWindow>
#include <QtTest>

#include "backend.h"
#include "filepicker.h"
#include "theme.h"
#include "translator.h"

namespace {

const QByteArray JobId = "a0123456789abcdef0123456789abcde";

QByteArray jobResponse(const QByteArray &fields) {
    return "{\"id\":\"" + JobId + "\"," + fields + "}";
}

class TestFilePicker : public FilePicker {
public:
    QUrl selection;
    void openRecording() override { emit selected(selection); }
};

class FakeApi {
public:
    struct Request {
        QByteArray line;
        QByteArray body;
    };

    FakeApi() {
        QObject::connect(&server, &QTcpServer::newConnection, &server, [this] {
            while (auto *socket = server.nextPendingConnection()) {
                QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket, data = QByteArray()]() mutable {
                    data += socket->readAll();
                    const qsizetype headerEnd = data.indexOf("\r\n\r\n");
                    if (headerEnd < 0)
                        return;

                    qsizetype contentLength = 0;
                    const auto headers = data.left(headerEnd).split('\n');
                    for (const auto &header : headers) {
                        if (header.toLower().startsWith("content-length:"))
                            contentLength = header.sliced(15).trimmed().toInt();
                    }
                    const qsizetype bodyStart = headerEnd + 4;
                    if (data.size() < bodyStart + contentLength)
                        return;

                    requests.append({headers.first().trimmed(), data.mid(bodyStart, contentLength)});
                    const auto [status, response] = replies.isEmpty()
                        ? QPair<int, QByteArray>{500, R"({"error":"Unexpected request"})"} : replies.takeFirst();
                    socket->write("HTTP/1.1 " + QByteArray::number(status) + " Response\r\n"
                                  "Content-Type: application/json\r\nConnection: close\r\nContent-Length: "
                                  + QByteArray::number(response.size()) + "\r\n\r\n" + response);
                    socket->disconnectFromHost();
                });
            }
        });
    }

    bool listen() { return server.listen(QHostAddress::LocalHost); }
    QUrl url() const { return QUrl(QString("http://127.0.0.1:%1/transcriptions").arg(server.serverPort())); }

    QList<QPair<int, QByteArray>> replies;
    QList<Request> requests;

private:
    QTcpServer server;
};

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text marked by qsTr(), tr() or QT_TR_NOOP(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr" && word != "QT_TR_NOOP") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class KnowledgeIngestTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void submitPollAndCopy() {
        FakeApi api;
        QVERIFY(api.listen());
        const auto processing = jobResponse("\"status\":\"processing\",\"source\":{\"url\":\"https://www.youtube.com/watch?v=jNQXAC9IVRw\"}");
        api.replies = {{202, processing}, {200, processing},
                       {200, jobResponse(R"("status":"completed","transcript":{"text":"Line 1\nLine <2> ","language":"pl"})")}};
        Backend backend(api.url(), 80);
        QWindow transcriptionWindow;
        backend.followWindowVisibility(transcriptionWindow);

        backend.submit("   https://youtu.be/jNQXAC9IVRw  ");
        QCOMPARE(backend.status(), "submitting");
        backend.submit("https://youtu.be/another-job");
        QTRY_COMPARE(backend.status(), "processing");
        QTest::qWait(150);
        QCOMPARE(api.requests.size(), 1);
        QCOMPARE(api.requests.first().line, "POST /transcriptions HTTP/1.1");
        const auto source = QJsonDocument::fromJson(api.requests.first().body).object().value("source").toObject();
        QCOMPARE(source.value("type").toString(), "youtube");
        QCOMPARE(source.value("url").toString(), "https://youtu.be/jNQXAC9IVRw");

        transcriptionWindow.showMinimized();
        QCOMPARE(transcriptionWindow.visibility(), QWindow::Minimized);
        QTest::qWait(150);
        QCOMPARE(api.requests.size(), 1);

        transcriptionWindow.showNormal();
        QWindow foregroundWindow;
        foregroundWindow.show();
        foregroundWindow.requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(&foregroundWindow));
        QCOMPARE(transcriptionWindow.visibility(), QWindow::Windowed);
        QVERIFY(transcriptionWindow.isExposed());
        QVERIFY(!transcriptionWindow.isActive());
        QCOMPARE(backend.status(), "processing");
        QTRY_COMPARE(backend.status(), "completed");
        QTest::qWait(150);
        QCOMPARE(api.requests.size(), 3);
        for (const auto &request : api.requests.sliced(1))
            QCOMPARE(request.line, "GET /transcriptions/" + JobId + " HTTP/1.1");
        QCOMPARE(backend.language(), "pl");
        QCOMPARE(backend.sourceLabel(), "https://www.youtube.com/watch?v=jNQXAC9IVRw");
        QCOMPARE(backend.transcript(), "Line 1\nLine <2> ");
        backend.copyTranscript();
        QVERIFY(backend.copied());
        QCOMPARE(QGuiApplication::clipboard()->text(), backend.transcript());
    }

    void pollingErrorRetriesTheSameJob() {
        FakeApi api;
        QVERIFY(api.listen());
        api.replies = {{202, jobResponse(R"("status":"processing")")}, {429, R"({"error":"Gemini quota reached."})"},
                       {200, jobResponse(R"("status":"cancelled","error":"Gemini cancelled transcription.")")}};
        Backend backend(api.url(), 20);
        backend.submit("https://youtu.be/jNQXAC9IVRw");
        QTRY_VERIFY(backend.canRetry());
        QVERIFY(backend.busy());
        QCOMPARE(backend.error(), "Gemini quota reached.");
        QTest::qWait(80);
        QCOMPARE(api.requests.size(), 2);

        backend.retryStatus();
        backend.retryStatus();
        QTRY_COMPARE(backend.status(), "cancelled");
        QCOMPARE(backend.error(), "Gemini cancelled transcription.");
        QVERIFY(!backend.canRetry());
        QCOMPARE(api.requests.size(), 3);
        QCOMPARE(api.requests.last().line, api.requests[1].line);
    }

    void submitsRecordingLinkAndLocalFile() {
        FakeApi api;
        QVERIFY(api.listen());
        const auto completed = jobResponse("\"status\":\"completed\",\"transcript\":{\"text\":\"Sample\"}");
        api.replies = {{202, completed}, {202, completed}};
        Backend backend(api.url());
        const QString url = "https://example.com/recording.mp3?download=1";
        backend.submit(url);
        QTRY_COMPARE(backend.status(), "completed");
        const auto source = QJsonDocument::fromJson(api.requests[0].body).object().value("source").toObject();
        QCOMPARE(source.value("type").toString(), "url");
        QCOMPARE(source.value("url").toString(), url);

        QTemporaryDir directory;
        const QString path = directory.filePath("sample recording.m4a");
        const QByteArray contents("media\0bytes", 11);
        QVERIFY(write(path, contents));
        TestFilePicker picker;
        picker.selection = QUrl::fromLocalFile(path);
        backend.useFilePicker(picker);
        backend.chooseFile();
        QCOMPARE(backend.selectedFileName(), "sample recording.m4a");
        backend.submit(url);
        QCOMPARE(backend.status(), "uploading");
        QTRY_COMPARE(backend.status(), "completed");
        QCOMPARE(backend.sourceLabel(), "sample recording.m4a");
        QCOMPARE(api.requests.size(), 2);
        QVERIFY(api.requests[1].body.contains("name=\"file\"; filename=\"sample recording.m4a\""));
        QVERIFY(api.requests[1].body.contains(contents));
        QVERIFY(!api.requests[1].body.contains(path.toUtf8()));
    }

    void submitReportsAnInvalidResponse() {
        FakeApi api;
        QVERIFY(api.listen());
        api.replies = {{202, R"({"id":"invalid/id","status":"processing"})"}};
        Backend backend(api.url(), 20);
        backend.submit("https://youtu.be/jNQXAC9IVRw");
        QTRY_COMPARE(backend.status(), "failed");
        QCOMPARE(backend.error(), "The local API returned an unreadable response.");
        QVERIFY(!backend.canRetry());
    }

    void apiErrorUsesTheCurrentLanguage() {
        QTemporaryDir directory;
        const QString languageFile = directory.filePath("language");
        QVERIFY(write(languageFile, "pl\n"));
        Translator translator(languageFile);
        QCoreApplication::installTranslator(&translator);

        FakeApi api;
        QVERIFY(api.listen());
        api.replies = {{400, R"({"error":"Invalid YouTube link.","errorCode":"invalid_source"})"},
                       {400, R"({"error":"Keep this API message.","errorCode":"new_api_error"})"}};
        Backend backend(api.url());
        backend.submit("invalid");
        QTRY_COMPARE(backend.status(), "failed");
        QCOMPARE(backend.error(), "Podaj adres YouTube lub bezpośredni link HTTPS do nagrania.");
        QVERIFY(write(languageFile, "en\n"));
        QTRY_COMPARE(backend.error(), "Provide a YouTube URL or a direct HTTPS link to a recording.");

        QVERIFY(write(languageFile, "pl\n"));
        QTRY_COMPARE(translator.language(), "pl");
        backend.submit("invalid");
        QTRY_COMPARE(backend.error(), "Keep this API message.");
        QCoreApplication::removeTranslator(&translator);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
        QCOMPARE(theme.textSize(), 12);
    }

    void themeFollowsShellTextSize() {
        QTemporaryDir directory;
        QVERIFY(QDir(directory.path()).mkpath("theme"));
        QVERIFY(write(directory.filePath("theme/shell.toml"), "[font]\nbase-size = 16 # theme default\n"));
        const QString userConfig = directory.filePath("config/shell.toml");
        Theme theme(directory.path(), nullptr, {}, {}, userConfig);
        QCOMPARE(theme.textSize(), 16);

        QVERIFY(QDir(directory.path()).mkpath("config"));
        QVERIFY(write(userConfig, "[bar]\nbase-size = 30\n[font]\nbase-size = 19\n"));
        QTRY_COMPARE(theme.textSize(), 19);

        QVERIFY(QFile::remove(userConfig));
        QTRY_COMPARE(theme.textSize(), 16);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "color4 = \"#348abd\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeUsesTheBasePaletteAccent() {
        QTemporaryDir directory;
        QVERIFY(QDir(directory.path()).mkpath("theme"));
        const QString path = directory.filePath("theme/colors.toml");
        QVERIFY(write(path, "blue = \"#123456\"\ncolor4 = \"#348abd\"\n"));
        Theme theme(directory.path());
        QCOMPARE(theme.accent(), QColor("#348abd"));
        QVERIFY(write(path, "blue = \"#123456\"\n"));
        QTRY_COMPARE(theme.accent(), QColor("#123456"));
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorResolvesOmarchyLanguageOverrides() {
        QTemporaryDir directory;
        QVERIFY(QDir(directory.path()).mkpath("omarchy"));
        QVERIFY(write(directory.filePath("omarchy/language"), "pl\n"));
        const QString overridePath = directory.filePath("other-language");
        QVERIFY(write(overridePath, "da\n"));

        const QByteArray originalConfig = qgetenv("XDG_CONFIG_HOME");
        const QByteArray originalOverride = qgetenv("OMARCHY_LANGUAGE_FILE");
        const auto restoreEnvironment = qScopeGuard([&] {
            if (originalConfig.isNull())
                qunsetenv("XDG_CONFIG_HOME");
            else
                qputenv("XDG_CONFIG_HOME", originalConfig);
            if (originalOverride.isNull())
                qunsetenv("OMARCHY_LANGUAGE_FILE");
            else
                qputenv("OMARCHY_LANGUAGE_FILE", originalOverride);
        });
        QVERIFY(qputenv("XDG_CONFIG_HOME", QFile::encodeName(directory.path())));
        QVERIFY(qunsetenv("OMARCHY_LANGUAGE_FILE"));
        Translator configTranslator;
        QCOMPARE(configTranslator.language(), "pl");

        QVERIFY(qputenv("OMARCHY_LANGUAGE_FILE", QFile::encodeName(overridePath)));
        Translator explicitTranslator;
        QCOMPARE(explicitTranslator.language(), "da");
        QVERIFY(write(overridePath, "ar\n"));
        QTRY_COMPARE(explicitTranslator.language(), "ar");
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowSubmitsAndCopiesATranscript() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.filePath("theme/shell.toml"), "[font]\nbase-size = 20\n"));
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        FakeApi api;
        QVERIFY(api.listen());
        const QString transcriptText = QString("<b>Sample transcript</b>\n\n")
            + QString("A paragraph of transcript that can be read in the desktop app.\n\n").repeated(20);
        const QJsonObject transcriptBody{{"text", transcriptText}, {"language", "en"}};
        const QString errorText = QString("The API could not process this YouTube URL. ").repeated(5).trimmed();
        const QJsonDocument invalidSource(QJsonObject{{"error", errorText}});
        api.replies = {{400, invalidSource.toJson(QJsonDocument::Compact)},
                       {202, jobResponse(R"("status":"processing")")},
                       {200, jobResponse(R"("status":"completed","transcript":)"
                                         + QJsonDocument(transcriptBody).toJson(QJsonDocument::Compact))}};
        TestFilePicker picker;
        picker.selection = QUrl::fromLocalFile(dir.filePath("recording.mp3"));
        Backend backend(api.url(), 100);
        backend.useFilePicker(picker);

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(560, 420);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *url = item(window->contentItem(), "urlField");
        auto *page = item(window->contentItem(), "page");
        auto *submit = item(window->contentItem(), "submitButton");
        auto *status = item(window->contentItem(), "jobStatus");
        auto *copy = item(window->contentItem(), "copyButton");
        auto *transcript = item(window->contentItem(), "transcriptText");
        QVERIFY(page && url && submit && status && copy && transcript);
        QVERIFY(url->hasActiveFocus());
        QVERIFY(!submit->isEnabled());
        QVERIFY(!copy->isEnabled());

        QTest::keyClick(window, Qt::Key_O, Qt::ControlModifier);
        QTRY_COMPARE(url->property("text").toString(), "recording.mp3");
        QTest::keyClick(window, Qt::Key_B);
        QCOMPARE(url->property("text").toString(), "b");
        QVERIFY(backend.selectedFileName().isEmpty());
        QVERIFY(submit->isEnabled());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(status->property("text").toString(), errorText);
        QTRY_VERIFY(page->property("contentHeight").toReal() > page->height()
                    - page->property("topMargin").toReal() - page->property("bottomMargin").toReal());

        QGuiApplication::clipboard()->setText("https://youtu.be/jNQXAC9IVRw");
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_COMPARE(status->property("text").toString(), "Transcription complete · https://youtu.be/jNQXAC9IVRw");
        QVERIFY(transcript->isVisible());
        QVERIFY(transcript->property("readOnly").toBool());
        QCOMPARE(transcript->property("text").toString(), transcriptText);
        QVERIFY(transcript->property("contentHeight").toReal() > window->height());
        QVERIFY(copy->isEnabled());

        url->setProperty("text", "https://youtu.be/Q4m7x9b2F0k");
        QCOMPARE(status->property("text").toString(), "Transcription complete · https://youtu.be/jNQXAC9IVRw");

        auto *discardDialog = window->findChild<QObject *>("discardDialog");
        QVERIFY(discardDialog);

        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(discardDialog->property("opened").toBool());
        QCOMPARE(discardDialog->property("title").toString(), "Start a new transcription?");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!discardDialog->property("visible").toBool());
        QCOMPARE(api.requests.size(), 3);

        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QTRY_VERIFY(discardDialog->property("opened").toBool());
        QCOMPARE(discardDialog->property("title").toString(), "Close Knowledge Ingest?");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!discardDialog->property("visible").toBool());

        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), backend.transcript());
        QCOMPARE(copy->property("text").toString(), "Copied");

        QGuiApplication::clipboard()->setText("https://youtu.be/Q4m7x9b2F0k");
        QTRY_COMPARE(copy->property("text").toString(), "Copy");
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(discardDialog->property("opened").toBool());
        QCOMPARE(api.requests.size(), 3);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!discardDialog->property("visible").toBool());

        // The caption reads on the accent: black on the fallback yellow.
        QCOMPARE(submit->property("contentItem").value<QQuickItem *>()->property("color").value<QColor>(),
                 theme.accentForeground());

        auto *help = window->findChild<QObject *>("help");
        QVERIFY(help);
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(help->property("opened").toBool());
        auto *shortcuts = help->property("contentItem").value<QQuickItem *>();
        QVERIFY(shortcuts);
        auto *closeKeys = item(shortcuts, "shortcutLabel8");
        auto *closeAction = item(shortcuts, "shortcutLabel9");
        QVERIFY(closeKeys && closeAction);
        QVERIFY(closeAction->x() >= closeKeys->x() + closeKeys->property("contentWidth").toReal());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY(write(dir.filePath("theme/shell.toml"), "[font]\nbase-size = 32\n"));
        QTRY_COMPARE(theme.textSize(), 32);
        url->forceActiveFocus();
        for (int step = 0; step < 5 && !transcript->hasActiveFocus(); ++step)
            QTest::keyClick(window, Qt::Key_Tab);
        QVERIFY(transcript->hasActiveFocus());
        auto *transcriptView = item(window->contentItem(), "transcriptView");
        QVERIFY(transcriptView);
        const QRectF viewport = transcriptView->mapRectToScene(transcriptView->boundingRect());
        QVERIFY(viewport.top() >= 0 && viewport.bottom() <= window->height());
        QVERIFY(viewport.left() >= 0 && viewport.right() <= window->width());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(KnowledgeIngestTests)
#include "knowledge-ingest_tests.moc"
