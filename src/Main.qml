import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1180
    height: 760
    minimumWidth: 780
    minimumHeight: 520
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
    function mix(a, b, t) {
        const ca = Qt.color(a)
        const cb = Qt.color(b)
        return Qt.rgba(
            ca.r + (cb.r - ca.r) * t,
            ca.g + (cb.g - ca.g) * t,
            ca.b + (cb.b - ca.b) * t,
            ca.a + (cb.a - ca.a) * t
        )
    }

    readonly property color railColor: theme.light
        ? win.mix(theme.background, theme.foreground, 0.035)
        : win.mix(theme.background, theme.foreground, 0.03)
    readonly property color cardColor: theme.light
        ? win.mix(theme.background, "#ffffff", 0.72)
        : win.mix(theme.background, theme.foreground, 0.055)
    readonly property color cardHoverColor: theme.light
        ? win.mix(theme.background, "#ffffff", 0.94)
        : win.mix(theme.background, theme.foreground, 0.095)
    readonly property color dockColor: theme.light
        ? win.mix(theme.background, "#ffffff", 0.88)
        : win.mix(theme.background, theme.foreground, 0.085)
    readonly property color shadowColor: Qt.alpha("black", theme.light ? 0.09 : 0.34)
    readonly property color borderColor: Qt.alpha(theme.foreground, theme.light ? 0.11 : 0.13)
    readonly property color hairlineColor: Qt.alpha(theme.foreground, theme.light ? 0.075 : 0.085)
    readonly property color mutedColor: Qt.alpha(theme.foreground, theme.light ? 0.58 : 0.62)
    readonly property color accentTint: Qt.alpha(theme.accent, theme.light ? 0.14 : 0.16)
    readonly property color accentBorder: Qt.alpha(theme.accent, theme.light ? 0.44 : 0.5)
    readonly property int cardRadius: theme.radius > 0 ? Math.min(theme.radius + 4, 16) : 12
    readonly property int controlRadius: theme.radius > 0 ? Math.min(theme.radius, 10) : 8

    property string activeHomeSection: "home"
    property bool allowClose: false
    property var pendingAction: null

    function navigateHomeSection(section) {
        win.activeHomeSection = section
        if (backend.currentView !== "home") {
            win.runWithUnsavedGuard(() => {
                backend.showHome()
                homeView.scrollToSection(section)
            })
        } else {
            homeView.scrollToSection(section)
        }
    }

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

    component RailButton: ToolButton {
        id: railBtn

        property string iconName: ""
        property string tooltipText: ""
        property bool active: false
        property bool accentDot: false

        implicitWidth: 36
        implicitHeight: 36
        padding: 0
        topInset: 0
        bottomInset: 0
        leftInset: 0
        rightInset: 0
        focusPolicy: Qt.NoFocus
        opacity: enabled ? 1.0 : 0.38
        ToolTip.visible: hovered && tooltipText.length > 0
        ToolTip.text: tooltipText
        ToolTip.delay: 250

        background: Rectangle {
            radius: Math.max(8, Math.min(win.controlRadius + 2, 11))
            color: railBtn.active
                ? win.accentTint
                : (railBtn.hovered && railBtn.enabled ? Qt.alpha(theme.foreground, theme.light ? 0.065 : 0.08) : "transparent")
            border.width: railBtn.active ? 1 : 0
            border.color: win.accentBorder
        }

        contentItem: Item {
            UiIcon {
                anchors.centerIn: parent
                name: railBtn.iconName
                size: 17
                color: railBtn.active
                    ? theme.accent
                    : (railBtn.hovered && railBtn.enabled ? theme.foreground : win.mutedColor)
            }

            Rectangle {
                visible: railBtn.accentDot
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: 6
                anchors.rightMargin: 6
                width: 6
                height: 6
                radius: 3
                color: theme.accent
            }
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            Rectangle {
                id: studioRail
                Layout.preferredWidth: 52
                Layout.fillHeight: true
                color: win.railColor

                Rectangle {
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.right: parent.right
                    width: 1
                    color: win.hairlineColor
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.topMargin: 12
                    anchors.bottomMargin: 12
                    spacing: 6

                    Item {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36

                        Rectangle {
                            anchors.fill: parent
                            radius: 10
                            color: brandMouse.containsMouse ? Qt.alpha(theme.foreground, 0.06) : "transparent"
                        }

                        Image {
                            anchors.centerIn: parent
                            source: "qrc:/omariff.svg"
                            sourceSize.width: 26
                            sourceSize.height: 26
                            width: 26
                            height: 26
                        }

                        MouseArea {
                            id: brandMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: win.navigateHomeSection("home")
                        }

                        ToolTip.visible: brandMouse.containsMouse
                        ToolTip.text: qsTr("Omariff — Home")
                        ToolTip.delay: 300
                    }

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 1
                        Layout.topMargin: 2
                        Layout.bottomMargin: 2
                        color: win.hairlineColor
                    }

                    RailButton {
                        Layout.alignment: Qt.AlignHCenter
                        iconName: "home"
                        active: backend.currentView === "home" && win.activeHomeSection === "home"
                        tooltipText: qsTr("Home")
                        onClicked: win.navigateHomeSection("home")
                    }

                    RailButton {
                        Layout.alignment: Qt.AlignHCenter
                        iconName: "clock"
                        active: backend.currentView === "home" && win.activeHomeSection === "recent"
                        tooltipText: qsTr("Recent Tabs")
                        onClicked: win.navigateHomeSection("recent")
                    }

                    RailButton {
                        Layout.alignment: Qt.AlignHCenter
                        iconName: "star"
                        active: backend.currentView === "home" && win.activeHomeSection === "favorites"
                        tooltipText: qsTr("Favorites")
                        onClicked: win.navigateHomeSection("favorites")
                    }

                    RailButton {
                        Layout.alignment: Qt.AlignHCenter
                        iconName: "folder"
                        active: backend.currentView === "home" && win.activeHomeSection === "mytabs"
                        tooltipText: qsTr("My Tabs")
                        onClicked: win.navigateHomeSection("mytabs")
                    }

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 1
                        Layout.topMargin: 4
                        Layout.bottomMargin: 4
                        color: win.hairlineColor
                    }

                    RailButton {
                        Layout.alignment: Qt.AlignHCenter
                        iconName: "search"
                        tooltipText: qsTr("Quick Search (Ctrl+K)")
                        onClicked: quickSearchOverlay.openSearch()
                    }

                    RailButton {
                        Layout.alignment: Qt.AlignHCenter
                        iconName: "plus"
                        tooltipText: qsTr("New Tab (Ctrl+N)")
                        onClicked: win.runWithUnsavedGuard(() => newTabDialog.openFresh())
                    }

                    RailButton {
                        Layout.alignment: Qt.AlignHCenter
                        iconName: "upload"
                        enabled: !backend.importingTab
                        tooltipText: qsTr("Import Guitar Pro (Ctrl+O)")
                        onClicked: win.runWithUnsavedGuard(() => backend.importGuitarPro())
                    }

                    Item { Layout.fillHeight: true }

                    RailButton {
                        Layout.alignment: Qt.AlignHCenter
                        visible: backend.hasCurrentTab
                        iconName: backend.playing ? "pause" : "play"
                        active: backend.currentView === "player"
                        accentDot: backend.isDirty
                        tooltipText: qsTr("Player — %1").arg(backend.currentTabTitle)
                        onClicked: backend.showPlayer()
                    }

                    RailButton {
                        Layout.alignment: Qt.AlignHCenter
                        iconName: "tuner"
                        enabled: backend.hasCurrentTab
                        active: backend.currentView === "player" && backend.tunerOpen
                        tooltipText: backend.hasCurrentTab
                            ? qsTr("Tuner (T)")
                            : qsTr("Open a tab to use the Tuner")
                        onClicked: {
                            if (backend.currentView !== "player")
                                backend.showPlayer()
                            backend.setTunerOpen(!backend.tunerOpen)
                        }
                    }

                    RailButton {
                        Layout.alignment: Qt.AlignHCenter
                        iconName: "keyboard"
                        tooltipText: qsTr("Keyboard Shortcuts (F1)")
                        onClicked: shortcutsOverlay.open()
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? 38 : 0
                    visible: backend.importingTab
                    color: win.accentTint

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 20
                        anchors.rightMargin: 12
                        spacing: 10

                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Opening Guitar Pro tab...")
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: theme.foreground
                            elide: Text.ElideRight
                        }

                        ToolButton {
                            implicitHeight: 26
                            focusPolicy: Qt.NoFocus
                            onClicked: backend.cancelImport()
                            background: Rectangle {
                                radius: 13
                                color: Qt.alpha(theme.foreground, 0.08)
                            }
                            contentItem: Label {
                                text: qsTr("Cancel")
                                font.pixelSize: 11
                                color: theme.foreground
                                leftPadding: 10
                                rightPadding: 10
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
                        color: win.accentBorder
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? 38 : 0
                    visible: backend.errorMessage.length > 0
                    color: Qt.alpha(theme.colors.red, theme.light ? 0.12 : 0.18)

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 20
                        anchors.rightMargin: 10
                        spacing: 10

                        Label {
                            Layout.fillWidth: true
                            text: backend.errorMessage
                            font.pixelSize: 12
                            color: theme.foreground
                            elide: Text.ElideRight
                        }

                        ToolButton {
                            id: clearErrBtn
                            implicitWidth: 26
                            implicitHeight: 26
                            focusPolicy: Qt.NoFocus
                            onClicked: backend.clearError()
                            background: Rectangle {
                                radius: 13
                                color: clearErrBtn.hovered ? Qt.alpha(theme.foreground, 0.1) : "transparent"
                            }
                            contentItem: UiIcon {
                                name: "close"
                                size: 13
                                color: theme.foreground
                            }
                        }
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 1
                        color: Qt.alpha(theme.colors.red, 0.32)
                    }
                }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: backend.currentView === "player" ? 1 : 0

                    HomeView {
                        id: homeView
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
            color: Qt.alpha("black", theme.light ? 0.35 : 0.58)
        }

        background: Rectangle {
            radius: win.cardRadius
            color: win.dockColor
            border.width: 1
            border.color: win.borderColor
        }

        contentItem: ColumnLayout {
            spacing: 16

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
                        implicitWidth: 88
                        implicitHeight: 36
                        radius: 18
                        color: discardBtn.hovered ? Qt.alpha(theme.colors.red, 0.14) : "transparent"
                        border.width: 1
                        border.color: discardBtn.hovered ? Qt.alpha(theme.colors.red, 0.4) : win.borderColor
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
                        implicitWidth: 84
                        implicitHeight: 36
                        radius: 18
                        color: cancelUnsavedBtn.hovered ? win.cardHoverColor : win.cardColor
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
                        implicitWidth: 88
                        implicitHeight: 36
                        radius: 18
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
