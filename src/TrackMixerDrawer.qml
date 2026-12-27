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

    readonly property bool anySoloActive: {
        const tracks = backend.currentTracks
        for (let i = 0; i < tracks.length; ++i) {
            if (tracks[i].solo)
                return true
        }
        return false
    }

    width: 332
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
                text: qsTr("Track Mixer")
                font.pixelSize: 14
                font.bold: true
                color: theme.foreground
            }

            Label {
                text: "(" + backend.currentTracks.length + ")"
                font.pixelSize: 12
                color: drawer.mutedColor
            }

            Item { Layout.fillWidth: true }

            ToolButton {
                id: resetBtn
                implicitHeight: 28
                focusPolicy: Qt.NoFocus
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Reset all volumes, mute, and solo")
                onClicked: backend.resetMixer()
                background: Rectangle {
                    radius: theme.radius
                    color: resetBtn.hovered ? drawer.surfaceHoverColor : "transparent"
                    border.width: 1
                    border.color: drawer.borderColor
                }
                contentItem: Label {
                    text: qsTr("Reset")
                    font.pixelSize: 11
                    color: theme.foreground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    leftPadding: 8
                    rightPadding: 8
                }
            }

            ToolButton {
                id: closeBtn
                implicitWidth: 28
                implicitHeight: 28
                focusPolicy: Qt.NoFocus
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Close Mixer (Esc)")
                onClicked: backend.setMixerOpen(false)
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

        ListView {
            id: trackList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            topMargin: 10
            bottomMargin: 12
            leftMargin: 12
            rightMargin: 12
            model: backend.currentTracks
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            delegate: Rectangle {
                id: trackCard

                required property var modelData

                readonly property bool isActiveTrack: modelData.index === backend.activeTrackIndex
                readonly property bool isAudible: drawer.anySoloActive ? modelData.solo : !modelData.muted

                width: trackList.width - trackList.leftMargin - trackList.rightMargin
                height: cardCol.implicitHeight + 20
                radius: theme.radius
                color: drawer.cardColor
                border.width: isActiveTrack ? 1.5 : 1
                border.color: isActiveTrack ? theme.accent : drawer.borderColor

                ColumnLayout {
                    id: cardCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        MouseArea {
                            Layout.fillWidth: true
                            implicitHeight: titleCol.implicitHeight
                            cursorShape: Qt.PointingHandCursor
                            onClicked: backend.setActiveTrackIndex(trackCard.modelData.index)

                            ColumnLayout {
                                id: titleCol
                                anchors.fill: parent
                                spacing: 2

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Rectangle {
                                        visible: trackCard.isActiveTrack
                                        Layout.preferredWidth: 7
                                        Layout.preferredHeight: 7
                                        radius: 4
                                        color: theme.accent
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: trackCard.modelData.name
                                        font.pixelSize: 13
                                        font.bold: true
                                        color: trackCard.isAudible
                                            ? theme.foreground
                                            : Qt.alpha(theme.foreground, 0.45)
                                        elide: Text.ElideRight
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: trackCard.modelData.instrumentName
                                    font.pixelSize: 11
                                    color: drawer.mutedColor
                                    elide: Text.ElideRight
                                }
                            }
                        }

                        Button {
                            id: muteBtn
                            text: "M"
                            focusPolicy: Qt.NoFocus
                            Material.roundedScale: theme.radius
                            implicitWidth: 30
                            implicitHeight: 28
                            ToolTip.visible: hovered
                            ToolTip.text: trackCard.modelData.muted ? qsTr("Unmute track") : qsTr("Mute track")
                            onClicked: backend.setTrackMuted(trackCard.modelData.index, !trackCard.modelData.muted)
                            background: Rectangle {
                                radius: theme.radius
                                color: trackCard.modelData.muted
                                    ? theme.colors.red
                                    : (muteBtn.hovered ? drawer.surfaceHoverColor : theme.background)
                                border.width: trackCard.modelData.muted ? 0 : 1
                                border.color: drawer.borderColor
                            }
                            contentItem: Label {
                                text: muteBtn.text
                                font.pixelSize: 11
                                font.bold: true
                                color: trackCard.modelData.muted ? theme.accentForeground : theme.foreground
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Button {
                            id: soloBtn
                            text: "S"
                            focusPolicy: Qt.NoFocus
                            Material.roundedScale: theme.radius
                            implicitWidth: 30
                            implicitHeight: 28
                            ToolTip.visible: hovered
                            ToolTip.text: trackCard.modelData.solo ? qsTr("Unsolo track") : qsTr("Solo track")
                            onClicked: backend.setTrackSolo(trackCard.modelData.index, !trackCard.modelData.solo)
                            background: Rectangle {
                                radius: theme.radius
                                color: trackCard.modelData.solo
                                    ? theme.accent
                                    : (soloBtn.hovered ? drawer.surfaceHoverColor : theme.background)
                                border.width: trackCard.modelData.solo ? 0 : 1
                                border.color: drawer.borderColor
                            }
                            contentItem: Label {
                                text: soloBtn.text
                                font.pixelSize: 11
                                font.bold: true
                                color: trackCard.modelData.solo ? theme.accentForeground : theme.foreground
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        opacity: trackCard.isAudible ? 1.0 : 0.45

                        Slider {
                            id: volSlider
                            Layout.fillWidth: true
                            from: 0.0
                            to: 1.0
                            stepSize: 0.05
                            value: trackCard.modelData.volume
                            focusPolicy: Qt.NoFocus
                            onMoved: backend.setTrackVolume(trackCard.modelData.index, value)
                        }

                        Label {
                            text: Math.round(volSlider.value * 100) + "%"
                            font.pixelSize: 11
                            font.family: "monospace"
                            color: drawer.mutedColor
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: 36
                        }
                    }
                }
            }
        }
    }
}
