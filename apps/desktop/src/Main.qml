import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 900
    height: 640
    minimumWidth: 560
    minimumHeight: 420
    visible: true
    title: "Knowledge Ingest"
    color: theme.background
    font.pixelSize: theme.textSize + 2

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: translator.rightToLeft
    readonly property bool canSubmit: !backend.busy && urlField.text.trim().length > 0
    readonly property color secondaryText: foregroundTint(0.75)
    readonly property color panelColor: foregroundTint(0.04)
    readonly property color borderColor: foregroundTint(0.22)
    property bool confirmClose: false

    function foregroundTint(alpha: real): color {
        return Qt.tint(theme.background, Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, alpha))
    }

    function submit(): void {
        if (!canSubmit)
            return
        if (backend.status === "completed" && !backend.copied) {
            discardDialog.closingWindow = false
            discardDialog.open()
            return
        }
        backend.submit(urlField.text)
    }

    onClosing: function(event) {
        if (!confirmClose && (backend.busy || (backend.status === "completed" && !backend.copied))) {
            event.accepted = false
            discardDialog.closingWindow = true
            discardDialog.open()
        }
    }

    onActiveFocusItemChanged: {
        let target = activeFocusItem
        for (let ancestor = target; ancestor; ancestor = ancestor.parent) {
            if (ancestor === transcriptView)
                target = transcriptView
            if (ancestor === pageContents) {
                page.reveal(target)
                break
            }
        }
    }

    Shortcut { sequences: ["F1", "Ctrl+?"]; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequences: ["Ctrl+Q", "Ctrl+W"]; onActivated: win.close() }
    Shortcut {
        sequence: "Ctrl+O"
        enabled: !backend.busy && !discardDialog.visible && !help.visible
        onActivated: backend.chooseFile()
    }
    Shortcut {
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        enabled: win.canSubmit && !discardDialog.visible && !help.visible
        onActivated: win.submit()
    }
    Shortcut {
        sequence: "Ctrl+Shift+C"
        enabled: backend.status === "completed" && !discardDialog.visible && !help.visible
        onActivated: backend.copyTranscript()
    }

    Connections {
        target: backend
        function onFileSelectionChanged() {
            if (backend.selectedFileName.length) {
                urlField.text = backend.selectedFileName
                urlField.forceActiveFocus()
                urlField.selectAll()
            }
        }
    }

    Flickable {
        id: page
        objectName: "page"
        anchors.fill: parent
        topMargin: 24
        bottomMargin: 28
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick
        contentWidth: width
        contentHeight: Math.max(height - topMargin - bottomMargin, pageContents.implicitHeight)
        ScrollBar.vertical: ScrollBar {}
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        function reveal(item: Item): void {
            const margin = 12
            const top = item.mapToItem(contentItem, 0, 0).y
            const bottom = top + Math.min(item.height, height - 2 * margin)
            if (top < contentY + margin)
                contentY = Math.max(-topMargin, top - margin)
            else if (bottom > contentY + height - margin)
                contentY = Math.min(contentHeight + bottomMargin - height, bottom + margin - height)
        }

        ColumnLayout {
            id: pageContents
            x: (page.width - width) / 2
            width: Math.min(page.width - 56, 960)
            height: page.contentHeight
            spacing: 16

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Transcription")
                    font.pixelSize: theme.textSize + 16
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                }

                Button {
                    text: qsTr("Shortcuts")
                    flat: true
                    Material.roundedScale: theme.radius
                    onClicked: help.open()
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true

                    Label {
                        id: urlLabel
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: backend.selectedFileName.length ? qsTr("Selected file") : qsTr("Recording URL")
                        color: win.secondaryText
                    }

                    Button {
                        text: qsTr("Choose file")
                        flat: true
                        enabled: !backend.busy
                        Material.roundedScale: theme.radius
                        onClicked: backend.chooseFile()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    TextField {
                        id: urlField
                        objectName: "urlField"
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.max(44, win.font.pixelSize + 24)
                        Accessible.name: urlLabel.text
                        inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
                        readOnly: backend.busy
                        selectByMouse: true
                        padding: 12
                        background: Rectangle {
                            color: win.panelColor
                            border.color: urlField.activeFocus ? theme.accent : win.borderColor
                            radius: theme.radius
                        }
                        Component.onCompleted: forceActiveFocus()
                        onTextEdited: backend.clearSelectedFile()
                        onAccepted: win.submit()
                    }

                    Button {
                        id: submitButton
                        objectName: "submitButton"
                        Layout.preferredHeight: Math.max(44, win.font.pixelSize + 24)
                        enabled: win.canSubmit
                        text: qsTr("Transcribe")
                        highlighted: true
                        hoverEnabled: true
                        Material.roundedScale: theme.radius
                        onClicked: win.submit()
                        background: Rectangle {
                            color: submitButton.enabled ? theme.accent : win.panelColor
                            border.color: submitButton.visualFocus ? theme.accentForeground : win.borderColor
                            border.width: submitButton.visualFocus ? 2 : 1
                            radius: theme.radius

                            Rectangle {
                                anchors.fill: parent
                                radius: parent.radius
                                color: theme.accentForeground
                                opacity: submitButton.down ? 0.18 : submitButton.hovered ? 0.08 : 0
                            }
                        }
                        contentItem: Label {
                            text: submitButton.text
                            font: submitButton.font
                            color: submitButton.enabled ? theme.accentForeground : win.secondaryText
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: backend.status !== "idle" || backend.error.length > 0
                spacing: 10

                BusyIndicator {
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                    running: backend.busy && !backend.canRetry
                    visible: running
                }

                Label {
                    objectName: "jobStatus"
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    color: win.secondaryText
                    text: {
                        if (backend.error.length > 0)
                            return backend.error
                        switch (backend.status) {
                        case "uploading": return qsTr("Uploading file…")
                        case "submitting": return qsTr("Submitting…")
                        case "processing": return qsTr("Transcribing…")
                        case "completed": return qsTr("Transcription complete · %1").arg(backend.sourceLabel)
                        default: return ""
                        }
                    }
                }

                Button {
                    objectName: "retryButton"
                    visible: backend.canRetry
                    text: qsTr("Check again")
                    Material.roundedScale: theme.radius
                    onClicked: backend.retryStatus()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: Math.max(148, transcriptContents.implicitHeight + 2 * transcriptContents.anchors.margins)
                color: win.panelColor
                border.color: win.borderColor
                radius: theme.radius

                ColumnLayout {
                    id: transcriptContents
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        Label {
                            Layout.minimumWidth: 0
                            text: qsTr("Transcript")
                            font.weight: Font.DemiBold
                            font.pixelSize: theme.textSize + 5
                            wrapMode: Text.Wrap
                        }

                        Label {
                            Layout.fillWidth: true
                            text: backend.language.length ? qsTr("Language %1").arg(backend.language) : ""
                            textFormat: Text.PlainText
                            color: win.secondaryText
                            elide: Text.ElideRight
                        }

                        Button {
                            objectName: "copyButton"
                            enabled: backend.status === "completed"
                            text: backend.copied ? qsTr("Copied") : qsTr("Copy")
                            Accessible.name: backend.copied ? text : qsTr("Copy transcript")
                            flat: true
                            Material.roundedScale: theme.radius
                            onClicked: backend.copyTranscript()
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 1
                        color: win.borderColor
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: transcriptPlaceholder.visible ? transcriptPlaceholder.implicitHeight + 12
                            : 3 * transcriptMetrics.lineSpacing + transcriptText.topPadding + transcriptText.bottomPadding

                        FontMetrics {
                            id: transcriptMetrics
                            font: transcriptText.font
                        }

                        ColumnLayout {
                            id: transcriptPlaceholder
                            anchors.centerIn: parent
                            width: Math.min(parent.width, 360)
                            spacing: 14
                            visible: backend.status !== "completed"

                            Row {
                                Layout.alignment: Qt.AlignHCenter
                                spacing: 4
                                Repeater {
                                    model: [8, 17, 26, 13, 20, 8]
                                    Rectangle {
                                        required property int modelData
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 3
                                        height: modelData
                                        radius: Math.min(theme.radius, width / 2)
                                        color: win.secondaryText
                                    }
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.Wrap
                                text: qsTr("Your transcript will appear here")
                                color: win.secondaryText
                            }
                        }

                        ScrollView {
                            id: transcriptView
                            objectName: "transcriptView"
                            anchors.fill: parent
                            visible: backend.status === "completed"
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                            TextArea {
                                id: transcriptText
                                objectName: "transcriptText"
                                Accessible.name: qsTr("Transcript")
                                text: backend.transcript
                                textFormat: TextEdit.PlainText
                                wrapMode: TextEdit.Wrap
                                readOnly: true
                                selectByMouse: true
                                font.pixelSize: theme.textSize + 4
                                topPadding: 8
                                bottomPadding: 8
                                leftPadding: 4
                                rightPadding: 12
                                background: null
                            }
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        width: Math.min(implicitWidth, win.width - 48)
        height: Math.min(implicitHeight, win.height - 48)
        modal: true
        focus: true
        padding: 24
        Overlay.modal: Rectangle { color: "#78000000" }
        background: Rectangle {
            color: theme.background
            border.color: win.borderColor
            radius: theme.radius
        }

        contentItem: ScrollView {
            id: shortcutScroll
            implicitWidth: shortcutContents.implicitWidth
            implicitHeight: shortcutContents.implicitHeight
            contentWidth: availableWidth
            contentHeight: shortcutContents.implicitHeight
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                id: shortcutContents
                width: shortcutScroll.availableWidth
                spacing: 10
                LayoutMirroring.enabled: win.rightToLeft
                LayoutMirroring.childrenInherit: true

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Keyboard shortcuts")
                    font.weight: Font.DemiBold
                    font.pixelSize: theme.textSize + 6
                    wrapMode: Text.Wrap
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 20
                    rowSpacing: 8

                    Repeater {
                        model: [
                            "Ctrl+O", qsTr("Choose file"),
                            "Ctrl+Enter", qsTr("Start transcription"),
                            "Ctrl+Shift+C", qsTr("Copy transcript"),
                            "F1 / Ctrl+?", qsTr("Show or hide shortcuts"),
                            "Ctrl+Q / Ctrl+W", qsTr("Close the window")
                        ]
                        delegate: Label {
                            required property int index
                            required property string modelData
                            objectName: "shortcutLabel" + index
                            Layout.fillWidth: index % 2 === 1
                            Layout.alignment: Qt.AlignTop
                            text: modelData
                            wrapMode: Text.Wrap
                            color: index % 2 === 0 ? theme.accent : theme.foreground
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: discardDialog
        objectName: "discardDialog"
        property bool closingWindow: true

        anchors.centerIn: Overlay.overlay
        width: Math.min(win.width - 48, Math.max(380, dialogButtons.naturalWidth + 32))
        title: closingWindow ? qsTr("Close Knowledge Ingest?") : qsTr("Start a new transcription?")
        modal: true
        focus: true
        padding: 20
        closePolicy: Popup.CloseOnEscape
        Overlay.modal: Rectangle { color: "#78000000" }

        background: Rectangle {
            color: theme.background
            border.color: win.borderColor
            radius: theme.radius
        }

        header: Item {
            implicitHeight: dialogTitle.implicitHeight

            Label {
                id: dialogTitle
                width: discardDialog.width
                padding: 20
                font.pixelSize: theme.textSize + 8
                font.weight: Font.DemiBold
                text: discardDialog.title
                wrapMode: Text.Wrap
                LayoutMirroring.enabled: win.rightToLeft
            }
        }

        contentItem: Label {
            LayoutMirroring.enabled: win.rightToLeft
            text: backend.busy ? qsTr("The transcript for this job will be unavailable here after closing.")
                               : qsTr("Copy the current transcript to keep it.")
            wrapMode: Text.Wrap
        }

        footer: Item {
            implicitHeight: dialogButtons.implicitHeight + 12

            GridLayout {
                id: dialogButtons
                readonly property real naturalWidth: keepButton.implicitWidth + discardButton.implicitWidth + columnSpacing
                x: 16
                width: discardDialog.width - 32
                columns: width >= naturalWidth ? 2 : 1
                LayoutMirroring.enabled: win.rightToLeft
                LayoutMirroring.childrenInherit: true

                Button {
                    id: keepButton
                    Layout.maximumWidth: dialogButtons.width
                    Layout.alignment: Qt.AlignRight
                    text: discardDialog.closingWindow ? qsTr("Keep open") : qsTr("Keep transcript")
                    flat: true
                    Material.roundedScale: theme.radius
                    onClicked: discardDialog.reject()
                }

                Button {
                    id: discardButton
                    Layout.maximumWidth: dialogButtons.width
                    Layout.alignment: Qt.AlignRight
                    text: discardDialog.closingWindow ? qsTr("Close window") : qsTr("Start transcription")
                    flat: true
                    Material.roundedScale: theme.radius
                    onClicked: discardDialog.accept()
                }
            }
        }
        onAccepted: {
            if (closingWindow) {
                win.confirmClose = true
                win.close()
            } else {
                backend.submit(urlField.text)
            }
        }
    }
}
