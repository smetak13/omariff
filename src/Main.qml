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
    readonly property bool overlayOpen: quickSearchOverlay.opened
        || newTabDialog.opened
        || shortcutsOverlay.opened
        || trackPropertiesDialog.opened
        || unsavedDialog.opened
    readonly property bool editShortcutActive: !win.textInputFocused
        && !win.overlayOpen
        && backend.currentView === "player"
        && backend.hasCurrentTab
        && backend.editMode
    readonly property color borderColor: Qt.alpha(theme.foreground, theme.light ? 0.12 : 0.14)
    readonly property color mutedColor: Qt.alpha(theme.foreground, 0.62)

    property bool allowClose: false
    property var pendingAction: null

    function runWithUnsavedGuard(action) {
        if (!backend.isDirty) {
            action()
            return
        }
        win.pendingAction = action
        unsavedDialog.open()
    }

    onClosing: close => {
        if (!win.allowClose && backend.isDirty) {
            close.accepted = false
            win.pendingAction = () => {
                win.allowClose = true
                win.close()
            }
            unsavedDialog.open()
        }
    }

    Shortcut {
        sequence: "Ctrl+Q"
        onActivated: win.runWithUnsavedGuard(() => {
            win.allowClose = true
            Qt.quit()
        })
    }
    Shortcut {
        sequence: "Ctrl+K"
        onActivated: {
            if (quickSearchOverlay.opened) {
                quickSearchOverlay.close()
            } else {
                shortcutsOverlay.close()
                newTabDialog.close()
                trackPropertiesDialog.close()
                quickSearchOverlay.openSearch()
            }
        }
    }
    Shortcut {
        sequence: "Ctrl+N"
        onActivated: {
            quickSearchOverlay.close()
            shortcutsOverlay.close()
            trackPropertiesDialog.close()
            win.runWithUnsavedGuard(() => newTabDialog.openFresh())
        }
    }
    Shortcut {
        sequence: "Ctrl+O"
        onActivated: {
            quickSearchOverlay.close()
            shortcutsOverlay.close()
            newTabDialog.close()
            trackPropertiesDialog.close()
            win.runWithUnsavedGuard(() => backend.importGuitarPro())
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
                trackPropertiesDialog.close()
                shortcutsOverlay.open()
            }
        }
    }
    Shortcut {
        sequence: "?"
        enabled: !win.textInputFocused && !quickSearchOverlay.opened && !newTabDialog.opened && !trackPropertiesDialog.opened && !unsavedDialog.opened
        onActivated: {
            if (shortcutsOverlay.opened)
                shortcutsOverlay.close()
            else
                shortcutsOverlay.open()
        }
    }
    Shortcut {
        sequence: "Ctrl+S"
        enabled: backend.hasCurrentTab && !unsavedDialog.opened
        onActivated: backend.saveCurrentTab()
    }
    Shortcut {
        sequence: "Ctrl+Z"
        enabled: win.editShortcutActive
        onActivated: backend.undo()
    }
    Shortcut {
        sequence: "Ctrl+Shift+Z"
        enabled: win.editShortcutActive
        onActivated: backend.redo()
    }
    Shortcut {
        sequence: "Space"
        enabled: !win.textInputFocused && !win.overlayOpen
            && backend.currentView === "player" && backend.hasCurrentTab
        onActivated: backend.togglePlay()
    }
    Shortcut {
        sequence: "Home"
        enabled: !win.textInputFocused && !win.overlayOpen
            && backend.currentView === "player" && backend.hasCurrentTab
        onActivated: backend.jumpToStart()
    }
    Shortcut {
        sequence: "0"
        enabled: !win.textInputFocused && !win.overlayOpen
            && backend.currentView === "player" && backend.hasCurrentTab && !backend.editMode
        onActivated: backend.jumpToStart()
    }
    Shortcut {
        sequence: "M"
        enabled: !win.textInputFocused && !win.overlayOpen
            && backend.currentView === "player" && backend.hasCurrentTab
        onActivated: backend.setMetronomeEnabled(!backend.metronomeEnabled)
    }
    Shortcut {
        sequence: "L"
        enabled: !win.textInputFocused && !win.overlayOpen
            && backend.currentView === "player" && backend.hasCurrentTab && !backend.editMode
        onActivated: backend.setLoopEnabled(!backend.loopEnabled)
    }
    Shortcut {
        sequence: "E"
        enabled: !win.textInputFocused && !win.overlayOpen
            && backend.currentView === "player" && backend.hasCurrentTab
        onActivated: backend.setEditMode(!backend.editMode)
    }
    Shortcut {
        sequence: "T"
        enabled: !win.textInputFocused && !win.overlayOpen
            && backend.currentView === "player" && backend.hasCurrentTab && !backend.editMode
        onActivated: backend.setTunerOpen(!backend.tunerOpen)
    }
    Shortcut {
        sequence: "Left"
        enabled: win.editShortcutActive
        onActivated: backend.moveCursorLeft()
    }
    Shortcut {
        sequence: "Right"
        enabled: win.editShortcutActive
        onActivated: backend.moveCursorRight()
    }
    Shortcut {
        sequence: "Up"
        enabled: win.editShortcutActive
        onActivated: backend.moveCursorUp()
    }
    Shortcut {
        sequence: "Down"
        enabled: win.editShortcutActive
        onActivated: backend.moveCursorDown()
    }
    Shortcut {
        sequence: "Tab"
        enabled: win.editShortcutActive
        onActivated: backend.moveCursorRight()
    }
    Shortcut {
        sequence: "Backtab"
        enabled: win.editShortcutActive
        onActivated: backend.moveCursorLeft()
    }
    Shortcut {
        sequence: "Delete"
        enabled: win.editShortcutActive
        onActivated: backend.clearNoteOrRest()
    }
    Shortcut {
        sequence: "Backspace"
        enabled: win.editShortcutActive
        onActivated: backend.clearNoteOrRest()
    }
    Shortcut {
        sequence: "0"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.enterFretDigit(0)
    }
    Shortcut {
        sequence: "1"
        enabled: win.editShortcutActive
        onActivated: {
            if (backend.activeTrackIsDrums) backend.setBeatDuration(1)
            else backend.enterFretDigit(1)
        }
    }
    Shortcut {
        sequence: "2"
        enabled: win.editShortcutActive
        onActivated: {
            if (backend.activeTrackIsDrums) backend.setBeatDuration(2)
            else backend.enterFretDigit(2)
        }
    }
    Shortcut {
        sequence: "3"
        enabled: win.editShortcutActive
        onActivated: {
            if (backend.activeTrackIsDrums) backend.setBeatDuration(4)
            else backend.enterFretDigit(3)
        }
    }
    Shortcut {
        sequence: "4"
        enabled: win.editShortcutActive
        onActivated: {
            if (backend.activeTrackIsDrums) backend.setBeatDuration(8)
            else backend.enterFretDigit(4)
        }
    }
    Shortcut {
        sequence: "5"
        enabled: win.editShortcutActive
        onActivated: {
            if (backend.activeTrackIsDrums) backend.setBeatDuration(16)
            else backend.enterFretDigit(5)
        }
    }
    Shortcut {
        sequence: "6"
        enabled: win.editShortcutActive
        onActivated: {
            if (backend.activeTrackIsDrums) backend.setBeatDuration(32)
            else backend.enterFretDigit(6)
        }
    }
    Shortcut {
        sequence: "7"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.enterFretDigit(7)
    }
    Shortcut {
        sequence: "8"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.enterFretDigit(8)
    }
    Shortcut {
        sequence: "9"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.enterFretDigit(9)
    }
    Shortcut {
        sequence: "Alt+1"
        enabled: win.editShortcutActive
        onActivated: backend.setBeatDuration(1)
    }
    Shortcut {
        sequence: "Alt+2"
        enabled: win.editShortcutActive
        onActivated: backend.setBeatDuration(2)
    }
    Shortcut {
        sequence: "Alt+3"
        enabled: win.editShortcutActive
        onActivated: backend.setBeatDuration(4)
    }
    Shortcut {
        sequence: "Alt+4"
        enabled: win.editShortcutActive
        onActivated: backend.setBeatDuration(8)
    }
    Shortcut {
        sequence: "Alt+5"
        enabled: win.editShortcutActive
        onActivated: backend.setBeatDuration(16)
    }
    Shortcut {
        sequence: "Alt+6"
        enabled: win.editShortcutActive
        onActivated: backend.setBeatDuration(32)
    }
    Shortcut {
        sequence: "."
        enabled: win.editShortcutActive
        onActivated: backend.toggleDotted()
    }
    Shortcut {
        sequence: "T"
        enabled: win.editShortcutActive
        onActivated: backend.toggleTriplet()
    }
    Shortcut {
        sequence: "P"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.togglePalmMute()
    }
    Shortcut {
        sequence: "H"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.toggleHammerOn()
    }
    Shortcut {
        sequence: "S"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.toggleSlide()
    }
    Shortcut {
        sequence: "B"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.toggleBend()
    }
    Shortcut {
        sequence: "V"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.toggleVibrato()
    }
    Shortcut {
        sequence: "L"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.toggleTie()
    }
    Shortcut {
        sequence: "G"
        enabled: win.editShortcutActive && !backend.activeTrackIsDrums
        onActivated: backend.toggleGhost()
    }
    Shortcut {
        sequence: "Return"
        enabled: win.editShortcutActive && backend.activeTrackIsDrums
        onActivated: backend.toggleDrumHit()
    }
    Shortcut {
        sequence: "Enter"
        enabled: win.editShortcutActive && backend.activeTrackIsDrums
        onActivated: backend.toggleDrumHit()
    }
    Shortcut {
        sequence: "X"
        enabled: win.editShortcutActive && backend.activeTrackIsDrums
        onActivated: backend.toggleDrumHit()
    }
    Shortcut {
        sequence: "Escape"
        enabled: win.overlayOpen
            || backend.tunerOpen || backend.mixerOpen || backend.editMode || backend.currentView !== "home"
        onActivated: {
            if (unsavedDialog.opened) {
                win.pendingAction = null
                unsavedDialog.close()
            } else if (trackPropertiesDialog.opened)
                trackPropertiesDialog.close()
            else if (shortcutsOverlay.opened)
                shortcutsOverlay.close()
            else if (quickSearchOverlay.opened)
                quickSearchOverlay.close()
            else if (newTabDialog.opened)
                newTabDialog.close()
            else if (backend.tunerOpen)
                backend.setTunerOpen(false)
            else if (backend.mixerOpen)
                backend.setMixerOpen(false)
            else if (backend.editMode)
                backend.setEditMode(false)
            else if (backend.currentView !== "home")
                win.runWithUnsavedGuard(() => backend.showHome())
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
                            onClicked: win.runWithUnsavedGuard(() => backend.showHome())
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
                        onClicked: win.runWithUnsavedGuard(() => backend.showHome())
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
                visible: backend.importingTab
                color: Qt.alpha(theme.accent, 0.14)

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 12
                    spacing: 10

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Opening Guitar Pro tab...")
                        font.pixelSize: 13
                        color: theme.foreground
                        elide: Text.ElideRight
                    }

                    ToolButton {
                        implicitHeight: 28
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.cancelImport()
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

                PlayerView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    onHomeRequested: win.runWithUnsavedGuard(() => backend.showHome())
                    onPropertiesRequested: trackPropertiesDialog.openForCurrent()
                }
            }
        }
    }

    QuickSearchOverlay {
        id: quickSearchOverlay
        onBandSelected: (title, artistKey) => win.runWithUnsavedGuard(() => {
            backend.selectBand(title, artistKey)
            backend.showHome()
        })
        onIndexedTabRequested: (id, filePath, title, artist) => win.runWithUnsavedGuard(() => {
            backend.openIndexedTab(id, filePath, title, artist)
        })
        onLocalTabRequested: id => win.runWithUnsavedGuard(() => {
            backend.openLocalTab(id)
        })
    }

    ShortcutsOverlay {
        id: shortcutsOverlay
    }

    NewTabDialog {
        id: newTabDialog
    }

    TrackPropertiesDialog {
        id: trackPropertiesDialog
    }

    Dialog {
        id: unsavedDialog

        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent ? parent.width - 48 : 420, 420)
        modal: true
        padding: 20

        Overlay.modal: Rectangle {
            color: Qt.alpha("black", 0.55)
        }

        background: Rectangle {
            radius: theme.radius
            color: theme.background
            border.width: 1
            border.color: win.borderColor
        }

        contentItem: ColumnLayout {
            spacing: 14

            Label {
                text: qsTr("Unsaved Changes")
                font.pixelSize: 17
                font.bold: true
                color: theme.foreground
            }

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("You have unsaved edits in \"%1\". Save before leaving?").arg(backend.currentTabTitle)
                font.pixelSize: 13
                color: win.mutedColor
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 8

                Button {
                    id: discardBtn
                    text: qsTr("Discard")
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    onClicked: {
                        const action = win.pendingAction
                        win.pendingAction = null
                        unsavedDialog.close()
                        if (action)
                            action()
                    }
                    background: Rectangle {
                        implicitWidth: 84
                        implicitHeight: 36
                        radius: theme.radius
                        color: discardBtn.hovered ? Qt.alpha(theme.colors.red, 0.2) : "transparent"
                        border.width: 1
                        border.color: win.borderColor
                    }
                    contentItem: Label {
                        text: discardBtn.text
                        font.pixelSize: 13
                        color: theme.colors.red
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    id: cancelUnsavedBtn
                    text: qsTr("Cancel")
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    onClicked: {
                        win.pendingAction = null
                        unsavedDialog.close()
                    }
                    background: Rectangle {
                        implicitWidth: 80
                        implicitHeight: 36
                        radius: theme.radius
                        color: cancelUnsavedBtn.hovered ? Qt.alpha(theme.foreground, 0.1) : "transparent"
                        border.width: 1
                        border.color: win.borderColor
                    }
                    contentItem: Label {
                        text: cancelUnsavedBtn.text
                        font.pixelSize: 13
                        color: theme.foreground
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    id: saveUnsavedBtn
                    text: qsTr("Save")
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    onClicked: {
                        if (backend.saveCurrentTab()) {
                            const action = win.pendingAction
                            win.pendingAction = null
                            unsavedDialog.close()
                            if (action)
                                action()
                        }
                    }
                    background: Rectangle {
                        implicitWidth: 84
                        implicitHeight: 36
                        radius: theme.radius
                        color: saveUnsavedBtn.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                    }
                    contentItem: Label {
                        text: saveUnsavedBtn.text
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
