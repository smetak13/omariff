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

    readonly property int gridColumns: scrollArea.width >= 980 ? 3 : (scrollArea.width >= 660 ? 2 : 1)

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
        if (entry.filePath && entry.filePath.length > 0)
            backend.openIndexedTab(entry.id, entry.filePath, entry.title || "", entry.artist || "")
        else
            backend.openLocalTab(entry.id)
    }

    function scrollToSection(section) {
        let targetY = 0
        if (section === "recent")
            targetY = recentSection.y + 8
        else if (section === "favorites")
            targetY = favoritesSection.y + 8
        else if (section === "mytabs")
            targetY = myTabsSection.y + 8
        const maxY = Math.max(0, scrollArea.contentHeight - scrollArea.height)
        scrollAnim.stop()
        scrollAnim.to = Math.max(0, Math.min(maxY, targetY))
        scrollAnim.start()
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

    NumberAnimation {
        id: scrollAnim
        target: scrollArea
        property: "contentY"
        duration: 240
        easing.type: Easing.OutCubic
    }

    component ScopePill: Button {
        id: pillRoot

        required property string scopeValue
        required property string labelText

        readonly property bool active: backend.searchScope === scopeValue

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
        implicitWidth: Math.max(54, pillLabel.implicitWidth + 22)
        implicitHeight: 26
        onClicked: backend.setSearchScope(scopeValue)
        background: Rectangle {
            radius: 13
            color: pillRoot.active
                ? win.cardHoverColor
                : (pillRoot.hovered ? Qt.alpha(theme.foreground, 0.05) : "transparent")
            border.width: pillRoot.active ? 1 : 0
            border.color: win.borderColor
        }
        contentItem: Label {
            id: pillLabel
            text: pillRoot.labelText
            font.pixelSize: 12
            font.bold: pillRoot.active
            color: pillRoot.active ? theme.foreground : win.mutedColor
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component BandCard: Rectangle {
        id: bandRoot

        required property var entry
        signal openClicked()

        implicitHeight: 58
        radius: win.cardRadius
        color: bandHover.containsMouse ? win.cardHoverColor : win.cardColor
        border.width: 1
        border.color: bandHover.containsMouse ? win.accentBorder : win.borderColor

        MouseArea {
            id: bandHover
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: bandRoot.openClicked()
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 14
            spacing: 10

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Label {
                    Layout.fillWidth: true
                    text: bandRoot.entry.artist || qsTr("Unknown Band")
                    font.pixelSize: 14
                    font.bold: true
                    color: theme.foreground
                    elide: Text.ElideRight
                }

                Label {
                    text: bandRoot.entry.songCount === 1
                        ? qsTr("1 tab")
                        : qsTr("%1 tabs").arg(bandRoot.entry.songCount)
                    font.pixelSize: 11
                    font.family: "monospace"
                    color: win.mutedColor
                }
            }

            UiIcon {
                name: "chevron-right"
                size: 15
                color: bandHover.containsMouse ? theme.accent : win.mutedColor
            }
        }
    }

    component TabCard: Rectangle {
        id: cardRoot

        required property var entry
        property bool showFavorite: true
        property bool showDelete: false

        signal openClicked()
        signal favoriteClicked()
        signal deleteClicked()

        readonly property string sourceBadge: {
            if (!cardRoot.entry || !cardRoot.entry.source)
                return ""
            if (cardRoot.entry.source === "tabs-folder")
                return "~/Tabs"
            if (cardRoot.entry.source === "imported")
                return qsTr("Imported")
            return qsTr("My Tab")
        }

        implicitHeight: 92
        radius: win.cardRadius
        color: cardHover.containsMouse ? win.cardHoverColor : win.cardColor
        border.width: 1
        border.color: cardHover.containsMouse ? win.accentBorder : win.borderColor

        MouseArea {
            id: cardHover
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: cardRoot.openClicked()
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 6

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        Layout.fillWidth: true
                        text: cardRoot.entry.title || qsTr("Untitled Tab")
                        font.pixelSize: 14
                        font.bold: true
                        color: theme.foreground
                        elide: Text.ElideRight
                    }

                    Label {
                        Layout.fillWidth: true
                        text: cardRoot.entry.artist && cardRoot.entry.artist.length > 0
                            ? cardRoot.entry.artist
                            : qsTr("Unknown Artist")
                        font.pixelSize: 12
                        color: win.mutedColor
                        elide: Text.ElideRight
                    }
                }

                ToolButton {
                    id: favBtn
                    visible: cardRoot.showFavorite
                    Layout.alignment: Qt.AlignTop
                    implicitWidth: 28
                    implicitHeight: 28
                    padding: 0
                    focusPolicy: Qt.NoFocus
                    ToolTip.visible: hovered
                    ToolTip.text: cardRoot.entry.isFavorite ? qsTr("Remove from Favorites") : qsTr("Add to Favorites")
                    onClicked: cardRoot.favoriteClicked()
                    background: Rectangle {
                        radius: 14
                        color: favBtn.hovered ? Qt.alpha(theme.foreground, 0.08) : "transparent"
                    }
                    contentItem: UiIcon {
                        name: cardRoot.entry.isFavorite ? "star-fill" : "star"
                        size: 14
                        color: cardRoot.entry.isFavorite ? theme.accent : Qt.alpha(theme.foreground, 0.34)
                    }
                }

                ToolButton {
                    id: delBtn
                    visible: cardRoot.showDelete
                    Layout.alignment: Qt.AlignTop
                    implicitWidth: 28
                    implicitHeight: 28
                    padding: 0
                    opacity: cardHover.containsMouse || delBtn.hovered ? 1.0 : 0.35
                    focusPolicy: Qt.NoFocus
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Delete tab")
                    onClicked: cardRoot.deleteClicked()
                    background: Rectangle {
                        radius: 14
                        color: delBtn.hovered ? Qt.alpha(theme.colors.red, 0.16) : "transparent"
                    }
                    contentItem: UiIcon {
                        name: "trash"
                        size: 13
                        color: delBtn.hovered ? theme.colors.red : win.mutedColor
                    }
                }
            }

            Item { Layout.fillHeight: true }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    Layout.fillWidth: true
                    text: cardRoot.entry.instruments && cardRoot.entry.instruments.length > 0
                        ? cardRoot.entry.instruments.slice(0, 3).join(" · ")
                        : qsTr("Tab")
                    font.pixelSize: 11
                    font.family: "monospace"
                    color: win.mutedColor
                    elide: Text.ElideRight
                }

                Rectangle {
                    visible: cardRoot.sourceBadge.length > 0
                    implicitHeight: 20
                    implicitWidth: srcLabel.implicitWidth + 14
                    radius: 10
                    color: cardRoot.entry.source === "tabs-folder" ? win.accentTint : theme.background
                    border.width: 1
                    border.color: cardRoot.entry.source === "tabs-folder" ? win.accentBorder : win.hairlineColor

                    Label {
                        id: srcLabel
                        anchors.centerIn: parent
                        text: cardRoot.sourceBadge
                        font.pixelSize: 10
                        font.bold: cardRoot.entry.source === "tabs-folder"
                        color: cardRoot.entry.source === "tabs-folder" ? theme.accent : win.mutedColor
                    }
                }
            }
        }
    }

    component EmptyNotice: Rectangle {
        id: emptyRoot

        required property string message

        Layout.fillWidth: true
        implicitHeight: 54
        radius: win.cardRadius
        color: "transparent"
        border.width: 1
        border.color: win.hairlineColor

        Label {
            anchors.fill: parent
            anchors.leftMargin: 18
            anchors.rightMargin: 18
            text: emptyRoot.message
            font.pixelSize: 13
            color: win.mutedColor
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    component SectionHeader: RowLayout {
        id: hdr

        property string titleText: ""
        property string metaText: ""

        Layout.fillWidth: true
        spacing: 8

        Label {
            text: hdr.titleText.toUpperCase()
            font.pixelSize: 11
            font.bold: true
            font.letterSpacing: 0.8
            color: win.mutedColor
        }

        Item { Layout.fillWidth: true }

        Label {
            visible: hdr.metaText.length > 0
            text: hdr.metaText
            font.pixelSize: 11
            font.family: "monospace"
            color: win.mutedColor
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            color: theme.background

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: win.hairlineColor
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 24
                anchors.rightMargin: 24
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 440
                    Layout.minimumWidth: 180
                    implicitHeight: 38
                    radius: 19
                    color: win.cardColor
                    border.width: 1
                    border.color: searchField.activeFocus ? theme.accent : win.borderColor

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 10
                        spacing: 8

                        UiIcon {
                            name: "search"
                            size: 15
                            color: searchField.activeFocus ? theme.accent : win.mutedColor
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            Label {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.right: parent.right
                                visible: searchField.text.length === 0
                                text: qsTr("Search local tabs, bands, songs…")
                                color: win.mutedColor
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }

                            TextInput {
                                id: searchField
                                anchors.fill: parent
                                color: theme.foreground
                                selectionColor: theme.accent
                                selectedTextColor: theme.accentForeground
                                font.pixelSize: 13
                                verticalAlignment: TextInput.AlignVCenter
                                clip: true
                                onTextChanged: searchDebounce.restart()
                                onAccepted: root.submitSearch()
                            }
                        }

                        ToolButton {
                            id: clearSearchBtn
                            visible: searchField.text.length > 0 || backend.searchQuery.length > 0 || backend.selectedBandKey.length > 0
                            implicitWidth: 24
                            implicitHeight: 24
                            padding: 0
                            focusPolicy: Qt.NoFocus
                            onClicked: root.clearSearch()
                            background: Rectangle {
                                radius: 12
                                color: clearSearchBtn.hovered ? Qt.alpha(theme.foreground, 0.1) : "transparent"
                            }
                            contentItem: UiIcon {
                                name: "close"
                                size: 12
                                color: win.mutedColor
                            }
                        }

                        Rectangle {
                            visible: searchField.text.length === 0
                            implicitHeight: 22
                            implicitWidth: hintLabel.implicitWidth + 12
                            radius: 11
                            color: win.railColor
                            border.width: 1
                            border.color: win.hairlineColor

                            Label {
                                id: hintLabel
                                anchors.centerIn: parent
                                text: "Ctrl+K"
                                font.pixelSize: 10
                                font.family: "monospace"
                                color: win.mutedColor
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.preferredHeight: 34
                    Layout.preferredWidth: scopeRow.implicitWidth + 8
                    radius: 17
                    color: win.railColor
                    border.width: 1
                    border.color: win.hairlineColor

                    RowLayout {
                        id: scopeRow
                        anchors.centerIn: parent
                        spacing: 2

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
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    id: importGpBtn
                    enabled: !backend.importingTab
                    focusPolicy: Qt.NoFocus
                    implicitWidth: importRow.implicitWidth + 28
                    implicitHeight: 36
                    padding: 0
                    topInset: 0
                    bottomInset: 0
                    leftInset: 0
                    rightInset: 0
                    onClicked: root.importRequested()
                    background: Rectangle {
                        radius: 18
                        color: importGpBtn.hovered ? win.cardHoverColor : win.cardColor
                        border.width: 1
                        border.color: win.borderColor
                    }
                    contentItem: Item {
                        RowLayout {
                            id: importRow
                            anchors.centerIn: parent
                            spacing: 6

                            UiIcon {
                                Layout.alignment: Qt.AlignVCenter
                                name: "upload"
                                size: 14
                                color: theme.foreground
                            }

                            Label {
                                Layout.alignment: Qt.AlignVCenter
                                text: backend.importingTab ? qsTr("Importing…") : qsTr("Import")
                                font.pixelSize: 12
                                font.bold: true
                                color: theme.foreground
                            }
                        }
                    }
                }

                Button {
                    id: newTabBtn
                    focusPolicy: Qt.NoFocus
                    implicitWidth: newTabRow.implicitWidth + 28
                    implicitHeight: 36
                    padding: 0
                    topInset: 0
                    bottomInset: 0
                    leftInset: 0
                    rightInset: 0
                    onClicked: root.newTabRequested()
                    background: Rectangle {
                        radius: 18
                        color: newTabBtn.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                    }
                    contentItem: Item {
                        RowLayout {
                            id: newTabRow
                            anchors.centerIn: parent
                            spacing: 6

                            UiIcon {
                                Layout.alignment: Qt.AlignVCenter
                                name: "plus"
                                size: 14
                                color: theme.accentForeground
                            }

                            Label {
                                Layout.alignment: Qt.AlignVCenter
                                text: qsTr("New Tab")
                                font.pixelSize: 12
                                font.bold: true
                                color: theme.accentForeground
                            }
                        }
                    }
                }
            }
        }

        Flickable {
            id: scrollArea
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: contentColumn.implicitHeight + 56
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            ColumnLayout {
                id: contentColumn
                width: Math.min(scrollArea.width - 48, 1120)
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 24
                spacing: 28

                RowLayout {
                    Layout.fillWidth: true
                    visible: backend.indexingTabs || backend.tabsFolderAvailable

                    Item { Layout.fillWidth: true }

                    Rectangle {
                        implicitHeight: 24
                        implicitWidth: indexRow.implicitWidth + 18
                        radius: 12
                        color: win.cardColor
                        border.width: 1
                        border.color: win.hairlineColor

                        RowLayout {
                            id: indexRow
                            anchors.centerIn: parent
                            spacing: 6

                            Rectangle {
                                Layout.preferredWidth: 6
                                Layout.preferredHeight: 6
                                radius: 3
                                color: backend.indexingTabs ? theme.accent : theme.colors.green
                            }

                            Label {
                                text: backend.indexingTabs
                                    ? qsTr("Indexing ~/Tabs…")
                                    : qsTr("%1 tabs · %2 bands indexed")
                                        .arg(backend.indexedTabCount)
                                        .arg(backend.indexedBandCount)
                                font.pixelSize: 11
                                font.family: "monospace"
                                color: win.mutedColor
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    visible: backend.selectedBandKey.length > 0

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Button {
                            id: backToResultsBtn
                            focusPolicy: Qt.NoFocus
                            implicitWidth: backRow.implicitWidth + 22
                            implicitHeight: 32
                            padding: 0
                            topInset: 0
                            bottomInset: 0
                            leftInset: 0
                            rightInset: 0
                            onClicked: backend.clearSelectedBand()
                            background: Rectangle {
                                radius: 16
                                color: backToResultsBtn.hovered ? win.cardHoverColor : win.cardColor
                                border.width: 1
                                border.color: win.borderColor
                            }
                            contentItem: Item {
                                RowLayout {
                                    id: backRow
                                    anchors.centerIn: parent
                                    spacing: 4

                                    UiIcon {
                                        Layout.alignment: Qt.AlignVCenter
                                        name: "back"
                                        size: 14
                                        color: theme.foreground
                                    }

                                    Label {
                                        Layout.alignment: Qt.AlignVCenter
                                        text: qsTr("Back")
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: theme.foreground
                                    }
                                }
                            }
                        }

                        Label {
                            text: backend.selectedBandName
                            font.pixelSize: 18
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
                            font.family: "monospace"
                            color: win.mutedColor
                        }
                    }

                    EmptyNotice {
                        visible: backend.selectedBandSongs.length === 0
                        message: qsTr("No tabs found for %1.").arg(backend.selectedBandName)
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: root.gridColumns
                        columnSpacing: 12
                        rowSpacing: 12

                        Repeater {
                            model: backend.selectedBandSongs
                            delegate: TabCard {
                                required property var modelData
                                Layout.fillWidth: true
                                entry: modelData
                                showFavorite: !!modelData.isLocal
                                onOpenClicked: root.openSongEntry(modelData)
                                onFavoriteClicked: backend.toggleFavorite(modelData.id)
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 20
                    visible: backend.selectedBandKey.length === 0 && backend.searchQuery.length > 0

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        visible: backend.searchScope !== "songs" && backend.searchBands.length > 0

                        SectionHeader {
                            titleText: qsTr("Bands matching \"%1\"").arg(backend.searchQuery)
                            metaText: String(backend.searchBands.length)
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            columns: root.gridColumns
                            columnSpacing: 12
                            rowSpacing: 12

                            Repeater {
                                model: backend.searchBands
                                delegate: BandCard {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    entry: modelData
                                    onOpenClicked: backend.selectBand(modelData.artist, modelData.artistKey)
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        visible: backend.searchScope !== "bands" && backend.searchSongs.length > 0

                        SectionHeader {
                            titleText: qsTr("Songs matching \"%1\"").arg(backend.searchQuery)
                            metaText: String(backend.searchSongs.length)
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            columns: root.gridColumns
                            columnSpacing: 12
                            rowSpacing: 12

                            Repeater {
                                model: backend.searchSongs
                                delegate: TabCard {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    entry: modelData
                                    showFavorite: !!modelData.isLocal
                                    onOpenClicked: root.openSongEntry(modelData)
                                    onFavoriteClicked: backend.toggleFavorite(modelData.id)
                                }
                            }
                        }
                    }

                    EmptyNotice {
                        visible: backend.searchBands.length === 0 && backend.searchSongs.length === 0
                        message: backend.indexingTabs
                            ? qsTr("Still indexing ~/Tabs…")
                            : qsTr("No matching bands or songs found for \"%1\".").arg(backend.searchQuery)
                    }
                }

                ColumnLayout {
                    id: recentSection
                    Layout.fillWidth: true
                    spacing: 12

                    SectionHeader {
                        titleText: qsTr("Recent Tabs")
                        metaText: qsTr("%1 of 10").arg(backend.recentTabs.length)
                    }

                    EmptyNotice {
                        visible: backend.recentTabs.length === 0
                        message: qsTr("No recently viewed tabs yet. Search your library, create a new tab, or import a Guitar Pro file.")
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        visible: backend.recentTabs.length > 0
                        columns: root.gridColumns
                        columnSpacing: 12
                        rowSpacing: 12

                        Repeater {
                            model: backend.recentTabs
                            delegate: TabCard {
                                required property var modelData
                                Layout.fillWidth: true
                                entry: modelData
                                onOpenClicked: backend.openLocalTab(modelData.id)
                                onFavoriteClicked: backend.toggleFavorite(modelData.id)
                            }
                        }
                    }
                }

                ColumnLayout {
                    id: favoritesSection
                    Layout.fillWidth: true
                    spacing: 12

                    SectionHeader {
                        titleText: qsTr("Favorites")
                        metaText: backend.favoriteTabs.length > 0
                            ? qsTr("%1 offline").arg(backend.favoriteTabs.length)
                            : ""
                    }

                    EmptyNotice {
                        visible: backend.favoriteTabs.length === 0
                        message: qsTr("Star any tab to keep a local offline copy here.")
                    }

                    Flow {
                        Layout.fillWidth: true
                        visible: backend.favoriteTabs.length > 0
                        spacing: 8

                        Repeater {
                            model: backend.favoriteTabs
                            delegate: Rectangle {
                                id: favChip
                                required property var modelData

                                implicitHeight: 36
                                implicitWidth: Math.min(360, favChipRow.implicitWidth + 22)
                                radius: 18
                                color: favChipMouse.containsMouse ? win.cardHoverColor : win.cardColor
                                border.width: 1
                                border.color: favChipMouse.containsMouse ? win.accentBorder : win.borderColor

                                MouseArea {
                                    id: favChipMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.openLocalTab(favChip.modelData.id)
                                }

                                RowLayout {
                                    id: favChipRow
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 8
                                    spacing: 8

                                    Label {
                                        Layout.fillWidth: true
                                        text: (favChip.modelData.artist && favChip.modelData.artist.length > 0
                                            ? favChip.modelData.artist + " — "
                                            : "") + (favChip.modelData.title || qsTr("Untitled Tab"))
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: theme.foreground
                                        elide: Text.ElideRight
                                    }

                                    ToolButton {
                                        id: favChipBtn
                                        implicitWidth: 22
                                        implicitHeight: 22
                                        padding: 0
                                        focusPolicy: Qt.NoFocus
                                        ToolTip.visible: hovered
                                        ToolTip.text: qsTr("Remove from Favorites")
                                        onClicked: backend.toggleFavorite(favChip.modelData.id)
                                        background: Rectangle {
                                            radius: 11
                                            color: favChipBtn.hovered ? Qt.alpha(theme.foreground, 0.08) : "transparent"
                                        }
                                        contentItem: UiIcon {
                                            name: "star-fill"
                                            size: 12
                                            color: theme.accent
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    id: myTabsSection
                    Layout.fillWidth: true
                    spacing: 12

                    SectionHeader {
                        titleText: qsTr("My Tabs")
                        metaText: backend.myTabs.length > 0
                            ? String(backend.myTabs.length)
                            : ""
                    }

                    EmptyNotice {
                        visible: backend.myTabs.length === 0
                        message: qsTr("No custom tabs yet. Click New Tab or Import to create your first tab.")
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        visible: backend.myTabs.length > 0
                        columns: root.gridColumns
                        columnSpacing: 12
                        rowSpacing: 12

                        Repeater {
                            model: backend.myTabs
                            delegate: TabCard {
                                required property var modelData
                                Layout.fillWidth: true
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
        }
    }

    Dialog {
        id: deleteConfirmDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent ? parent.width - 48 : 420, 420)
        modal: true
        padding: 22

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
                text: qsTr("Delete Tab?")
                font.pixelSize: 17
                font.bold: true
                color: theme.foreground
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Remove \"%1\" from your local library? This cannot be undone.").arg(root.pendingDeleteTitle)
                font.pixelSize: 13
                color: win.mutedColor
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
                        radius: 18
                        color: cancelDelBtn.hovered ? win.cardHoverColor : win.cardColor
                        border.width: 1
                        border.color: win.borderColor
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
                        implicitWidth: 88
                        implicitHeight: 36
                        radius: 18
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
