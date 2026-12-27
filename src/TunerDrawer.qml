import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: drawer

    readonly property color surfaceColor: theme.light
        ? Qt.darker(theme.background, 1.04)
        : Qt.lighter(theme.background, 1.25)
    readonly property color cardColor: theme.light
        ? Qt.darker(theme.background, 1.02)
        : Qt.lighter(theme.background, 1.15)
    readonly property color surfaceHoverColor: theme.light
        ? Qt.darker(theme.background, 1.08)
        : Qt.lighter(theme.background, 1.45)
    readonly property color borderColor: Qt.alpha(theme.foreground, theme.light ? 0.12 : 0.14)
    readonly property color mutedColor: Qt.alpha(theme.foreground, 0.62)
    readonly property color inTuneColor: theme.colors.green
    readonly property bool activeInTune: backend.tunerHasSignal && backend.tunerInTune
    readonly property color indicatorColor: !backend.tunerHasSignal
        ? drawer.mutedColor
        : (drawer.activeInTune ? drawer.inTuneColor : theme.accent)
    readonly property bool showingSongStrings: backend.tunerMode === "song"
        && !backend.tunerUsingDrumFallback
        && backend.tunerTargetStrings.length > 0

    width: 344
    color: drawer.surfaceColor

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: drawer.borderColor
    }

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
                implicitWidth: inTuneTag.implicitWidth + 12
                radius: Math.min(theme.radius, 10)
                color: Qt.alpha(drawer.inTuneColor, 0.2)
                border.width: 1
                border.color: drawer.inTuneColor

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
                focusPolicy: Qt.NoFocus
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Close Tuner (Esc)")
                onClicked: backend.setTunerOpen(false)
                background: Rectangle {
                    radius: theme.radius
                    color: closeBtn.hovered ? drawer.surfaceHoverColor : "transparent"
                }
                contentItem: Label {
                    text: "×"
                    font.pixelSize: 16
                    color: theme.foreground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: drawer.borderColor
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                width: parent.width
                spacing: 14

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 14
                    Layout.rightMargin: 14
                    Layout.topMargin: 14
                    spacing: 12

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 34
                        radius: theme.radius
                        color: theme.background
                        border.width: 1
                        border.color: drawer.borderColor

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 2
                            spacing: 2

                            Button {
                                id: songModeBtn
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                text: qsTr("Song Tuning")
                                focusPolicy: Qt.NoFocus
                                onClicked: backend.setTunerMode("song")
                                background: Rectangle {
                                    radius: Math.max(0, theme.radius - 2)
                                    color: backend.tunerMode === "song"
                                        ? theme.accent
                                        : (songModeBtn.hovered ? drawer.surfaceHoverColor : "transparent")
                                }
                                contentItem: Label {
                                    text: songModeBtn.text
                                    font.pixelSize: 12
                                    font.bold: backend.tunerMode === "song"
                                    color: backend.tunerMode === "song" ? theme.accentForeground : theme.foreground
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }

                            Button {
                                id: chromaticModeBtn
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                text: qsTr("Chromatic")
                                focusPolicy: Qt.NoFocus
                                onClicked: backend.setTunerMode("chromatic")
                                background: Rectangle {
                                    radius: Math.max(0, theme.radius - 2)
                                    color: backend.tunerMode === "chromatic"
                                        ? theme.accent
                                        : (chromaticModeBtn.hovered ? drawer.surfaceHoverColor : "transparent")
                                }
                                contentItem: Label {
                                    text: chromaticModeBtn.text
                                    font.pixelSize: 12
                                    font.bold: backend.tunerMode === "chromatic"
                                    color: backend.tunerMode === "chromatic" ? theme.accentForeground : theme.foreground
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
                        color: drawer.mutedColor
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
                                radius: theme.radius
                                color: micCombo.hovered && micCombo.enabled ? drawer.surfaceHoverColor : theme.background
                                border.width: 1
                                border.color: drawer.borderColor
                            }
                            contentItem: Label {
                                leftPadding: 10
                                rightPadding: micCombo.indicator.width + 8
                                text: backend.tunerInputDevices.length > 0
                                    ? micCombo.displayText
                                    : qsTr("No microphone found")
                                font.pixelSize: 12
                                color: backend.tunerInputDevices.length > 0 ? theme.foreground : drawer.mutedColor
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                            }
                        }

                        ToolButton {
                            id: refreshMicBtn
                            implicitWidth: 34
                            implicitHeight: 34
                            focusPolicy: Qt.NoFocus
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Refresh microphones")
                            onClicked: backend.refreshTunerDevices()
                            background: Rectangle {
                                radius: theme.radius
                                color: refreshMicBtn.hovered ? drawer.surfaceHoverColor : theme.background
                                border.width: 1
                                border.color: drawer.borderColor
                            }
                            contentItem: Label {
                                text: "↻"
                                font.pixelSize: 15
                                color: theme.foreground
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }

                    Rectangle {
                        visible: backend.tunerStatusMessage.length > 0
                        Layout.fillWidth: true
                        implicitHeight: statusLabel.implicitHeight + 16
                        radius: theme.radius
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

                    Item {
                        Layout.fillWidth: true
                        implicitHeight: readoutCard.implicitHeight

                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: -3
                            radius: theme.radius + 3
                            color: Qt.alpha(drawer.inTuneColor, drawer.activeInTune ? 0.24 : 0.0)
                            border.width: drawer.activeInTune ? 1 : 0
                            border.color: Qt.alpha(drawer.inTuneColor, 0.5)
                            Behavior on color { ColorAnimation { duration: 150 } }
                        }

                        Rectangle {
                            id: readoutCard
                            width: parent.width
                            implicitHeight: readoutCol.implicitHeight + 30
                            radius: theme.radius
                            color: drawer.cardColor
                            border.width: drawer.activeInTune ? 1.5 : 1
                            border.color: drawer.activeInTune ? drawer.inTuneColor : drawer.borderColor
                            Behavior on border.color { ColorAnimation { duration: 150 } }

                            ColumnLayout {
                                id: readoutCol
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.margins: 16
                                spacing: 10

                                Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: backend.tunerHasSignal ? backend.tunerDetectedNote : "—"
                                    font.pixelSize: 48
                                    font.bold: true
                                    font.family: "monospace"
                                    color: drawer.indicatorColor
                                    Behavior on color { ColorAnimation { duration: 120 } }
                                }

                                RowLayout {
                                    Layout.alignment: Qt.AlignHCenter
                                    spacing: 12

                                    Label {
                                        text: backend.tunerHasSignal
                                            ? backend.tunerDetectedFrequency.toFixed(1) + " Hz"
                                            : qsTr("Play a string")
                                        font.pixelSize: 12
                                        font.family: "monospace"
                                        color: drawer.mutedColor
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
                                    Layout.topMargin: 4
                                    implicitHeight: 54

                                    readonly property real clampedCents: backend.tunerHasSignal
                                        ? Math.max(-50, Math.min(50, backend.tunerCentsOffset))
                                        : 0
                                    readonly property real trackWidth: Math.max(40, width - 8)
                                    readonly property real trackLeft: (width - trackWidth) / 2
                                    readonly property real needleCenterX: trackLeft + ((clampedCents + 50) / 100.0) * trackWidth

                                    Rectangle {
                                        id: meterTrack
                                        x: meterArea.trackLeft
                                        y: 22
                                        width: meterArea.trackWidth
                                        height: 6
                                        radius: 3
                                        color: Qt.alpha(theme.foreground, 0.12)
                                    }

                                    Rectangle {
                                        x: meterArea.trackLeft + 0.45 * meterArea.trackWidth
                                        y: 18
                                        width: 0.10 * meterArea.trackWidth
                                        height: 14
                                        radius: 3
                                        color: Qt.alpha(drawer.inTuneColor, drawer.activeInTune ? 0.45 : 0.22)
                                        Behavior on color { ColorAnimation { duration: 150 } }
                                    }

                                    Repeater {
                                        model: [-50, -25, -10, -5, 0, 5, 10, 25, 50]

                                        Rectangle {
                                            required property int modelData
                                            x: meterArea.trackLeft + ((modelData + 50) / 100.0) * meterArea.trackWidth - width / 2
                                            y: modelData === 0 ? 11 : (Math.abs(modelData) === 25 || Math.abs(modelData) === 50 ? 14 : 17)
                                            width: modelData === 0 ? 2 : 1
                                            height: modelData === 0 ? 28 : (Math.abs(modelData) === 25 || Math.abs(modelData) === 50 ? 22 : 16)
                                            color: modelData === 0
                                                ? drawer.inTuneColor
                                                : Qt.alpha(theme.foreground, Math.abs(modelData) === 5 ? 0.42 : 0.24)
                                        }
                                    }

                                    Rectangle {
                                        id: needle
                                        x: meterArea.needleCenterX - width / 2
                                        y: 8
                                        width: 4
                                        height: 34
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
                                            color: drawer.mutedColor
                                        }

                                        Item { Layout.fillWidth: true }

                                        Label {
                                            text: "0"
                                            font.pixelSize: 10
                                            font.family: "monospace"
                                            font.bold: true
                                            color: drawer.activeInTune ? drawer.inTuneColor : drawer.mutedColor
                                        }

                                        Item { Layout.fillWidth: true }

                                        Label {
                                            text: "+50 ♯"
                                            font.pixelSize: 10
                                            font.family: "monospace"
                                            color: drawer.mutedColor
                                        }
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.topMargin: 2
                                    spacing: 4

                                    RowLayout {
                                        Layout.fillWidth: true

                                        Label {
                                            text: qsTr("Input Level")
                                            font.pixelSize: 10
                                            color: drawer.mutedColor
                                        }

                                        Item { Layout.fillWidth: true }

                                        Label {
                                            text: Math.round(backend.tunerSignalLevel * 100) + "%"
                                            font.pixelSize: 10
                                            font.family: "monospace"
                                            color: drawer.mutedColor
                                        }
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true
                                        implicitHeight: 5
                                        radius: 3
                                        color: Qt.alpha(theme.foreground, 0.12)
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
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        visible: drawer.showingSongStrings

                        Label {
                            text: qsTr("Target Strings")
                            font.pixelSize: 12
                            font.bold: true
                            color: theme.foreground
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: backend.tunerTargetStrings

                                delegate: Rectangle {
                                    id: stringPill

                                    required property var modelData
                                    required property int index

                                    readonly property bool isTarget: backend.tunerHasSignal
                                        && index === backend.tunerClosestStringIndex
                                    readonly property bool isPillInTune: isTarget && backend.tunerInTune

                                    width: Math.max(46, Math.floor((parent.width - (Math.min(backend.tunerTargetStrings.length, 6) - 1) * 6) / Math.min(backend.tunerTargetStrings.length, 6)))
                                    height: 54
                                    radius: theme.radius
                                    color: isPillInTune
                                        ? Qt.alpha(drawer.inTuneColor, 0.22)
                                        : (isTarget ? Qt.alpha(theme.accent, 0.2) : drawer.cardColor)
                                    border.width: isTarget ? 1.5 : 1
                                    border.color: isPillInTune
                                        ? drawer.inTuneColor
                                        : (isTarget ? theme.accent : drawer.borderColor)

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
                                            color: drawer.mutedColor
                                        }

                                        Label {
                                            Layout.alignment: Qt.AlignHCenter
                                            text: stringPill.modelData.noteName
                                            font.pixelSize: 13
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

                    Item { Layout.preferredHeight: 8 }
                }
            }
        }
    }
}
