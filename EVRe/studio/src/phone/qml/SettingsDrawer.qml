// SPDX-License-Identifier: Apache-2.0
// The Settings drawer, opened by the header's sliders (the rail's across): a page from the end edge (the right; the
// left in Arabic), so it reads apart from Connect. Device: Allow writes, Reconnect by itself, Connect to the last device when the app opens. Polling: on or off and its
// interval, the measured rate. Recording: where the file goes, or what the last one is (Record itself is in the
// header). Display: the theme, the language with its restart, the screen kept on. Help at the end. A register's sheet
// that wants writes opens it at Allow writes, that row lit for a moment (openAtWrites).
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import EVRe.Phone

DrawerPage {
    id: drawer
    // the Help screen asked for: Main.qml opens it once the drawer is gone
    signal helpAsked()

    edge: rtl ? Qt.LeftEdge : Qt.RightEdge
    prefix: "settings"
    title: qsTr("Settings")
    property bool atWrites: false
    function openAtWrites() {
        atWrites = true
        open()
    }
    onAboutToShow: {
        // at its top every time (it kept the scroll it was left at)
        flick.contentY = 0
        if (!atWrites) return
        atWrites = false
        drawer.show(writesRow, 16)
        writesRow.flash()
    }

    startColumn: [
        DrawerPage.Group {
            text: qsTr("Device")
            DrawerPage.SwitchRow {
                id: writesRow
                text: qsTr("Allow writes")
                switchName: "writesSwitch"
                glowName: "writesGlow"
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
        },
        DrawerPage.Group {
            text: qsTr("Recording")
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
            DrawerPage.SwitchRow {
                text: qsTr("Dark theme")
                switchName: "themeSwitch"
                checked: PhoneTheme.dark
                onToggled: on => PhoneTheme.dark = on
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
                DrawerPage.ChoiceBox {
                    objectName: "languageBox"
                    textName: "languageText"
                    Layout.fillWidth: true
                    // each language in its own words, as the desktop's sidebar lists them
                    model: [qsTr("System"), "English", "العربية"]
                    currentIndex: Math.max(0, PhoneLanguage.codes.indexOf(PhoneLanguage.choice))
                    onActivated: index => PhoneLanguage.choice = PhoneLanguage.codes[index]
                }
            }
            DrawerPage.Note {
                objectName: "languageNote"
                visible: PhoneLanguage.pending
                text: qsTr("The language changes when the app is opened again.")
                color: PhoneTheme.warn
                font.pixelSize: 14
            }
            // the way to it now, as the desktop's sidebar has it: the app closed and opened again
            DrawerPage.OutlinedButton {
                objectName: "restartButton"
                visible: PhoneLanguage.pending
                text: qsTr("Restart now")
                onClicked: PhoneLanguage.restart()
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
            onClicked: {
                drawer.close()
                drawer.helpAsked()
            }
        }
    ]
}
