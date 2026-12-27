import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: popup

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min((parent ? parent.width : 800) - 48, 600)
    height: Math.min((parent ? parent.height : 740) - 48, 660)
    modal: true
    focus: true
    padding: 22
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    readonly property var shortcutsModel: [
        { keys: "Space", desc: qsTr("Play / Pause") },
        { keys: "Home / 0", desc: qsTr("Jump to start (or loop start)") },
        { keys: "M", desc: qsTr("Toggle metronome") },
        { keys: "L", desc: qsTr("Toggle loop") },
        { keys: "Shift + Click", desc: qsTr("Mark loop range from current bar") },
        { keys: "T", desc: qsTr("Toggle tuner drawer (outside edit mode)") },
        { keys: "E", desc: qsTr("Toggle Edit Mode") },
        { keys: "Ctrl+K", desc: qsTr("Quick-search / switch tab") },
        { keys: "Ctrl+S", desc: qsTr("Save tab to My Tabs") },
        { keys: "Ctrl+N", desc: qsTr("Create new tab") },
        { keys: "Ctrl+O", desc: qsTr("Import Guitar Pro file") },
        { keys: "Ctrl+Z / Ctrl+Shift+Z", desc: qsTr("Undo / Redo (in Edit Mode)") },
        { keys: "Arrows / Tab", desc: qsTr("Move cursor (in Edit Mode)") },
        { keys: "0–9", desc: qsTr("Enter fret 0–24 (pitched, Edit Mode)") },
        { keys: "Alt+1–6 / 1–6", desc: qsTr("Duration: whole to 32nd (pitched / drums)") },
        { keys: ". / T", desc: qsTr("Toggle dotted / triplet (in Edit Mode)") },
        { keys: "P H S B V L G", desc: qsTr("PM, H/P, slide, bend, vibrato, tie, ghost") },
        { keys: "Enter / X", desc: qsTr("Toggle drum hit (drums, Edit Mode)") },
        { keys: "Delete / Backspace", desc: qsTr("Clear note or mark rest (in Edit Mode)") },
        { keys: "F1 / ?", desc: qsTr("Show shortcuts overlay") },
        { keys: "Escape", desc: qsTr("Close overlay/drawer or exit Edit Mode") },
        { keys: "Ctrl+Q", desc: qsTr("Quit (prompts if unsaved)") }
    ]

    Overlay.modal: Rectangle {
        color: Qt.alpha("black", theme.light ? 0.35 : 0.58)
    }

    background: Rectangle {
        radius: win.cardRadius
        color: win.dockColor
        border.width: 1
        border.color: win.borderColor
    }

    contentItem: ColumnLayout {
        spacing: 14

        RowLayout {
            Layout.fillWidth: true

            Label {
                text: qsTr("Keyboard Shortcuts")
                font.pixelSize: 17
                font.bold: true
                color: theme.foreground
            }

            Item { Layout.fillWidth: true }

            ToolButton {
                id: closeBtn
                implicitWidth: 30
                implicitHeight: 30
                padding: 0
                topInset: 0
                bottomInset: 0
                leftInset: 0
                rightInset: 0
                focusPolicy: Qt.NoFocus
                onClicked: popup.close()
                background: Rectangle {
                    radius: 15
                    color: closeBtn.hovered ? Qt.alpha(theme.foreground, 0.08) : "transparent"
                }
                contentItem: UiIcon {
                    name: "close"
                    size: 15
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
                spacing: 4

                Repeater {
                    model: popup.shortcutsModel
                    delegate: Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: 34
                        radius: Math.max(6, win.controlRadius)
                        color: "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 4
                            anchors.rightMargin: 4
                            spacing: 12

                            Label {
                                Layout.fillWidth: true
                                text: modelData.desc
                                font.pixelSize: 13
                                color: theme.foreground
                            }

                            Rectangle {
                                implicitHeight: 24
                                implicitWidth: keyLabel.implicitWidth + 14
                                radius: Math.max(6, win.controlRadius - 1)
                                color: win.cardColor
                                border.width: 1
                                border.color: win.borderColor

                                Label {
                                    id: keyLabel
                                    anchors.centerIn: parent
                                    text: modelData.keys
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                    font.bold: true
                                    color: theme.accent
                                }
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: win.hairlineColor
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Single-key shortcuts are disabled while a text field has focus.")
            font.pixelSize: 12
            color: win.mutedColor
            wrapMode: Text.WordWrap
        }
    }
}
