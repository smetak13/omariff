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

    readonly property color surfaceColor: theme.light
        ? Qt.darker(theme.background, 1.05)
        : Qt.lighter(theme.background, 1.3)
    readonly property color borderColor: Qt.alpha(theme.foreground, theme.light ? 0.14 : 0.16)
    readonly property color mutedColor: Qt.alpha(theme.foreground, 0.62)

    readonly property var shortcutsModel: [
        { keys: "Space", desc: qsTr("Play / Pause") },
        { keys: "Home / 0", desc: qsTr("Jump to start (or loop start)") },
        { keys: "M", desc: qsTr("Toggle metronome") },
        { keys: "L", desc: qsTr("Toggle loop") },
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
        color: Qt.alpha("black", 0.55)
    }

    background: Rectangle {
        radius: theme.radius
        color: theme.background
        border.width: 1
        border.color: popup.borderColor
    }

    contentItem: ColumnLayout {
        spacing: 14

        RowLayout {
            Layout.fillWidth: true

            Label {
                text: qsTr("Keyboard Shortcuts")
                font.pixelSize: 18
                font.bold: true
                color: theme.foreground
            }

            Item { Layout.fillWidth: true }

            ToolButton {
                id: closeBtn
                implicitWidth: 32
                implicitHeight: 32
                focusPolicy: Qt.NoFocus
                onClicked: popup.close()
                background: Rectangle {
                    radius: theme.radius
                    color: closeBtn.hovered ? Qt.alpha(theme.foreground, 0.1) : "transparent"
                }
                contentItem: Label {
                    text: "×"
                    font.pixelSize: 18
                    color: theme.foreground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                width: parent.width
                spacing: 6

                Repeater {
                    model: popup.shortcutsModel
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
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
                            radius: Math.min(theme.radius, 6)
                            color: popup.surfaceColor
                            border.width: 1
                            border.color: popup.borderColor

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

        Label {
            Layout.fillWidth: true
            Layout.topMargin: 4
            text: qsTr("Single-key shortcuts are disabled while a text field has focus.")
            font.pixelSize: 12
            color: popup.mutedColor
            wrapMode: Text.WordWrap
        }
    }
}
