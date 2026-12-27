import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 48 : 480, 480)
    modal: true
    padding: 22

    readonly property var instrumentOptions: [
        { label: qsTr("Guitar"), category: "Guitar", instrument: 30, isDrums: false },
        { label: qsTr("Bass"), category: "Bass", instrument: 33, isDrums: false },
        { label: qsTr("Drums"), category: "Drums", instrument: 0, isDrums: true }
    ]

    readonly property var currentInstrument: instrumentOptions[instrumentCombo.currentIndex] || instrumentOptions[0]

    readonly property var filteredTunings: {
        const cat = currentInstrument.category
        const out = []
        const all = backend.tuningPresets || []
        for (let i = 0; i < all.length; ++i) {
            if (all[i].category === cat)
                out.push(all[i])
        }
        return out
    }

    function openFresh() {
        titleField.text = ""
        artistField.text = ""
        tempoSpin.value = 120
        timeNumSpin.value = 4
        timeDenCombo.currentIndex = 1
        instrumentCombo.currentIndex = 0
        tuningCombo.currentIndex = 0
        open()
        titleField.forceActiveFocus()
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

    function submit() {
        const inst = currentInstrument
        let tuning = []
        if (!inst.isDrums && filteredTunings.length > 0) {
            const idx = Math.max(0, Math.min(tuningCombo.currentIndex, filteredTunings.length - 1))
            tuning = filteredTunings[idx].tuning
        }
        const denValues = [2, 4, 8, 16]
        const den = denValues[timeDenCombo.currentIndex] || 4
        if (backend.createNewTab(
                titleField.text,
                artistField.text,
                spinValue(tempoSpin),
                spinValue(timeNumSpin),
                den,
                inst.instrument,
                tuning,
                inst.isDrums)) {
            close()
        }
    }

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

        Label {
            text: qsTr("Create New Tab")
            font.pixelSize: 17
            font.bold: true
            color: theme.foreground
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Label {
                text: qsTr("Title")
                font.pixelSize: 12
                color: win.mutedColor
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 38
                radius: win.controlRadius
                color: win.cardColor
                border.width: 1
                border.color: titleField.activeFocus ? theme.accent : win.borderColor

                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    visible: titleField.text.length === 0
                    text: qsTr("Untitled Tab")
                    color: win.mutedColor
                    font.pixelSize: 13
                    elide: Text.ElideRight
                }

                TextInput {
                    id: titleField
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    color: theme.foreground
                    selectionColor: theme.accent
                    selectedTextColor: theme.accentForeground
                    font.pixelSize: 13
                    verticalAlignment: TextInput.AlignVCenter
                    clip: true
                    onAccepted: dialog.submit()
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Label {
                text: qsTr("Artist")
                font.pixelSize: 12
                color: win.mutedColor
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 38
                radius: win.controlRadius
                color: win.cardColor
                border.width: 1
                border.color: artistField.activeFocus ? theme.accent : win.borderColor

                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    visible: artistField.text.length === 0
                    text: qsTr("Artist Name")
                    color: win.mutedColor
                    font.pixelSize: 13
                    elide: Text.ElideRight
                }

                TextInput {
                    id: artistField
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    color: theme.foreground
                    selectionColor: theme.accent
                    selectedTextColor: theme.accentForeground
                    font.pixelSize: 13
                    verticalAlignment: TextInput.AlignVCenter
                    clip: true
                    onAccepted: dialog.submit()
                }
            }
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
                    color: win.mutedColor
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
                    color: win.mutedColor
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
                        font.pixelSize: 16
                        font.bold: true
                        color: win.mutedColor
                    }

                    ComboBox {
                        id: timeDenCombo
                        Layout.preferredWidth: 74
                        model: ["2", "4", "8", "16"]
                        currentIndex: 1
                        Material.roundedScale: theme.radius
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4

                Label {
                    text: qsTr("Instrument")
                    font.pixelSize: 12
                    color: win.mutedColor
                }

                ComboBox {
                    id: instrumentCombo
                    Layout.fillWidth: true
                    model: dialog.instrumentOptions
                    textRole: "label"
                    Material.roundedScale: theme.radius
                    onCurrentIndexChanged: tuningCombo.currentIndex = 0
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4

                Label {
                    text: qsTr("Tuning")
                    font.pixelSize: 12
                    color: win.mutedColor
                }

                ComboBox {
                    id: tuningCombo
                    Layout.fillWidth: true
                    enabled: !dialog.currentInstrument.isDrums
                    model: dialog.currentInstrument.isDrums
                        ? [{ name: qsTr("Standard 6-Lane Kit") }]
                        : dialog.filteredTunings
                    textRole: "name"
                    Material.roundedScale: theme.radius
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 6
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
                    color: cancelBtn.hovered ? win.cardHoverColor : win.cardColor
                    border.width: 1
                    border.color: win.borderColor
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
                id: createBtn
                text: qsTr("Create Tab")
                highlighted: true
                focusPolicy: Qt.NoFocus
                Material.roundedScale: theme.radius
                onClicked: dialog.submit()
                background: Rectangle {
                    implicitWidth: 112
                    implicitHeight: 36
                    radius: 18
                    color: createBtn.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                }
                contentItem: Label {
                    text: createBtn.text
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
