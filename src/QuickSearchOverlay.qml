import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: popup

    parent: Overlay.overlay
    x: Math.round(((parent ? parent.width : 800) - width) / 2)
    y: 72
    width: Math.min((parent ? parent.width : 800) - 48, 600)
    height: Math.min(contentColumn.implicitHeight + 24, Math.max(240, (parent ? parent.height : 600) - 140))
    modal: true
    focus: true
    padding: 12
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property int selectedIndex: 0

    readonly property color surfaceColor: theme.light
        ? Qt.darker(theme.background, 1.04)
        : Qt.lighter(theme.background, 1.25)
    readonly property color borderColor: Qt.alpha(theme.foreground, theme.light ? 0.14 : 0.16)
    readonly property color mutedColor: Qt.alpha(theme.foreground, 0.62)

    readonly property var filteredItems: {
        const q = queryField.text.trim().toLowerCase()
        const seen = {}
        const result = []

        function appendList(list, groupLabel, isOnline) {
            if (!list)
                return
            for (let i = 0; i < list.length; ++i) {
                const item = list[i]
                if (!item || !item.id || seen[item.id])
                    continue
                const title = (item.title || "").toLowerCase()
                const artist = (item.artist || "").toLowerCase()
                if (isOnline || q.length === 0 || title.indexOf(q) !== -1 || artist.indexOf(q) !== -1) {
                    seen[item.id] = true
                    result.push({
                        id: item.id,
                        songId: item.songId || 0,
                        isOnline: isOnline,
                        title: item.title || qsTr("Untitled Tab"),
                        artist: item.artist || "",
                        group: groupLabel,
                        isFavorite: !!item.isFavorite,
                        instruments: item.instruments || []
                    })
                }
            }
        }

        appendList(backend.favoriteTabs, qsTr("Favorite"), false)
        appendList(backend.myTabs, qsTr("My Tab"), false)
        appendList(backend.recentTabs, qsTr("Recent"), false)
        if (q.length >= 2)
            appendList(backend.searchResults, qsTr("Songsterr"), true)
        return result
    }

    Timer {
        id: searchDebounce
        interval: 350
        repeat: false
        onTriggered: {
            const q = queryField.text.trim()
            if (q.length >= 2)
                backend.searchSongsterr(q)
            else
                backend.clearSongsterrSearch()
        }
    }

    function openSearch() {
        queryField.text = ""
        selectedIndex = 0
        open()
        queryField.forceActiveFocus()
    }

    function activateSelected() {
        if (filteredItems.length === 0)
            return
        const idx = Math.max(0, Math.min(selectedIndex, filteredItems.length - 1))
        const item = filteredItems[idx]
        if (!item)
            return
        if (item.isOnline && item.songId > 0) {
            backend.openSongsterrTab(item.songId, item.title, item.artist)
            close()
        } else if (item.id) {
            backend.openLocalTab(item.id)
            close()
        }
    }

    onFilteredItemsChanged: {
        if (selectedIndex >= filteredItems.length)
            selectedIndex = Math.max(0, filteredItems.length - 1)
    }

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
        id: contentColumn
        spacing: 10

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 42
            radius: theme.radius
            color: popup.surfaceColor
            border.width: 1
            border.color: queryField.activeFocus ? theme.accent : popup.borderColor

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 10
                spacing: 8

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.right: parent.right
                        visible: queryField.text.length === 0
                        text: qsTr("Quick switch: Favorites, My Tabs, Recent, or Songsterr...")
                        color: popup.mutedColor
                        font.pixelSize: 14
                        elide: Text.ElideRight
                    }

                    TextInput {
                        id: queryField
                        anchors.fill: parent
                        color: theme.foreground
                        selectionColor: theme.accent
                        selectedTextColor: theme.accentForeground
                        font.pixelSize: 14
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
                    visible: backend.searching && queryField.text.trim().length >= 2
                    text: qsTr("Searching...")
                    font.pixelSize: 11
                    color: popup.mutedColor
                }

                Rectangle {
                    implicitHeight: 22
                    implicitWidth: escHint.implicitWidth + 10
                    radius: Math.min(theme.radius, 5)
                    color: Qt.alpha(theme.foreground, 0.08)

                    Label {
                        id: escHint
                        anchors.centerIn: parent
                        text: "Esc"
                        font.pixelSize: 11
                        color: popup.mutedColor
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
                radius: theme.radius
                color: index === popup.selectedIndex
                    ? Qt.alpha(theme.accent, 0.18)
                    : (itemMouse.containsMouse ? popup.surfaceColor : "transparent")
                border.width: index === popup.selectedIndex ? 1 : 0
                border.color: Qt.alpha(theme.accent, 0.5)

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

                    Label {
                        visible: modelData.isFavorite
                        text: "★"
                        font.pixelSize: 13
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
                            color: popup.mutedColor
                            elide: Text.ElideRight
                        }
                    }

                    Rectangle {
                        implicitHeight: 22
                        implicitWidth: groupText.implicitWidth + 12
                        radius: Math.min(theme.radius, 5)
                        color: Qt.alpha(theme.foreground, 0.08)

                        Label {
                            id: groupText
                            anchors.centerIn: parent
                            text: modelData.group
                            font.pixelSize: 11
                            color: popup.mutedColor
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                visible: popup.filteredItems.length === 0
                text: backend.searching
                    ? qsTr("Searching Songsterr for \"%1\"...").arg(queryField.text.trim())
                    : (queryField.text.trim().length > 0
                        ? qsTr("No tabs match \"%1\".").arg(queryField.text.trim())
                        : qsTr("No tabs in Favorites, My Tabs, or Recent history yet."))
                font.pixelSize: 13
                color: popup.mutedColor
            }
        }
    }
}
