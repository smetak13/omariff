import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: root

    signal newTabRequested()
    signal importRequested()
    signal searchSubmitted(string query)

    property string pendingDeleteId: ""
    property string pendingDeleteTitle: ""

    function submitSearch() {
        searchDebounce.stop()
        const q = searchField.text.trim()
        if (q.length === 0)
            backend.clearSearch()
        else
            backend.searchTabs(q)
        root.searchSubmitted(q)
    }

    function clearSearch() {
        searchDebounce.stop()
        searchField.text = ""
        backend.clearSearch()
    }

    function openSongEntry(entry) {
        if (!entry)
            return
        if (entry.isLocal)
            backend.openLocalTab(entry.id)
        else
            backend.openIndexedTab(entry.id, entry.filePath || "", entry.title || "", entry.artist || "")
    }

    Timer {
        id: searchDebounce
        interval: 120
        repeat: false
        onTriggered: {
            const q = searchField.text.trim()
            if (q.length === 0)
                backend.clearSearch()
            else
                backend.searchTabs(q)
        }
    }

    readonly property color surfaceColor: theme.light
        ? Qt.darker(theme.background, 1.04)
        : Qt.lighter(theme.background, 1.25)
    readonly property color surfaceHoverColor: theme.light
        ? Qt.darker(theme.background, 1.08)
        : Qt.lighter(theme.background, 1.45)
    readonly property color borderColor: Qt.alpha(theme.foreground, theme.light ? 0.12 : 0.14)
    readonly property color mutedColor: Qt.alpha(theme.foreground, 0.62)

    component ScopePill: Button {
        id: pillRoot

        required property string scopeValue
        required property string labelText

        readonly property bool active: backend.searchScope === scopeValue

        focusPolicy: Qt.NoFocus
        Material.roundedScale: theme.radius
        implicitHeight: 28
        onClicked: backend.setSearchScope(scopeValue)
        background: Rectangle {
            implicitWidth: Math.max(58, pillLabel.implicitWidth + 20)
            implicitHeight: 28
            radius: Math.min(theme.radius, 6)
            color: pillRoot.active
                ? theme.accent
                : (pillRoot.hovered ? root.surfaceHoverColor : root.surfaceColor)
            border.width: pillRoot.active ? 0 : 1
            border.color: root.borderColor
        }
        contentItem: Label {
            id: pillLabel
            text: pillRoot.labelText
            font.pixelSize: 12
            font.bold: pillRoot.active
            color: pillRoot.active ? theme.accentForeground : theme.foreground
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component BandRow: Rectangle {
        id: bandRoot

        required property var entry
        signal openClicked()

        Layout.fillWidth: true
        implicitHeight: 50
        radius: theme.radius
        color: bandHover.containsMouse ? root.surfaceHoverColor : root.surfaceColor
        border.width: 1
        border.color: bandHover.containsMouse ? Qt.alpha(theme.accent, 0.5) : root.borderColor

        MouseArea {
            id: bandHover
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: bandRoot.openClicked()
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 12

            Label {
                Layout.fillWidth: true
                text: bandRoot.entry.artist || qsTr("Unknown Band")
                font.pixelSize: 14
                font.bold: true
                color: theme.foreground
                elide: Text.ElideRight
            }

            Rectangle {
                implicitHeight: 22
                implicitWidth: countLabel.implicitWidth + 14
                radius: Math.min(theme.radius, 6)
                color: Qt.alpha(theme.accent, 0.14)

                Label {
                    id: countLabel
                    anchors.centerIn: parent
                    text: bandRoot.entry.songCount === 1
                        ? qsTr("1 tab")
                        : qsTr("%1 tabs").arg(bandRoot.entry.songCount)
                    font.pixelSize: 11
                    color: theme.foreground
                }
            }

            Label {
                text: "›"
                font.pixelSize: 18
                color: root.mutedColor
            }
        }
    }

    component TabRow: Rectangle {
        id: rowRoot

        required property var entry
        property bool showFavorite: true
        property bool showDelete: false

        signal openClicked()
        signal favoriteClicked()
        signal deleteClicked()

        Layout.fillWidth: true
        implicitHeight: 58
        radius: theme.radius
        color: rowHover.containsMouse ? root.surfaceHoverColor : root.surfaceColor
        border.width: 1
        border.color: rowHover.containsMouse ? Qt.alpha(theme.accent, 0.5) : root.borderColor

        MouseArea {
            id: rowHover
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: rowRoot.openClicked()
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 10
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Label {
                    Layout.fillWidth: true
                    text: rowRoot.entry.title || qsTr("Untitled Tab")
                    font.pixelSize: 14
                    font.bold: true
                    color: theme.foreground
                    elide: Text.ElideRight
                }

                Label {
                    Layout.fillWidth: true
                    text: rowRoot.entry.artist && rowRoot.entry.artist.length > 0
                        ? rowRoot.entry.artist
                        : qsTr("Unknown Artist")
                    font.pixelSize: 12
                    color: root.mutedColor
                    elide: Text.ElideRight
                }
            }

            Row {
                spacing: 6
                visible: rowRoot.entry.instruments && rowRoot.entry.instruments.length > 0

                Repeater {
                    model: rowRoot.entry.instruments || []
                    delegate: Rectangle {
                        required property string modelData
                        implicitHeight: 22
                        implicitWidth: badgeLabel.implicitWidth + 14
                        radius: Math.min(theme.radius, 6)
                        color: Qt.alpha(theme.foreground, 0.08)

                        Label {
                            id: badgeLabel
                            anchors.centerIn: parent
                            text: modelData
                            font.pixelSize: 11
                            color: root.mutedColor
                        }
                    }
                }
            }

            Rectangle {
                implicitHeight: 22
                implicitWidth: sourceLabel.implicitWidth + 12
                radius: Math.min(theme.radius, 6)
                color: Qt.alpha(theme.accent, 0.14)
                visible: rowRoot.entry.source && rowRoot.entry.source !== "local"

                Label {
                    id: sourceLabel
                    anchors.centerIn: parent
                    text: rowRoot.entry.source === "tabs-folder" ? qsTr("~/Tabs") : qsTr("Imported")
                    font.pixelSize: 11
                    color: theme.foreground
                }
            }

            ToolButton {
                id: favBtn
                visible: rowRoot.showFavorite
                implicitWidth: 34
                implicitHeight: 34
                focusPolicy: Qt.NoFocus
                ToolTip.visible: hovered
                ToolTip.text: rowRoot.entry.isFavorite ? qsTr("Remove from Favorites") : qsTr("Add to Favorites")
                onClicked: rowRoot.favoriteClicked()
                background: Rectangle {
                    radius: theme.radius
                    color: favBtn.hovered ? Qt.alpha(theme.foreground, 0.1) : "transparent"
                }
                contentItem: Label {
                    text: rowRoot.entry.isFavorite ? "★" : "☆"
                    font.pixelSize: 16
                    color: rowRoot.entry.isFavorite ? theme.accent : root.mutedColor
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            ToolButton {
                id: delBtn
                visible: rowRoot.showDelete
                implicitWidth: 34
                implicitHeight: 34
                focusPolicy: Qt.NoFocus
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Delete tab")
                onClicked: rowRoot.deleteClicked()
                background: Rectangle {
                    radius: theme.radius
                    color: delBtn.hovered ? Qt.alpha(theme.colors.red, 0.18) : "transparent"
                }
                contentItem: Label {
                    text: "×"
                    font.pixelSize: 18
                    color: delBtn.hovered ? theme.colors.red : root.mutedColor
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }

    component EmptyNotice: Rectangle {
        id: emptyRoot

        required property string message

        Layout.fillWidth: true
        implicitHeight: 54
        radius: theme.radius
        color: "transparent"
        border.width: 1
        border.color: root.borderColor

        Label {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            text: emptyRoot.message
            font.pixelSize: 13
            color: root.mutedColor
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    Flickable {
        id: scrollArea
        anchors.fill: parent
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 56
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
        }

        ColumnLayout {
            id: contentColumn
            width: Math.min(scrollArea.width - 48, 1040)
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 28
            spacing: 24

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 44
                        radius: theme.radius
                        color: root.surfaceColor
                        border.width: 1
                        border.color: searchField.activeFocus ? theme.accent : root.borderColor

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 6
                            spacing: 8

                            Item {
                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                Label {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    visible: searchField.text.length === 0
                                    text: qsTr("Search local tabs by band or song (e.g. \"bodom\")...")
                                    color: root.mutedColor
                                    font.pixelSize: 14
                                    elide: Text.ElideRight
                                }

                                TextInput {
                                    id: searchField
                                    anchors.fill: parent
                                    color: theme.foreground
                                    selectionColor: theme.accent
                                    selectedTextColor: theme.accentForeground
                                    font.pixelSize: 14
                                    verticalAlignment: TextInput.AlignVCenter
                                    clip: true
                                    onTextChanged: searchDebounce.restart()
                                    onAccepted: root.submitSearch()
                                }
                            }

                            ToolButton {
                                id: clearSearchBtn
                                visible: searchField.text.length > 0 || backend.searchQuery.length > 0 || backend.selectedBandKey.length > 0
                                implicitWidth: 28
                                implicitHeight: 28
                                focusPolicy: Qt.NoFocus
                                onClicked: root.clearSearch()
                                contentItem: Label {
                                    text: "×"
                                    font.pixelSize: 16
                                    color: root.mutedColor
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }

                            Button {
                                id: searchBtn
                                text: qsTr("Search")
                                highlighted: true
                                focusPolicy: Qt.NoFocus
                                Material.roundedScale: theme.radius
                                implicitHeight: 32
                                onClicked: root.submitSearch()
                                background: Rectangle {
                                    implicitWidth: Math.max(82, searchBtnLabel.implicitWidth + 24)
                                    implicitHeight: 32
                                    radius: Math.max(0, theme.radius - 2)
                                    color: searchBtn.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                                }
                                contentItem: Label {
                                    id: searchBtnLabel
                                    text: searchBtn.text
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: theme.accentForeground
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }
                    }

                    Button {
                        id: newTabBtn
                        text: qsTr("New Tab")
                        focusPolicy: Qt.NoFocus
                        Material.roundedScale: theme.radius
                        implicitHeight: 44
                        onClicked: root.newTabRequested()
                        background: Rectangle {
                            implicitWidth: 104
                            implicitHeight: 44
                            radius: theme.radius
                            color: newTabBtn.hovered ? root.surfaceHoverColor : root.surfaceColor
                            border.width: 1
                            border.color: root.borderColor
                        }
                        contentItem: Label {
                            text: newTabBtn.text
                            font.pixelSize: 13
                            font.bold: true
                            color: theme.foreground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Button {
                        id: importGpBtn
                        text: backend.importingTab ? qsTr("Importing...") : qsTr("Import GP")
                        enabled: !backend.importingTab
                        focusPolicy: Qt.NoFocus
                        Material.roundedScale: theme.radius
                        implicitHeight: 44
                        onClicked: root.importRequested()
                        background: Rectangle {
                            implicitWidth: 108
                            implicitHeight: 44
                            radius: theme.radius
                            color: importGpBtn.hovered ? root.surfaceHoverColor : root.surfaceColor
                            border.width: 1
                            border.color: root.borderColor
                        }
                        contentItem: Label {
                            text: importGpBtn.text
                            font.pixelSize: 13
                            font.bold: true
                            color: theme.foreground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    ScopePill {
                        scopeValue: "all"
                        labelText: qsTr("All")
                    }

                    ScopePill {
                        scopeValue: "bands"
                        labelText: qsTr("Bands")
                    }

                    ScopePill {
                        scopeValue: "songs"
                        labelText: qsTr("Songs")
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        visible: backend.indexingTabs || backend.tabsFolderAvailable
                        text: backend.indexingTabs
                            ? qsTr("Indexing ~/Tabs...")
                            : qsTr("%1 tabs · %2 bands in ~/Tabs")
                                .arg(backend.indexedTabCount)
                                .arg(backend.indexedBandCount)
                        font.pixelSize: 12
                        color: root.mutedColor
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10
                visible: backend.selectedBandKey.length > 0

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Button {
                        id: backToResultsBtn
                        text: qsTr("← Back")
                        focusPolicy: Qt.NoFocus
                        Material.roundedScale: theme.radius
                        implicitHeight: 30
                        onClicked: backend.clearSelectedBand()
                        background: Rectangle {
                            implicitWidth: backBtnLabel.implicitWidth + 20
                            implicitHeight: 30
                            radius: Math.min(theme.radius, 6)
                            color: backToResultsBtn.hovered ? root.surfaceHoverColor : root.surfaceColor
                            border.width: 1
                            border.color: root.borderColor
                        }
                        contentItem: Label {
                            id: backBtnLabel
                            text: backToResultsBtn.text
                            font.pixelSize: 12
                            color: theme.foreground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Label {
                        text: backend.selectedBandName
                        font.pixelSize: 16
                        font.bold: true
                        color: theme.foreground
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Label {
                        text: backend.selectedBandSongs.length === 1
                            ? qsTr("1 tab")
                            : qsTr("%1 tabs").arg(backend.selectedBandSongs.length)
                        font.pixelSize: 12
                        color: root.mutedColor
                    }
                }

                EmptyNotice {
                    visible: backend.selectedBandSongs.length === 0
                    message: qsTr("No tabs found for %1.").arg(backend.selectedBandName)
                }

                Repeater {
                    model: backend.selectedBandSongs
                    delegate: TabRow {
                        required property var modelData
                        entry: modelData
                        showFavorite: !!modelData.isLocal
                        onOpenClicked: root.openSongEntry(modelData)
                        onFavoriteClicked: backend.toggleFavorite(modelData.id)
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 16
                visible: backend.selectedBandKey.length === 0 && backend.searchQuery.length > 0

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    visible: backend.searchScope !== "songs" && backend.searchBands.length > 0

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: qsTr("Bands")
                            font.pixelSize: 16
                            font.bold: true
                            color: theme.foreground
                        }

                        Label {
                            text: qsTr("matching \"%1\"").arg(backend.searchQuery)
                            font.pixelSize: 12
                            color: root.mutedColor
                            elide: Text.ElideRight
                        }

                        Item { Layout.fillWidth: true }

                        Label {
                            text: backend.searchBands.length.toString()
                            font.pixelSize: 12
                            color: root.mutedColor
                        }
                    }

                    Repeater {
                        model: backend.searchBands
                        delegate: BandRow {
                            required property var modelData
                            entry: modelData
                            onOpenClicked: backend.selectBand(modelData.artist, modelData.artistKey)
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    visible: backend.searchScope !== "bands" && backend.searchSongs.length > 0

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: qsTr("Songs")
                            font.pixelSize: 16
                            font.bold: true
                            color: theme.foreground
                        }

                        Label {
                            text: qsTr("matching \"%1\"").arg(backend.searchQuery)
                            font.pixelSize: 12
                            color: root.mutedColor
                            elide: Text.ElideRight
                        }

                        Item { Layout.fillWidth: true }

                        Label {
                            text: backend.searchSongs.length.toString()
                            font.pixelSize: 12
                            color: root.mutedColor
                        }
                    }

                    Repeater {
                        model: backend.searchSongs
                        delegate: TabRow {
                            required property var modelData
                            entry: modelData
                            showFavorite: !!modelData.isLocal
                            onOpenClicked: root.openSongEntry(modelData)
                            onFavoriteClicked: backend.toggleFavorite(modelData.id)
                        }
                    }
                }

                EmptyNotice {
                    visible: backend.searchBands.length === 0 && backend.searchSongs.length === 0
                    message: backend.indexingTabs
                        ? qsTr("Still indexing ~/Tabs...")
                        : qsTr("No matching bands or songs found for \"%1\".").arg(backend.searchQuery)
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        text: qsTr("Recent Tabs")
                        font.pixelSize: 16
                        font.bold: true
                        color: theme.foreground
                    }

                    Label {
                        text: qsTr("Last 10 viewed")
                        font.pixelSize: 12
                        color: root.mutedColor
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        visible: backend.recentTabs.length > 0
                        text: backend.recentTabs.length.toString()
                        font.pixelSize: 12
                        color: root.mutedColor
                    }
                }

                EmptyNotice {
                    visible: backend.recentTabs.length === 0
                    message: qsTr("No recently viewed tabs yet. Search your local library, create a new tab, or import a Guitar Pro file.")
                }

                Repeater {
                    model: backend.recentTabs
                    delegate: TabRow {
                        required property var modelData
                        entry: modelData
                        onOpenClicked: backend.openLocalTab(modelData.id)
                        onFavoriteClicked: backend.toggleFavorite(modelData.id)
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        text: qsTr("Favorites")
                        font.pixelSize: 16
                        font.bold: true
                        color: theme.foreground
                    }

                    Label {
                        text: qsTr("Stored locally for offline access")
                        font.pixelSize: 12
                        color: root.mutedColor
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        visible: backend.favoriteTabs.length > 0
                        text: backend.favoriteTabs.length.toString()
                        font.pixelSize: 12
                        color: root.mutedColor
                    }
                }

                EmptyNotice {
                    visible: backend.favoriteTabs.length === 0
                    message: qsTr("Star any tab to keep a local offline copy here.")
                }

                Repeater {
                    model: backend.favoriteTabs
                    delegate: TabRow {
                        required property var modelData
                        entry: modelData
                        onOpenClicked: backend.openLocalTab(modelData.id)
                        onFavoriteClicked: backend.toggleFavorite(modelData.id)
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        text: qsTr("My Tabs")
                        font.pixelSize: 16
                        font.bold: true
                        color: theme.foreground
                    }

                    Label {
                        text: qsTr("Created, imported, and edited tabs")
                        font.pixelSize: 12
                        color: root.mutedColor
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        visible: backend.myTabs.length > 0
                        text: backend.myTabs.length.toString()
                        font.pixelSize: 12
                        color: root.mutedColor
                    }
                }

                EmptyNotice {
                    visible: backend.myTabs.length === 0
                    message: qsTr("No custom tabs yet. Click New Tab or Import GP to create your first tab.")
                }

                Repeater {
                    model: backend.myTabs
                    delegate: TabRow {
                        required property var modelData
                        entry: modelData
                        showDelete: true
                        onOpenClicked: backend.openLocalTab(modelData.id)
                        onFavoriteClicked: backend.toggleFavorite(modelData.id)
                        onDeleteClicked: {
                            root.pendingDeleteId = modelData.id
                            root.pendingDeleteTitle = modelData.title || qsTr("Untitled Tab")
                            deleteConfirmDialog.open()
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: deleteConfirmDialog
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
            border.color: root.borderColor
        }

        contentItem: ColumnLayout {
            spacing: 14

            Label {
                text: qsTr("Delete Tab?")
                font.pixelSize: 16
                font.bold: true
                color: theme.foreground
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Remove \"%1\" from your local library? This cannot be undone.").arg(root.pendingDeleteTitle)
                font.pixelSize: 13
                color: root.mutedColor
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Item { Layout.fillWidth: true }

                Button {
                    id: cancelDelBtn
                    text: qsTr("Cancel")
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    onClicked: deleteConfirmDialog.close()
                    background: Rectangle {
                        implicitWidth: 84
                        implicitHeight: 36
                        radius: theme.radius
                        color: cancelDelBtn.hovered ? root.surfaceHoverColor : root.surfaceColor
                        border.width: 1
                        border.color: root.borderColor
                    }
                    contentItem: Label {
                        text: cancelDelBtn.text
                        font.pixelSize: 13
                        color: theme.foreground
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    id: confirmDelBtn
                    text: qsTr("Delete")
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    onClicked: {
                        backend.deleteLocalTab(root.pendingDeleteId)
                        deleteConfirmDialog.close()
                    }
                    background: Rectangle {
                        implicitWidth: 84
                        implicitHeight: 36
                        radius: theme.radius
                        color: confirmDelBtn.hovered ? Qt.lighter(theme.colors.red, 1.08) : theme.colors.red
                    }
                    contentItem: Label {
                        text: confirmDelBtn.text
                        font.pixelSize: 13
                        font.bold: true
                        color: "white"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }
    }
}
