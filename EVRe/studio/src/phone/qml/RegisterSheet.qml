// SPDX-License-Identifier: Apache-2.0
// A register's sheet, from the screen's foot, opened by a tap on its row: everything about it in one place. Under its
// drag handle and beside its close cross: the register's name, its address and group; its value large with its unit
// (left to right in every language), "not refreshed" and "on the chart" when so, the decoded text (the bit fields, an
// enum's name) or the error in red; a small line of its last values (RegisterList::trend, at most TREND_POINTS) with
// their lowest and highest; Plot (or Take off the chart), Pin (or Unpin) and Copy, what they did said under them.
// A writable register then has the desktop's quick write: a field that starts with the value now (the number pad for
// a number; an enum: the list of its values, one chosen), its unit and Write beside it; Enter writes too
// (PhoneSession.write, the desktop's path). A value past the map's limits, or a register that moves something
// (danger), is asked first in a warning box: Write anyway or Cancel. The answer shows under it in its colour: written,
// then what the device holds, read back; or the refusal's text. With no link the sheet says
// so and offers Connect. With Allow writes off it offers that, the same switch as in Settings: the field is there at
// once, the sheet still open, and nothing is written by that tap.
// The soft keyboard: keyboardLift (Main.qml) is what it covers of the window; the sheet grows by it and keeps its
// content above it, scrolled so that the field and Write show while the field is typed in.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

