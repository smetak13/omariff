import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 48 : 560, 560)
    height: Math.min(parent ? parent.height - 48 : 620, 620)
    modal: true
    padding: 20

    readonly property color surfaceColor: win.cardColor
    readonly property color surfaceHoverColor: win.cardHoverColor
    readonly property color borderColor: win.borderColor
    readonly property color mutedColor: win.mutedColor

    readonly property var denValues: [1, 2, 4, 8, 16]
    readonly property var instrumentOptions: [
        { label: qsTr("Guitar — Distortion"), instrument: 30, isDrums: false, category: "Guitar" },
        { label: qsTr("Guitar — Overdrive"), instrument: 29, isDrums: false, category: "Guitar" },
        { label: qsTr("Guitar — Clean Electric"), instrument: 27, isDrums: false, category: "Guitar" },
        { label: qsTr("Guitar — Steel Acoustic"), instrument: 25, isDrums: false, category: "Guitar" },
        { label: qsTr("Guitar — Nylon Acoustic"), instrument: 24, isDrums: false, category: "Guitar" },
        { label: qsTr("Bass — Fingered"), instrument: 33, isDrums: false, category: "Bass" },
        { label: qsTr("Bass — Picked"), instrument: 34, isDrums: false, category: "Bass" },
        { label: qsTr("Bass — Slap"), instrument: 36, isDrums: false, category: "Bass" },
        { label: qsTr("Keys — Acoustic Piano"), instrument: 0, isDrums: false, category: "Keys" },
        { label: qsTr("Keys — Electric Piano"), instrument: 4, isDrums: false, category: "Keys" },
        { label: qsTr("Keys — Organ"), instrument: 16, isDrums: false, category: "Keys" },
        { label: qsTr("Keys — Synth Lead"), instrument: 80, isDrums: false, category: "Keys" },
        { label: qsTr("Drums — GM Kit"), instrument: 0, isDrums: true, category: "Drums" }
    ]

    readonly property var addTrackOptions: [
        { label: qsTr("Guitar"), instrument: 30, isDrums: false, tuning: [64, 59, 55, 50, 45, 40] },
        { label: qsTr("Bass"), instrument: 33, isDrums: false, tuning: [43, 38, 33, 28] },
        { label: qsTr("Drums"), instrument: 0, isDrums: true, tuning: [] },
        { label: qsTr("Keys"), instrument: 0, isDrums: false, tuning: [64, 59, 55, 50, 45, 40] }
    ]

    property var editableTuning: []
    property bool currentIsDrums: false

    function findInstrumentIndex(instrument, isDrums) {
        if (isDrums)
            return instrumentOptions.length - 1
        for (let i = 0; i < instrumentOptions.length; ++i) {
            if (!instrumentOptions[i].isDrums && instrumentOptions[i].instrument === instrument)
                return i
        }
        return 0
    }

    function refreshActiveTrackFields() {
        trackNameField.text = backend.activeTrackName
        currentIsDrums = backend.activeTrackIsDrums
        instrumentCombo.currentIndex = findInstrumentIndex(backend.activeTrackInstrument, currentIsDrums)
        const srcTuning = backend.activeTrackTuning || []
        const copy = []
        for (let i = 0; i < srcTuning.length; ++i)
            copy.push(srcTuning[i])
        if (!currentIsDrums && copy.length === 0)
            copy.push(64, 59, 55, 50, 45, 40)
        editableTuning = copy
        tuningPresetCombo.currentIndex = 0
    }

    function openForCurrent() {
        titleField.text = backend.currentTabTitle
        artistField.text = backend.currentTabArtist
        tempoSpin.value = backend.currentMeasureTempo
        timeNumSpin.value = backend.currentMeasureTimeSigNum
        const denIdx = denValues.indexOf(backend.currentMeasureTimeSigDen)
        timeDenCombo.currentIndex = denIdx >= 0 ? denIdx : 2
        refreshActiveTrackFields()
        open()
        titleField.forceActiveFocus()
    }

    function setStringNote(index, midiNote) {
        const clamped = Math.max(12, Math.min(108, midiNote))
        const copy = editableTuning.slice()
        copy[index] = clamped
        editableTuning = copy
    }

    function applyTuningPreset(idx) {
        const presets = backend.tuningPresets || []
        if (idx <= 0 || idx > presets.length)
            return
        const src = presets[idx - 1].tuning || []
        const copy = []
        for (let i = 0; i < src.length; ++i)
            copy.push(src[i])
        editableTuning = copy
    }

    function spinValue(spin) {
        if (spin && spin.contentItem && spin.contentItem.text !== undefined) {
            const parsed = parseInt(spin.contentItem.text, 10)
            if (!isNaN(parsed)) {
                const clamped = Math.max(spin.from, Math.min(spin.to, parsed))
                spin.value = clamped
                return clamped
            }
        }
        return spin ? spin.value : 0
    }

    function applyChanges() {
        const inst = instrumentOptions[instrumentCombo.currentIndex] || instrumentOptions[0]
        const den = denValues[timeDenCombo.currentIndex] || 4
        const tuningToSave = inst.isDrums ? [] : editableTuning.slice()
        backend.updateSongAndTrackProperties(
            titleField.text,
            artistField.text,
            spinValue(tempoSpin),
            spinValue(timeNumSpin),
            den,
            trackNameField.text,
            inst.instrument,
            tuningToSave,
            inst.isDrums
        )
        close()
    }

    function addNewTrack() {
        const opt = addTrackOptions[addTrackTypeCombo.currentIndex] || addTrackOptions[0]
        const name = addTrackNameField.text.trim().length > 0
            ? addTrackNameField.text.trim()
            : opt.label
        if (backend.addTrack(name, opt.instrument, opt.tuning, opt.isDrums)) {
            addTrackNameField.text = ""
            refreshActiveTrackFields()
        }
    }

    Overlay.modal: Rectangle {
        color: Qt.alpha("black", theme.light ? 0.35 : 0.58)
    }

    background: Rectangle {
        radius: win.cardRadius
        color: win.dockColor
        border.width: 1
        border.color: dialog.borderColor
    }

    contentItem: ColumnLayout {
        spacing: 12

        RowLayout {
            Layout.fillWidth: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Song & Track Properties")
                font.pixelSize: 18
                font.bold: true
                color: theme.foreground
            }

            Label {
                text: qsTr("Bar %1").arg(backend.cursorMeasure + 1)
                font.pixelSize: 12
                font.family: "monospace"
                color: dialog.mutedColor
            }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: formCol.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            ColumnLayout {
                id: formCol
                width: parent.width - 8
                spacing: 12

                Label {
                    text: qsTr("SONG")
                    font.pixelSize: 11
                    font.bold: true
                    color: dialog.mutedColor
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Label {
                            text: qsTr("Title")
                            font.pixelSize: 12
                            color: dialog.mutedColor
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 36
                            radius: theme.radius
                            color: dialog.surfaceColor
                            border.width: 1
                            border.color: titleField.activeFocus ? theme.accent : dialog.borderColor

                            TextInput {
                                id: titleField
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                color: theme.foreground
                                selectionColor: theme.accent
                                selectedTextColor: theme.accentForeground
                                font.pixelSize: 13
                                verticalAlignment: TextInput.AlignVCenter
                                clip: true
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Label {
                            text: qsTr("Artist")
                            font.pixelSize: 12
                            color: dialog.mutedColor
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 36
                            radius: theme.radius
                            color: dialog.surfaceColor
                            border.width: 1
                            border.color: artistField.activeFocus ? theme.accent : dialog.borderColor

                            TextInput {
                                id: artistField
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                color: theme.foreground
                                selectionColor: theme.accent
                                selectedTextColor: theme.accentForeground
                                font.pixelSize: 13
                                verticalAlignment: TextInput.AlignVCenter
                                clip: true
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: dialog.borderColor
                }

                Label {
                    text: qsTr("CURRENT MEASURE (BAR %1)").arg(backend.cursorMeasure + 1)
                    font.pixelSize: 11
                    font.bold: true
                    color: dialog.mutedColor
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Label {
                            text: qsTr("Tempo (BPM)")
                            font.pixelSize: 12
                            color: dialog.mutedColor
                        }

                        SpinBox {
                            id: tempoSpin
                            Layout.fillWidth: true
                            from: 20
                            to: 320
                            value: 120
                            editable: true
                            Material.roundedScale: theme.radius
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Label {
                            text: qsTr("Time Signature")
                            font.pixelSize: 12
                            color: dialog.mutedColor
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            SpinBox {
                                id: timeNumSpin
                                Layout.fillWidth: true
                                from: 1
                                to: 16
                                value: 4
                                Material.roundedScale: theme.radius
                            }

                            Label {
                                text: "/"
                                font.pixelSize: 15
                                font.bold: true
                                color: dialog.mutedColor
                            }

                            ComboBox {
                                id: timeDenCombo
                                Layout.preferredWidth: 74
                                model: ["1", "2", "4", "8", "16"]
                                currentIndex: 2
                                Material.roundedScale: theme.radius
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: dialog.borderColor
                }

                Label {
                    text: qsTr("ACTIVE TRACK")
                    font.pixelSize: 11
                    font.bold: true
                    color: dialog.mutedColor
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Label {
                            text: qsTr("Track Name")
                            font.pixelSize: 12
                            color: dialog.mutedColor
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 36
                            radius: theme.radius
                            color: dialog.surfaceColor
                            border.width: 1
                            border.color: trackNameField.activeFocus ? theme.accent : dialog.borderColor

                            TextInput {
                                id: trackNameField
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                color: theme.foreground
                                selectionColor: theme.accent
                                selectedTextColor: theme.accentForeground
                                font.pixelSize: 13
                                verticalAlignment: TextInput.AlignVCenter
                                clip: true
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Label {
                            text: qsTr("Instrument")
                            font.pixelSize: 12
                            color: dialog.mutedColor
                        }

                        ComboBox {
                            id: instrumentCombo
                            Layout.fillWidth: true
                            model: dialog.instrumentOptions
                            textRole: "label"
                            Material.roundedScale: theme.radius
                            onActivated: index => {
                                const inst = dialog.instrumentOptions[index]
                                dialog.currentIsDrums = inst ? inst.isDrums : false
                                if (!dialog.currentIsDrums && dialog.editableTuning.length === 0)
                                    dialog.editableTuning = [64, 59, 55, 50, 45, 40]
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: !dialog.currentIsDrums
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: qsTr("Tuning Preset")
                            font.pixelSize: 12
                            color: dialog.mutedColor
                        }

                        ComboBox {
                            id: tuningPresetCombo
                            Layout.fillWidth: true
                            Material.roundedScale: theme.radius
                            model: {
                                const items = [qsTr("Keep / Custom")]
                                const presets = backend.tuningPresets || []
                                for (let i = 0; i < presets.length; ++i)
                                    items.push(presets[i].name + " (" + presets[i].category + ")")
                                return items
                            }
                            onActivated: index => dialog.applyTuningPreset(index)
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 6

                        Repeater {
                            model: dialog.editableTuning.length

                            Rectangle {
                                required property int index
                                width: 82
                                height: 48
                                radius: theme.radius
                                color: dialog.surfaceColor
                                border.width: 1
                                border.color: dialog.borderColor

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 4
                                    spacing: 1

                                    Label {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: qsTr("S%1 · %2").arg(index + 1).arg(backend.midiNoteName(dialog.editableTuning[index]))
                                        font.pixelSize: 10
                                        font.bold: true
                                        font.family: "monospace"
                                        color: theme.foreground
                                    }

                                    RowLayout {
                                        Layout.alignment: Qt.AlignHCenter
                                        spacing: 4

                                        Button {
                                            text: "−"
                                            implicitWidth: 22
                                            implicitHeight: 20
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
                                            onClicked: dialog.setStringNote(index, dialog.editableTuning[index] - 1)
                                            background: Rectangle {
                                                radius: Math.max(0, theme.radius - 2)
                                                color: dialog.surfaceHoverColor
                                            }
                                            contentItem: Label {
                                                text: "−"
                                                font.pixelSize: 11
                                                color: theme.foreground
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                        }

                                        Label {
                                            text: String(dialog.editableTuning[index])
                                            font.pixelSize: 10
                                            font.family: "monospace"
                                            color: dialog.mutedColor
                                            Layout.preferredWidth: 18
                                            horizontalAlignment: Text.AlignHCenter
                                        }

                                        Button {
                                            text: "+"
                                            implicitWidth: 22
                                            implicitHeight: 20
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
                                            onClicked: dialog.setStringNote(index, dialog.editableTuning[index] + 1)
                                            background: Rectangle {
                                                radius: Math.max(0, theme.radius - 2)
                                                color: dialog.surfaceHoverColor
                                            }
                                            contentItem: Label {
                                                text: "+"
                                                font.pixelSize: 11
                                                color: theme.foreground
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

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: dialog.borderColor
                }

                Label {
                    text: qsTr("TRACKS")
                    font.pixelSize: 11
                    font.bold: true
                    color: dialog.mutedColor
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Repeater {
                        model: backend.currentTracks

                        Rectangle {
                            id: trackRow
                            required property var modelData
                            required property int index

                            Layout.fillWidth: true
                            height: 36
                            radius: theme.radius
                            color: index === backend.activeTrackIndex
                                ? Qt.alpha(theme.accent, theme.light ? 0.14 : 0.18)
                                : dialog.surfaceColor
                            border.width: 1
                            border.color: index === backend.activeTrackIndex ? theme.accent : dialog.borderColor

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 6
                                spacing: 8

                                Label {
                                    Layout.fillWidth: true
                                    text: trackRow.modelData.name + " · " + trackRow.modelData.instrumentName
                                    font.pixelSize: 12
                                    color: theme.foreground
                                    elide: Text.ElideRight
                                }

                                Button {
                                    id: removeTrackBtn
                                    text: qsTr("Remove")
                                    enabled: backend.currentTracks.length > 1
                                    focusPolicy: Qt.NoFocus
                                    implicitHeight: 24
                                    onClicked: {
                                        if (backend.removeTrack(trackRow.index))
                                            dialog.refreshActiveTrackFields()
                                    }
                                    background: Rectangle {
                                        implicitWidth: 60
                                        implicitHeight: 24
                                        radius: Math.max(0, theme.radius - 2)
                                        color: removeTrackBtn.hovered && removeTrackBtn.enabled
                                            ? Qt.alpha(theme.colors.red, 0.22)
                                            : "transparent"
                                    }
                                    contentItem: Label {
                                        text: removeTrackBtn.text
                                        font.pixelSize: 11
                                        color: removeTrackBtn.enabled ? theme.colors.red : dialog.mutedColor
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    ComboBox {
                        id: addTrackTypeCombo
                        Layout.preferredWidth: 110
                        model: dialog.addTrackOptions
                        textRole: "label"
                        Material.roundedScale: theme.radius
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 36
                        radius: theme.radius
                        color: dialog.surfaceColor
                        border.width: 1
                        border.color: addTrackNameField.activeFocus ? theme.accent : dialog.borderColor

                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            visible: addTrackNameField.text.length === 0
                            text: qsTr("New track name")
                            font.pixelSize: 12
                            color: dialog.mutedColor
                        }

                        TextInput {
                            id: addTrackNameField
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            color: theme.foreground
                            selectionColor: theme.accent
                            selectedTextColor: theme.accentForeground
                            font.pixelSize: 12
                            verticalAlignment: TextInput.AlignVCenter
                            clip: true
                            onAccepted: dialog.addNewTrack()
                        }
                    }

                    Button {
                        id: addTrackBtn
                        text: qsTr("+ Add Track")
                        focusPolicy: Qt.NoFocus
                        implicitHeight: 36
                        Material.roundedScale: theme.radius
                        onClicked: dialog.addNewTrack()
                        background: Rectangle {
                            implicitWidth: 96
                            implicitHeight: 36
                            radius: 18
                            color: addTrackBtn.hovered ? dialog.surfaceHoverColor : dialog.surfaceColor
                            border.width: 1
                            border.color: dialog.borderColor
                        }
                        contentItem: Label {
                            text: addTrackBtn.text
                            font.pixelSize: 12
                            font.bold: true
                            color: theme.foreground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Item { Layout.fillWidth: true }

            Button {
                id: cancelBtn
                text: qsTr("Cancel")
                focusPolicy: Qt.NoFocus
                Material.roundedScale: theme.radius
                onClicked: dialog.close()
                background: Rectangle {
                    implicitWidth: 88
                    implicitHeight: 36
                    radius: 18
                    color: cancelBtn.hovered ? win.cardHoverColor : dialog.surfaceColor
                    border.width: 1
                    border.color: dialog.borderColor
                }
                contentItem: Label {
                    text: cancelBtn.text
                    font.pixelSize: 13
                    color: theme.foreground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Button {
                id: applyBtn
                text: qsTr("Apply")
                highlighted: true
                focusPolicy: Qt.NoFocus
                Material.roundedScale: theme.radius
                onClicked: dialog.applyChanges()
                background: Rectangle {
                    implicitWidth: 96
                    implicitHeight: 36
                    radius: 18
                    color: applyBtn.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                }
                contentItem: Label {
                    text: applyBtn.text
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
