// SPDX-License-Identifier: Apache-2.0
// The math lines (MathBook), a sheet from the window's foot, opened from the Chart's more menu, from the sheet of lines and from
// a math line's own menu. The list: each line with a tick (on the chart or not), its formula or what is wrong with it, a tap on
// the words changes it; "New math line". The form: the name, the unit and the formula, with what a phone's keyboard makes hard
// beside it: the names that fit what is typed (at first the registers on the chart) as buttons, and the signs of a
// formula. A line under them says that it is right and what it reads, or what is wrong; Save waits until it is right.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

Drawer {
    id: sheet
    property bool rtl: false
    property real keyboardLift: 0
    readonly property MathBook book: PhoneSession.math
    // the form: open, on a line (-1: a new one)
    property bool form: false
    property int editing: -1
    readonly property var verdict: book.check(formulaField.text)
    // Delete asks in its own place first
    property bool asking: false

    function openList() {
        form = book.count === 0
        if (form) begin(-1, book.freeName(), "W", "")
        open()
    }
    function openLine(index, name, unit, formula) {
        begin(index, name, unit, formula)
        open()
    }
    function begin(index, name, unit, formula) {
        editing = index
        asking = false
        nameField.text = name
        unitField.text = unit
        formulaField.text = formula
        formulaField.cursorPosition = formula.length
        form = true
        flick.contentY = 0
    }
    // a back: the form to the list, when it came from there
    function back() {
        if (asking) asking = false
        else if (form && book.count > 0 && fromList) form = false
        else close()
    }
    property bool fromList: false
    onAboutToShow: fromList = !form
    function put(text) {
        const at = formulaField.cursorPosition
        // the keyboard stays as it is: up for one who types, away for one who taps names and signs
        formulaField.insert(at, text)
    }
    // here, not in the name's button: the text changes the names offered, and the button is gone before its next line
    function takeName(name) {
        const taken = book.take(formulaField.text, formulaField.cursorPosition, name)
        formulaField.text = taken.text
        formulaField.cursorPosition = taken.cursor
    }

    edge: Qt.BottomEdge
    interactive: opened
    topPadding: 0
    bottomPadding: 0
    readonly property real room: parent ? parent.height - 24 : 600
    height: Math.min(room, 20 + 48 + 1 + (form ? formColumn.implicitHeight + 24 : Math.max(120, lines.contentHeight) + 72) + keyboardLift)
    enter: Transition {
        NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        NumberAnimation { duration: PhoneSession.motion ? 220 : 0; easing.type: Easing.OutCubic }
    }
    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.5)
    }
    background: SheetFace {}

    // a field with its name over it, as in Connect
    component Field: TextField {
        Layout.fillWidth: true
        implicitHeight: 48
        topPadding: 8
        bottomPadding: 8
        inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
    }
    component SignButton: AbstractButton {
        id: sign
        // the seven as wide as each other, not as their signs
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        implicitHeight: 48
        focusPolicy: Qt.NoFocus
        onClicked: sheet.put(text)
        background: Item {
            Rectangle {
                anchors.fill: parent
                anchors.margins: 2
                radius: 8
                color: PhoneTheme.surface2
                border.color: PhoneTheme.border
                PressTint { pressed: sign.pressed }
            }
        }
        contentItem: Text {
            text: sign.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: PhoneTheme.text
            font.pixelSize: 18
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 20
        anchors.bottomMargin: sheet.keyboardLift
        spacing: 0
        LayoutMirroring.enabled: sheet.rtl
        LayoutMirroring.childrenInherit: true

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 4
            Label {
                objectName: "mathTitle"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                text: !sheet.form ? qsTr("Math lines") : sheet.editing < 0 ? qsTr("New math line") : qsTr("Change the math line")
                color: PhoneTheme.text
                font.pixelSize: 17
                font.bold: true
                elide: Text.ElideRight
            }
            ToolButton {
                id: cross
                objectName: "mathClose"
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Close")
                onClicked: sheet.close()
                background: Item {
                    PressTint {
                        anchors.margins: 4
                        radius: 8
                        pressed: cross.down
                    }
                }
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
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: PhoneTheme.border
        }

        // the list
        ListView {
            id: lines
            objectName: "mathList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !sheet.form
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: sheet.book
            ScrollBar.vertical: SlimScrollBar { of: lines }
            delegate: Item {
                id: line
                required property int index
                required property string name
                required property string unit
                required property string formula
                required property bool on
                required property string error
                required property int series
                objectName: "mathRow"
                readonly property color colour: PhoneTheme.series[series % PhoneTheme.series.length]
                width: ListView.view.width
                height: Math.max(60, words.implicitHeight + 16)
                AbstractButton {
                    id: tick
                    objectName: "mathTick"
                    width: 54
                    height: parent.height
                    anchors.left: parent.left
                    focusPolicy: Qt.NoFocus
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: line.name
                    Accessible.checked: line.on
                    onClicked: sheet.book.setOn(line.index, !line.on)
                    background: PressTint {
                        radius: 0
                        pressed: tick.pressed
                    }
                    contentItem: Item {
                        Rectangle {
                            anchors.centerIn: parent
                            width: 22
                            height: 22
                            radius: 6
                            color: line.on ? line.colour : "transparent"
                            border.width: 2
                            border.color: line.on ? line.colour : PhoneTheme.control
                            PhoneIcon {
                                anchors.centerIn: parent
                                visible: line.on
                                kind: "check"
                                size: 16
                                color: PhoneTheme.surface
                            }
                        }
                    }
                }
                AbstractButton {
                    id: openArea
                    objectName: "mathOpen"
                    anchors.left: tick.right
                    anchors.right: parent.right
                    height: parent.height
                    focusPolicy: Qt.NoFocus
                    Accessible.name: qsTr("Change %1").arg(line.name)
                    onClicked: sheet.begin(line.index, line.name, line.unit, line.formula)
                    background: PressTint {
                        radius: 0
                        pressed: openArea.pressed
                    }
                    contentItem: Item {
                        Column {
                            id: words
                            anchors.left: parent.left
                            anchors.right: next.left
                            anchors.rightMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            Label {
                                objectName: "mathName"
                                width: parent.width
                                horizontalAlignment: Text.AlignLeft
                                text: line.unit.length > 0 ? "\u2066ƒ " + line.name + " [" + line.unit + "]\u2069" : "\u2066ƒ " + line.name + "\u2069"
                                color: PhoneTheme.text
                                font.pixelSize: 15
                                font.weight: Font.Medium
                                elide: Text.ElideRight
                            }
                            Label {
                                objectName: "mathFormula"
                                width: parent.width
                                horizontalAlignment: Text.AlignLeft
                                text: line.error.length > 0 ? line.error : "\u2066" + line.formula + "\u2069"
                                color: line.error.length > 0 ? PhoneTheme.bad : PhoneTheme.muted
                                font.pixelSize: 13
                                wrapMode: Text.Wrap
                                maximumLineCount: 3
                                elide: Text.ElideRight
                            }
                        }
                        PhoneIcon {
                            id: next
                            anchors.right: parent.right
                            anchors.rightMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            kind: "next"
                            size: 18
                            color: PhoneTheme.muted
                            rotation: sheet.rtl ? 180 : 0
                        }
                    }
                }
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: 54
                    height: 1
                    color: PhoneTheme.border
                }
            }
            Label {
                anchors.centerIn: parent
                width: parent.width - 48
                visible: lines.count === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: qsTr("No math line yet.")
                color: PhoneTheme.muted
                font.pixelSize: 15
            }
        }
        Button {
            objectName: "mathNew"
            Material.roundedScale: Material.SmallScale
            Layout.fillWidth: true
            Layout.margins: 12
            implicitHeight: 48
            visible: !sheet.form
            highlighted: true
            Material.accent: PhoneTheme.accentFill
            text: qsTr("New math line")
            onClicked: sheet.begin(-1, sheet.book.freeName(), "W", "")
        }

        // the form
        Flickable {
            id: flick
            objectName: "mathFlick"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: sheet.form
            contentHeight: formColumn.implicitHeight + 24
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: SlimScrollBar { of: flick }
            ColumnLayout {
                id: formColumn
                x: 16
                y: 12
                width: flick.width - 32
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        DrawerPage.Caption { text: qsTr("Name") }
                        Field {
                            id: nameField
                            objectName: "mathNameField"
                            maximumLength: 40
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: false
                        Layout.preferredWidth: 104
                        spacing: 4
                        DrawerPage.Caption { text: qsTr("Unit") }
                        Field {
                            id: unitField
                            objectName: "mathUnitField"
                            maximumLength: 12
                        }
                    }
                }
                DrawerPage.Caption { text: qsTr("Formula, for example %1").arg("\u2066SUPPLY_V * SUPPLY_I\u2069") }
                // a formula reads left to right in every language
                Field {
                    id: formulaField
                    objectName: "mathFormulaField"
                    LayoutMirroring.enabled: false
                    horizontalAlignment: Text.AlignLeft
                    Accessible.name: qsTr("Formula")
                    font.family: PhoneTheme.monoFamily
                    font.pixelSize: 15
                    onAccepted: if (saveButton.enabled) saveButton.clicked()
                }
                // the names that fit: a tap puts one in
                ListView {
                    id: names
                    objectName: "mathNames"
                    Layout.fillWidth: true
                    implicitHeight: 48
                    orientation: ListView.Horizontal
                    LayoutMirroring.enabled: false
                    LayoutMirroring.childrenInherit: true
                    spacing: 8
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: sheet.form ? sheet.book.suggest(formulaField.text, formulaField.cursorPosition) : []
                    delegate: AbstractButton {
                        id: suggestion
                        required property var modelData
                        objectName: "mathSuggestion"
                        text: modelData.name
                        implicitHeight: 48
                        implicitWidth: Math.max(48, chipWords.implicitWidth + 24)
                        focusPolicy: Qt.NoFocus
                        onClicked: sheet.takeName(modelData.name)
                        background: Item {
                            Rectangle {
                                anchors.fill: parent
                                anchors.topMargin: 6
                                anchors.bottomMargin: 6
                                radius: 8
                                color: PhoneTheme.accentSoft
                                border.color: PhoneTheme.accent
                                PressTint { pressed: suggestion.pressed }
                            }
                        }
                        contentItem: Item {
                            Row {
                                id: chipWords
                                anchors.centerIn: parent
                                spacing: 5
                                Text {
                                    text: suggestion.modelData.name
                                    color: PhoneTheme.text
                                    font.pixelSize: 14
                                    font.weight: Font.Medium
                                }
                                Text {
                                    visible: text.length > 0
                                    text: suggestion.modelData.detail
                                    color: PhoneTheme.muted
                                    font.pixelSize: 13
                                }
                            }
                        }
                    }
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: names.count === 0
                        text: formulaField.length === 0 ? qsTr("Type a register's name") : ""
                        color: PhoneTheme.muted
                        font.pixelSize: 13
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    LayoutMirroring.enabled: false
                    LayoutMirroring.childrenInherit: true
                    Repeater {
                        model: ["+", "-", "*", "/", "^", "(", ")"]
                        SignButton {
                            required property string modelData
                            objectName: "mathSign"
                            text: modelData
                        }
                    }
                }
                Label {
                    objectName: "mathState"
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                    text: formulaField.length === 0 ? " " : PhoneTheme.breakable(sheet.verdict.text)
                    // not right yet is no fault while it is being typed: quiet, not red
                    color: sheet.verdict.ok ? PhoneTheme.good : PhoneTheme.muted
                    font.pixelSize: 14
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Button {
                        objectName: "mathDelete"
                        Material.roundedScale: Material.SmallScale
                        visible: sheet.editing >= 0
                        implicitHeight: 52
                        flat: !sheet.asking
                        highlighted: sheet.asking
                        Material.accent: PhoneTheme.badFill
                        Material.foreground: sheet.asking ? "white" : PhoneTheme.bad
                        // the second tap deletes it
                        text: sheet.asking ? qsTr("Delete it?") : qsTr("Delete")
                        onClicked: {
                            if (!sheet.asking) {
                                sheet.asking = true
                                return
                            }
                            sheet.book.remove(sheet.editing)
                            sheet.done()
                        }
                    }
                    Button {
                        id: saveButton
                        objectName: "mathSave"
                        Material.roundedScale: Material.SmallScale
                        Layout.fillWidth: true
                        implicitHeight: 52
                        highlighted: true
                        Material.accent: PhoneTheme.accentFill
                        enabled: sheet.verdict.ok && nameField.text.trim().length > 0
                        text: sheet.editing < 0 ? qsTr("Draw it") : qsTr("Save")
                        onClicked: if (sheet.book.save(sheet.editing, nameField.text, unitField.text, formulaField.text)) sheet.done()
                    }
                }
            }
        }
    }
    // saved or deleted: the list again when it came from there, else the chart
    function done() {
        Qt.inputMethod.hide()
        asking = false
        if (fromList && book.count > 0) form = false
        else close()
    }
}
