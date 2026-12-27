import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omariff 1.0

Item {
    id: root

    signal homeRequested()
    signal propertiesRequested()

    readonly property color surfaceColor: theme.light
        ? Qt.darker(theme.background, 1.04)
        : Qt.lighter(theme.background, 1.25)
    readonly property color surfaceHoverColor: theme.light
        ? Qt.darker(theme.background, 1.08)
        : Qt.lighter(theme.background, 1.45)
    readonly property color borderColor: Qt.alpha(theme.foreground, theme.light ? 0.12 : 0.14)
    readonly property color mutedColor: Qt.alpha(theme.foreground, 0.62)

    component TogglePill: Button {
        id: toggleBtn

        property bool active: false
        property string tooltipText: ""

        focusPolicy: Qt.NoFocus
        Material.roundedScale: theme.radius
        implicitHeight: 32
        ToolTip.visible: hovered && tooltipText.length > 0
        ToolTip.text: tooltipText

        background: Rectangle {
            implicitWidth: Math.max(36, toggleLabel.implicitWidth + 20)
            implicitHeight: 32
            radius: theme.radius
            color: toggleBtn.active
                ? theme.accent
                : (toggleBtn.hovered ? root.surfaceHoverColor : root.surfaceColor)
            border.width: toggleBtn.active ? 0 : 1
            border.color: root.borderColor
        }
        contentItem: Label {
            id: toggleLabel
            text: toggleBtn.text
            font.pixelSize: 12
            font.bold: toggleBtn.active
            color: toggleBtn.active ? theme.accentForeground : theme.foreground
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component EditPill: Button {
        id: editBtn

        property bool active: false
        property string tooltipText: ""

        focusPolicy: Qt.NoFocus
        Material.roundedScale: theme.radius
        padding: 0
        leftPadding: 0
        rightPadding: 0
        topPadding: 0
        bottomPadding: 0
        implicitWidth: Math.max(28, editLabel.implicitWidth + 14)
        implicitHeight: 28
        Layout.preferredWidth: implicitWidth
        Layout.preferredHeight: implicitHeight
        opacity: enabled ? 1.0 : 0.45
        ToolTip.visible: hovered && tooltipText.length > 0
        ToolTip.text: tooltipText

        background: Rectangle {
            radius: theme.radius
            color: editBtn.active
                ? theme.accent
                : (editBtn.hovered && editBtn.enabled ? root.surfaceHoverColor : theme.background)
            border.width: editBtn.active ? 0 : 1
            border.color: root.borderColor
        }
        contentItem: Label {
            id: editLabel
            text: editBtn.text
            font.pixelSize: 11
            font.bold: editBtn.active
            color: editBtn.active ? theme.accentForeground : theme.foreground
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 54
            color: root.surfaceColor
            visible: backend.hasCurrentTab

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 8

                TogglePill {
                    text: qsTr("← Home")
                    tooltipText: qsTr("Back to Home (Esc)")
                    onClicked: root.homeRequested()
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 120
                    spacing: 1

                    Label {
                        Layout.fillWidth: true
                        text: backend.isDirty
                            ? backend.currentTabTitle + " •"
                            : backend.currentTabTitle
                        font.pixelSize: 14
                        font.bold: true
                        color: theme.foreground
                        elide: Text.ElideRight
                    }

                    Label {
                        Layout.fillWidth: true
                        text: backend.currentTabArtist.length > 0
                            ? backend.currentTabArtist
                            : qsTr("Unknown Artist")
                        font.pixelSize: 11
                        color: root.mutedColor
                        elide: Text.ElideRight
                    }
                }

                ComboBox {
                    id: trackSelector
                    Layout.preferredWidth: 190
                    Layout.maximumWidth: 240
                    implicitHeight: 34
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    model: backend.currentTracks
                    textRole: "name"
                    currentIndex: backend.activeTrackIndex
                    onActivated: index => backend.setActiveTrackIndex(index)
                    background: Rectangle {
                        radius: theme.radius
                        color: trackSelector.hovered ? root.surfaceHoverColor : theme.background
                        border.width: 1
                        border.color: root.borderColor
                    }
                    contentItem: Label {
                        leftPadding: 10
                        rightPadding: trackSelector.indicator.width + 8
                        text: trackSelector.displayText
                        font.pixelSize: 12
                        color: theme.foreground
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                }

                TogglePill {
                    text: qsTr("Mixer")
                    active: backend.mixerOpen
                    tooltipText: qsTr("Track Mixer")
                    onClicked: backend.setMixerOpen(!backend.mixerOpen)
                }

                TogglePill {
                    text: backend.currentTabIsFavorite ? "★" : "☆"
                    active: backend.currentTabIsFavorite
                    tooltipText: backend.currentTabIsFavorite ? qsTr("Remove from Favorites") : qsTr("Add to Favorites")
                    onClicked: backend.toggleFavorite()
                }

                TogglePill {
                    text: qsTr("Edit")
                    active: backend.editMode
                    tooltipText: qsTr("Toggle Edit Mode (E)")
                    onClicked: backend.setEditMode(!backend.editMode)
                }

                TogglePill {
                    text: qsTr("Tuner")
                    active: backend.tunerOpen
                    tooltipText: qsTr("Toggle Microphone Tuner (T)")
                    onClicked: backend.setTunerOpen(!backend.tunerOpen)
                }

                Button {
                    id: saveButton
                    text: backend.isDirty ? qsTr("Save *") : qsTr("Save")
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    implicitHeight: 32
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Save to My Tabs (Ctrl+S)")
                    onClicked: backend.saveCurrentTab()
                    background: Rectangle {
                        implicitWidth: Math.max(64, saveLabel.implicitWidth + 22)
                        implicitHeight: 32
                        radius: theme.radius
                        color: backend.isDirty
                            ? (saveButton.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent)
                            : (saveButton.hovered ? root.surfaceHoverColor : theme.background)
                        border.width: backend.isDirty ? 0 : 1
                        border.color: root.borderColor
                    }
                    contentItem: Label {
                        id: saveLabel
                        text: saveButton.text
                        font.pixelSize: 12
                        font.bold: backend.isDirty
                        color: backend.isDirty ? theme.accentForeground : theme.foreground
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
                color: root.borderColor
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? editToolbarCol.implicitHeight + 12 : 0
            visible: backend.hasCurrentTab && backend.editMode
            color: root.surfaceColor

            ColumnLayout {
                id: editToolbarCol
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                anchors.topMargin: 6
                anchors.bottomMargin: 6
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 5

                    EditPill {
                        text: qsTr("Undo")
                        enabled: backend.canUndo
                        tooltipText: qsTr("Undo (Ctrl+Z)")
                        onClicked: backend.undo()
                    }

                    EditPill {
                        text: qsTr("Redo")
                        enabled: backend.canRedo
                        tooltipText: qsTr("Redo (Ctrl+Shift+Z)")
                        onClicked: backend.redo()
                    }

                    Rectangle {
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: 20
                        color: root.borderColor
                    }

                    Repeater {
                        model: [
                            { label: "W", dur: 1, tip: qsTr("Whole note (Alt+1)") },
                            { label: "H", dur: 2, tip: qsTr("Half note (Alt+2)") },
                            { label: "Q", dur: 4, tip: qsTr("Quarter note (Alt+3)") },
                            { label: "8", dur: 8, tip: qsTr("8th note (Alt+4)") },
                            { label: "16", dur: 16, tip: qsTr("16th note (Alt+5)") },
                            { label: "32", dur: 32, tip: qsTr("32nd note (Alt+6)") }
                        ]

                        EditPill {
                            required property var modelData
                            text: modelData.label
                            active: backend.currentBeatDuration === modelData.dur
                            tooltipText: modelData.tip
                            onClicked: backend.setBeatDuration(modelData.dur)
                        }
                    }

                    EditPill {
                        text: "."
                        active: backend.currentBeatDotted
                        tooltipText: qsTr("Dotted (.)")
                        onClicked: backend.toggleDotted()
                    }

                    EditPill {
                        text: "3"
                        active: backend.currentBeatTriplet
                        tooltipText: qsTr("Triplet (T)")
                        onClicked: backend.toggleTriplet()
                    }

                    Rectangle {
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: 20
                        color: root.borderColor
                    }

                    EditPill {
                        visible: backend.activeTrackIsDrums
                        text: qsTr("Hit")
                        tooltipText: qsTr("Cycle drum hit (Click / Enter / X)")
                        onClicked: backend.toggleDrumHit()
                    }

                    EditPill {
                        visible: !backend.activeTrackIsDrums
                        text: "PM"
                        active: backend.currentBeatPalmMute
                        tooltipText: qsTr("Palm Mute (P)")
                        onClicked: backend.togglePalmMute()
                    }

                    EditPill {
                        visible: !backend.activeTrackIsDrums
                        text: "H/P"
                        active: backend.currentNoteHammerOn
                        tooltipText: qsTr("Hammer-on / Pull-off (H)")
                        onClicked: backend.toggleHammerOn()
                    }

                    EditPill {
                        visible: !backend.activeTrackIsDrums
                        text: "/"
                        active: backend.currentNoteSlide
                        tooltipText: qsTr("Slide (S)")
                        onClicked: backend.toggleSlide()
                    }

                    EditPill {
                        visible: !backend.activeTrackIsDrums
                        text: "b"
                        active: backend.currentNoteBend
                        tooltipText: qsTr("Bend (B)")
                        onClicked: backend.toggleBend()
                    }

                    EditPill {
                        visible: !backend.activeTrackIsDrums
                        text: "~"
                        active: backend.currentNoteVibrato
                        tooltipText: qsTr("Vibrato (V)")
                        onClicked: backend.toggleVibrato()
                    }

                    EditPill {
                        visible: !backend.activeTrackIsDrums
                        text: "Tie"
                        active: backend.currentNoteTie
                        tooltipText: qsTr("Tie (L)")
                        onClicked: backend.toggleTie()
                    }

                    EditPill {
                        visible: !backend.activeTrackIsDrums
                        text: "(n)"
                        active: backend.currentNoteGhost
                        tooltipText: qsTr("Ghost Note (G)")
                        onClicked: backend.toggleGhost()
                    }

                    Item { Layout.fillWidth: true }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 5

                    EditPill {
                        text: qsTr("+ Bar Before")
                        tooltipText: qsTr("Insert empty measure before current bar")
                        onClicked: backend.insertMeasureBefore()
                    }

                    EditPill {
                        text: qsTr("+ Bar After")
                        tooltipText: qsTr("Insert empty measure after current bar")
                        onClicked: backend.insertMeasureAfter()
                    }

                    EditPill {
                        text: qsTr("Delete Bar")
                        enabled: backend.currentMeasureCount > 1
                        tooltipText: qsTr("Delete current measure")
                        onClicked: backend.deleteMeasure()
                    }

                    EditPill {
                        text: qsTr("Copy Bar")
                        tooltipText: qsTr("Copy current measure")
                        onClicked: backend.copyMeasure()
                    }

                    EditPill {
                        text: qsTr("Paste Bar")
                        enabled: backend.hasMeasureClipboard
                        tooltipText: qsTr("Replace current measure with copied measure")
                        onClicked: backend.pasteMeasure()
                    }

                    EditPill {
                        text: qsTr("Properties")
                        tooltipText: qsTr("Edit song, measure, track properties & add/remove tracks")
                        onClicked: root.propertiesRequested()
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        text: qsTr("Bar %1 · Beat %2 · %3 %4")
                            .arg(backend.cursorMeasure + 1)
                            .arg(backend.cursorBeat + 1)
                            .arg(backend.activeTrackIsDrums ? qsTr("Lane") : qsTr("Str"))
                            .arg(backend.cursorString + 1)
                        font.pixelSize: 11
                        font.family: "monospace"
                        color: root.mutedColor
                    }
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: root.borderColor
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 32 : 0
            visible: backend.hasCurrentTab && (backend.loopStartMeasure >= 0 || backend.editMode || backend.audioLoading || backend.audioStatus.length > 0 || backend.originalAudioLocked)
            color: Qt.alpha(theme.accent, theme.light ? 0.08 : 0.12)

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 16
                spacing: 12

                Label {
                    visible: backend.editMode
                    text: qsTr("Edit Mode active")
                    font.pixelSize: 12
                    font.bold: true
                    color: theme.accent
                }

                Label {
                    visible: backend.loopStartMeasure >= 0
                    text: backend.loopEnabled
                        ? qsTr("Looping bars %1–%2").arg(backend.loopStartMeasure + 1).arg(backend.loopEndMeasure + 1)
                        : qsTr("Loop range: bars %1–%2 (paused)").arg(backend.loopStartMeasure + 1).arg(backend.loopEndMeasure + 1)
                    font.pixelSize: 12
                    color: theme.foreground
                }

                ToolButton {
                    visible: backend.loopStartMeasure >= 0
                    implicitHeight: 24
                    focusPolicy: Qt.NoFocus
                    onClicked: backend.clearLoopRange()
                    contentItem: Label {
                        text: qsTr("Clear loop")
                        font.pixelSize: 11
                        color: theme.accent
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Label {
                    visible: backend.audioStatus.length > 0
                    text: backend.audioStatus
                    font.pixelSize: 12
                    font.bold: backend.audioLoading
                    color: backend.audioLoading ? theme.accent : root.mutedColor
                }

                ToolButton {
                    visible: backend.audioLoading
                    implicitHeight: 24
                    focusPolicy: Qt.NoFocus
                    onClicked: backend.cancelAudioDownload()
                    contentItem: Label {
                        text: qsTr("Cancel")
                        font.pixelSize: 11
                        color: theme.accent
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Label {
                    visible: backend.originalAudioLocked && !backend.audioLoading
                    text: qsTr("Original audio disabled while transposed — using MIDI")
                    font.pixelSize: 12
                    color: root.mutedColor
                }

                Item { Layout.fillWidth: true }

                Label {
                    text: backend.editMode
                        ? (backend.activeTrackIsDrums
                            ? qsTr("Arrows/Tab move · Click/Enter/X hit · 1–6 dur · Del rest")
                            : qsTr("Arrows/Tab move · 0–9 fret · Alt+1–6 dur · Del rest"))
                        : qsTr("Click any beat to seek · Drag across measures to loop")
                    font.pixelSize: 11
                    color: root.mutedColor
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: root.borderColor
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                visible: !backend.hasCurrentTab
                spacing: 14

                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("No tab open")
                    font.pixelSize: 22
                    font.bold: true
                    color: theme.foreground
                }

                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Choose a tab from Home or press Ctrl+K to jump into any song.")
                    font.pixelSize: 13
                    color: root.mutedColor
                }

                Button {
                    id: emptyBackBtn
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Back to Home")
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    onClicked: root.homeRequested()
                    background: Rectangle {
                        implicitWidth: 126
                        implicitHeight: 38
                        radius: theme.radius
                        color: emptyBackBtn.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                    }
                    contentItem: Label {
                        text: emptyBackBtn.text
                        font.pixelSize: 13
                        font.bold: true
                        color: theme.accentForeground
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            Flickable {
                id: tabFlick
                anchors.fill: parent
                visible: backend.hasCurrentTab
                clip: true
                contentWidth: width
                contentHeight: Math.max(height, tabCanvas.contentHeight)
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
                    height: Math.max(tabFlick.height, contentHeight)
                    tabBackend: backend
                    backgroundColor: theme.background
                    foregroundColor: theme.foreground
                    accentColor: theme.accent
                    accentForegroundColor: theme.accentForeground
                    mutedColor: root.mutedColor
                    borderColor: root.borderColor
                    lightTheme: theme.light
                    viewportY: tabFlick.contentY
                    viewportHeight: tabFlick.height

                    onPlayheadRowChanged: (rowTop, rowBottom) => {
                        const margin = 36
                        if (rowTop < tabFlick.contentY + margin || rowBottom > tabFlick.contentY + tabFlick.height - margin) {
                            const maxY = Math.max(0, tabFlick.contentHeight - tabFlick.height)
                            const targetY = Math.max(0, Math.min(maxY, rowTop - margin))
                            autoScrollAnim.stop()
                            autoScrollAnim.to = targetY
                            autoScrollAnim.start()
                        }
                    }
                }
            }

            TrackMixerDrawer {
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                z: 10
                visible: backend.hasCurrentTab && backend.mixerOpen
            }

            TunerDrawer {
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                z: 11
                visible: backend.hasCurrentTab && backend.tunerOpen
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 88
            color: root.surfaceColor
            visible: backend.hasCurrentTab

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: root.borderColor
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                anchors.topMargin: 8
                anchors.bottomMargin: 8
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Button {
                        id: playPauseBtn
                        text: backend.playing
                            ? qsTr("⏸ Pause")
                            : (backend.audioLoading && backend.audioSource === "original" ? qsTr("Cancel") : qsTr("▶ Play"))
                        focusPolicy: Qt.NoFocus
                        Material.roundedScale: theme.radius
                        implicitHeight: 34
                        ToolTip.visible: hovered
                        ToolTip.text: backend.audioLoading && backend.audioSource === "original"
                            ? qsTr("Cancel audio download")
                            : qsTr("Play / Pause (Space)")
                        onClicked: backend.togglePlay()
                        background: Rectangle {
                            implicitWidth: 92
                            implicitHeight: 34
                            radius: theme.radius
                            color: playPauseBtn.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                        }
                        contentItem: Label {
                            text: playPauseBtn.text
                            font.pixelSize: 13
                            font.bold: true
                            color: theme.accentForeground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    TogglePill {
                        text: qsTr("■ Stop")
                        tooltipText: qsTr("Stop and return to start")
                        onClicked: backend.stopPlayback()
                    }

                    Rectangle {
                        implicitHeight: 32
                        implicitWidth: sourceRow.implicitWidth + 4
                        radius: theme.radius
                        color: theme.background
                        border.width: 1
                        border.color: root.borderColor

                        RowLayout {
                            id: sourceRow
                            anchors.centerIn: parent
                            spacing: 2

                            Item {
                                implicitWidth: origSourceBtn.implicitWidth
                                implicitHeight: 28

                                Button {
                                    id: origSourceBtn
                                    anchors.fill: parent
                                    text: backend.audioLoading ? qsTr("Loading…") : qsTr("Original")
                                    enabled: !backend.originalAudioLocked
                                    focusPolicy: Qt.NoFocus
                                    implicitWidth: Math.max(68, origSourceLabel.implicitWidth + 16)
                                    implicitHeight: 28
                                    onClicked: backend.setAudioSource("original")
                                    background: Rectangle {
                                        radius: Math.max(0, theme.radius - 2)
                                        color: backend.audioSource === "original"
                                            ? theme.accent
                                            : (origSourceBtn.hovered ? root.surfaceHoverColor : "transparent")
                                    }
                                    contentItem: Label {
                                        id: origSourceLabel
                                        text: origSourceBtn.text
                                        font.pixelSize: 12
                                        font.bold: backend.audioSource === "original"
                                        color: !origSourceBtn.enabled
                                            ? Qt.alpha(theme.foreground, 0.35)
                                            : (backend.audioSource === "original" ? theme.accentForeground : theme.foreground)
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
                                implicitHeight: 28
                                onClicked: backend.setAudioSource("midi")
                                background: Rectangle {
                                    implicitWidth: 56
                                    implicitHeight: 28
                                    radius: Math.max(0, theme.radius - 2)
                                    color: backend.audioSource === "midi"
                                        ? theme.accent
                                        : (midiSourceBtn.hovered ? root.surfaceHoverColor : "transparent")
                                }
                                contentItem: Label {
                                    text: midiSourceBtn.text
                                    font.pixelSize: 12
                                    font.bold: backend.audioSource === "midi"
                                    color: backend.audioSource === "midi" ? theme.accentForeground : theme.foreground
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }
                    }

                    TogglePill {
                        text: qsTr("Metronome")
                        active: backend.metronomeEnabled
                        tooltipText: qsTr("Toggle Metronome (M)")
                        onClicked: backend.setMetronomeEnabled(!backend.metronomeEnabled)
                    }

                    ComboBox {
                        id: countInBox
                        Layout.preferredWidth: 148
                        implicitHeight: 32
                        leftPadding: 10
                        rightPadding: 28
                        focusPolicy: Qt.NoFocus
                        Material.roundedScale: theme.radius
                        model: [qsTr("Count-in: Off"), qsTr("Count-in: 1 bar"), qsTr("Count-in: 2 bars")]
                        currentIndex: backend.countInBars
                        onActivated: index => backend.setCountInBars(index)
                        background: Rectangle {
                            radius: theme.radius
                            color: countInBox.hovered ? root.surfaceHoverColor : theme.background
                            border.width: 1
                            border.color: root.borderColor
                        }
                        contentItem: Label {
                            text: countInBox.displayText
                            font.pixelSize: 12
                            color: theme.foreground
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                        }
                    }

                    TogglePill {
                        text: qsTr("Loop")
                        active: backend.loopEnabled
                        tooltipText: qsTr("Toggle Loop (L)")
                        onClicked: backend.setLoopEnabled(!backend.loopEnabled)
                    }

                    Item { Layout.fillWidth: true }

                    Rectangle {
                        visible: backend.countInActive
                        implicitHeight: 24
                        implicitWidth: countInBadgeLabel.implicitWidth + 16
                        radius: theme.radius
                        color: theme.accent

                        Label {
                            id: countInBadgeLabel
                            anchors.centerIn: parent
                            text: qsTr("Count-in %1/%2").arg(backend.countInBeat).arg(backend.countInTotalBeats)
                            font.pixelSize: 11
                            font.bold: true
                            color: theme.accentForeground
                        }
                    }

                    Label {
                        text: qsTr("Bar %1 · Beat %2").arg(backend.playheadMeasure + 1).arg(backend.playheadBeat + 1)
                        font.pixelSize: 12
                        font.family: "monospace"
                        color: root.mutedColor
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        text: qsTr("Speed %1%").arg(backend.speedPercent)
                        font.pixelSize: 12
                        font.bold: true
                        font.family: "monospace"
                        color: theme.foreground
                        Layout.preferredWidth: 84
                    }

                    Slider {
                        id: speedSlider
                        Layout.preferredWidth: 140
                        Layout.maximumWidth: 180
                        from: 25
                        to: 200
                        stepSize: 5
                        value: backend.speedPercent
                        focusPolicy: Qt.NoFocus
                        onMoved: backend.setSpeedPercent(Math.round(value))
                    }

                    TogglePill {
                        text: "50%"
                        active: backend.speedPercent === 50
                        implicitHeight: 28
                        onClicked: backend.setSpeedPercent(50)
                    }

                    TogglePill {
                        text: "75%"
                        active: backend.speedPercent === 75
                        implicitHeight: 28
                        onClicked: backend.setSpeedPercent(75)
                    }

                    TogglePill {
                        text: "100%"
                        active: backend.speedPercent === 100
                        implicitHeight: 28
                        onClicked: backend.setSpeedPercent(100)
                    }

                    TogglePill {
                        id: gradualBtn
                        text: backend.gradualSpeedupEnabled
                            ? qsTr("Speedup %1→%2% (+%3%)").arg(backend.gradualStartPercent).arg(backend.gradualTargetPercent).arg(backend.gradualStepPercent)
                            : qsTr("Gradual Speedup")
                        active: backend.gradualSpeedupEnabled
                        implicitHeight: 28
                        tooltipText: qsTr("Configure automatic loop speedup")
                        onClicked: gradualPopover.open()
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        text: qsTr("Transpose")
                        font.pixelSize: 12
                        color: root.mutedColor
                    }

                    TogglePill {
                        text: "−"
                        implicitHeight: 28
                        enabled: backend.transposeSemitones > -12
                        onClicked: backend.setTransposeSemitones(backend.transposeSemitones - 1)
                    }

                    Label {
                        text: backend.transposeSemitones > 0
                            ? "+" + backend.transposeSemitones
                            : String(backend.transposeSemitones)
                        font.pixelSize: 12
                        font.bold: true
                        font.family: "monospace"
                        color: backend.transposeSemitones !== 0 ? theme.accent : theme.foreground
                        horizontalAlignment: Text.AlignHCenter
                        Layout.preferredWidth: 28
                    }

                    TogglePill {
                        text: "+"
                        implicitHeight: 28
                        enabled: backend.transposeSemitones < 12
                        onClicked: backend.setTransposeSemitones(backend.transposeSemitones + 1)
                    }

                    Label {
                        visible: backend.activeTrackTuningLabel.length > 0
                        text: backend.activeTrackTuningLabel
                        font.pixelSize: 12
                        color: root.mutedColor
                        elide: Text.ElideRight
                        Layout.maximumWidth: 220
                    }
                }
            }
        }
    }

    Popup {
        id: gradualPopover
        parent: gradualBtn
        x: 0
        y: -implicitHeight - 8
        width: 280
        padding: 14
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            radius: theme.radius
            color: theme.background
            border.width: 1
            border.color: root.borderColor
        }

        ColumnLayout {
            width: parent.width
            spacing: 10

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
                    color: root.mutedColor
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
                    color: root.mutedColor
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
                    color: root.mutedColor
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
}
