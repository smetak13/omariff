import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1120
    height: 740
    minimumWidth: 720
    minimumHeight: 500
    visible: true
    title: "Omariff"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    Shortcut {
        sequence: "Ctrl+Q"
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "Escape"
        enabled: backend.currentView !== "home"
        onActivated: backend.showHome()
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 56
                color: theme.background

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20
                    spacing: 12

                    Image {
                        source: "qrc:/omariff.svg"
                        sourceSize.width: 24
                        sourceSize.height: 24
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                    }

                    Label {
                        text: "Omariff"
                        font.pixelSize: 18
                        font.bold: true
                        color: theme.foreground
                    }

                    Item { Layout.fillWidth: true }

                    Button {
                        id: homeNavButton
                        text: qsTr("Home")
                        highlighted: backend.currentView === "home"
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.showHome()
                        background: Rectangle {
                            implicitWidth: 72
                            implicitHeight: 34
                            radius: theme.radius
                            color: homeNavButton.highlighted
                                ? theme.accent
                                : (homeNavButton.hovered ? Qt.alpha(theme.foreground, 0.08) : "transparent")
                        }
                        contentItem: Label {
                            text: homeNavButton.text
                            font: homeNavButton.font
                            color: homeNavButton.highlighted ? theme.accentForeground : theme.foreground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Button {
                        id: playerNavButton
                        text: qsTr("Player")
                        highlighted: backend.currentView === "player"
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.showPlayer()
                        background: Rectangle {
                            implicitWidth: 72
                            implicitHeight: 34
                            radius: theme.radius
                            color: playerNavButton.highlighted
                                ? theme.accent
                                : (playerNavButton.hovered ? Qt.alpha(theme.foreground, 0.08) : "transparent")
                        }
                        contentItem: Label {
                            text: playerNavButton.text
                            font: playerNavButton.font
                            color: playerNavButton.highlighted ? theme.accentForeground : theme.foreground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 1
                    color: theme.colors.selection
                    opacity: 0.6
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: backend.currentView === "player" ? 1 : 0

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 14

                        Image {
                            Layout.alignment: Qt.AlignHCenter
                            source: "qrc:/omariff.svg"
                            sourceSize.width: 64
                            sourceSize.height: 64
                            Layout.preferredWidth: 64
                            Layout.preferredHeight: 64
                        }

                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Omariff"
                            font.pixelSize: 28
                            font.bold: true
                            color: theme.foreground
                        }

                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("Guitar tablature player and editor")
                            font.pixelSize: 15
                            color: theme.foreground
                            opacity: 0.7
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 16

                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("No tab open")
                            font.pixelSize: 24
                            font.bold: true
                            color: theme.foreground
                        }

                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("Choose a tab from Home to start playing or editing.")
                            font.pixelSize: 14
                            color: theme.foreground
                            opacity: 0.7
                        }

                        Button {
                            id: backToHomeButton
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("Back to Home")
                            highlighted: true
                            Material.roundedScale: theme.radius
                            focusPolicy: Qt.NoFocus
                            onClicked: backend.showHome()
                            contentItem: Label {
                                text: backToHomeButton.text
                                font: backToHomeButton.font
                                color: theme.accentForeground
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                }
            }
        }
    }
}
