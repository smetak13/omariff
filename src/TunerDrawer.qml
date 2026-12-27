import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: drawer

    readonly property color inTuneColor: theme.colors.green
    readonly property bool activeInTune: backend.tunerHasSignal && backend.tunerInTune
    readonly property color indicatorColor: !backend.tunerHasSignal
        ? win.mutedColor
        : (drawer.activeInTune ? drawer.inTuneColor : theme.accent)
    readonly property bool showingSongStrings: backend.tunerMode === "song"
        && !backend.tunerUsingDrumFallback
        && backend.tunerTargetStrings.length > 0

    width: 336

    Rectangle {
        anchors.fill: card
        anchors.topMargin: 4
        anchors.bottomMargin: -4
        radius: card.radius
        color: win.shadowColor
    }

    Rectangle {
        id: card
        anchors.fill: parent
        radius: win.cardRadius
        color: win.dockColor
        border.width: 1
        border.color: win.borderColor
        clip: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 10
                Layout.topMargin: 12
                Layout.bottomMargin: 10
                spacing: 8

                Label {
                    text: qsTr("Tuner")
                    font.pixelSize: 14
                    font.bold: true
                    color: theme.foreground
                }

                Rectangle {
                    visible: drawer.activeInTune
                    implicitHeight: 20
                    implicitWidth: inTuneTag.implicitWidth + 14
                    radius: 10
                    color: Qt.alpha(drawer.inTuneColor, 0.16)
                    border.width: 1
                    border.color: Qt.alpha(drawer.inTuneColor, 0.55)

                    Label {
                        id: inTuneTag
                        anchors.centerIn: parent
                        text: qsTr("In Tune")
                        font.pixelSize: 10
                        font.bold: true
                        color: drawer.inTuneColor
                    }
                }

                Item { Layout.fillWidth: true }

                ToolButton {
                    id: closeBtn
                    implicitWidth: 28
                    implicitHeight: 28
                    padding: 0
                    focusPolicy: Qt.NoFocus
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Close Tuner (Esc)")
                    onClicked: backend.setTunerOpen(false)
                    background: Rectangle {
                        radius: 14
                        color: closeBtn.hovered ? Qt.alpha(theme.foreground, 0.08) : "transparent"
                    }
                    contentItem: UiIcon {
                        name: "close"
                        size: 14
                        color: win.mutedColor
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: win.hairlineColor
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: parent.width
                    spacing: 0

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.margins: 14
                        spacing: 12

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 34
                            radius: 17
                            color: win.railColor
                            border.width: 1
                            border.color: win.hairlineColor

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 3
                                spacing: 2

                                Button {
                                    id: songModeBtn
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    padding: 0
                                    leftPadding: 0
                                    rightPadding: 0
                                    topPadding: 0
                                    bottomPadding: 0
                                    topInset: 0
                                    bottomInset: 0
                                    leftInset: 0
                                    rightInset: 0
                                    text: qsTr("Song Tuning")
                                    focusPolicy: Qt.NoFocus
                                    onClicked: backend.setTunerMode("song")
                                    background: Rectangle {
                                        radius: 14
                                        color: backend.tunerMode === "song"
                                            ? win.cardHoverColor
                                            : (songModeBtn.hovered ? Qt.alpha(theme.foreground, 0.05) : "transparent")
                                        border.width: backend.tunerMode === "song" ? 1 : 0
                                        border.color: win.borderColor
                                    }
                                    contentItem: Label {
                                        text: songModeBtn.text
                                        font.pixelSize: 12
                                        font.bold: backend.tunerMode === "song"
                                        color: backend.tunerMode === "song" ? theme.foreground : win.mutedColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }

                                Button {
                                    id: chromaticModeBtn
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    padding: 0
                                    leftPadding: 0
                                    rightPadding: 0
                                    topPadding: 0
                                    bottomPadding: 0
                                    topInset: 0
                                    bottomInset: 0
                                    leftInset: 0
                                    rightInset: 0
                                    text: qsTr("Chromatic")
                                    focusPolicy: Qt.NoFocus
                                    onClicked: backend.setTunerMode("chromatic")
                                    background: Rectangle {
                                        radius: 14
                                        color: backend.tunerMode === "chromatic"
                                            ? win.cardHoverColor
                                            : (chromaticModeBtn.hovered ? Qt.alpha(theme.foreground, 0.05) : "transparent")
                                        border.width: backend.tunerMode === "chromatic" ? 1 : 0
                                        border.color: win.borderColor
                                    }
                                    contentItem: Label {
                                        text: chromaticModeBtn.text
                                        font.pixelSize: 12
                                        font.bold: backend.tunerMode === "chromatic"
                                        color: backend.tunerMode === "chromatic" ? theme.foreground : win.mutedColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            text: backend.tunerMode === "chromatic"
                                ? qsTr("Chromatic · A4 = 440 Hz")
                                : (backend.tunerUsingDrumFallback
                                    ? qsTr("Drum track · using Chromatic mode")
                                    : (backend.activeTrackTuningLabel.length > 0
                                        ? backend.activeTrackTuningLabel
                                        : qsTr("Standard tuning")))
                            font.pixelSize: 11
                            font.family: "monospace"
                            color: win.mutedColor
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            ComboBox {
                                id: micCombo
                                Layout.fillWidth: true
                                implicitHeight: 34
                                focusPolicy: Qt.NoFocus
                                Material.roundedScale: theme.radius
                                enabled: backend.tunerInputDevices.length > 0
                                model: backend.tunerInputDevices
                                textRole: "name"
                                currentIndex: backend.tunerSelectedDeviceIndex
                                onActivated: index => backend.setTunerDeviceIndex(index)
                                background: Rectangle {
                                    radius: 17
                                    color: micCombo.hovered && micCombo.enabled ? win.cardHoverColor : win.cardColor
                                    border.width: 1
                                    border.color: win.borderColor
                                }
                                indicator: UiIcon {
                                    x: micCombo.width - width - 10
                                    y: (micCombo.height - height) / 2
                                    name: "chevron-down"
                                    size: 13
                                    color: win.mutedColor
                                }
                                contentItem: Label {
                                    leftPadding: 14
                                    rightPadding: 28
                                    text: backend.tunerInputDevices.length > 0
                                        ? micCombo.displayText
                                        : qsTr("No microphone found")
                                    font.pixelSize: 12
                                    color: backend.tunerInputDevices.length > 0 ? theme.foreground : win.mutedColor
                                    verticalAlignment: Text.AlignVCenter
                                    elide: Text.ElideRight
                                }
                            }

                            ToolButton {
                                id: refreshMicBtn
                                implicitWidth: 34
                                implicitHeight: 34
                                padding: 0
                                topInset: 0
                                bottomInset: 0
                                leftInset: 0
                                rightInset: 0
                                focusPolicy: Qt.NoFocus
                                ToolTip.visible: hovered
                                ToolTip.text: qsTr("Refresh microphones")
                                onClicked: backend.refreshTunerDevices()
                                background: Rectangle {
                                    radius: 17
                                    color: refreshMicBtn.hovered ? win.cardHoverColor : win.cardColor
                                    border.width: 1
                                    border.color: win.borderColor
                                }
                                contentItem: UiIcon {
                                    name: "refresh"
                                    size: 14
                                    color: win.mutedColor
                                }
                            }
                        }

                        Rectangle {
                            visible: backend.tunerStatusMessage.length > 0
                            Layout.fillWidth: true
                            implicitHeight: statusLabel.implicitHeight + 16
                            radius: win.controlRadius
                            color: Qt.alpha(theme.colors.red, theme.light ? 0.1 : 0.16)
                            border.width: 1
                            border.color: Qt.alpha(theme.colors.red, 0.35)

                            Label {
                                id: statusLabel
                                anchors.fill: parent
                                anchors.margins: 8
                                text: backend.tunerStatusMessage
                                font.pixelSize: 12
                                color: theme.foreground
                                wrapMode: Text.WordWrap
                            }
                        }

                        Rectangle {
                            id: readoutCard
                            Layout.fillWidth: true
                            implicitHeight: readoutCol.implicitHeight + 28
                            radius: win.cardRadius
                            color: drawer.activeInTune ? Qt.alpha(drawer.inTuneColor, 0.12) : win.cardColor
                            border.width: drawer.activeInTune ? 1.5 : 1
                            border.color: drawer.activeInTune ? drawer.inTuneColor : win.borderColor
                            Behavior on border.color { ColorAnimation { duration: 150 } }
                            Behavior on color { ColorAnimation { duration: 150 } }

                            ColumnLayout {
                                id: readoutCol
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.margins: 14
                                spacing: 10

                                Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: backend.tunerHasSignal ? backend.tunerDetectedNote : "—"
                                    font.pixelSize: 44
                                    font.bold: true
                                    font.family: "monospace"
                                    color: drawer.indicatorColor
                                    Behavior on color { ColorAnimation { duration: 120 } }
                                }

                                RowLayout {
                                    Layout.alignment: Qt.AlignHCenter
                                    spacing: 10

                                    Label {
                                        text: backend.tunerHasSignal
                                            ? backend.tunerDetectedFrequency.toFixed(1) + " Hz"
                                            : qsTr("Play a string")
                                        font.pixelSize: 12
                                        font.family: "monospace"
                                        color: win.mutedColor
                                    }

                                    Label {
                                        visible: backend.tunerHasSignal
                                        text: {
                                            const c = Math.round(backend.tunerCentsOffset)
                                            return (c > 0 ? "+" : "") + c + " ct"
                                        }
                                        font.pixelSize: 12
                                        font.bold: true
                                        font.family: "monospace"
                                        color: drawer.indicatorColor
                                    }
                                }

                                Item {
                                    id: meterArea
                                    Layout.fillWidth: true
                                    Layout.topMargin: 2
                                    implicitHeight: 50

                                    readonly property real clampedCents: backend.tunerHasSignal
                                        ? Math.max(-50, Math.min(50, backend.tunerCentsOffset))
                                        : 0
                                    readonly property real trackWidth: Math.max(40, width - 8)
                                    readonly property real trackLeft: (width - trackWidth) / 2
                                    readonly property real needleCenterX: trackLeft + ((clampedCents + 50) / 100.0) * trackWidth

                                    Rectangle {
                                        x: meterArea.trackLeft
                                        y: 20
                                        width: meterArea.trackWidth
                                        height: 6
                                        radius: 3
                                        color: Qt.alpha(theme.foreground, 0.11)
                                    }

                                    Rectangle {
                                        x: meterArea.trackLeft + 0.45 * meterArea.trackWidth
                                        y: 16
                                        width: 0.10 * meterArea.trackWidth
                                        height: 14
                                        radius: 3
                                        color: Qt.alpha(drawer.inTuneColor, drawer.activeInTune ? 0.42 : 0.2)
                                        Behavior on color { ColorAnimation { duration: 150 } }
                                    }

                                    Repeater {
                                        model: [-50, -25, -10, -5, 0, 5, 10, 25, 50]

                                        Rectangle {
                                            required property int modelData
                                            x: meterArea.trackLeft + ((modelData + 50) / 100.0) * meterArea.trackWidth - width / 2
                                            y: modelData === 0 ? 10 : (Math.abs(modelData) === 25 || Math.abs(modelData) === 50 ? 13 : 16)
                                            width: modelData === 0 ? 2 : 1
                                            height: modelData === 0 ? 26 : (Math.abs(modelData) === 25 || Math.abs(modelData) === 50 ? 20 : 14)
                                            color: modelData === 0
                                                ? drawer.inTuneColor
                                                : Qt.alpha(theme.foreground, Math.abs(modelData) === 5 ? 0.4 : 0.22)
                                        }
                                    }

                                    Rectangle {
                                        x: meterArea.needleCenterX - width / 2
                                        y: 7
                                        width: 4
                                        height: 32
                                        radius: 2
                                        opacity: backend.tunerHasSignal ? 1.0 : 0.35
                                        color: drawer.indicatorColor

                                        Behavior on x {
                                            NumberAnimation {
                                                duration: 90
                                                easing.type: Easing.OutCubic
                                            }
                                        }
                                        Behavior on color { ColorAnimation { duration: 120 } }
                                        Behavior on opacity { NumberAnimation { duration: 140 } }
                                    }

                                    RowLayout {
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.bottom: parent.bottom
                                        anchors.leftMargin: 4
                                        anchors.rightMargin: 4

                                        Label {
                                            text: "♭ -50"
                                            font.pixelSize: 10
                                            font.family: "monospace"
                                            color: win.mutedColor
                                        }

                                        Item { Layout.fillWidth: true }

                                        Label {
                                            text: "0"
                                            font.pixelSize: 10
                                            font.family: "monospace"
                                            font.bold: true
                                            color: drawer.activeInTune ? drawer.inTuneColor : win.mutedColor
                                        }

                                        Item { Layout.fillWidth: true }

                                        Label {
                                            text: "+50 ♯"
                                            font.pixelSize: 10
                                            font.family: "monospace"
                                            color: win.mutedColor
                                        }
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4

                                    RowLayout {
                                        Layout.fillWidth: true

                                        Label {
                                            text: qsTr("Input Level")
                                            font.pixelSize: 10
                                            color: win.mutedColor
                                        }

                                        Item { Layout.fillWidth: true }

                                        Label {
                                            text: Math.round(backend.tunerSignalLevel * 100) + "%"
                                            font.pixelSize: 10
                                            font.family: "monospace"
                                            color: win.mutedColor
                                        }
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true
                                        implicitHeight: 5
                                        radius: 3
                                        color: Qt.alpha(theme.foreground, 0.11)
                                        clip: true

                                        Rectangle {
                                            anchors.left: parent.left
                                            anchors.top: parent.top
                                            anchors.bottom: parent.bottom
                                            width: parent.width * Math.max(0, Math.min(1, backend.tunerSignalLevel))
                                            radius: 3
                                            color: drawer.activeInTune ? drawer.inTuneColor : theme.accent

                                            Behavior on width {
                                                NumberAnimation {
                                                    duration: 60
                                                    easing.type: Easing.OutQuad
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            visible: drawer.showingSongStrings

                            Label {
                                text: qsTr("TARGET STRINGS")
                                font.pixelSize: 10
                                font.bold: true
                                font.letterSpacing: 0.8
                                color: win.mutedColor
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                columns: Math.min(6, Math.max(1, backend.tunerTargetStrings.length))
                                columnSpacing: 6
                                rowSpacing: 6

                                Repeater {
                                    model: backend.tunerTargetStrings

                                    delegate: Rectangle {
                                        id: stringPill

                                        required property var modelData
                                        required property int index

                                        readonly property bool isTarget: backend.tunerHasSignal
                                            && index === backend.tunerClosestStringIndex
                                        readonly property bool isPillInTune: isTarget && backend.tunerInTune

                                        Layout.fillWidth: true
                                        height: 50
                                        radius: Math.max(8, win.controlRadius)
                                        color: isPillInTune
                                            ? Qt.alpha(drawer.inTuneColor, 0.2)
                                            : (isTarget ? win.accentTint : win.cardColor)
                                        border.width: isTarget ? 1.5 : 1
                                        border.color: isPillInTune
                                            ? drawer.inTuneColor
                                            : (isTarget ? theme.accent : win.borderColor)

                                        ToolTip.visible: pillHover.hovered
                                        ToolTip.text: qsTr("String %1 · %2 (%3 Hz)")
                                            .arg(modelData.stringNumber)
                                            .arg(modelData.noteName)
                                            .arg(modelData.frequency.toFixed(1))

                                        HoverHandler {
                                            id: pillHover
                                        }

                                        ColumnLayout {
                                            anchors.centerIn: parent
                                            spacing: 1

                                            Label {
                                                Layout.alignment: Qt.AlignHCenter
                                                text: String(stringPill.modelData.stringNumber)
                                                font.pixelSize: 10
                                                color: win.mutedColor
                                            }

                                            Label {
                                                Layout.alignment: Qt.AlignHCenter
                                                text: stringPill.modelData.noteName
                                                font.pixelSize: 12
                                                font.bold: true
                                                font.family: "monospace"
                                                color: stringPill.isPillInTune
                                                    ? drawer.inTuneColor
                                                    : (stringPill.isTarget ? theme.accent : theme.foreground)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
