// SPDX-License-Identifier: Apache-2.0
// The Registers screen: every register of the map as a row (RegisterRow: the name, a small live trend, the value and
// its unit, its line's colour while it is on the chart), in sections by group (each group's header in the list over its
// rows; none is kept over the rows: on a phone it covered the row under it, its value cut), the values live while the
// link is up (PhoneSession.registerList, RegisterModel's values copied once a frame). A tap on a row opens the register's
// sheet (Main.qml: its value, trend, Plot, Pin, Copy and Write). A search field at the top (the desktop's search: name,
// description, group, unit or address), its magnifier and its clear cross drawn; how many registers show, quietly at the
// list's foot. While no link is up a slim strip over the list's foot says so: with the last device by its name, a
// Connect that takes it up again at one tap and "Other…" for the Connect drawer; with none yet, a button to the drawer. No row
// moves for it, and the last values stay (greyed). With no map, or
// a search that finds nothing, the screen says so with one button (the drawer, or clearing the search). What a sheet's
// Plot, Pin or Copy did shows a moment at the bottom too.
// Each group folds (the owner): its header, slim, with how many registers it holds, is a button with a drawn chevron at
// its end ("v" open, ">" folded, mirrored in Arabic); folded, its rows go (a short fold of their height). The folds are
// kept per map (PhoneSession.foldedGroups); a search shows its matches in every group, the folds left as they were for
// when it is cleared. A folded group's registers are polled as any.
// A long press on a row (or Pin in its sheet) pins the register as a tile over the list (PinTile): two columns upright,
// more across, in the order they were pinned; the tiles scroll with the list, the search stops at the top. No pin: no
// tile and no empty space.
// With perf (phone_app.h) a bar runs at the top, so the window draws every frame and the speed line times frames.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

