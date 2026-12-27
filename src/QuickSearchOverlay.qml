import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: popup

    parent: Overlay.overlay
    x: Math.round(((parent ? parent.width : 800) - width) / 2)
    y: 68
    width: Math.min((parent ? parent.width : 800) - 48, 600)
    height: Math.min(contentColumn.implicitHeight + 24, Math.max(240, (parent ? parent.height : 600) - 140))
    modal: true
    focus: true
    padding: 12
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property int selectedIndex: 0

    readonly property var filteredItems: {
        const q = queryField.text.trim().toLowerCase()
        const seen = {}
        const result = []

        function appendLocalList(list, groupLabel) {
            if (!list)
                return
            for (let i = 0; i < list.length; ++i) {
                const item = list[i]
                if (!item || !item.id || seen[item.id])
                    continue
                const title = (item.title || "").toLowerCase()
                const artist = (item.artist || "").toLowerCase()
                if (q.length === 0 || title.indexOf(q) !== -1 || artist.indexOf(q) !== -1) {
                    seen[item.id] = true
                    result.push({
                        kind: "local",
                        id: item.id,
                        filePath: "",
                        artistKey: "",
                        title: item.title || qsTr("Untitled Tab"),
                        artist: item.artist || "",
                        group: groupLabel,
                        isFavorite: !!item.isFavorite
                    })
                }
            }
        }

        appendLocalList(backend.favoriteTabs, qsTr("Favorite"))
        appendLocalList(backend.myTabs, qsTr("My Tab"))
        appendLocalList(backend.recentTabs, qsTr("Recent"))

        if (q.length >= 2) {
            const bands = backend.searchBands || []
            for (let i = 0; i < Math.min(bands.length, 8); ++i) {
                const b = bands[i]
                if (!b || !b.artistKey)
                    continue
                result.push({
                    kind: "band",
                    id: "band:" + b.artistKey,
                    filePath: "",
                    artistKey: b.artistKey,
                    title: b.artist || qsTr("Unknown Band"),
                    artist: b.songCount === 1 ? qsTr("1 tab") : qsTr("%1 tabs").arg(b.songCount),
                    group: qsTr("Band"),
                    isFavorite: false
                })
            }

            const songs = backend.searchSongs || []
            for (let i = 0; i < Math.min(songs.length, 20); ++i) {
                const s = songs[i]
                if (!s || !s.id || seen[s.id])
                    continue
                seen[s.id] = true
                result.push({
                    kind: (s.filePath && s.filePath.length > 0) ? "indexed" : "local",
                    id: s.id,
                    filePath: s.filePath || "",
                    artistKey: "",
                    title: s.title || qsTr("Untitled Tab"),
                    artist: s.artist || "",
                    group: s.isLocal ? qsTr("Local") : qsTr("~/Tabs"),
                    isFavorite: !!s.isFavorite
                })
            }
        }

        return result
    }

    Timer {
        id: searchDebounce
        interval: 120
        repeat: false
        onTriggered: {
            const q = queryField.text.trim()
            if (q.length >= 2)
                backend.searchTabs(q, "all")
            else
                backend.clearSearch()
        }
    }

    function openSearch() {
        queryField.text = ""
        selectedIndex = 0
        open()
        queryField.forceActiveFocus()
    }

    signal bandSelected(string title, string artistKey)
    signal indexedTabRequested(string id, string filePath, string title, string artist)
    signal localTabRequested(string id)

    function activateSelected() {
        if (filteredItems.length === 0)
            return
        const idx = Math.max(0, Math.min(selectedIndex, filteredItems.length - 1))
        const item = filteredItems[idx]
        if (!item)
            return
        if (item.kind === "band") {
            close()
            bandSelected(item.title, item.artistKey)
        } else if (item.kind === "indexed") {
            close()
            indexedTabRequested(item.id, item.filePath, item.title, item.artist)
        } else if (item.id) {
            close()
            localTabRequested(item.id)
        }
    }

    onFilteredItemsChanged: {
        if (selectedIndex >= filteredItems.length)
            selectedIndex = Math.max(0, filteredItems.length - 1)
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
        id: contentColumn
        spacing: 10

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 42
            radius: 21
            color: win.cardColor
            border.width: 1
            border.color: queryField.activeFocus ? theme.accent : win.borderColor

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 10
                spacing: 8

                UiIcon {
                    name: "search"
                    size: 15
                    color: queryField.activeFocus ? theme.accent : win.mutedColor
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.right: parent.right
                        visible: queryField.text.length === 0
                        text: qsTr("Jump to Favorites, My Tabs, Recent, Bands, or Songs…")
                        color: win.mutedColor
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }

                    TextInput {
                        id: queryField
                        anchors.fill: parent
                        color: theme.foreground
                        selectionColor: theme.accent
                        selectedTextColor: theme.accentForeground
                        font.pixelSize: 13
                        verticalAlignment: TextInput.AlignVCenter
                        clip: true
                        onTextChanged: searchDebounce.restart()
                        Keys.onDownPressed: {
                            if (popup.filteredItems.length > 0)
                                popup.selectedIndex = (popup.selectedIndex + 1) % popup.filteredItems.length
                        }
                        Keys.onUpPressed: {
                            if (popup.filteredItems.length > 0)
                                popup.selectedIndex = (popup.selectedIndex - 1 + popup.filteredItems.length) % popup.filteredItems.length
                        }
                        Keys.onReturnPressed: popup.activateSelected()
                        Keys.onEnterPressed: popup.activateSelected()
                    }
                }

                Label {
                    visible: backend.indexingTabs && queryField.text.trim().length >= 2
                    text: qsTr("Indexing…")
                    font.pixelSize: 11
                    color: win.mutedColor
                }

                Rectangle {
                    implicitHeight: 22
                    implicitWidth: escHint.implicitWidth + 12
                    radius: 11
                    color: win.railColor
                    border.width: 1
                    border.color: win.hairlineColor

                    Label {
                        id: escHint
                        anchors.centerIn: parent
                        text: "Esc"
                        font.pixelSize: 10
                        font.family: "monospace"
                        color: win.mutedColor
                    }
                }
            }
        }

        ListView {
            id: resultsList
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(Math.max(contentHeight, 56), 340)
            clip: true
            spacing: 4
            model: popup.filteredItems
            currentIndex: popup.selectedIndex

            delegate: Rectangle {
                required property var modelData
                required property int index

                width: resultsList.width
                height: 48
                radius: Math.max(8, win.controlRadius + 2)
                color: index === popup.selectedIndex
                    ? win.accentTint
                    : (itemMouse.containsMouse ? win.cardColor : "transparent")
                border.width: index === popup.selectedIndex ? 1 : 0
                border.color: win.accentBorder

                MouseArea {
                    id: itemMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onEntered: popup.selectedIndex = index
                    onClicked: {
                        popup.selectedIndex = index
                        popup.activateSelected()
                    }
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 10

                    UiIcon {
                        visible: modelData.isFavorite
                        name: "star-fill"
                        size: 13
                        color: theme.accent
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        Label {
                            Layout.fillWidth: true
                            text: modelData.title
                            font.pixelSize: 13
                            font.bold: true
                            color: theme.foreground
                            elide: Text.ElideRight
                        }

                        Label {
                            Layout.fillWidth: true
                            visible: modelData.artist.length > 0
                            text: modelData.artist
                            font.pixelSize: 11
                            color: win.mutedColor
                            elide: Text.ElideRight
                        }
                    }

                    Rectangle {
                        implicitHeight: 22
                        implicitWidth: groupText.implicitWidth + 14
                        radius: 11
                        color: modelData.kind === "band" ? win.accentTint : win.railColor
                        border.width: 1
                        border.color: modelData.kind === "band" ? win.accentBorder : win.hairlineColor

                        Label {
                            id: groupText
                            anchors.centerIn: parent
                            text: modelData.group
                            font.pixelSize: 10
                            font.bold: modelData.kind === "band"
                            color: modelData.kind === "band" ? theme.accent : win.mutedColor
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                visible: popup.filteredItems.length === 0
                text: backend.indexingTabs
                    ? qsTr("Indexing ~/Tabs…")
                    : (queryField.text.trim().length > 0
                        ? qsTr("No tabs or bands match \"%1\".").arg(queryField.text.trim())
                        : qsTr("No tabs in Favorites, My Tabs, or Recent history yet."))
                font.pixelSize: 13
                color: win.mutedColor
            }
        }
    }
}
