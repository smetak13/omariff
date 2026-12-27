import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omariff 1.0

Item {
    id: root

    signal homeRequested()
    signal propertiesRequested()

    readonly property bool hasStatusBanner: backend.hasCurrentTab && (
        backend.loopStartMeasure >= 0
        || backend.audioLoading
        || backend.audioStatus.length > 0
        || backend.originalAudioLocked
    )
    readonly property string countInShortLabel: backend.countInBars === 0
        ? qsTr("Off")
        : (backend.countInBars === 1 ? "1 bar" : "2 bars")

    component HeaderIconBtn: ToolButton {
        id: hBtn

        property string iconName: ""
        property bool active: false
        property string tooltipText: ""

        implicitWidth: 32
        implicitHeight: 32
        padding: 0
        topInset: 0
        bottomInset: 0
        leftInset: 0
        rightInset: 0
        focusPolicy: Qt.NoFocus
        ToolTip.visible: hovered && tooltipText.length > 0
        ToolTip.text: tooltipText
        ToolTip.delay: 250

        background: Rectangle {
            radius: 16
            color: hBtn.active
                ? win.accentTint
                : (hBtn.hovered ? Qt.alpha(theme.foreground, 0.07) : "transparent")
            border.width: hBtn.active ? 1 : 0
            border.color: win.accentBorder
        }
        contentItem: UiIcon {
            name: hBtn.iconName
            size: 16
            color: hBtn.active
                ? theme.accent
                : (hBtn.hovered ? theme.foreground : win.mutedColor)
        }
    }

    component DockIconBtn: ToolButton {
        id: dBtn

        property string iconName: ""
        property bool active: false
        property string tooltipText: ""

        implicitWidth: 32
        implicitHeight: 32
        padding: 0
        topInset: 0
        bottomInset: 0
        leftInset: 0
        rightInset: 0
        focusPolicy: Qt.NoFocus
        ToolTip.visible: hovered && tooltipText.length > 0
        ToolTip.text: tooltipText
        ToolTip.delay: 250

        background: Rectangle {
            radius: 16
            color: dBtn.active
                ? win.accentTint
                : (dBtn.hovered ? Qt.alpha(theme.foreground, 0.07) : "transparent")
            border.width: dBtn.active ? 1 : 0
            border.color: win.accentBorder
        }
        contentItem: UiIcon {
            name: dBtn.iconName
            size: 15
            color: dBtn.active
                ? theme.accent
                : (dBtn.hovered ? theme.foreground : win.mutedColor)
        }
    }

    component EditChip: Button {
        id: chipBtn

        property bool active: false
        property string tooltipText: ""

        focusPolicy: Qt.NoFocus
        padding: 0
        leftPadding: 0
        rightPadding: 0
        topPadding: 0
        bottomPadding: 0
        implicitWidth: Math.max(26, chipLabel.implicitWidth + 14)
        implicitHeight: 26
        topInset: 0
        bottomInset: 0
        leftInset: 0
        rightInset: 0
        opacity: enabled ? 1.0 : 0.42
        ToolTip.visible: hovered && tooltipText.length > 0
        ToolTip.text: tooltipText
        ToolTip.delay: 250

        background: Rectangle {
            radius: Math.max(6, win.controlRadius)
            color: chipBtn.active
                ? win.accentTint
                : (chipBtn.hovered && chipBtn.enabled ? win.cardHoverColor : theme.background)
            border.width: 1
            border.color: chipBtn.active ? win.accentBorder : win.borderColor
        }
        contentItem: Label {
            id: chipLabel
            text: chipBtn.text
            font.pixelSize: 11
            font.family: "monospace"
            font.bold: chipBtn.active
            color: chipBtn.active ? theme.accent : theme.foreground
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component EditDivider: Item {
        width: 1
        height: 26
        Layout.preferredWidth: 1
        Layout.preferredHeight: 26

        Rectangle {
            anchors.centerIn: parent
            width: 1
            height: 18
            color: win.hairlineColor
        }
    }

    component PresetPill: Button {
        id: preBtn

        property bool active: false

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
        implicitHeight: 28
        implicitWidth: Math.max(48, preLabel.implicitWidth + 18)

        background: Rectangle {
            radius: 14
            color: preBtn.active
                ? theme.accent
                : (preBtn.hovered ? win.cardHoverColor : win.cardColor)
            border.width: preBtn.active ? 0 : 1
            border.color: win.borderColor
        }
        contentItem: Label {
            id: preLabel
            text: preBtn.text
            font.pixelSize: 11
            font.family: "monospace"
            font.bold: preBtn.active
            color: preBtn.active ? theme.accentForeground : theme.foreground
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 52
            color: theme.background
            visible: backend.hasCurrentTab

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: win.hairlineColor
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 8

                Button {
                    id: libraryBtn
                    focusPolicy: Qt.NoFocus
                    implicitWidth: libraryRow.implicitWidth + 18
                    implicitHeight: 30
                    padding: 0
                    topInset: 0
                    bottomInset: 0
                    leftInset: 0
                    rightInset: 0
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Back to Library (Esc)")
                    onClicked: root.homeRequested()
                    background: Rectangle {
                        radius: 15
                        color: libraryBtn.hovered ? Qt.alpha(theme.foreground, 0.065) : "transparent"
                    }
                    contentItem: Item {
                        RowLayout {
                            id: libraryRow
                            anchors.centerIn: parent
                            spacing: 4

                            UiIcon {
                                Layout.alignment: Qt.AlignVCenter
                                name: "back"
                                size: 14
                                color: libraryBtn.hovered ? theme.foreground : win.mutedColor
                            }

                            Label {
                                Layout.alignment: Qt.AlignVCenter
                                text: qsTr("Library")
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: libraryBtn.hovered ? theme.foreground : win.mutedColor
                            }
                        }
                    }
                }

                Label {
                    text: "/"
                    font.pixelSize: 13
                    color: Qt.alpha(theme.foreground, 0.28)
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 100
                    spacing: 6

                    Label {
                        text: backend.isDirty
                            ? backend.currentTabTitle + " •"
                            : backend.currentTabTitle
                        font.pixelSize: 14
                        font.bold: true
                        color: theme.foreground
                        elide: Text.ElideRight
                        Layout.maximumWidth: 340
                    }

                    Label {
                        visible: backend.currentTabArtist.length > 0 && root.width >= 900
                        Layout.fillWidth: true
                        text: "— " + backend.currentTabArtist
                        font.pixelSize: 13
                        color: win.mutedColor
                        elide: Text.ElideRight
                    }
                }

                ComboBox {
                    id: trackSelector
                    Layout.preferredWidth: 176
                    Layout.maximumWidth: 220
                    implicitHeight: 32
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    model: backend.currentTracks
                    textRole: "name"
                    currentIndex: backend.activeTrackIndex
                    onActivated: index => backend.setActiveTrackIndex(index)
                    Connections {
                        target: backend
                        function onActiveTrackIndexChanged() {
                            if (trackSelector.currentIndex !== backend.activeTrackIndex)
                                trackSelector.currentIndex = backend.activeTrackIndex
                        }
                        function onCurrentTabChanged() {
                            trackSelector.currentIndex = backend.activeTrackIndex
                        }
                        function onTracksChanged() {
                            trackSelector.currentIndex = backend.activeTrackIndex
                        }
                    }
                    background: Rectangle {
                        radius: 16
                        color: trackSelector.hovered ? win.cardHoverColor : win.cardColor
                        border.width: 1
                        border.color: win.borderColor
                    }
                    indicator: UiIcon {
                        x: trackSelector.width - width - 10
                        y: (trackSelector.height - height) / 2
                        name: "chevron-down"
                        size: 13
                        color: win.mutedColor
                    }
                    contentItem: Label {
                        leftPadding: 14
                        rightPadding: 28
                        text: trackSelector.displayText
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: theme.foreground
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                    popup: Popup {
                        y: trackSelector.height + 6
                        width: Math.max(trackSelector.width, 210)
                        padding: 6
                        background: Rectangle {
                            radius: win.cardRadius
                            color: win.dockColor
                            border.width: 1
                            border.color: win.borderColor
                        }
                        contentItem: ListView {
                            clip: true
                            implicitHeight: Math.min(contentHeight, 260)
                            model: trackSelector.popup.visible ? trackSelector.delegateModel : null
                            currentIndex: trackSelector.highlightedIndex
                            spacing: 2
                        }
                    }
                    delegate: ItemDelegate {
                        id: trackDel
                        required property int index
                        required property var modelData
                        width: trackSelector.popup.width - 12
                        height: 32
                        highlighted: trackSelector.highlightedIndex === index
                        background: Rectangle {
                            radius: Math.max(6, win.controlRadius)
                            color: trackDel.index === trackSelector.currentIndex
                                ? win.accentTint
                                : (trackDel.hovered ? Qt.alpha(theme.foreground, 0.06) : "transparent")
                        }
                        contentItem: Label {
                            text: trackDel.modelData.name
                            font.pixelSize: 12
                            font.bold: trackDel.index === trackSelector.currentIndex
                            color: trackDel.index === trackSelector.currentIndex ? theme.accent : theme.foreground
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                        }
                    }
                }

                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 18
                    color: win.hairlineColor
                }

                HeaderIconBtn {
                    iconName: backend.currentTabIsFavorite ? "star-fill" : "star"
                    active: backend.currentTabIsFavorite
                    tooltipText: backend.currentTabIsFavorite ? qsTr("Remove from Favorites") : qsTr("Add to Favorites")
                    onClicked: backend.toggleFavorite()
                }

                HeaderIconBtn {
                    iconName: "sliders"
                    active: backend.mixerOpen
                    tooltipText: qsTr("Track Mixer")
                    onClicked: backend.setMixerOpen(!backend.mixerOpen)
                }

                HeaderIconBtn {
                    iconName: "tuner"
                    active: backend.tunerOpen
                    tooltipText: qsTr("Microphone Tuner (T)")
                    onClicked: backend.setTunerOpen(!backend.tunerOpen)
                }

                HeaderIconBtn {
                    iconName: "edit"
                    active: backend.editMode
                    tooltipText: qsTr("Toggle Edit Mode (E)")
                    onClicked: backend.setEditMode(!backend.editMode)
                }

                HeaderIconBtn {
                    iconName: "settings"
                    tooltipText: qsTr("Song & Track Properties")
                    onClicked: root.propertiesRequested()
                }

                Button {
                    id: saveButton
                    focusPolicy: Qt.NoFocus
                    implicitWidth: saveRow.implicitWidth + (backend.isDirty ? 26 : 22)
                    implicitHeight: 32
                    padding: 0
                    topInset: 0
                    bottomInset: 0
                    leftInset: 0
                    rightInset: 0
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Save to My Tabs (Ctrl+S)")
                    onClicked: backend.saveCurrentTab()
                    background: Rectangle {
                        radius: 16
                        color: backend.isDirty
                            ? (saveButton.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent)
                            : (saveButton.hovered ? win.cardHoverColor : win.cardColor)
                        border.width: backend.isDirty ? 0 : 1
                        border.color: win.borderColor
                    }
                    contentItem: Item {
                        RowLayout {
                            id: saveRow
                            anchors.centerIn: parent
                            spacing: 5

                            UiIcon {
                                Layout.alignment: Qt.AlignVCenter
                                name: "save"
                                size: 13
                                color: backend.isDirty ? theme.accentForeground : win.mutedColor
                            }

                            Label {
                                Layout.alignment: Qt.AlignVCenter
                                text: backend.isDirty ? qsTr("Save *") : qsTr("Save")
                                font.pixelSize: 12
                                font.bold: backend.isDirty
                                color: backend.isDirty ? theme.accentForeground : theme.foreground
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 32 : 0
            visible: root.hasStatusBanner
            color: win.accentTint

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: win.hairlineColor
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 18
                anchors.rightMargin: 14
                spacing: 12

                Label {
                    visible: backend.loopStartMeasure >= 0
                    text: backend.loopEnabled
                        ? qsTr("Looping bars %1–%2").arg(backend.loopStartMeasure + 1).arg(backend.loopEndMeasure + 1)
                        : qsTr("Loop range: bars %1–%2 (paused)").arg(backend.loopStartMeasure + 1).arg(backend.loopEndMeasure + 1)
                    font.pixelSize: 11
                    font.weight: Font.Medium
                    color: theme.foreground
                }

                ToolButton {
                    id: clearLoopBtn
                    visible: backend.loopStartMeasure >= 0
                    implicitHeight: 22
                    padding: 0
                    focusPolicy: Qt.NoFocus
                    onClicked: backend.clearLoopRange()
                    background: Rectangle {
                        radius: 11
                        color: clearLoopBtn.hovered ? Qt.alpha(theme.accent, 0.18) : "transparent"
                    }
                    contentItem: Label {
                        text: qsTr("Clear")
                        font.pixelSize: 11
                        font.bold: true
                        color: theme.accent
                        leftPadding: 8
                        rightPadding: 8
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Label {
                    visible: backend.audioStatus.length > 0
                    text: backend.audioStatus
                    font.pixelSize: 11
                    font.bold: backend.audioLoading
                    color: backend.audioLoading ? theme.accent : win.mutedColor
                }

                ToolButton {
                    id: cancelDlBtn
                    visible: backend.audioLoading
                    implicitHeight: 22
                    padding: 0
                    focusPolicy: Qt.NoFocus
                    onClicked: backend.cancelAudioDownload()
                    background: Rectangle {
                        radius: 11
                        color: cancelDlBtn.hovered ? Qt.alpha(theme.accent, 0.18) : "transparent"
                    }
                    contentItem: Label {
                        text: qsTr("Cancel")
                        font.pixelSize: 11
                        font.bold: true
                        color: theme.accent
                        leftPadding: 8
                        rightPadding: 8
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Label {
                    visible: backend.originalAudioLocked && !backend.audioLoading
                    text: qsTr("Original audio disabled while transposed — using MIDI")
                    font.pixelSize: 11
                    color: win.mutedColor
                }

                Item { Layout.fillWidth: true }

                Label {
                    visible: backend.countInActive
                    text: qsTr("Count-in %1/%2").arg(backend.countInBeat).arg(backend.countInTotalBeats)
                    font.pixelSize: 11
                    font.family: "monospace"
                    font.bold: true
                    color: theme.accent
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                visible: !backend.hasCurrentTab
                spacing: 14

                UiIcon {
                    Layout.alignment: Qt.AlignHCenter
                    name: "music"
                    size: 32
                    color: win.mutedColor
                }

                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("No tab open")
                    font.pixelSize: 22
                    font.bold: true
                    color: theme.foreground
                }

                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Choose a tab from Library or press Ctrl+K to jump into any song.")
                    font.pixelSize: 13
                    color: win.mutedColor
                }

                Button {
                    id: emptyBackBtn
                    Layout.alignment: Qt.AlignHCenter
                    focusPolicy: Qt.NoFocus
                    implicitWidth: emptyBackRow.implicitWidth + 32
                    implicitHeight: 38
                    padding: 0
                    topInset: 0
                    bottomInset: 0
                    leftInset: 0
                    rightInset: 0
                    onClicked: root.homeRequested()
                    background: Rectangle {
                        radius: 19
                        color: emptyBackBtn.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                    }
                    contentItem: Item {
                        RowLayout {
                            id: emptyBackRow
                            anchors.centerIn: parent
                            spacing: 6

                            UiIcon {
                                Layout.alignment: Qt.AlignVCenter
                                name: "back"
                                size: 14
                                color: theme.accentForeground
                            }

                            Label {
                                Layout.alignment: Qt.AlignVCenter
                                text: qsTr("Back to Library")
                                font.pixelSize: 13
                                font.bold: true
                                color: theme.accentForeground
                            }
                        }
                    }
                }
            }

            Flickable {
                id: tabFlick
                anchors.fill: parent
                visible: backend.hasCurrentTab
                clip: true
                topMargin: backend.editMode ? 62 : 6
                bottomMargin: 96
                contentWidth: width
                contentHeight: Math.max(height - topMargin - bottomMargin, tabCanvas.contentHeight)
                boundsBehavior: Flickable.StopAtBounds

                NumberAnimation {
                    id: autoScrollAnim
                    target: tabFlick
                    property: "contentY"
                    duration: 220
                    easing.type: Easing.OutCubic
                }

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }

                TabCanvas {
                    id: tabCanvas
                    width: tabFlick.width
                    height: Math.max(tabFlick.height - tabFlick.topMargin - tabFlick.bottomMargin, contentHeight)
                    tabBackend: backend
                    backgroundColor: theme.background
                    foregroundColor: theme.foreground
                    accentColor: theme.accent
                    accentForegroundColor: theme.accentForeground
                    mutedColor: win.mutedColor
                    borderColor: win.borderColor
                    lightTheme: theme.light
                    viewportY: tabFlick.contentY
                    viewportHeight: tabFlick.height

                    onPlayheadRowChanged: (rowTop, rowBottom) => {
                        const topPad = backend.editMode ? 76 : 28
                        const botPad = 112
                        if (rowTop < tabFlick.contentY + topPad || rowBottom > tabFlick.contentY + tabFlick.height - botPad) {
                            const maxY = Math.max(0, tabFlick.contentHeight + tabFlick.bottomMargin - tabFlick.height)
                            const targetY = Math.max(0, Math.min(maxY, rowTop - topPad))
                            autoScrollAnim.stop()
                            autoScrollAnim.to = targetY
                            autoScrollAnim.start()
                        }
                    }
                }
            }

            Item {
                id: editFloatingWrap
                visible: backend.hasCurrentTab && backend.editMode
                z: 8
                anchors.top: parent.top
                anchors.topMargin: 12
                anchors.horizontalCenter: parent.horizontalCenter
                width: editPill.width
                height: editPill.height

                Rectangle {
                    anchors.fill: editPill
                    anchors.topMargin: 3
                    anchors.bottomMargin: -3
                    radius: editPill.radius
                    color: win.shadowColor
                }

                Rectangle {
                    id: editPill
                    width: Math.min(root.width - 32, editRow.implicitWidth + 24)
                    height: 40
                    radius: 20
                    color: win.dockColor
                    border.width: 1
                    border.color: win.borderColor

                    Flickable {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        clip: true
                        contentWidth: editRow.implicitWidth
                        contentHeight: height
                        interactive: contentWidth > width
                        boundsBehavior: Flickable.StopAtBounds

                        RowLayout {
                            id: editRow
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 5

                        Label {
                            Layout.preferredHeight: 26
                            verticalAlignment: Text.AlignVCenter
                            rightPadding: 6
                            text: qsTr("Bar %1 · B%2 · %3 %4")
                                .arg(backend.cursorMeasure + 1)
                                .arg(backend.cursorBeat + 1)
                                .arg(backend.activeTrackIsDrums ? qsTr("Lane") : qsTr("Str"))
                                .arg(backend.cursorString + 1)
                            font.pixelSize: 11
                            font.family: "monospace"
                            color: win.mutedColor
                        }

                        EditDivider {}

                        ToolButton {
                            id: undoBtn
                            implicitWidth: 26
                            implicitHeight: 26
                            padding: 0
                            enabled: backend.canUndo
                            opacity: enabled ? 1.0 : 0.35
                            focusPolicy: Qt.NoFocus
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Undo (Ctrl+Z)")
                            onClicked: backend.undo()
                            background: Rectangle {
                                radius: 13
                                color: undoBtn.hovered && undoBtn.enabled ? Qt.alpha(theme.foreground, 0.08) : "transparent"
                            }
                            contentItem: UiIcon {
                                name: "undo"
                                size: 13
                                color: theme.foreground
                            }
                        }

                        ToolButton {
                            id: redoBtn
                            implicitWidth: 26
                            implicitHeight: 26
                            padding: 0
                            enabled: backend.canRedo
                            opacity: enabled ? 1.0 : 0.35
                            focusPolicy: Qt.NoFocus
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Redo (Ctrl+Shift+Z)")
                            onClicked: backend.redo()
                            background: Rectangle {
                                radius: 13
                                color: redoBtn.hovered && redoBtn.enabled ? Qt.alpha(theme.foreground, 0.08) : "transparent"
                            }
                            contentItem: UiIcon {
                                name: "redo"
                                size: 13
                                color: theme.foreground
                            }
                        }

                        EditDivider {}

                        Repeater {
                            model: [
                                { label: "W", dur: 1, tip: qsTr("Whole note (Alt+1)") },
                                { label: "H", dur: 2, tip: qsTr("Half note (Alt+2)") },
                                { label: "Q", dur: 4, tip: qsTr("Quarter note (Alt+3)") },
                                { label: "8", dur: 8, tip: qsTr("8th note (Alt+4)") },
                                { label: "16", dur: 16, tip: qsTr("16th note (Alt+5)") },
                                { label: "32", dur: 32, tip: qsTr("32nd note (Alt+6)") }
                            ]

                            EditChip {
                                required property var modelData
                                text: modelData.label
                                active: backend.currentBeatDuration === modelData.dur
                                tooltipText: modelData.tip
                                onClicked: backend.setBeatDuration(modelData.dur)
                            }
                        }

                        EditChip {
                            text: "."
                            active: backend.currentBeatDotted
                            tooltipText: qsTr("Dotted (.)")
                            onClicked: backend.toggleDotted()
                        }

                        EditChip {
                            text: "3"
                            active: backend.currentBeatTriplet
                            tooltipText: qsTr("Triplet (T)")
                            onClicked: backend.toggleTriplet()
                        }

                        EditDivider {}

                        EditChip {
                            visible: backend.activeTrackIsDrums
                            text: qsTr("Hit")
                            tooltipText: qsTr("Cycle drum hit (Click / Enter / X)")
                            onClicked: backend.toggleDrumHit()
                        }

                        EditChip {
                            visible: !backend.activeTrackIsDrums
                            text: "PM"
                            active: backend.currentBeatPalmMute
                            tooltipText: qsTr("Palm Mute (P)")
                            onClicked: backend.togglePalmMute()
                        }

                        EditChip {
                            visible: !backend.activeTrackIsDrums
                            text: "H/P"
                            active: backend.currentNoteHammerOn
                            tooltipText: qsTr("Hammer-on / Pull-off (H)")
                            onClicked: backend.toggleHammerOn()
                        }

                        EditChip {
                            visible: !backend.activeTrackIsDrums
                            text: "/"
                            active: backend.currentNoteSlide
                            tooltipText: qsTr("Slide (S)")
                            onClicked: backend.toggleSlide()
                        }

                        EditChip {
                            visible: !backend.activeTrackIsDrums
                            text: "b"
                            active: backend.currentNoteBend
                            tooltipText: qsTr("Bend (B)")
                            onClicked: backend.toggleBend()
                        }

                        EditChip {
                            visible: !backend.activeTrackIsDrums
                            text: "~"
                            active: backend.currentNoteVibrato
                            tooltipText: qsTr("Vibrato (V)")
                            onClicked: backend.toggleVibrato()
                        }

                        EditChip {
                            visible: !backend.activeTrackIsDrums
                            text: "Tie"
                            active: backend.currentNoteTie
                            tooltipText: qsTr("Tie (L)")
                            onClicked: backend.toggleTie()
                        }

                        EditChip {
                            visible: !backend.activeTrackIsDrums
                            text: "(n)"
                            active: backend.currentNoteGhost
                            tooltipText: qsTr("Ghost Note (G)")
                            onClicked: backend.toggleGhost()
                        }

                        EditDivider {}

                        EditChip {
                            id: barsMenuBtn
                            text: qsTr("+ Bar ▾")
                            tooltipText: qsTr("Measure operations")
                            onClicked: measureMenuPopup.open()
                        }

                        ToolButton {
                            id: editPropsBtn
                            implicitWidth: 26
                            implicitHeight: 26
                            padding: 0
                            topInset: 0
                            bottomInset: 0
                            leftInset: 0
                            rightInset: 0
                            focusPolicy: Qt.NoFocus
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Song & Track Properties")
                            onClicked: root.propertiesRequested()
                            background: Rectangle {
                                radius: 13
                                color: editPropsBtn.hovered ? Qt.alpha(theme.foreground, 0.08) : "transparent"
                            }
                            contentItem: UiIcon {
                                name: "settings"
                                size: 13
                                color: win.mutedColor
                            }
                        }
                        }
                    }
                }
            }

            TrackMixerDrawer {
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                anchors.topMargin: 14
                anchors.bottomMargin: 88
                anchors.rightMargin: (backend.tunerOpen && root.width >= 900) ? 358 : 14
                z: 10
                visible: backend.hasCurrentTab && backend.mixerOpen
            }

            TunerDrawer {
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                anchors.topMargin: 14
                anchors.bottomMargin: 88
                anchors.rightMargin: 14
                z: 11
                visible: backend.hasCurrentTab && backend.tunerOpen
            }

            Item {
                id: transportDockWrap
                visible: backend.hasCurrentTab
                z: 8
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 18
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(parent.width - 28, transportDock.implicitWidth)
                height: transportDock.implicitHeight

                Rectangle {
                    anchors.fill: transportDock
                    anchors.topMargin: 4
                    anchors.bottomMargin: -4
                    radius: transportDock.radius
                    color: win.shadowColor
                }

                Rectangle {
                    id: transportDock
                    anchors.centerIn: parent
                    implicitWidth: dockRow.implicitWidth + 24
                    implicitHeight: 52
                    radius: 26
                    color: win.dockColor
                    border.width: 1
                    border.color: win.borderColor

                    RowLayout {
                        id: dockRow
                        anchors.centerIn: parent
                        spacing: 8

                        ToolButton {
                            id: playPauseBtn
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
                            implicitWidth: 36
                            implicitHeight: 36
                            Layout.preferredWidth: 36
                            Layout.preferredHeight: 36
                            ToolTip.visible: hovered
                            ToolTip.text: backend.audioLoading && backend.audioSource === "original"
                                ? qsTr("Cancel audio download")
                                : qsTr("Play / Pause (Space)")
                            onClicked: backend.togglePlay()
                            background: Rectangle {
                                radius: 18
                                color: playPauseBtn.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                            }
                            contentItem: UiIcon {
                                name: backend.playing
                                    ? "pause"
                                    : (backend.audioLoading && backend.audioSource === "original" ? "close" : "play")
                                size: 15
                                color: theme.accentForeground
                            }
                        }

                        ToolButton {
                            id: stopBtn
                            focusPolicy: Qt.NoFocus
                            padding: 0
                            topInset: 0
                            bottomInset: 0
                            leftInset: 0
                            rightInset: 0
                            implicitWidth: 30
                            implicitHeight: 30
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Stop and return to start")
                            onClicked: backend.stopPlayback()
                            background: Rectangle {
                                radius: 15
                                color: stopBtn.hovered ? win.cardHoverColor : win.cardColor
                                border.width: 1
                                border.color: win.borderColor
                            }
                            contentItem: UiIcon {
                                name: "stop"
                                size: 11
                                color: win.mutedColor
                            }
                        }

                        Rectangle {
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 22
                            color: win.hairlineColor
                        }

                        Rectangle {
                            implicitHeight: 32
                            implicitWidth: sourceRow.implicitWidth + 6
                            radius: 16
                            color: win.railColor
                            border.width: 1
                            border.color: win.hairlineColor

                            RowLayout {
                                id: sourceRow
                                anchors.centerIn: parent
                                spacing: 2

                                Item {
                                    implicitWidth: origSourceBtn.implicitWidth
                                    implicitHeight: 26

                                    Button {
                                        id: origSourceBtn
                                        anchors.fill: parent
                                        text: backend.audioLoading ? qsTr("Loading…") : qsTr("Original")
                                        enabled: !backend.originalAudioLocked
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
                                        implicitWidth: Math.max(64, origSourceLabel.implicitWidth + 18)
                                        implicitHeight: 26
                                        onClicked: backend.setAudioSource("original")
                                        background: Rectangle {
                                            radius: 13
                                            color: backend.audioSource === "original"
                                                ? win.cardHoverColor
                                                : (origSourceBtn.hovered && origSourceBtn.enabled ? Qt.alpha(theme.foreground, 0.05) : "transparent")
                                            border.width: backend.audioSource === "original" ? 1 : 0
                                            border.color: win.borderColor
                                        }
                                        contentItem: Label {
                                            id: origSourceLabel
                                            text: origSourceBtn.text
                                            font.pixelSize: 12
                                            font.bold: backend.audioSource === "original"
                                            color: !origSourceBtn.enabled
                                                ? Qt.alpha(theme.foreground, 0.35)
                                                : (backend.audioSource === "original" ? theme.foreground : win.mutedColor)
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }

                                    HoverHandler {
                                        id: origHover
                                    }

                                    ToolTip.visible: origHover.hovered
                                    ToolTip.text: backend.originalAudioLocked
                                        ? qsTr("Original audio requires 0 semitone transpose")
                                        : (backend.hasYoutubeVideoId
                                            ? qsTr("Play synced YouTube original audio")
                                            : qsTr("Search and play original audio via YouTube (yt-dlp)"))
                                }

                                Button {
                                    id: midiSourceBtn
                                    text: qsTr("MIDI")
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
                                    implicitWidth: 50
                                    implicitHeight: 26
                                    onClicked: backend.setAudioSource("midi")
                                    background: Rectangle {
                                        radius: 13
                                        color: backend.audioSource === "midi"
                                            ? win.cardHoverColor
                                            : (midiSourceBtn.hovered ? Qt.alpha(theme.foreground, 0.05) : "transparent")
                                        border.width: backend.audioSource === "midi" ? 1 : 0
                                        border.color: win.borderColor
                                    }
                                    contentItem: Label {
                                        text: midiSourceBtn.text
                                        font.pixelSize: 12
                                        font.bold: backend.audioSource === "midi"
                                        color: backend.audioSource === "midi" ? theme.foreground : win.mutedColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 22
                            color: win.hairlineColor
                        }

                        Button {
                            id: speedBtn
                            focusPolicy: Qt.NoFocus
                            padding: 0
                            topInset: 0
                            bottomInset: 0
                            leftInset: 0
                            rightInset: 0
                            implicitWidth: speedRow.implicitWidth + 20
                            implicitHeight: 32
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Playback speed & Gradual Speedup")
                            onClicked: speedPopover.opened ? speedPopover.close() : speedPopover.open()
                            background: Rectangle {
                                radius: 16
                                color: (speedPopover.opened || backend.gradualSpeedupEnabled || backend.speedPercent !== 100)
                                    ? win.accentTint
                                    : (speedBtn.hovered ? Qt.alpha(theme.foreground, 0.07) : "transparent")
                                border.width: (speedPopover.opened || backend.gradualSpeedupEnabled || backend.speedPercent !== 100) ? 1 : 0
                                border.color: win.accentBorder
                            }
                            contentItem: Item {
                                RowLayout {
                                    id: speedRow
                                    anchors.centerIn: parent
                                    spacing: 5

                                    Label {
                                        Layout.alignment: Qt.AlignVCenter
                                        text: backend.speedPercent + "%"
                                        font.pixelSize: 12
                                        font.family: "monospace"
                                        font.bold: true
                                        color: (backend.gradualSpeedupEnabled || backend.speedPercent !== 100)
                                            ? theme.accent
                                            : theme.foreground
                                    }

                                    Rectangle {
                                        visible: backend.gradualSpeedupEnabled
                                        Layout.preferredWidth: 6
                                        Layout.preferredHeight: 6
                                        radius: 3
                                        color: theme.accent
                                    }
                                }
                            }
                        }

                        DockIconBtn {
                            iconName: "loop"
                            active: backend.loopEnabled
                            tooltipText: qsTr("Toggle Loop (L)")
                            onClicked: backend.setLoopEnabled(!backend.loopEnabled)
                        }

                        DockIconBtn {
                            iconName: "metro"
                            active: backend.metronomeEnabled
                            tooltipText: qsTr("Toggle Metronome (M)")
                            onClicked: backend.setMetronomeEnabled(!backend.metronomeEnabled)
                        }

                        Button {
                            id: countInBtn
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
                            implicitWidth: countInLabel.implicitWidth + 18
                            implicitHeight: 28
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Count-in bars before Play (click to cycle)")
                            onClicked: backend.setCountInBars((backend.countInBars + 1) % 3)
                            background: Rectangle {
                                radius: 14
                                color: backend.countInBars > 0
                                    ? win.accentTint
                                    : (countInBtn.hovered ? Qt.alpha(theme.foreground, 0.07) : "transparent")
                                border.width: backend.countInBars > 0 ? 1 : 0
                                border.color: win.accentBorder
                            }
                            contentItem: Label {
                                id: countInLabel
                                text: backend.countInActive
                                    ? qsTr("CI %1/%2").arg(backend.countInBeat).arg(backend.countInTotalBeats)
                                    : qsTr("CI: %1").arg(root.countInShortLabel)
                                font.pixelSize: 11
                                font.family: "monospace"
                                font.bold: backend.countInBars > 0
                                color: backend.countInBars > 0 ? theme.accent : win.mutedColor
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Rectangle {
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 22
                            color: win.hairlineColor
                        }

                        Button {
                            id: syncBtn
                            visible: backend.audioSource === "original"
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
                            implicitWidth: syncBtnLabel.implicitWidth + 20
                            implicitHeight: 32
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Adjust original audio sync offset")
                            onClicked: syncPopover.opened ? syncPopover.close() : syncPopover.open()
                            background: Rectangle {
                                radius: 16
                                color: (syncPopover.opened || !backend.audioOffsetAuto)
                                    ? win.accentTint
                                    : (syncBtn.hovered ? Qt.alpha(theme.foreground, 0.07) : "transparent")
                                border.width: (syncPopover.opened || !backend.audioOffsetAuto) ? 1 : 0
                                border.color: win.accentBorder
                            }
                            contentItem: Label {
                                id: syncBtnLabel
                                text: qsTr("Sync")
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: (syncPopover.opened || !backend.audioOffsetAuto) ? theme.accent : win.mutedColor
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Button {
                            id: transposeBtn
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
                            implicitWidth: transposeLabel.implicitWidth + 20
                            implicitHeight: 32
                            ToolTip.visible: hovered
                            ToolTip.text: backend.activeTrackTuningLabel.length > 0
                                ? qsTr("Transpose · %1").arg(backend.activeTrackTuningLabel)
                                : qsTr("Transpose playback pitch")
                            onClicked: transposePopover.opened ? transposePopover.close() : transposePopover.open()
                            background: Rectangle {
                                radius: 16
                                color: (transposePopover.opened || backend.transposeSemitones !== 0)
                                    ? win.accentTint
                                    : (transposeBtn.hovered ? Qt.alpha(theme.foreground, 0.07) : "transparent")
                                border.width: (transposePopover.opened || backend.transposeSemitones !== 0) ? 1 : 0
                                border.color: win.accentBorder
                            }
                            contentItem: Label {
                                id: transposeLabel
                                text: (backend.transposeSemitones > 0
                                    ? "+" + backend.transposeSemitones
                                    : (backend.transposeSemitones === 0 ? "±0" : String(backend.transposeSemitones))) + " st"
                                font.pixelSize: 12
                                font.family: "monospace"
                                font.bold: backend.transposeSemitones !== 0
                                color: backend.transposeSemitones !== 0 ? theme.accent : win.mutedColor
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }

                        Rectangle {
                            visible: root.width >= 960
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 22
                            color: win.hairlineColor
                        }

                        Label {
                            visible: root.width >= 960
                            text: "%1:%2".arg(backend.playheadMeasure + 1).arg(backend.playheadBeat + 1)
                            font.pixelSize: 11
                            font.family: "monospace"
                            color: win.mutedColor
                            rightPadding: 4
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: measureMenuPopup
        parent: barsMenuBtn
        x: Math.round((barsMenuBtn.width - width) / 2)
        y: barsMenuBtn.height + 10
        width: 176
        padding: 6
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            radius: win.cardRadius
            color: win.dockColor
            border.width: 1
            border.color: win.borderColor
        }

        contentItem: ColumnLayout {
            spacing: 2

            Repeater {
                model: [
                    { label: qsTr("Insert Bar Before"), key: "before", enabled: true },
                    { label: qsTr("Insert Bar After"), key: "after", enabled: true },
                    { label: qsTr("Copy Bar"), key: "copy", enabled: true },
                    { label: qsTr("Paste Bar"), key: "paste", enabled: backend.hasMeasureClipboard },
                    { label: qsTr("Delete Bar"), key: "delete", enabled: backend.currentMeasureCount > 1 }
                ]

                delegate: Button {
                    id: mItem
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 30
                    enabled: modelData.enabled
                    opacity: enabled ? 1.0 : 0.4
                    focusPolicy: Qt.NoFocus
                    onClicked: {
                        measureMenuPopup.close()
                        if (modelData.key === "before")
                            backend.insertMeasureBefore()
                        else if (modelData.key === "after")
                            backend.insertMeasureAfter()
                        else if (modelData.key === "copy")
                            backend.copyMeasure()
                        else if (modelData.key === "paste")
                            backend.pasteMeasure()
                        else if (modelData.key === "delete")
                            backend.deleteMeasure()
                    }
                    background: Rectangle {
                        radius: Math.max(6, win.controlRadius)
                        color: mItem.hovered && mItem.enabled
                            ? (mItem.modelData.key === "delete" ? Qt.alpha(theme.colors.red, 0.14) : Qt.alpha(theme.foreground, 0.07))
                            : "transparent"
                    }
                    contentItem: Label {
                        text: mItem.modelData.label
                        font.pixelSize: 12
                        color: mItem.modelData.key === "delete" ? theme.colors.red : theme.foreground
                        leftPadding: 10
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }
    }

    Popup {
        id: speedPopover
        parent: speedBtn
        x: Math.round((speedBtn.width - width) / 2)
        y: -implicitHeight - 16
        width: 288
        padding: 16
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            radius: win.cardRadius
            color: win.dockColor
            border.width: 1
            border.color: win.borderColor
        }

        contentItem: ColumnLayout {
            spacing: 12

            RowLayout {
                Layout.fillWidth: true

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Playback Speed")
                    font.pixelSize: 13
                    font.bold: true
                    color: theme.foreground
                }

                Label {
                    text: backend.speedPercent + "%"
                    font.pixelSize: 13
                    font.family: "monospace"
                    font.bold: true
                    color: theme.accent
                }
            }

            Slider {
                Layout.fillWidth: true
                from: 25
                to: 200
                stepSize: 5
                value: backend.speedPercent
                focusPolicy: Qt.NoFocus
                onMoved: backend.setSpeedPercent(Math.round(value))
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                PresetPill {
                    Layout.fillWidth: true
                    text: "50%"
                    active: backend.speedPercent === 50
                    onClicked: backend.setSpeedPercent(50)
                }

                PresetPill {
                    Layout.fillWidth: true
                    text: "75%"
                    active: backend.speedPercent === 75
                    onClicked: backend.setSpeedPercent(75)
                }

                PresetPill {
                    Layout.fillWidth: true
                    text: "100%"
                    active: backend.speedPercent === 100
                    onClicked: backend.setSpeedPercent(100)
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: win.hairlineColor
            }

            RowLayout {
                Layout.fillWidth: true

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Gradual Speedup")
                    font.pixelSize: 13
                    font.bold: true
                    color: theme.foreground
                }

                Switch {
                    checked: backend.gradualSpeedupEnabled
                    focusPolicy: Qt.NoFocus
                    onToggled: backend.setGradualSpeedupEnabled(checked)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Start %")
                    font.pixelSize: 12
                    color: win.mutedColor
                }
                SpinBox {
                    from: 25
                    to: 200
                    stepSize: 5
                    value: backend.gradualStartPercent
                    onValueModified: backend.setGradualStartPercent(value)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: qsTr("+Step % per loop")
                    font.pixelSize: 12
                    color: win.mutedColor
                }
                SpinBox {
                    from: 1
                    to: 50
                    stepSize: 1
                    value: backend.gradualStepPercent
                    onValueModified: backend.setGradualStepPercent(value)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Target %")
                    font.pixelSize: 12
                    color: win.mutedColor
                }
                SpinBox {
                    from: 25
                    to: 200
                    stepSize: 5
                    value: backend.gradualTargetPercent
                    onValueModified: backend.setGradualTargetPercent(value)
                }
            }
        }
    }

    Popup {
        id: transposePopover
        parent: transposeBtn
        x: Math.round((transposeBtn.width - width) / 2)
        y: -implicitHeight - 16
        width: 268
        padding: 16
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            radius: win.cardRadius
            color: win.dockColor
            border.width: 1
            border.color: win.borderColor
        }

        contentItem: ColumnLayout {
            spacing: 12

            RowLayout {
                Layout.fillWidth: true

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Transpose")
                    font.pixelSize: 13
                    font.bold: true
                    color: theme.foreground
                }

                Button {
                    id: resetTransposeBtn
                    text: qsTr("Reset")
                    enabled: backend.transposeSemitones !== 0
                    opacity: enabled ? 1.0 : 0.4
                    focusPolicy: Qt.NoFocus
                    implicitWidth: 50
                    implicitHeight: 24
                    padding: 0
                    leftPadding: 0
                    rightPadding: 0
                    topPadding: 0
                    bottomPadding: 0
                    topInset: 0
                    bottomInset: 0
                    leftInset: 0
                    rightInset: 0
                    onClicked: backend.setTransposeSemitones(0)
                    background: Rectangle {
                        implicitWidth: 50
                        implicitHeight: 24
                        radius: 12
                        color: resetTransposeBtn.hovered && resetTransposeBtn.enabled ? win.cardHoverColor : win.cardColor
                        border.width: 1
                        border.color: win.borderColor
                    }
                    contentItem: Label {
                        text: qsTr("Reset")
                        font.pixelSize: 11
                        color: theme.foreground
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ToolButton {
                    id: transposeDownBtn
                    implicitWidth: 34
                    implicitHeight: 34
                    padding: 0
                    topInset: 0
                    bottomInset: 0
                    leftInset: 0
                    rightInset: 0
                    enabled: backend.transposeSemitones > -12
                    opacity: enabled ? 1.0 : 0.35
                    focusPolicy: Qt.NoFocus
                    onClicked: backend.setTransposeSemitones(backend.transposeSemitones - 1)
                    background: Rectangle {
                        radius: 17
                        color: transposeDownBtn.hovered && transposeDownBtn.enabled ? win.cardHoverColor : win.cardColor
                        border.width: 1
                        border.color: win.borderColor
                    }
                    contentItem: UiIcon {
                        name: "minus"
                        size: 14
                        color: theme.foreground
                    }
                }

                Label {
                    Layout.fillWidth: true
                    text: (backend.transposeSemitones > 0
                        ? "+" + backend.transposeSemitones
                        : String(backend.transposeSemitones)) + " st"
                    font.pixelSize: 16
                    font.family: "monospace"
                    font.bold: true
                    color: backend.transposeSemitones !== 0 ? theme.accent : theme.foreground
                    horizontalAlignment: Text.AlignHCenter
                }

                ToolButton {
                    id: transposeUpBtn
                    implicitWidth: 34
                    implicitHeight: 34
                    padding: 0
                    topInset: 0
                    bottomInset: 0
                    leftInset: 0
                    rightInset: 0
                    enabled: backend.transposeSemitones < 12
                    opacity: enabled ? 1.0 : 0.35
                    focusPolicy: Qt.NoFocus
                    onClicked: backend.setTransposeSemitones(backend.transposeSemitones + 1)
                    background: Rectangle {
                        radius: 17
                        color: transposeUpBtn.hovered && transposeUpBtn.enabled ? win.cardHoverColor : win.cardColor
                        border.width: 1
                        border.color: win.borderColor
                    }
                    contentItem: UiIcon {
                        name: "plus"
                        size: 14
                        color: theme.foreground
                    }
                }
            }

            Rectangle {
                visible: backend.activeTrackTuningLabel.length > 0
                Layout.fillWidth: true
                implicitHeight: tuningInfoLabel.implicitHeight + 14
                radius: win.controlRadius
                color: win.cardColor
                border.width: 1
                border.color: win.hairlineColor

                Label {
                    id: tuningInfoLabel
                    anchors.fill: parent
                    anchors.margins: 7
                    text: backend.activeTrackTuningLabel
                    font.pixelSize: 11
                    font.family: "monospace"
                    color: theme.foreground
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Original audio requires 0 st; MIDI is used when transposed.")
                font.pixelSize: 11
                color: win.mutedColor
                wrapMode: Text.WordWrap
            }
        }
    }

    Popup {
        id: syncPopover
        parent: syncBtn
        x: Math.round((syncBtn.width - width) / 2)
        y: -implicitHeight - 16
        width: 304
        padding: 16
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        onOpened: {
            syncInput.text = String(backend.audioOffsetMs)
        }

        function applyManualOffset() {
            const parsed = parseInt(syncInput.text, 10)
            if (!isNaN(parsed)) {
                backend.setAudioOffsetMs(parsed)
                syncInput.text = String(backend.audioOffsetMs)
            }
        }

        readonly property bool canApplyManual: {
            const parsed = parseInt(syncInput.text, 10)
            return !isNaN(parsed) && (backend.audioOffsetAuto || parsed !== backend.audioOffsetMs)
        }

        Connections {
            target: backend
            function onAudioOffsetChanged() {
                if (!syncInput.activeFocus)
                    syncInput.text = String(backend.audioOffsetMs)
            }
        }

        background: Rectangle {
            radius: win.cardRadius
            color: win.dockColor
            border.width: 1
            border.color: win.borderColor
        }

        contentItem: ColumnLayout {
            spacing: 12

            RowLayout {
                Layout.fillWidth: true

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Audio Sync")
                    font.pixelSize: 13
                    font.bold: true
                    color: theme.foreground
                }

                Label {
                    text: (backend.audioOffsetAuto ? qsTr("Auto ") : qsTr("Manual "))
                        + (backend.audioOffsetMs >= 0 ? "+" : "")
                        + backend.audioOffsetMs + " ms"
                    font.pixelSize: 12
                    font.family: "monospace"
                    font.bold: true
                    color: backend.audioOffsetAuto ? win.mutedColor : theme.accent
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                PresetPill {
                    text: "-100ms"
                    implicitWidth: 66
                    onClicked: backend.nudgeAudioOffset(-100)
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 30
                    radius: 15
                    color: win.cardColor
                    border.width: 1
                    border.color: syncInput.activeFocus ? theme.accent : win.borderColor

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 4

                        TextInput {
                            id: syncInput
                            Layout.fillWidth: true
                            color: theme.foreground
                            font.pixelSize: 12
                            font.family: "monospace"
                            font.bold: true
                            horizontalAlignment: TextInput.AlignHCenter
                            verticalAlignment: TextInput.AlignVCenter
                            selectByMouse: true
                            clip: true
                            text: String(backend.audioOffsetMs)
                            validator: IntValidator {
                                bottom: -15000
                                top: 15000
                            }
                            onAccepted: syncPopover.applyManualOffset()
                        }

                        Label {
                            text: "ms"
                            font.pixelSize: 11
                            font.family: "monospace"
                            color: win.mutedColor
                        }
                    }
                }

                PresetPill {
                    text: "+100ms"
                    implicitWidth: 66
                    onClicked: backend.nudgeAudioOffset(100)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Shift audio to match tab & metronome")
                    font.pixelSize: 11
                    color: win.mutedColor
                    wrapMode: Text.WordWrap
                }

                PresetPill {
                    text: qsTr("Apply")
                    active: syncPopover.canApplyManual
                    enabled: syncPopover.canApplyManual
                    opacity: enabled ? 1.0 : 0.45
                    onClicked: syncPopover.applyManualOffset()
                }

                PresetPill {
                    text: qsTr("Auto")
                    active: backend.audioOffsetAuto
                    onClicked: backend.resetAudioOffsetAuto()
                }
            }
        }
    }
}