Item {
    id: screen
    property bool perf: false
    readonly property var registers: PhoneSession.registerList
    // in landscape the cards keep a phone's width, in the middle: a card 900 wide reads as a stretched line
    readonly property real columnWidth: 640
    // across (760 x 384 on the owner's phone, beside the rail): the search 40 high, the rows one line 42 high
    // (RegisterRow's compact), so five rows show with their groups' headers (36, they fold)
    readonly property bool wide: width > height
    readonly property var seriesColours: PhoneTheme.series
    readonly property var folds: PhoneSession.foldedGroups
    readonly property bool searching: registers.search.length > 0
    // the pinned registers' tiles over the list; while a search is typed (its field in use) they make room for its matches
    readonly property bool tiled: PhoneSession.pins.count > 0 && !searching && !searchField.activeFocus
    // the line about pinning: in the first run that has values to pin, gone with that run or the first pin
    property bool hintDue: false
    Component.onCompleted: hintDue = !PhoneSession.pinHintSeen
    // a long press on a row or a tile
    function togglePin(source) {
        const on = !PhoneSession.pinned(source)
        const name = PhoneSession.registerList.entry(source).name
        if (PhoneSession.setPin(source, on))
            screen.showNotice(on ? qsTr("%1 pinned at the top").arg(name) : qsTr("%1 unpinned").arg(name))
    }
    // a tap's fold moves the rows' height; rows the list reuses while it scrolls take theirs at once
    property bool foldMoving: false
    Timer {
        id: foldMotion
        interval: 450
        onTriggered: screen.foldMoving = false
    }
    function toggleFold(group) {
        screen.foldMoving = PhoneSession.motion
        foldMotion.restart()
        PhoneSession.setGroupFolded(group, screen.folds.indexOf(group) < 0)
    }

    // a back clears a search first (Main.qml)
    function clearSearch() { searchField.text = "" }

    signal connectAsked()
    // the last device, which one tap cannot connect to: it wants its token, or is not plugged in (Main.qml)
    signal lastAsked()
    signal sheetAsked(int source)

    function showNotice(text) {
        noticeText.text = PhoneTheme.breakable(text)
        notice.opacity = 1
        noticeTimer.restart()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // perf: frames drawn all the time, not only when something moves
        Item {
            id: runnerTrack
            objectName: "perfRunner"
            Layout.fillWidth: true
            visible: screen.perf
            implicitHeight: 3
            clip: true
            Rectangle {
                width: 48
                height: 3
                color: PhoneTheme.accent
                NumberAnimation on x {
                    running: screen.perf
                    from: -48
                    to: runnerTrack.width
                    duration: 1500
                    loops: Animation.Infinite
                }
            }
        }

        // the list, and over it the bar with the search (at its foot the strip that says there is no link). Without tiles the bar
        // stands over the list; with them it lies between the tiles and the rows and moves with both, until it stops at
        // the top: the tiles scroll away, the search stays at hand
        Item {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ListView {
                id: list
                objectName: "registerList"
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                // with tiles the bar is among the list's content (its room is kept over the rows) until it stops at the top
                anchors.topMargin: screen.tiled ? 0 : topBar.height
                width: Math.min(parent.width, screen.columnWidth)
                clip: true
                model: screen.registers
                reuseItems: true
                boundsBehavior: Flickable.DragOverBounds
                ScrollIndicator.vertical: ScrollIndicator {}
                // room over the rows for the pinned registers' tiles and, with them, for the bar (tilesArea)
                topMargin: tilesArea.height
                // how far down from its top, the tiles counted
                readonly property real scrolled: contentY - originY + topMargin
                // at its top it stays there as the tiles come, go or grow: it would keep its rows where they were, a new
                // tile out of sight over them
                property real marginWas: 0
                property bool tiledWas: false
                onTopMarginChanged: {
                    const atTop = !moving && contentY - originY + marginWas < 4
                    marginWas = topMargin
                    // further down no row moves: with tiles the list reaches up under the bar, by the bar's height
                    const under = screen.tiled === tiledWas ? 0 : screen.tiled ? -topBar.height : topBar.height
                    tiledWas = screen.tiled
                    if (atTop) toTop()
                    else contentY += under
                }
                function toTop() { contentY = originY - topMargin }
                // the phone turned: the rows are of another height then, so the list's place is kept by its first whole row
                // in view, as far from the view's top as it was (in rows); at its top it stays there. Placed again at each step of
                // the turn's layout, for as long as it takes; a finger ends that
                property var kept: null
                readonly property bool across: screen.wide
                onAcrossChanged: hold(across ? 48 : 42) // the rows' height before
                // another language too: with the other direction the list is laid out again
                Connections {
                    target: PhoneLanguage
                    function onApplying() { list.hold(list.across ? 42 : 48) }
                }
                function hold(rowHeight) {
                    if (scrolled < 4) {
                        kept = { index: -1, offset: 0 }
                    } else {
                        const under = screen.tiled ? topBar.y + topBar.height : 0
                        let first = null
                        for (const item of contentItem.children) {
                            if (item.source === undefined || !item.visible || item.y < contentY + under - 0.5) continue
                            if (first === null || item.y < first.y) first = item
                        }
                        if (first === null) return
                        kept = { index: screen.registers.rowOf(first.source), offset: (first.y - contentY - under) / rowHeight }
                    }
                    Qt.callLater(keepPlace)
                    keeping.restart()
                }
                onHeightChanged: if (kept) Qt.callLater(keepPlace)
                onMovementStarted: kept = null
                Timer {
                    id: keeping
                    interval: 300
                    onTriggered: {
                        list.keepPlace()
                        list.kept = null
                    }
                }
                function keepPlace() {
                    if (kept === null) return
                    if (kept.index < 0) {
                        toTop()
                        return
                    }
                    forceLayout()
                    if (!itemAtIndex(kept.index)) positionViewAtIndex(kept.index, ListView.Beginning)
                    const item = itemAtIndex(kept.index)
                    if (!item) return
                    const under = screen.tiled ? topBar.height : 0
                    const last = Math.max(originY - topMargin, originY + contentHeight - height)
                    contentY = Math.min(last, Math.max(originY - topMargin, item.y - under - kept.offset * item.height))
                }
                Connections {
                    target: screen.registers
                    // another search or map: from the top, tiles and all
                    function onModelReset() { Qt.callLater(list.toTop) }
                }

                // the pinned registers' tiles, then the bar's room; or the hint about pinning, once. It scrolls with the rows
                Item {
                    id: tilesArea
                    parent: list.contentItem
                    y: list.originY - height
                    readonly property real tilesHeight: screen.tiled ? tiles.height + 10 : 0
                    width: list.width
                    height: screen.tiled ? tilesHeight + topBar.height : pinHint.visible ? pinHint.height : 0
                    Grid {
                        id: tiles
                        objectName: "pinTiles"
                        x: 12
                        y: 10
                        width: parent.width - 24
                        visible: screen.tiled
                        columnSpacing: 10
                        rowSpacing: 10
                        // two upright, as many as fit across
                        columns: Math.max(2, Math.floor((width + columnSpacing) / (144 + columnSpacing)))
                        readonly property real tileWidth: (width - (columns - 1) * columnSpacing) / columns
                        Repeater {
                            // none while they are hidden: a search with many registers has nothing to keep up with
                            model: screen.tiled ? PhoneSession.pins : null
                            PinTile {
                                width: tiles.tileWidth
                                compact: screen.wide
                                seriesColours: screen.seriesColours
                                inView: y + height > list.scrolled - 10
                                onOpened: source => screen.sheetAsked(source)
                                onHeld: source => screen.togglePin(source)
                            }
                        }
                    }
                    Label {
                        id: pinHint
                        objectName: "pinHint"
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        height: 26
                        // once there, it stays with the link lost: it going would move the rows
                        visible: screen.hintDue && (PhoneSession.connected || PhoneSession.valuesKept) && PhoneSession.pins.count === 0 && !screen.searching
                        verticalAlignment: Text.AlignVCenter
                        horizontalAlignment: Text.AlignLeft
                        text: qsTr("Hold a register to pin it at the top")
                        color: PhoneTheme.muted
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        onVisibleChanged: if (visible) PhoneSession.pinHintSeen = true
                    }
                }

                section.property: "group"
                section.criteria: ViewSection.FullString
                // the group's name over its rows, on the window's background, the rows on the surface, so each group reads
                // as a panel of its own. In the list only, not kept at the view's top: a header kept there lay over the
                // rows passing under it and cut their values (the owner's phone). Slim, as wide as the list: the whole
                // header folds the group or opens it, its count and a chevron at its end; while a search is typed it is
                // a header alone
                section.labelPositioning: ViewSection.InlineLabels
                section.delegate: Rectangle {
                    id: head
                    required property string section
                    readonly property bool named: section.length > 0
                    readonly property bool folded: named && !screen.searching && screen.folds.indexOf(section) >= 0
                    objectName: "groupHeader"
                    width: ListView.view.width
                    height: named ? screen.wide ? 36 : 40 : 4
                    color: PhoneTheme.bg
                    Accessible.role: Accessible.Button
                    Accessible.name: head.folded ? qsTr("Open %1").arg(head.section) : qsTr("Fold %1").arg(head.section)
                    Accessible.onPressAction: if (head.named && !screen.searching) screen.toggleFold(head.section)
                    PressTint {
                        pressed: headTap.pressed && head.named && !screen.searching
                    }
                    Label {
                        id: groupName
                        objectName: "regGroup"
                        anchors.left: parent.left
                        anchors.right: groupCount.left
                        anchors.leftMargin: 16
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignLeft
                        text: head.section
                        color: PhoneTheme.muted
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    // how many registers it holds (not over a search's matches: they are the foot's to count)
                    Label {
                        id: groupCount
                        objectName: "regGroupCount"
                        anchors.right: chevron.left
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        visible: head.named && !screen.searching
                        text: PhoneSession.groupSize(head.section)
                        color: PhoneTheme.muted
                        font.pixelSize: 13
                        font.features: { "tnum": 1 }
                    }
                    // "v" open, ">" folded (in Arabic "<": the start is at the right)
                    PhoneIcon {
                        id: chevron
                        objectName: "groupChevron"
                        anchors.right: parent.right
                        anchors.rightMargin: 12
                        anchors.verticalCenter: parent.verticalCenter
                        visible: head.named && !screen.searching
                        kind: !head.folded ? "down" : Qt.application.layoutDirection === Qt.RightToLeft ? "back" : "next"
                        size: 16
                        color: PhoneTheme.muted
                    }
                    TapHandler {
                        id: headTap
                        enabled: head.named && !screen.searching
                        onTapped: screen.toggleFold(head.section)
                    }
                }

                delegate: RegisterRow {
                    width: ListView.view.width
                    compact: screen.wide
                    seriesColours: screen.seriesColours
                    inView: y + height > list.contentY && y < list.contentY + list.height
                    folded: !screen.searching && screen.folds.indexOf(group) >= 0
                    foldMotion: screen.foldMoving
                    // the list takes the focus from the search field first: a closed sheet gives it back to what had it,
                    // and the field's keyboard came up again over the list
                    onOpened: source => {
                        if (searchField.activeFocus) list.forceActiveFocus()
                        screen.sheetAsked(source)
                    }
                    onHeld: source => screen.togglePin(source)
                }

                // how many registers show, quietly at the list's foot
                footer: Item {
                    width: ListView.view.width
                    height: screen.registers.count > 0 ? Math.max(56, offline.height) : 0
                    Label {
                        objectName: "registerCount"
                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, parent.width - 32)
                        visible: screen.registers.count > 0
                        text: screen.registers.count === screen.registers.total
                              ? qsTr("registers: %1").arg(screen.registers.total)
                              : qsTr("registers: %1 of %2").arg(screen.registers.count).arg(screen.registers.total)
                        color: PhoneTheme.muted
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                }
            }
            Rectangle {
                id: topBar
                objectName: "registersBar"
                width: parent.width
                height: bar.implicitHeight
                y: screen.tiled ? Math.max(0, tilesArea.tilesHeight - list.scrolled) : 0
                color: PhoneTheme.bg
                ColumnLayout {
                    id: bar
                    width: parent.width
                    spacing: 0

                    // the search field: a rounded bar, the magnifier at its start, the clear cross at its end while it holds text
                    Rectangle {
                        id: searchBox
                        objectName: "searchBox"
                        Layout.fillWidth: true
                        Layout.maximumWidth: screen.columnWidth - 24
                        Layout.alignment: Qt.AlignHCenter
                        Layout.leftMargin: 12
                        Layout.rightMargin: 12
                        Layout.topMargin: screen.wide ? 4 : 8
                        Layout.bottomMargin: 4
                        implicitHeight: screen.wide ? 40 : 48
                        radius: 8
                        color: PhoneTheme.surface2
                        border.color: searchField.activeFocus ? PhoneTheme.accent : PhoneTheme.border
                        border.width: searchField.activeFocus ? 2 : 1

                        PhoneIcon {
                            objectName: "searchIcon"
                            anchors.left: parent.left
                            anchors.leftMargin: 14
                            anchors.verticalCenter: parent.verticalCenter
                            kind: "search"
                            size: 22
                            color: PhoneTheme.muted
                        }
                        TextInput {
                            id: searchField
                            objectName: "registerSearch"
                            anchors.left: parent.left
                            anchors.right: clearButton.visible ? clearButton.left : parent.right
                            anchors.leftMargin: 48
                            anchors.rightMargin: clearButton.visible ? 0 : 16
                            anchors.verticalCenter: parent.verticalCenter
                            horizontalAlignment: Text.AlignLeft
                            color: PhoneTheme.text
                            selectionColor: PhoneTheme.accentFill
                            selectedTextColor: "white"
                            font.pixelSize: 16
                            clip: true
                            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                            onTextChanged: screen.registers.search = text
                            Accessible.role: Accessible.EditableText
                            Accessible.name: placeholder.text
                        }
                        Label {
                            id: placeholder
                            objectName: "searchPlaceholder"
                            anchors.left: searchField.left
                            anchors.right: searchField.right
                            anchors.verticalCenter: parent.verticalCenter
                            horizontalAlignment: Text.AlignLeft
                            visible: searchField.text.length === 0
                            text: qsTr("Search: name, unit, address")
                            color: PhoneTheme.muted
                            font.pixelSize: 16
                            elide: Text.ElideRight
                        }
                        // a cross drawn, not a character: a phone's font may not have one
                        ToolButton {
                            id: clearButton
                            objectName: "searchClear"
                            // a press: a rounded square's flat tint, not Material's circle
                            background: Item {
                                implicitWidth: 48
                                implicitHeight: 48
                                PressTint {
                                    anchors.margins: 4
                                    radius: 8
                                    pressed: parent.parent ? parent.parent.down : false
                                }
                            }
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            width: 48
                            height: 48
                            visible: searchField.text.length > 0
                            Accessible.name: qsTr("Clear")
                            onClicked: searchField.text = ""
                            contentItem: Item {
                                PhoneIcon {
                                    objectName: "clearIcon"
                                    anchors.centerIn: parent
                                    kind: "clear"
                                    size: 20
                                    color: PhoneTheme.muted
                                }
                            }
                        }
                    }
                }
            }

            // no link: a slim strip over the list's foot saying so, and the way to the drawer. Over the list, which keeps its
            // place under it (the footer has the strip's room, so the last row is never behind it): it comes and goes and
            // no row moves. A link lost for a moment does not bring it: the header says that at once
            Rectangle {
                id: offline
                objectName: "registersOffline"
                readonly property bool trying: PhoneSession.state !== PhoneSession.Off && PhoneSession.state !== PhoneSession.Closed
                readonly property bool due: !PhoneSession.connected && screen.registers.total > 0 && (!trying || tryingLong)
                property bool tryingLong: false
                // the device connected to last, offered by its name; not while a try goes on, nor while the app waits for it
                // to be plugged in
                readonly property var last: PhoneSession.recents.length > 0 ? PhoneSession.recents[0] : null
                readonly property bool known: last !== null && !trying && PhoneSession.waitingFor.length === 0
                // it was the one tried and refused, or lost: why
                readonly property bool lastFailed: known && PhoneSession.state === PhoneSession.Closed
                        && (last.usb ? !PhoneSession.tcp
                                     : PhoneSession.tcp && last.host === PhoneSession.host && last.port === PhoneSession.port)
                readonly property string lastWhere: !known ? ""
                        : !last.usb ? qsTr("Not connected · %1").arg(last.host)
                        : last.plugged ? qsTr("Not connected · %1").arg("USB " + last.ids)
                                       : qsTr("USB %1, not plugged in").arg(last.ids)
                // a board plugged in or out shows here too
                Timer {
                    interval: 2000
                    repeat: true
                    running: offline.due && offline.known && offline.last.usb && Qt.application.state === Qt.ApplicationActive
                    onTriggered: PhoneSession.refreshPorts()
                }
                Timer {
                    interval: 2000
                    running: !PhoneSession.connected && offline.trying
                    onTriggered: offline.tryingLong = true
                }
                Connections {
                    target: PhoneSession
                    function onLinkChanged() { if (PhoneSession.connected) offline.tryingLong = false }
                }
                // at the start as it is, no fade
                property bool settled: false
                Component.onCompleted: Qt.callLater(() => offline.settled = true)
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                width: Math.min(parent.width, screen.columnWidth)
                implicitHeight: Math.max(56, offlineRow.implicitHeight + 12)
                opacity: due ? 1 : 0
                visible: opacity > 0
                Behavior on opacity {
                    enabled: offline.settled && PhoneSession.motion
                    NumberAnimation { duration: 180 }
                }
                color: PhoneTheme.surface
                // apart from the rows it lies over
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 1
                    color: PhoneTheme.control
                }
                // a tap on it is not the row's under it
                MouseArea {
                    anchors.fill: parent
                    enabled: offline.due
                }
                RowLayout {
                    id: offlineRow
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 16
                    anchors.rightMargin: 8
                    spacing: 12
                    Rectangle {
                        objectName: "offlineDot"
                        Layout.alignment: Qt.AlignVCenter
                        implicitWidth: 8
                        implicitHeight: 8
                        radius: 2
                        color: offline.trying ? PhoneTheme.warn : PhoneTheme.muted
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label {
                            objectName: offline.known ? "offlineDevice" : "offlineTitle"
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            text: !offline.known ? PhoneSession.pillText
                                  : offline.last.name.length > 0 ? offline.last.name : offline.last.usb ? offline.last.ids : offline.last.host
                            color: PhoneTheme.text
                            font.pixelSize: 14
                            font.weight: Font.Medium
                            elide: Text.ElideRight
                        }
                        Label {
                            objectName: "offlineText"
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            text: offline.lastFailed && PhoneSession.linkText.length > 0 ? PhoneTheme.breakable(PhoneSession.linkText)
                                  : offline.known ? offline.lastWhere
                                  : PhoneSession.waitingFor.length > 0
                                  ? qsTr("Connects by itself once %1 is plugged in.").arg(PhoneSession.waitingFor)
                                  : PhoneSession.valuesKept ? qsTr("The last values stay until the link is back.")
                                                            : qsTr("The values show once the link is up.")
                            color: offline.lastFailed ? PhoneTheme.bad : PhoneTheme.muted
                            font.pixelSize: 12
                            wrapMode: Text.Wrap
                            maximumLineCount: 3
                            elide: Text.ElideRight
                        }
                    }
                    Button {
                        objectName: "registersOther"
                        Material.roundedScale: Material.SmallScale
                        Layout.preferredHeight: 48
                        Layout.rightMargin: -6
                        leftPadding: 8
                        rightPadding: 8
                        visible: offline.known
                        flat: true
                        Material.foreground: PhoneTheme.accent
                        text: qsTr("Other…")
                        Accessible.name: qsTr("Another device: open Connect")
                        onClicked: screen.connectAsked()
                    }
                    Button {
                        objectName: "registersConnect"
                        Material.roundedScale: Material.SmallScale
                        Layout.preferredHeight: 48
                        text: offline.known ? qsTr("Connect") : qsTr("Connect…")
                        highlighted: true
                        Material.accent: PhoneTheme.accentFill
                        onClicked: {
                            if (!offline.known) screen.connectAsked()
                            else if (!PhoneSession.connectLast()) screen.lastAsked()
                        }
                    }
                }
            }
        }
    }

    // nothing to show: no map (the way to the drawer), or a search that matches nothing (the way back to all)
    EmptyState {
        objectName: "registersEmptyState"
        prefix: "registersEmpty"
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 320)
        visible: screen.registers.count === 0
        icon: screen.registers.total === 0 ? "registers" : "search"
        title: screen.registers.total === 0 ? qsTr("No registers") : qsTr("No match")
        text: screen.registers.total === 0 ? qsTr("Choose a map in the Connect drawer.")
                                           : qsTr("No register matches \"%1\".").arg(screen.registers.search)
        action: screen.registers.total === 0 ? qsTr("Open the Connect drawer") : qsTr("Clear the search")
        onActed: {
            if (screen.registers.total === 0) screen.connectAsked()
            else searchField.text = ""
        }
    }

    // what a sheet's Plot or Copy did, a moment over the list's foot (a snackbar: the text colour's panel, the surface's text)
    Rectangle {
        id: notice
        objectName: "registerNotice"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        // over the strip and its button, not on them
        anchors.bottomMargin: offline.visible ? offline.height + 8 : 16
        width: Math.min(parent.width - 32, noticeText.implicitWidth + 32)
        height: noticeText.implicitHeight + 28
        radius: 8
        color: PhoneTheme.text
        opacity: 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
        Label {
            id: noticeText
            objectName: "registerNoticeText"
            anchors.fill: parent
            anchors.margins: 14
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            color: PhoneTheme.surface
            font.pixelSize: 14
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
        }
        Timer {
            id: noticeTimer
            interval: 4000
            onTriggered: notice.opacity = 0
        }
    }
    Connections {
        target: PhoneSession
        function onNotice(text) { screen.showNotice(text) }
    }
}
