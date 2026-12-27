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
    title: backend.currentView === "player" && backend.hasCurrentTab
        ? backend.currentTabTitle + " — Omariff"
        : "Omariff"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool textInputFocused: win.activeFocusItem !== null
        && (win.activeFocusItem instanceof TextInput || win.activeFocusItem instanceof TextEdit)
    readonly property color borderColor: Qt.alpha(theme.foreground, theme.light ? 0.12 : 0.14)
    readonly property color mutedColor: Qt.alpha(theme.foreground, 0.62)

    Shortcut {
        sequence: "Ctrl+Q"
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "Ctrl+K"
        onActivated: {
            if (quickSearchOverlay.opened) {
                quickSearchOverlay.close()
            } else {
                shortcutsOverlay.close()
                newTabDialog.close()
                quickSearchOverlay.openSearch()
            }
        }
    }
    Shortcut {
        sequence: "Ctrl+N"
        onActivated: {
            quickSearchOverlay.close()
            shortcutsOverlay.close()
            newTabDialog.openFresh()
        }
    }
    Shortcut {
        sequence: "Ctrl+O"
        onActivated: {
            quickSearchOverlay.close()
            shortcutsOverlay.close()
            newTabDialog.close()
            backend.importGuitarPro()
        }
    }
    Shortcut {
        sequence: "F1"
        onActivated: {
            if (shortcutsOverlay.opened) {
                shortcutsOverlay.close()
            } else {
                quickSearchOverlay.close()
                newTabDialog.close()
                shortcutsOverlay.open()
            }
        }
    }
    Shortcut {
        sequence: "?"
        enabled: !win.textInputFocused && !quickSearchOverlay.opened && !newTabDialog.opened
        onActivated: {
            if (shortcutsOverlay.opened)
                shortcutsOverlay.close()
            else
                shortcutsOverlay.open()
        }
    }
    Shortcut {
        sequence: "Escape"
        enabled: shortcutsOverlay.opened || quickSearchOverlay.opened || newTabDialog.opened || backend.currentView !== "home"
        onActivated: {
            if (shortcutsOverlay.opened)
                shortcutsOverlay.close()
            else if (quickSearchOverlay.opened)
                quickSearchOverlay.close()
            else if (newTabDialog.opened)
                newTabDialog.close()
            else if (backend.currentView !== "home")
                backend.showHome()
        }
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
                    spacing: 10

                    Item {
                        implicitWidth: brandRow.implicitWidth
                        implicitHeight: brandRow.implicitHeight

                        RowLayout {
                            id: brandRow
                            spacing: 10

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
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: backend.showHome()
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Button {
                        id: quickSearchBtn
                        focusPolicy: Qt.NoFocus
                        Material.roundedScale: theme.radius
                        onClicked: quickSearchOverlay.openSearch()
                        background: Rectangle {
                            implicitWidth: quickSearchRow.implicitWidth + 22
                            implicitHeight: 34
                            radius: theme.radius
                            color: quickSearchBtn.hovered
                                ? Qt.alpha(theme.foreground, 0.1)
                                : Qt.alpha(theme.foreground, 0.05)
                            border.width: 1
                            border.color: win.borderColor
                        }
                        contentItem: RowLayout {
                            id: quickSearchRow
                            spacing: 10

                            Label {
                                text: qsTr("Quick Switch")
                                font.pixelSize: 12
                                color: win.mutedColor
                            }

                            Rectangle {
                                implicitHeight: 20
                                implicitWidth: ctrlKLabel.implicitWidth + 10
                                radius: Math.min(theme.radius, 4)
                                color: Qt.alpha(theme.foreground, 0.08)

                                Label {
                                    id: ctrlKLabel
                                    anchors.centerIn: parent
                                    text: "Ctrl+K"
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                    color: win.mutedColor
                                }
                            }
                        }
                    }

                    Button {
                        id: homeNavButton
                        text: qsTr("Home")
                        highlighted: backend.currentView === "home"
                        focusPolicy: Qt.NoFocus
                        Material.roundedScale: theme.radius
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
                        Material.roundedScale: theme.radius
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

                    ToolButton {
                        id: shortcutsBtn
                        implicitWidth: 34
                        implicitHeight: 34
                        focusPolicy: Qt.NoFocus
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Keyboard Shortcuts (F1)")
                        onClicked: shortcutsOverlay.open()
                        background: Rectangle {
                            radius: theme.radius
                            color: shortcutsBtn.hovered ? Qt.alpha(theme.foreground, 0.08) : "transparent"
                            border.width: 1
                            border.color: win.borderColor
                        }
                        contentItem: Label {
                            text: "?"
                            font.pixelSize: 14
                            font.bold: true
                            color: theme.foreground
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
                    color: win.borderColor
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? 40 : 0
                visible: backend.loadingTab || backend.importingTab
                color: Qt.alpha(theme.accent, 0.14)

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 12
                    spacing: 10

                    Label {
                        Layout.fillWidth: true
                        text: backend.importingTab
                            ? qsTr("Importing Guitar Pro tab...")
                            : qsTr("Loading tab from Songsterr...")
                        font.pixelSize: 13
                        color: theme.foreground
                        elide: Text.ElideRight
                    }

                    ToolButton {
                        implicitHeight: 28
                        focusPolicy: Qt.NoFocus
                        onClicked: {
                            if (backend.importingTab)
                                backend.cancelImport()
                            else
                                backend.cancelSongsterrLoad()
                        }
                        contentItem: Label {
                            text: qsTr("Cancel")
                            font.pixelSize: 12
                            color: theme.foreground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? 40 : 0
                visible: backend.errorMessage.length > 0
                color: Qt.alpha(theme.colors.red, 0.16)

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 12
                    spacing: 10

                    Label {
                        Layout.fillWidth: true
                        text: backend.errorMessage
                        font.pixelSize: 13
                        color: theme.foreground
                        elide: Text.ElideRight
                    }

                    ToolButton {
                        implicitWidth: 28
                        implicitHeight: 28
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.clearError()
                        contentItem: Label {
                            text: "×"
                            font.pixelSize: 16
                            color: theme.foreground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: backend.currentView === "player" ? 1 : 0

                HomeView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    onNewTabRequested: newTabDialog.openFresh()
                    onImportRequested: backend.importGuitarPro()
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 14

                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: backend.hasCurrentTab ? backend.currentTabTitle : qsTr("No tab open")
                            font.pixelSize: 24
                            font.bold: true
                            color: theme.foreground
                        }

                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: backend.hasCurrentTab
                                ? (backend.currentTabArtist.length > 0 ? backend.currentTabArtist : qsTr("Unknown Artist"))
                                : qsTr("Choose a tab from Home to start playing or editing.")
                            font.pixelSize: 14
                            color: win.mutedColor
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 10

                            Button {
                                id: playerFavButton
                                visible: backend.hasCurrentTab
                                text: backend.currentTabIsFavorite ? qsTr("★ Favorited") : qsTr("☆ Favorite")
                                focusPolicy: Qt.NoFocus
                                Material.roundedScale: theme.radius
                                onClicked: backend.toggleFavorite()
                                background: Rectangle {
                                    implicitWidth: 116
                                    implicitHeight: 38
                                    radius: theme.radius
                                    color: playerFavButton.hovered
                                        ? Qt.alpha(theme.foreground, 0.1)
                                        : Qt.alpha(theme.foreground, 0.05)
                                    border.width: 1
                                    border.color: backend.currentTabIsFavorite ? theme.accent : win.borderColor
                                }
                                contentItem: Label {
                                    text: playerFavButton.text
                                    font.pixelSize: 13
                                    color: backend.currentTabIsFavorite ? theme.accent : theme.foreground
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }

                            Button {
                                id: backToHomeButton
                                text: qsTr("Back to Home")
                                highlighted: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                onClicked: backend.showHome()
                                background: Rectangle {
                                    implicitWidth: 120
                                    implicitHeight: 38
                                    radius: theme.radius
                                    color: backToHomeButton.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                                }
                                contentItem: Label {
                                    text: backToHomeButton.text
                                    font.pixelSize: 13
                                    font.bold: true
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

    QuickSearchOverlay {
        id: quickSearchOverlay
    }

    ShortcutsOverlay {
        id: shortcutsOverlay
    }

    NewTabDialog {
        id: newTabDialog
    }
}
