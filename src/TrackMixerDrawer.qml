import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: drawer

    readonly property bool anySoloActive: {
        const tracks = backend.currentTracks
        for (let i = 0; i < tracks.length; ++i) {
            if (tracks[i].solo)
                return true
        }
        return false
    }

    width: 332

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
                    text: qsTr("Track Mixer")
                    font.pixelSize: 14
                    font.bold: true
                    color: theme.foreground
                }

                Rectangle {
                    implicitHeight: 20
                    implicitWidth: countBadge.implicitWidth + 12
                    radius: 10
                    color: win.cardColor
                    border.width: 1
                    border.color: win.hairlineColor

                    Label {
                        id: countBadge
                        anchors.centerIn: parent
                        text: String(backend.currentTracks.length)
                        font.pixelSize: 10
                        font.family: "monospace"
                        color: win.mutedColor
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    id: resetBtn
                    implicitWidth: Math.max(54, resetLabel.implicitWidth + 20)
                    implicitHeight: 26
                    padding: 0
                    leftPadding: 0
                    rightPadding: 0
                    topPadding: 0
                    bottomPadding: 0
                    topInset: 0
                    bottomInset: 0
                    leftInset: 0
                    rightInset: 0
                    focusPolicy: Qt.NoFocus
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Reset all volumes, mute, and solo")
                    onClicked: backend.resetMixer()
                    background: Rectangle {
                        implicitWidth: Math.max(54, resetLabel.implicitWidth + 20)
                        implicitHeight: 26
                        radius: 13
                        color: resetBtn.hovered ? win.cardHoverColor : win.cardColor
                        border.width: 1
                        border.color: win.borderColor
                    }
                    contentItem: Label {
                        id: resetLabel
                        text: qsTr("Reset")
                        font.pixelSize: 11
                        color: theme.foreground
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                ToolButton {
                    id: closeBtn
                    implicitWidth: 28
                    implicitHeight: 28
                    padding: 0
                    leftPadding: 0
                    rightPadding: 0
                    topPadding: 0
                    bottomPadding: 0
                    topInset: 0
                    bottomInset: 0
                    leftInset: 0
                    rightInset: 0
                    focusPolicy: Qt.NoFocus
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Close Mixer (Esc)")
                    onClicked: backend.setMixerOpen(false)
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

            ListView {
                id: trackList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 8
                topMargin: 12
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
                    radius: Math.max(8, win.controlRadius + 2)
                    color: win.cardColor
                    border.width: 1
                    border.color: isActiveTrack ? win.accentBorder : win.borderColor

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
                                    spacing: 1

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Rectangle {
                                            visible: trackCard.isActiveTrack
                                            Layout.preferredWidth: 6
                                            Layout.preferredHeight: 6
                                            radius: 3
                                            color: theme.accent
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            text: trackCard.modelData.name
                                            font.pixelSize: 13
                                            font.bold: true
                                            color: trackCard.isAudible
                                                ? theme.foreground
                                                : Qt.alpha(theme.foreground, 0.44)
                                            elide: Text.ElideRight
                                        }
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: trackCard.modelData.instrumentName
                                        font.pixelSize: 11
                                        color: win.mutedColor
                                        elide: Text.ElideRight
                                    }
                                }
                            }

                            Button {
                                id: muteBtn
                                text: "M"
                                focusPolicy: Qt.NoFocus
                                padding: 0
                                leftPadding: 0
                                rightPadding: 0
                                topPadding: 0
                                bottomPadding: 0
                                topInset: 0
                                bottomInset: 0
                                leftInset: 0
                                rightInset: 0
                                implicitWidth: 28
                                implicitHeight: 26
                                ToolTip.visible: hovered
                                ToolTip.text: trackCard.modelData.muted ? qsTr("Unmute track") : qsTr("Mute track")
                                onClicked: backend.setTrackMuted(trackCard.modelData.index, !trackCard.modelData.muted)
                                background: Rectangle {
                                    radius: 8
                                    color: trackCard.modelData.muted
                                        ? theme.colors.red
                                        : (muteBtn.hovered ? win.cardHoverColor : theme.background)
                                    border.width: trackCard.modelData.muted ? 0 : 1
                                    border.color: win.borderColor
                                }
                                contentItem: Label {
                                    text: muteBtn.text
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: trackCard.modelData.muted ? "white" : win.mutedColor
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }

                            Button {
                                id: soloBtn
                                text: "S"
                                focusPolicy: Qt.NoFocus
                                padding: 0
                                leftPadding: 0
                                rightPadding: 0
                                topPadding: 0
                                bottomPadding: 0
                                topInset: 0
                                bottomInset: 0
                                leftInset: 0
                                rightInset: 0
                                implicitWidth: 28
                                implicitHeight: 26
                                ToolTip.visible: hovered
                                ToolTip.text: trackCard.modelData.solo ? qsTr("Unsolo track") : qsTr("Solo track")
                                onClicked: backend.setTrackSolo(trackCard.modelData.index, !trackCard.modelData.solo)
                                background: Rectangle {
                                    radius: 8
                                    color: trackCard.modelData.solo
                                        ? theme.accent
                                        : (soloBtn.hovered ? win.cardHoverColor : theme.background)
                                    border.width: trackCard.modelData.solo ? 0 : 1
                                    border.color: win.borderColor
                                }
                                contentItem: Label {
                                    text: soloBtn.text
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: trackCard.modelData.solo ? theme.accentForeground : win.mutedColor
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
                                color: win.mutedColor
                                horizontalAlignment: Text.AlignRight
                                Layout.preferredWidth: 36
                            }
                        }
                    }
                }
            }
        }
    }
}
