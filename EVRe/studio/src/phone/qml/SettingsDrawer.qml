// SPDX-License-Identifier: Apache-2.0
// The Settings drawer, opened by the header's sliders (the rail's across): a page from the end edge (the right; the
// left in Arabic), so it reads apart from Connect. Device: Allow writes, Reconnect by itself, Connect to the last device when the app opens. Polling: on or off and its
// interval, the measured rate. Recording: where the file goes, or what the last one is (Record itself is in the
// header). Display: the theme, the language (applied at once), the screen kept on. Help at the end.
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

DrawerPage {
    id: drawer
    // the Help screen asked for: Main.qml opens it once the drawer is gone
    signal helpAsked()
    signal recordingsAsked()

    edge: rtl ? Qt.LeftEdge : Qt.RightEdge
    prefix: "settings"
    title: qsTr("Settings")
    choiceLists: [languageBox, autoSendBox]
    // at its top every time (it kept the scroll it was left at)
    onAboutToShow: flick.contentY = 0

    // one of the themes: a rounded square 40 high in a 48 dp target
    component ThemeTile: AbstractButton {
        id: tile
        property string code
        readonly property bool chosen: PhoneTheme.choice === code
        objectName: "theme_" + code
        implicitWidth: Math.max(72, tileText.implicitWidth + 20)
        implicitHeight: 48
        focusPolicy: Qt.NoFocus
        Accessible.role: Accessible.RadioButton
        Accessible.name: text
        Accessible.checked: chosen
        onClicked: PhoneTheme.choice = code
        background: Item {
            Rectangle {
                objectName: "themeFace"
                anchors.fill: parent
                anchors.topMargin: 4
                anchors.bottomMargin: 4
                radius: 8
                color: tile.chosen ? PhoneTheme.accentSoft : "transparent"
                border.color: tile.chosen ? PhoneTheme.accent : PhoneTheme.control
                PressTint { pressed: tile.pressed }
            }
        }
        contentItem: Item {
            Label {
                id: tileText
                objectName: "themeText"
                anchors.centerIn: parent
                text: tile.text
                color: tile.chosen ? PhoneTheme.accent : PhoneTheme.text
                font.pixelSize: 14
                font.weight: Font.Medium
            }
        }
    }

    startColumn: [
        DrawerPage.Group {
            text: qsTr("Device")
            DrawerPage.SwitchRow {
                text: qsTr("Allow writes")
                switchName: "writesSwitch"
                checked: PhoneSession.writesEnabled
                onToggled: on => PhoneSession.writesEnabled = on
            }
            DrawerPage.SwitchRow {
                text: qsTr("Reconnect by itself")
                switchName: "reconnectSwitch"
                checked: PhoneSession.autoReconnect
                onToggled: on => PhoneSession.autoReconnect = on
            }
            DrawerPage.SwitchRow {
                text: qsTr("Connect to the last device when the app opens")
                switchName: "connectStartSwitch"
                checked: PhoneSession.connectAtStart
                onToggled: on => PhoneSession.connectAtStart = on
            }
        },
        DrawerPage.Group {
            text: qsTr("Polling")
            DrawerPage.SwitchRow {
                text: qsTr("Poll the registers")
                switchName: "pollSwitch"
                checked: PhoneSession.polling
                onToggled: on => PhoneSession.polling = on
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    text: qsTr("Interval (ms)")
                    color: PhoneTheme.text
                    font.pixelSize: 16
                    elide: Text.ElideRight
                }
                SpinBox {
                    id: intervalBox
                    objectName: "intervalBox"
                    from: 0
                    to: 60000
                    stepSize: 10
                    editable: true
                    value: PhoneSession.intervalMs
                    Accessible.name: qsTr("Interval (ms)")
                    onActiveFocusChanged: if (activeFocus) {
                        drawer.typing = intervalBox
                        Qt.callLater(drawer.reveal)
                    }
                    onValueModified: PhoneSession.intervalMs = value
                    // milliseconds stay left to right, as every number
                    LayoutMirroring.enabled: false
                    // a typed number taken once the typing rests (the owner: 10 typed over 100 polled at 100 until
                    // another button was pressed: a SpinBox takes its text only on Enter or when its focus goes, and a
                    // phone's keyboard gives neither). The rest, so "10" is not polled at 1 ms on its way
                    Timer {
                        id: intervalTyped
                        interval: 600
                        onTriggered: {
                            const typed = intervalBox.valueFromText(intervalBox.contentItem.text, intervalBox.locale)
                            if (!isNaN(typed) && typed >= intervalBox.from && typed <= intervalBox.to
                                    && typed !== PhoneSession.intervalMs)
                                PhoneSession.intervalMs = typed
                        }
                    }
                    Connections {
                        target: intervalBox.contentItem
                        // not the box's own writing of its value: a text typed
                        function onTextChanged() {
                            if (intervalBox.contentItem.text !== intervalBox.textFromValue(intervalBox.value, intervalBox.locale))
                                intervalTyped.restart()
                        }
                    }
                }
            }
            DrawerPage.Note {
                objectName: "pollText"
                text: PhoneSession.pollText.length > 0 ? PhoneSession.pollText : qsTr("0 ms: as fast as the device answers")
            }
            // the device sends by itself: apart from the polls, with what it does or why it is not offered under it
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: PhoneTheme.border
            }
            DrawerPage.SwitchRow {
                objectName: "autoSendRow"
                text: qsTr("Auto send")
                switchName: "autoSendSwitch"
                enabled: PhoneSession.autoSendOffered || PhoneSession.autoSend
                opacity: enabled ? 1 : 0.5
                checked: PhoneSession.autoSend
                onToggled: on => PhoneSession.autoSend = on
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                visible: PhoneSession.autoSendOffered
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    text: qsTr("Times a second")
                    color: PhoneTheme.text
                    font.pixelSize: 16
                    elide: Text.ElideRight
                }
                ChoiceBox {
                    id: autoSendBox
                    title: qsTr("Times a second")
                    tiles: true
                    objectName: "autoSendBox"
                    textName: "autoSendRateText"
                    Layout.preferredWidth: 136
                    model: PhoneSession.autoSendRates
                    readonly property int chosen: Math.max(0, PhoneSession.autoSendRates.indexOf(PhoneSession.autoSendHz))
                    currentIndex: chosen
                    onModelChanged: currentIndex = Qt.binding(() => chosen)
                    displayText: String(PhoneSession.autoSendHz)
                    onActivated: index => PhoneSession.autoSendHz = PhoneSession.autoSendRates[index]
                }
            }
            DrawerPage.Note {
                objectName: "autoSendText"
                text: PhoneSession.autoSendText
                color: PhoneSession.autoSendShort ? PhoneTheme.warn : PhoneTheme.muted
            }
        },
        DrawerPage.Group {
            text: qsTr("Recording")
            // every recording on the phone: how many, a tap lists them
            AbstractButton {
                id: recordingsRow
                objectName: "recordingsRow"
                Layout.fillWidth: true
                implicitHeight: 48
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Recordings") + ", " + PhoneSession.recordings.count
                onClicked: drawer.recordingsAsked()
                background: PressTint {
                    radius: 8
                    pressed: recordingsRow.pressed
                }
                contentItem: RowLayout {
                    spacing: 8
                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignLeft
                        text: qsTr("Recordings")
                        color: PhoneTheme.text
                        font.pixelSize: 16
                        elide: Text.ElideRight
                    }
                    Label {
                        objectName: "recordingsCount"
                        text: PhoneSession.recordings.count
                        color: PhoneTheme.muted
                        font.pixelSize: 15
                    }
                    PhoneIcon {
                        kind: "next"
                        size: 18
                        color: PhoneTheme.muted
                        rotation: Qt.application.layoutDirection === Qt.RightToLeft ? 180 : 0
                    }
                }
            }
            DrawerPage.Note {
                objectName: "recordText"
                text: PhoneSession.recordText.length > 0 ? PhoneSession.recordText
                                                         : qsTr("A CSV of the logged registers, in the app's folder.")
            }
        }
    ]

    endColumn: [
        DrawerPage.Group {
            text: qsTr("Display")
            // System, Light or Dark side by side, the one chosen lit; on a narrow phone under their name
            GridLayout {
                id: themeRow
                objectName: "themeRow"
                Layout.fillWidth: true
                columns: themeName.implicitWidth + columnSpacing + themeTiles.implicitWidth <= width ? 2 : 1
                columnSpacing: 12
                rowSpacing: 0
                Label {
                    id: themeName
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    text: qsTr("Theme")
                    color: PhoneTheme.text
                    font.pixelSize: 16
                }
                Row {
                    id: themeTiles
                    spacing: 8
                    ThemeTile {
                        code: "system"
                        text: qsTr("System")
                    }
                    ThemeTile {
                        code: "light"
                        text: qsTr("Light")
                    }
                    ThemeTile {
                        code: "dark"
                        text: qsTr("Dark")
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Label {
                    horizontalAlignment: Text.AlignLeft
                    text: qsTr("Language")
                    color: PhoneTheme.text
                    font.pixelSize: 16
                }
                ChoiceBox {
                    id: languageBox
                    title: qsTr("Language")
                    notes: [qsTr("As the phone's"), "", ""]
                    objectName: "languageBox"
                    textName: "languageText"
                    Layout.fillWidth: true
                    // each language in its own words, as the desktop's sidebar lists them
                    model: [qsTr("System"), "English", "العربية"]
                    readonly property int chosen: Math.max(0, PhoneLanguage.codes.indexOf(PhoneLanguage.choice))
                    currentIndex: chosen
                    // "System" said in another language is another model: a box starts at its first again
                    onModelChanged: currentIndex = Qt.binding(() => chosen)
                    onActivated: index => PhoneLanguage.choice = PhoneLanguage.codes[index]
                }
            }
            DrawerPage.SwitchRow {
                text: qsTr("Keep the screen on while connected")
                switchName: "keepScreenSwitch"
                checked: PhoneSession.keepScreenOn
                onToggled: on => PhoneSession.keepScreenOn = on
            }
        },
        DrawerPage.OutlinedButton {
            objectName: "helpButton"
            text: qsTr("Help")
            // Settings stays under it: a back from the Help returns here, one step
            onClicked: drawer.helpAsked()
        }
    ]
}