Drawer {
    id: sheet
    property bool rtl: false
    property real keyboardLift: 0
    property int source: -1
    property var entry: ({})
    property var trend: ({})
    property var choices: []
    property string chosen: ""
    property string question: ""
    property string pending: ""
    property string answer: ""
    property bool answerOk: false
    property bool waiting: false
    // after a write the device answered: the value it read back (PhoneSession.readBack)
    property bool readBackDue: false
    property string readBack: ""
    // what Plot or Copy did, or why not
    property string done: ""
    // pinned over the list (PhoneSession.pins, looked at again when they change)
    readonly property bool pinned: PhoneSession.pins.count >= 0 && PhoneSession.pinned(sheet.source)
    property bool doneOk: true
    readonly property bool canWrite: PhoneSession.connected && PhoneSession.writesEnabled
    // the write's row, once there, stays with the link lost: Write waits, what is typed too, and nothing moves
    property bool writeShown: false
    onCanWriteChanged: if (canWrite) writeShown = true
    // Write comes up where Allow writes was: a finger that taps twice does not write. By the clock: a Timer goes with the
    // frames, and on a phone that draws slowly Write would not answer for seconds
    property double allowedAt: 0
    function rested() {
        const since = Date.now() - sheet.allowedAt
        return since < 0 || since >= 600 // below 0: the clock was set back
    }
    // while it runs the field and Write are kept in view (revealField)
    Timer {
        id: allowRest
        objectName: "allowRest"
        interval: 600
    }
    readonly property bool writable: sheet.entry.writable === true
    // its trend's: its unit's, as its row has it
    readonly property color unitColour: PhoneTheme.unitTones[PhoneTheme.unitFamily(sheet.entry.unit || "")]
    // its line's colour on the chart, as its row's bar has it
    readonly property color lineColour: sheet.entry.series >= 0
                                        ? PhoneTheme.series[sheet.entry.series % PhoneTheme.series.length] : PhoneTheme.accent
    readonly property bool failed: (sheet.entry.error || "").length > 0
    // a number typed with digits: the number pad (not hex or binary, which need letters)
    property bool numberPad: false

    signal connectAsked()
    property bool connectAfter: false
    onClosed: if (connectAfter) {
        connectAfter = false
        connectAsked()
    }

    edge: Qt.BottomEdge
    // the content, the drawer's paddings and the keyboard's part: nothing to scroll while it fits the window
    height: Math.min(flick.contentHeight + topPadding + bottomPadding + keyboardLift, parent ? parent.height - 24 : 600)
    // its slide (Material's takes about as long); at once when Android's animations are removed
    enter: Transition {
        NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
    }
    background: Rectangle {
        color: PhoneTheme.surface
        topLeftRadius: 16
        topRightRadius: 16
        border.color: PhoneTheme.border
        // the drag handle: the sheet can be pulled down
        Rectangle {
            objectName: "sheetHandle"
            anchors.horizontalCenter: parent.horizontalCenter
            y: 10
            width: 32
            height: 4
            radius: 1
            color: PhoneTheme.control
        }
    }

    function openFor(source) {
        sheet.source = source
        sheet.writeShown = sheet.canWrite
        sheet.refresh()
        sheet.choices = PhoneSession.choices(source)
        sheet.fillIn()
        sheet.question = ""
        sheet.answer = ""
        sheet.waiting = false
        sheet.readBackDue = false
        sheet.readBack = ""
        sheet.done = ""
        flick.contentY = 0
        sheet.open()
    }
    // the value now, to start the write from
    function fillIn() {
        const now = PhoneSession.editText(sheet.source)
        valueField.text = now
        valueField.cursorPosition = 0 // a long one from its start
        sheet.chosen = now
        sheet.numberPad = sheet.entry.numeric === true && sheet.choices.length === 0 && !/^\s*0[xXbB]/.test(now)
    }
    function allowWrites() {
        sheet.fillIn()
        allowRest.restart()
        sheet.allowedAt = Date.now()
        PhoneSession.writesEnabled = true
    }
    function refresh() {
        sheet.entry = PhoneSession.registerList.entry(sheet.source)
        sheet.trend = PhoneSession.registerList.trend(sheet.source)
        trendCanvas.requestPaint()
    }
    function typed() { return sheet.choices.length > 0 ? sheet.chosen : valueField.text }
    function send(text) {
        sheet.question = ""
        sheet.answer = qsTr("Writing…")
        sheet.waiting = true
        sheet.readBackDue = false
        sheet.readBack = ""
        PhoneSession.write(sheet.source, text)
    }
    function apply() {
        const text = sheet.typed()
        const asked = PhoneSession.writeQuestion(sheet.source, text)
        if (asked.length > 0) {
            sheet.pending = text
            sheet.question = asked
            sheet.answer = ""
        } else {
            sheet.send(text)
        }
    }
    // the question's Cancel, and a back while it is asked
    function cancelQuestion() {
        sheet.question = ""
        sheet.answer = qsTr("Not written")
        sheet.answerOk = false
        sheet.waiting = false
    }
    function togglePlot() {
        const on = !sheet.entry.plotted
        if (PhoneSession.setPlot(sheet.source, on)) {
            sheet.done = on ? qsTr("%1 on the chart").arg(sheet.entry.name) : qsTr("%1 off the chart").arg(sheet.entry.name)
            sheet.doneOk = true
        }
        sheet.refresh()
    }
    function togglePin() {
        const on = !sheet.pinned
        if (!PhoneSession.setPin(sheet.source, on)) return
        sheet.done = on ? qsTr("%1 pinned at the top").arg(sheet.entry.name) : qsTr("%1 unpinned").arg(sheet.entry.name)
        sheet.doneOk = true
    }
    function copy() {
        const copied = PhoneSession.registerList.copy(sheet.source)
        if (copied.length > 0) {
            sheet.done = qsTr("Copied: %1").arg(copied)
            sheet.doneOk = true
        }
    }
    // the field being typed in and Write in the view, above the keyboard: the flick scrolled to them; and as they come up
    // under Allow writes
    function revealField() {
        if (!valueField.activeFocus && !allowRest.running) return
        const top = column.y + writeRow.mapToItem(column, 0, 0).y - 8
        const bottom = column.y + writeRow.mapToItem(column, 0, writeRow.height).y + 8
        const most = Math.max(0, flick.contentHeight - flick.height)
        let y = flick.contentY
        if (bottom - y > flick.height) y = bottom - flick.height
        if (top < y) y = top
        flick.contentY = Math.max(0, Math.min(y, most))
    }
    onKeyboardLiftChanged: Qt.callLater(revealField)
    onHeightChanged: Qt.callLater(revealField)

    // the value now, as the device sends it
    Connections {
        target: PhoneSession.registerList
        enabled: sheet.visible
        function onDataChanged(topLeft, bottomRight, roles) {
            const at = PhoneSession.registerList.rowOf(sheet.source)
            if (at >= topLeft.row && at <= bottomRight.row) sheet.refresh()
        }
    }
    Connections {
        target: PhoneSession
        function onWriteAnswered(row, ok, text) {
            if (row !== sheet.source) return
            sheet.answer = text
            sheet.answerOk = ok
            sheet.waiting = false
            sheet.readBackDue = ok
        }
        // what the device holds after the write, read back by the engine
        function onReadBack(row, text) {
            if (row !== sheet.source || !sheet.readBackDue) return
            sheet.readBackDue = false
            sheet.readBack = text
        }
        // the chart's limit of lines: why Plot did nothing
        function onNotice(text) {
            if (!sheet.visible) return
            sheet.done = text
            sheet.doneOk = false
        }
    }

    // a small rounded label: "not refreshed", "on the chart"
    component Tag: Rectangle {
        property alias text: tagText.text
        property alias textColor: tagText.color
        property color dot: "transparent"
        property alias textName: tagText.objectName
        implicitWidth: tagRow.implicitWidth + 16
        implicitHeight: 24
        radius: 6
        Row {
            id: tagRow
            anchors.centerIn: parent
            spacing: 6
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                visible: parent.parent.dot.a > 0
                width: 6
                height: 6
                radius: 1.5
                color: parent.parent.dot
            }
            Label {
                id: tagText
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 12
                font.weight: Font.Medium
            }
        }
    }

    // Plot, Pin and Copy: an outlined button, its drawn icon before its text, 48 high; the icon alone when the row has no
    // room for the words (wordless)
    component SheetAction: AbstractButton {
        id: action
        property string glyph: "chart"
        property bool wordless: false
        implicitHeight: 48
        implicitWidth: actionRow.implicitWidth + 24
        Accessible.name: text
        focusPolicy: Qt.NoFocus
        background: Rectangle {
            y: 4
            width: parent.width
            height: parent.height - 8
            radius: 8
            color: "transparent"
            border.color: PhoneTheme.control
            PressTint {
                pressed: action.pressed
            }
        }
        contentItem: Item {
            Row {
                id: actionRow
                anchors.centerIn: parent
                spacing: 8
                PhoneIcon {
                    anchors.verticalCenter: parent.verticalCenter
                    kind: action.glyph
                    size: 18
                    color: PhoneTheme.accent
                }
                Label {
                    objectName: "actionText"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !action.wordless
                    width: Math.min(implicitWidth, action.width - 16 - 26)
                    text: action.text
                    color: PhoneTheme.text
                    font.pixelSize: 14
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                }
            }
        }
    }

    Flickable {
        id: flick
        objectName: "sheetFlick"
        anchors.fill: parent
        // the keyboard's part of the sheet stays empty
        anchors.bottomMargin: sheet.keyboardLift
        contentWidth: width
        contentHeight: column.implicitHeight + 40
        onContentHeightChanged: if (allowRest.running) Qt.callLater(sheet.revealField)
        // more than the window holds: a scroll bar that stays, so a row cut at the foot reads as more to scroll
        ScrollBar.vertical: SlimScrollBar { of: flick }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        // a popup is not a child of the window's items: it mirrors by its own
        LayoutMirroring.enabled: sheet.rtl
        LayoutMirroring.childrenInherit: true

        // upright one column; across two side by side, so the sheet fits the low window (760 x 384): the register, its
        // value and trend at the start, Plot, Copy and the write at the end, each from the top
        GridLayout {
            id: column
            readonly property bool twoColumns: sheet.parent !== null && sheet.parent.width > sheet.parent.height
            // at most a phone's width upright (600), 900 across, in the middle: wider reads as a stretched line. Across the
            // close cross stays in the sheet's corner while the rest scrolls: the columns end before it
            readonly property real crossRoom: twoColumns ? 56 : 20
            width: Math.min(flick.width - 20 - crossRoom, twoColumns ? 900 : 600)
            x: sheet.rtl ? Math.max((flick.width - width) / 2, crossRoom)
                         : Math.min((flick.width - width) / 2, flick.width - crossRoom - width)
            y: 24
            columns: twoColumns ? 2 : 1
            columnSpacing: 24
            rowSpacing: 10
            readonly property real partWidth: twoColumns ? (width - columnSpacing) / 2 : width

            ColumnLayout {
                objectName: "sheetAbout"
                Layout.preferredWidth: column.partWidth
                Layout.maximumWidth: column.partWidth
                Layout.alignment: Qt.AlignTop
                spacing: 10

                // the name, its address and group; the close cross
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label {
                            objectName: "sheetName"
                            horizontalAlignment: Text.AlignLeft
                            Layout.fillWidth: true
                            // the one place that says all of a long name: on as many lines as it takes, broken after a
                            // "_" where it can be
                            readonly property string name: sheet.entry.name || ""
                            text: PhoneTheme.breakable(name)
                            color: PhoneTheme.text
                            font.pixelSize: name.length > 24 ? 17 : 20
                            font.weight: Font.Medium
                            wrapMode: Text.Wrap
                        }
                        // the address left to right, then the group
                        Label {
                            objectName: "sheetAddr"
                            horizontalAlignment: Text.AlignLeft
                            Layout.fillWidth: true
                            text: (sheet.entry.addr || "") + (sheet.entry.group ? "  ·  " + sheet.entry.group : "")
                            color: PhoneTheme.muted
                            font.pixelSize: 13
                            wrapMode: Text.Wrap
                        }
                    }
                    ToolButton {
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
                        // upright beside the name; across the sheet's corner has it (cornerClose)
                        objectName: visible ? "sheetClose" : "sheetCloseUpright"
                        visible: !column.twoColumns
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 48
                        Layout.alignment: Qt.AlignTop
                        focusPolicy: Qt.NoFocus
                        Accessible.name: qsTr("Close")
                        onClicked: sheet.close()
                        contentItem: Item {
                            PhoneIcon {
                                anchors.centerIn: parent
                                kind: "clear"
                                size: 20
                                color: PhoneTheme.muted
                            }
                        }
                    }
                }

                // the value large and its unit, left to right in every language, at the start edge; "not refreshed" and
                // "on the chart" right after them when they fit there, else on a line of their own under them. Beside
                // the value, Plot adds no line: the sheet keeps its height and its close cross stays under the finger
                Item {
                    id: valueLine
                    Layout.fillWidth: true
                    Layout.topMargin: -6
                    readonly property bool tagsBeside: !tags.visible
                                                       || valueRow.implicitWidth + 12 + tags.implicitWidth <= width
                    implicitHeight: tagsBeside ? valueText.implicitHeight
                                               : valueText.implicitHeight + 10 + tags.implicitHeight
                    Row {
                        id: valueRow
                        objectName: "sheetValueRow"
                        LayoutMirroring.enabled: false
                        LayoutMirroring.childrenInherit: true
                        x: sheet.rtl ? parent.width - width : 0
                        spacing: 8
                        Label {
                            id: valueText
                            objectName: "sheetValue"
                            width: Math.min(implicitWidth, column.partWidth - unitBig.width - 8)
                            text: sheet.entry.value || ""
                            color: sheet.failed ? PhoneTheme.bad : sheet.entry.stale ? PhoneTheme.muted : PhoneTheme.text
                            // bytes, or a number of many figures: smaller, on as many lines as it takes, never cut
                            readonly property bool lengthy: text.length > 14
                            font.pixelSize: lengthy ? text.length > 24 ? 17 : 22 : 34
                            font.weight: Font.DemiBold
                            font.features: { "tnum": 1 }
                            wrapMode: lengthy ? Text.Wrap : Text.NoWrap
                            elide: lengthy ? Text.ElideNone : Text.ElideRight
                        }
                        Label {
                            id: unitBig
                            objectName: "sheetValueUnit"
                            anchors.baseline: valueText.baseline
                            visible: text.length > 0
                            text: sheet.entry.unit || ""
                            color: PhoneTheme.muted
                            font.pixelSize: 18
                        }
                    }
                    Row {
                        id: tags
                        visible: sheet.entry.staleTold === true || sheet.entry.plotted === true
                        spacing: 8
                        x: valueLine.tagsBeside ? (sheet.rtl ? valueRow.x - 12 - width : valueRow.width + 12)
                                                : (sheet.rtl ? parent.width - width : 0)
                        y: valueLine.tagsBeside ? (valueText.implicitHeight - height) / 2 : valueText.implicitHeight + 10
                        Tag {
                            objectName: "sheetStaleTag"
                            visible: sheet.entry.staleTold === true
                            color: PhoneTheme.warnSoft
                            text: qsTr("not refreshed")
                            textColor: PhoneTheme.warn
                            textName: "sheetStale"
                        }
                        Tag {
                            objectName: "sheetPlottedTag"
                            visible: sheet.entry.plotted === true
                            color: PhoneTheme.accentSoft
                            dot: sheet.lineColour
                            text: qsTr("on the chart")
                            textColor: PhoneTheme.text
                            textName: "sheetPlotted"
                        }
                    }
                }
                Label {
                    objectName: "sheetDecoded"
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    visible: !sheet.failed && text.length > 0
                    text: sheet.entry.decoded || ""
                    color: PhoneTheme.muted
                    font.pixelSize: 14
                    wrapMode: Text.Wrap
                }
                Label {
                    objectName: "sheetError"
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    visible: sheet.failed
                    text: sheet.entry.error || ""
                    color: PhoneTheme.bad
                    font.pixelSize: 14
                    wrapMode: Text.Wrap
                }

                // the last values: a line over the span kept, its highest and lowest at its top and foot at the end, the
                // span under its start. Left to right in every language (time goes that way on the chart too); no text
                // lies over the line
                Rectangle {
                    objectName: "sheetTrend"
                    Layout.fillWidth: true
                    Layout.topMargin: 2
                    implicitHeight: 84
                    visible: sheet.trend.points !== undefined
                    radius: 10
                    color: PhoneTheme.surface2
                    LayoutMirroring.enabled: false
                    LayoutMirroring.childrenInherit: true
                    readonly property bool flat: sheet.trend.min === sheet.trend.max
                    // the line, drawn (no new module): the newest value at the end edge, a small rounded square on it
                    Canvas {
                        id: trendCanvas
                        objectName: "sheetTrendLine"
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: Math.max(trendMax.implicitWidth, trendMin.implicitWidth) + 24
                        anchors.topMargin: 14
                        anchors.bottomMargin: 28
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            const points = sheet.trend.points
                            if (!points || points.length < 2) return
                            const span = Math.max(sheet.trend.seconds, 1e-6)
                            const low = sheet.trend.min, high = sheet.trend.max
                            const flat = high - low <= 0
                            const xOf = p => (1 + p.x / span) * (width - 4) + 1
                            const yOf = p => flat ? height / 2 : height - (p.y - low) / (high - low) * height
                            ctx.strokeStyle = sheet.unitColour
                            ctx.lineWidth = 2
                            ctx.lineJoin = "round"
                            ctx.beginPath()
                            ctx.moveTo(xOf(points[0]), yOf(points[0]))
                            // broken where no value came, as the chart's lines
                            const starts = sheet.trend.starts || []
                            for (let i = 1; i < points.length; ++i) {
                                if (starts.includes(i)) ctx.moveTo(xOf(points[i]), yOf(points[i]))
                                else ctx.lineTo(xOf(points[i]), yOf(points[i]))
                            }
                            ctx.stroke()
                            const last = points[points.length - 1]
                            ctx.fillStyle = sheet.unitColour
                            ctx.beginPath()
                            ctx.roundedRect(xOf(last) - 3, yOf(last) - 3, 6, 6, 1.5, 1.5)
                            ctx.fill()
                        }
                    }
                    // the highest at the line's top, the lowest at its foot; one value alone at its middle
                    Label {
                        id: trendMax
                        objectName: "sheetTrendMax"
                        anchors.right: parent.right
                        anchors.rightMargin: 12
                        anchors.verticalCenter: parent.flat ? trendCanvas.verticalCenter : trendCanvas.top
                        text: sheet.trend.maxText || ""
                        color: PhoneTheme.muted
                        font.pixelSize: 12
                        font.features: { "tnum": 1 }
                    }
                    Label {
                        id: trendMin
                        objectName: "sheetTrendMin"
                        anchors.right: parent.right
                        anchors.rightMargin: 12
                        anchors.verticalCenter: trendCanvas.bottom
                        visible: !parent.flat
                        text: sheet.trend.minText || ""
                        color: PhoneTheme.muted
                        font.pixelSize: 12
                        font.features: { "tnum": 1 }
                    }
                    Label {
                        objectName: "sheetTrendSpan"
                        anchors.left: parent.left
                        anchors.bottom: parent.bottom
                        anchors.leftMargin: 12
                        anchors.bottomMargin: 5
                        text: sheet.trend.seconds !== undefined ? qsTr("last %1 s").arg(Math.max(1, Math.round(sheet.trend.seconds))) : ""
                        color: PhoneTheme.muted
                        font.pixelSize: 11
                    }
                }

            }
            ColumnLayout {
                objectName: "sheetActions"
                Layout.preferredWidth: column.partWidth
                Layout.maximumWidth: column.partWidth
                Layout.alignment: Qt.AlignTop
                // under the corner's close cross
                Layout.topMargin: column.twoColumns ? 36 : 0
                spacing: 10

                // Plot, Pin and Copy, side by side
                RowLayout {
                    id: actionsRow
                    Layout.fillWidth: true
                    spacing: 8
                    // Plot's room is that of its longer words from the start: the buttons do not move when it turns
                    // into Take off the chart. Both measured, not from their implicit widths (a button's label is cut
                    // to its width, so a narrow start stayed narrow)
                    TextMetrics {
                        id: plotRoom
                        font.pixelSize: 14
                        font.weight: Font.Medium
                        text: qsTr("Take off the chart")
                    }
                    TextMetrics {
                        id: copyRoom
                        font.pixelSize: 14
                        font.weight: Font.Medium
                        text: qsTr("Copy")
                    }
                    // Pin's too, the longer of its two words
                    TextMetrics {
                        id: pinRoom
                        font.pixelSize: 14
                        font.weight: Font.Medium
                        text: qsTr("Pin")
                    }
                    TextMetrics {
                        id: unpinRoom
                        font.pixelSize: 14
                        font.weight: Font.Medium
                        text: qsTr("Unpin")
                    }
                    readonly property real beside: 18 + 8 + 24
                    readonly property real plotWidth: sheet.entry.plottable === true
                                                      ? Math.ceil(plotRoom.advanceWidth) + beside + spacing : 0
                    readonly property real pinWidth: Math.ceil(Math.max(pinRoom.advanceWidth, unpinRoom.advanceWidth)) + beside
                    readonly property real copyWidth: Math.ceil(copyRoom.advanceWidth) + beside
                    // narrow (a phone 384 dp wide): Copy its two sheets alone, so no button's word is cut
                    readonly property bool copyWordless: plotWidth + pinWidth + spacing + copyWidth > width
                    // narrower still (320 dp): Pin its pin alone too, no "Un..."
                    readonly property bool pinWordless: plotWidth + pinWidth + spacing + 48 > width
                    // and across on a small phone, two columns: "Take off" in place of "Take off the chart"
                    readonly property bool plotShort: plotWidth + 48 + spacing + 48 > width
                    SheetAction {
                        objectName: "sheetPlot"
                        Layout.fillWidth: true
                        Layout.preferredWidth: actionsRow.plotWidth
                        visible: sheet.entry.plottable === true
                        glyph: "chart"
                        text: sheet.entry.plotted !== true ? qsTr("Plot") : actionsRow.plotShort ? qsTr("Take off") : qsTr("Take off the chart")
                        Accessible.name: sheet.entry.plotted === true ? qsTr("Take off the chart") : text
                        onClicked: sheet.togglePlot()
                    }
                    SheetAction {
                        objectName: "sheetPin"
                        Layout.fillWidth: !actionsRow.pinWordless
                        Layout.preferredWidth: actionsRow.pinWordless ? 48 : actionsRow.pinWidth
                        wordless: actionsRow.pinWordless
                        glyph: "pin"
                        text: sheet.pinned ? qsTr("Unpin") : qsTr("Pin")
                        onClicked: sheet.togglePin()
                    }
                    SheetAction {
                        objectName: "sheetCopy"
                        Layout.fillWidth: !actionsRow.copyWordless
                        Layout.preferredWidth: actionsRow.copyWordless ? 48 : actionsRow.copyWidth
                        wordless: actionsRow.copyWordless
                        glyph: "copy"
                        text: qsTr("Copy")
                        onClicked: sheet.copy()
                    }
                }
                // its line kept while empty: what Plot or Copy did does not grow the sheet under the finger
                Label {
                    objectName: "sheetDone"
                    Layout.fillWidth: true
                    Layout.topMargin: -4
                    horizontalAlignment: Text.AlignLeft
                    // many bytes copied: three lines of them
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    text: PhoneTheme.breakable(sheet.done)
                    color: sheet.doneOk ? PhoneTheme.muted : PhoneTheme.warn
                    font.pixelSize: 13
                    wrapMode: Text.Wrap
                }

                // the write: a line above it, its title and the map's limits
                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    visible: sheet.writable
                    implicitHeight: 1
                    color: PhoneTheme.border
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: sheet.writable
                    spacing: 8
                    Label {
                        objectName: "sheetWriteTitle"
                        horizontalAlignment: Text.AlignLeft
                        text: qsTr("Write")
                        color: PhoneTheme.accent
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }
                    Label {
                        objectName: "sheetLimits"
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignLeft
                        visible: text.length > 0
                        text: {
                            if (sheet.writeShown && !PhoneSession.connected) return qsTr("waits for the link")
                            const limits = sheet.source >= 0 ? PhoneSession.limitsText(sheet.source) : ""
                            return limits.length > 0 ? qsTr("The map's limits: %1").arg(limits) : ""
                        }
                        color: sheet.writeShown && !PhoneSession.connected ? PhoneTheme.warn : PhoneTheme.muted
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }
                }

                // no link: why, and the way to the drawer; writes off: why, and their switch
                Label {
                    objectName: "sheetBlocked"
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    visible: sheet.writable && !sheet.writeShown
                    text: !PhoneSession.connected ? qsTr("Not connected: connect in the Connect drawer first.")
                                                  : qsTr("Writes are off, so nothing is sent by accident.")
                    color: PhoneSession.connected ? PhoneTheme.muted : PhoneTheme.warn
                    font.pixelSize: 15
                    wrapMode: Text.Wrap
                }
                Button {
                    objectName: "sheetConnect"
                    Material.roundedScale: Material.SmallScale
                    Layout.fillWidth: true
                    visible: sheet.writable && !sheet.writeShown
                    text: PhoneSession.connected ? qsTr("Allow writes") : qsTr("Open the Connect drawer")
                    highlighted: true
                    Material.accent: PhoneTheme.accentFill
                    // the drawer once the sheet is gone: one popup at a time
                    onClicked: {
                        if (PhoneSession.connected) {
                            sheet.allowWrites()
                            return
                        }
                        sheet.connectAfter = true
                        sheet.close()
                    }
                }

                // an enum: its values as a list, one chosen
                Rectangle {
                    objectName: "sheetChoices"
                    Layout.fillWidth: true
                    visible: sheet.writable && sheet.writeShown && sheet.choices.length > 0
                    implicitHeight: choiceColumn.implicitHeight + 2
                    radius: 12
                    color: "transparent"
                    border.color: PhoneTheme.border
                    clip: true
                    Column {
                        id: choiceColumn
                        x: 1
                        y: 1
                        width: parent.width - 2
                        Repeater {
                            model: sheet.choices
                            Rectangle {
                                id: choice
                                required property var modelData
                                required property int index
                                readonly property bool picked: sheet.chosen === modelData.value
                                objectName: "sheetChoice_" + modelData.value
                                width: choiceColumn.width
                                height: Math.max(48, choiceText.implicitHeight + 12)
                                // the first and the last row rounded as the list's frame: a chosen row's tint stays inside it
                                topLeftRadius: index === 0 ? 11 : 0
                                topRightRadius: index === 0 ? 11 : 0
                                bottomLeftRadius: index === sheet.choices.length - 1 ? 11 : 0
                                bottomRightRadius: index === sheet.choices.length - 1 ? 11 : 0
                                color: choiceTap.pressed ? PhoneTheme.surface2 : picked ? PhoneTheme.accentSoft : "transparent"
                                Accessible.role: Accessible.RadioButton
                                Accessible.name: modelData.text
                                Accessible.checked: picked
                                // the chosen one: its row tinted and a drawn tick at its end, as a phone's own lists of
                                // one of many (no radio's circle: the owner's rule, no circles; a rounded square would
                                // read as a check box, many of many)
                                PhoneIcon {
                                    id: tick
                                    objectName: "choiceCheck"
                                    anchors.right: parent.right
                                    anchors.rightMargin: 14
                                    anchors.verticalCenter: parent.verticalCenter
                                    kind: "check"
                                    size: 20
                                    color: PhoneTheme.accent
                                    visible: choice.picked
                                }
                                Label {
                                    id: choiceText
                                    anchors.left: parent.left
                                    anchors.right: tick.left
                                    anchors.leftMargin: 16
                                    anchors.rightMargin: 8
                                    anchors.verticalCenter: parent.verticalCenter
                                    horizontalAlignment: Text.AlignLeft
                                    text: choice.modelData.text
                                    color: PhoneTheme.text
                                    font.pixelSize: 15
                                    font.weight: choice.picked ? Font.Medium : Font.Normal
                                    // a long name on two lines: its number is at the end
                                    wrapMode: Text.Wrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                }
                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: 1
                                    visible: choice.index < sheet.choices.length - 1
                                    color: PhoneTheme.border
                                }
                                TapHandler {
                                    id: choiceTap
                                    onTapped: sheet.chosen = choice.modelData.value
                                }
                            }
                        }
                    }
                }
                // the quick write: a number or a text in the field, its unit after it (left to right in every language),
                // Write at the end (the left in Arabic); an enum's Write under its list
                RowLayout {
                    id: writeRow
                    objectName: "sheetWriteRow"
                    Layout.fillWidth: true
                    visible: sheet.writable && sheet.writeShown
                    spacing: 10
                    RowLayout {
                        Layout.fillWidth: true
                        visible: sheet.choices.length === 0
                        LayoutMirroring.enabled: false
                        LayoutMirroring.childrenInherit: true
                        spacing: 10
                        TextField {
                            id: valueField
                            objectName: "sheetField"
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            font.pixelSize: 18
                            font.features: { "tnum": 1 }
                            inputMethodHints: sheet.numberPad ? Qt.ImhFormattedNumbersOnly | Qt.ImhNoPredictiveText
                                                              : Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                            EnterKey.type: Qt.EnterKeySend
                            // not while a write waits for its answer (Write is off then): Send tapped twice wrote twice
                            onAccepted: if (sheet.question.length === 0 && !sheet.waiting) sheet.apply()
                            onActiveFocusChanged: if (activeFocus) Qt.callLater(sheet.revealField)
                        }
                        Label {
                            objectName: "sheetUnit"
                            visible: text.length > 0
                            text: sheet.entry.unit || ""
                            color: PhoneTheme.muted
                            font.pixelSize: 18
                        }
                    }
                    Item {
                        Layout.fillWidth: true
                        visible: sheet.choices.length > 0
                    }
                    Button {
                        objectName: "sheetApply"
                        Material.roundedScale: Material.SmallScale
                        Layout.preferredHeight: 56
                        Layout.minimumWidth: 96
                        enabled: sheet.canWrite && sheet.question.length === 0 && !sheet.waiting
                        Material.accent: PhoneTheme.accentFill
                        highlighted: true
                        text: qsTr("Write")
                        onClicked: if (sheet.rested()) sheet.apply()
                    }
                }

                // asked first: past the limits, or a register that moves something; a warning, in its colours
                Rectangle {
                    objectName: "sheetQuestion"
                    Layout.fillWidth: true
                    visible: sheet.question.length > 0
                    implicitHeight: questionColumn.implicitHeight + 28
                    radius: 12
                    color: PhoneTheme.warnSoft
                    border.color: PhoneTheme.warn
                    PhoneIcon {
                        id: warningIcon
                        objectName: "sheetQuestionIcon"
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.leftMargin: 14
                        anchors.topMargin: 14
                        kind: "warning"
                        color: PhoneTheme.warn
                        markColor: PhoneTheme.surface
                    }
                    ColumnLayout {
                        id: questionColumn
                        anchors.left: warningIcon.right
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.leftMargin: 12
                        anchors.rightMargin: 14
                        anchors.topMargin: 14
                        spacing: 6
                        Label {
                            objectName: "sheetQuestionTitle"
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            text: qsTr("Check before writing")
                            color: PhoneTheme.warn
                            font.pixelSize: 15
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        Label {
                            objectName: "sheetQuestionText"
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            text: PhoneTheme.breakable(sheet.question)
                            color: PhoneTheme.text
                            font.pixelSize: 15
                            wrapMode: Text.Wrap
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 2
                            spacing: 8
                            Button {
                                objectName: "sheetWriteAnyway"
                                Material.roundedScale: Material.SmallScale
                                Material.accent: PhoneTheme.accentFill
                                highlighted: true
                                text: qsTr("Write anyway")
                                onClicked: sheet.send(sheet.pending)
                            }
                            Button {
                                objectName: "sheetCancel"
                                Material.roundedScale: Material.SmallScale
                                flat: true
                                Material.foreground: PhoneTheme.text
                                text: qsTr("Cancel")
                                onClicked: sheet.cancelQuestion()
                            }
                        }
                    }
                }

                // the answer, in its colour on its soft tone; once written, what the device holds (read back)
                Rectangle {
                    objectName: "sheetAnswerBox"
                    Layout.fillWidth: true
                    visible: sheet.answer.length > 0
                    implicitHeight: answerColumn.implicitHeight + 20
                    radius: 10
                    color: sheet.waiting ? PhoneTheme.surface2 : sheet.answerOk ? PhoneTheme.goodSoft : PhoneTheme.badSoft
                    Rectangle {
                        id: answerDot
                        anchors.left: parent.left
                        anchors.leftMargin: 14
                        anchors.top: parent.top
                        anchors.topMargin: 10 + (answerText.height - height) / 2
                        width: 8
                        height: 8
                        radius: 2
                        color: answerText.color
                    }
                    ColumnLayout {
                        id: answerColumn
                        anchors.left: answerDot.right
                        anchors.right: parent.right
                        anchors.leftMargin: 10
                        anchors.rightMargin: 14
                        anchors.top: parent.top
                        anchors.topMargin: 10
                        spacing: 2
                        Label {
                            id: answerText
                            objectName: "sheetAnswer"
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            text: PhoneTheme.breakable(sheet.answer)
                            color: sheet.waiting ? PhoneTheme.muted : sheet.answerOk ? PhoneTheme.good : PhoneTheme.bad
                            font.pixelSize: 15
                            wrapMode: Text.Wrap
                        }
                        Label {
                            objectName: "sheetReadBack"
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            visible: sheet.answerOk && sheet.readBack.length > 0
                            text: qsTr("Read back: %1").arg(sheet.readBack + (sheet.entry.unit ? " " + sheet.entry.unit : ""))
                            color: PhoneTheme.text
                            font.pixelSize: 14
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }
        }
    }
    // across, the close cross at the sheet's top end corner, over the actions' column (upright it is beside the name)
    ToolButton {
        id: cornerClose
        objectName: visible ? "sheetClose" : "sheetCloseCorner"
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
        visible: column.twoColumns
        LayoutMirroring.enabled: sheet.rtl
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 8
        anchors.rightMargin: 8
        width: 48
        height: 48
        focusPolicy: Qt.NoFocus
        Accessible.name: qsTr("Close")
        onClicked: sheet.close()
        contentItem: Item {
            PhoneIcon {
                anchors.centerIn: parent
                kind: "clear"
                size: 20
                color: PhoneTheme.muted
            }
        }
    }
}
