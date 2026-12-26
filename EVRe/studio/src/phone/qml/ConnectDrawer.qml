// SPDX-License-Identifier: Apache-2.0
// The Connect drawer, opened by a tap on the header's link line (the rail's link across): a page from the start edge
// (the left; the right in Arabic). With no link wanted, from the quickest way in to the longest: "Plugged in now", the
// USB devices on the phone, a tap connects (the baud rate under them, for a serial adapter); "Recent", the last devices
// that answered over TCP or USB (PhoneSession.recents), a tap connects, the cross at a row's end takes it off the list; "New
// address", a host, a port and a token, the map and Connect. A token is kept only with Remember ticked: a recent device that wants one and has none kept fills
// the fields in and asks for it. While a link is wanted these give way to its state: a dot in its colour and its
// words, the device's ID, the link's health, what troubles it, and Disconnect (Cancel, Stop reconnecting); the map can
// be changed with the link up. A link that closed says why at the top, over the lists.
// At the app's start the last device connects by itself; one that wants its token opens this page on it, its field ready
// (openAtToken); so does a tap on Connect in the Registers' strip, and for a USB device that is not plugged in the page opens
// at its row under Recent, lit for a moment (openAtRecent).
// A link asked for here closes the page once it is up, after a moment in which its green state is seen: the values are
// under it. Not when the try fails (the reason stays in view), when a reconnect by itself comes through, or when the page
// was opened with the link up (to look at it, or to disconnect).
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Dialogs
import QtQuick.Layouts
import EVRe.Phone

DrawerPage {
    id: drawer

    edge: rtl ? Qt.RightEdge : Qt.LeftEdge
    title: qsTr("Connect")
    choiceLists: [baudBox, mapBox]
    onAboutToShow: {
        PhoneSession.refreshPorts()
        // at its top every time (it kept the scroll it was left at)
        flick.contentY = 0
        drawer.askedFor = ""
        drawer.askedHere = false
        upSeen.stop()
        if (atToken) drawer.askToken(PhoneSession.recents[0])
        if (atRecent) Qt.callLater(() => {
            const row = recentRows.itemAt(0)
            if (!row) return
            drawer.show(row, 16)
            row.flash()
        })
        atRecent = false
    }
    // the field once the page is in: the focus is the popup's until then
    onOpened: {
        if (atToken) {
            tokenField.forceActiveFocus()
            // across, Connect under it in sight too
            Qt.callLater(() => drawer.show(connectNew, 16))
        }
        atToken = false
    }
    property bool atToken: false
    function openAtToken() {
        atToken = true
        open()
    }
    property bool atRecent: false
    function openAtRecent() {
        atRecent = true
        open()
    }

    // a try started by a tap on this page, still under way: its link up closes the page
    property bool askedHere: false
    Connections {
        target: PhoneSession
        enabled: drawer.askedHere
        function onLinkChanged() {
            switch (PhoneSession.state) {
            case PhoneSession.Waiting:
            case PhoneSession.Connecting:
                break
            case PhoneSession.Connected:
                if (!upSeen.running) upSeen.start()
                break
            default: // refused, lost or stopped: what comes after is no longer this tap's
                drawer.askedHere = false
                upSeen.stop()
            }
        }
    }
    Timer {
        id: upSeen
        objectName: "upSeen"
        interval: 900
        onTriggered: {
            drawer.askedHere = false
            drawer.close()
        }
    }

    // a board plugged in or out shows in the list while the drawer is open
    Timer {
        interval: 2000
        repeat: true
        running: drawer.visible
        onTriggered: PhoneSession.refreshPorts()
    }

    // the state's colour, as the header's line has it (connected but timeouts or errors rising: the warning's)
    readonly property color stateColor: {
        switch (PhoneSession.state) {
        case PhoneSession.Connected: return PhoneSession.linkTroubled ? PhoneTheme.warn : PhoneTheme.good
        case PhoneSession.Closed: return PhoneTheme.bad
        case PhoneSession.Off: return PhoneTheme.text
        default: return PhoneTheme.warn
        }
    }
    readonly property bool linkUp: PhoneSession.wantConnected || PhoneSession.state === PhoneSession.Connected
    // the recent device whose token is asked for, by its name
    property string askedFor: ""

    function connectTyped() {
        drawer.askedFor = ""
        drawer.askedHere = true
        PhoneSession.connectTcp(hostField.text, parseInt(portField.text), tokenField.text, remember.checked)
    }
    // a TCP device's address in the fields
    function fillIn(recent) {
        hostField.text = recent.host
        portField.text = recent.port
        tokenField.text = ""
    }
    function askToken(recent) {
        drawer.fillIn(recent)
        drawer.askedFor = recent.name
    }
    function connectRecent(recent, index) {
        if (!recent.usb) drawer.fillIn(recent)
        drawer.askedHere = true
        if (PhoneSession.connectRecent(index)) return
        drawer.askedHere = false
        if (!recent.token) return
        drawer.askedFor = recent.name
        tokenField.forceActiveFocus()
    }

    // a device to connect to by a tap: its icon, its name over what tells it from another, and at its end a chevron or
    // the cross that forgets it, a button of its own (also on a row that cannot connect now)
    component DeviceRow: Item {
        id: deviceRow
        property string glyph: "usb"
        property string title: ""
        property string detail: ""
        // plugged in now: the likely one, lit
        property bool lit: false
        property bool usable: true
        property bool forgettable: false
        signal chosen()
        signal forgotten()
        // lit for a moment: the finger was sent here
        function flash() { glowMotion.restart() }
        Layout.fillWidth: true
        implicitHeight: 64
        AbstractButton {
            id: deviceButton
            objectName: "deviceButton"
            anchors.fill: parent
            enabled: deviceRow.usable
            focusPolicy: Qt.NoFocus
            Accessible.name: deviceRow.title + ", " + deviceRow.detail
            onClicked: deviceRow.chosen()
            background: Rectangle {
                radius: 10
                color: deviceRow.lit ? PhoneTheme.accentSoft : PhoneTheme.surface
                border.color: deviceRow.lit ? PhoneTheme.accent : PhoneTheme.border
                PressTint {
                    pressed: deviceButton.pressed
                }
            }
            contentItem: Item {
                PhoneIcon {
                    id: deviceIcon
                    anchors.left: parent.left
                    anchors.leftMargin: 16
                    anchors.verticalCenter: parent.verticalCenter
                    kind: deviceRow.glyph
                    color: deviceRow.lit ? PhoneTheme.accent : PhoneTheme.muted
                }
                Label {
                    id: deviceName
                    objectName: "deviceName"
                    anchors.left: deviceIcon.right
                    anchors.right: parent.right
                    anchors.leftMargin: 14
                    anchors.rightMargin: 52
                    // the two lines together in the middle of the row
                    anchors.bottom: parent.verticalCenter
                    anchors.bottomMargin: -2
                    horizontalAlignment: Text.AlignLeft
                    text: deviceRow.title
                    color: deviceRow.usable ? PhoneTheme.text : PhoneTheme.muted
                    font.pixelSize: 16
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                }
                Label {
                    id: deviceDetail
                    objectName: "deviceDetail"
                    anchors.left: deviceName.left
                    anchors.right: deviceName.right
                    anchors.top: deviceName.bottom
                    anchors.topMargin: 1
                    horizontalAlignment: Text.AlignLeft
                    text: deviceRow.detail
                    color: PhoneTheme.muted
                    font.pixelSize: 13
                    elide: Text.ElideRight
                }
                PhoneIcon {
                    anchors.right: parent.right
                    anchors.rightMargin: 17
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !deviceRow.forgettable
                    kind: drawer.rtl ? "back" : "next"
                    size: 18
                    color: PhoneTheme.muted
                }
            }
        }
        Rectangle {
            id: glow
            objectName: "deviceGlow"
            anchors.fill: parent
            radius: 10
            color: Qt.alpha(PhoneTheme.accent, 0.12)
            border.color: PhoneTheme.accent
            border.width: 2
            opacity: 0
            SequentialAnimation {
                id: glowMotion
                NumberAnimation { target: glow; property: "opacity"; to: 1; duration: PhoneSession.motion ? 250 : 0 }
                PauseAnimation { duration: 1600 }
                NumberAnimation { target: glow; property: "opacity"; to: 0; duration: PhoneSession.motion ? 700 : 0 }
            }
        }
        ToolButton {
            id: forget
            objectName: "deviceForget"
            anchors.right: parent.right
            anchors.rightMargin: 2
            anchors.verticalCenter: parent.verticalCenter
            width: 48
            height: 48
            visible: deviceRow.forgettable
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("Forget %1").arg(deviceRow.title)
            onClicked: deviceRow.forgotten()
            background: Item {
                PressTint {
                    anchors.margins: 4
                    radius: 8
                    pressed: forget.down
                }
            }
            contentItem: Item {
                PhoneIcon {
                    anchors.centerIn: parent
                    kind: "clear"
                    size: 18
                    color: PhoneTheme.muted
                }
            }
        }
    }
    // a field's way into the view above the keyboard
    component Field: TextField {
        id: field
        Layout.fillWidth: true
        // 48 high in the card, its caption over it: Material's 56 is for a title inside its frame
        implicitHeight: 48
        topPadding: 8
        bottomPadding: 8
        onActiveFocusChanged: if (activeFocus) {
            drawer.typing = field
            Qt.callLater(drawer.reveal)
        }
    }

    FileDialog {
        id: mapDialog
        title: qsTr("Open map")
        nameFilters: [qsTr("Maps (*.json)")]
        onAccepted: PhoneSession.loadMap(selectedFile.toString())
    }

    startColumn: [
        // the link: what it is, or why it is not, by a dot in the state's colour
        DrawerPage.Group {
            objectName: "linkCard"
            visible: PhoneSession.state !== PhoneSession.Off
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Rectangle {
                    objectName: "linkDot"
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 6
                    width: 10
                    height: 10
                    radius: 2.5
                    color: PhoneSession.state === PhoneSession.Off ? PhoneTheme.muted : drawer.stateColor
                }
                DrawerPage.Note {
                    objectName: "linkText"
                    text: PhoneSession.linkText
                    color: drawer.stateColor
                    font.pixelSize: 15
                    font.weight: Font.Medium
                }
            }
            DrawerPage.Note {
                objectName: "linkDetail"
                Layout.leftMargin: 20
                visible: text.length > 0
                text: PhoneSession.linkDetail
            }
            DrawerPage.Note {
                objectName: "deviceText"
                Layout.leftMargin: 20
                visible: PhoneSession.state === PhoneSession.Connected
                text: PhoneSession.deviceText
                color: PhoneTheme.text
                font.pixelSize: 14
            }
            DrawerPage.Note {
                objectName: "deviceWarning"
                Layout.leftMargin: 20
                visible: text.length > 0 && PhoneSession.state === PhoneSession.Connected
                text: PhoneSession.deviceWarning
                color: PhoneTheme.warn
            }
            // the link's health, live, as the desktop's status bar: latency, frames each way, timeouts, error
            // answers and bad frames. Its parts wrap whole, a dot between two on one line and none at a line's start
            // or end (wrapped as a sentence, a line began or ended with the dot)
            Flow {
                id: healthFlow
                objectName: "linkHealth"
                Layout.fillWidth: true
                Layout.leftMargin: 20
                visible: PhoneSession.state === PhoneSession.Connected && text.length > 0
                property string text: PhoneSession.healthText
                readonly property var parts: text.length > 0 ? text.split(" · ") : []
                Repeater {
                    id: healthParts
                    // a count, not the texts: the parts stay as their numbers change
                    model: healthFlow.parts.length
                    Row {
                        id: healthPart
                        required property int index
                        objectName: "linkHealthPart"
                        Text {
                            text: healthFlow.parts[healthPart.index] || ""
                            color: PhoneTheme.muted
                            font.pixelSize: 13
                            font.features: { "tnum": 1 }
                        }
                        // the dot after this part, shown while the next one is on the same line
                        Text {
                            objectName: "linkHealthDot"
                            leftPadding: 6
                            rightPadding: 6
                            horizontalAlignment: Text.AlignHCenter
                            text: "·"
                            color: PhoneTheme.muted
                            font.pixelSize: 13
                            opacity: {
                                const next = healthParts.count > 0 ? healthParts.itemAt(healthPart.index + 1) : null
                                return next && Math.abs(next.y - healthPart.y) < 0.5 ? 1 : 0
                            }
                        }
                    }
                }
            }
            // while timeouts, errors or bad frames rise: why the link's line is amber, with the warning's mark
            RowLayout {
                objectName: "linkTroubleRow"
                Layout.fillWidth: true
                Layout.leftMargin: 20
                visible: PhoneSession.state === PhoneSession.Connected && PhoneSession.linkTroubled
                spacing: 6
                PhoneIcon {
                    objectName: "linkTroubleIcon"
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 1
                    kind: "warn"
                    size: 16
                    color: PhoneTheme.warn
                }
                DrawerPage.Note {
                    objectName: "linkTrouble"
                    text: PhoneSession.troubleText
                    color: PhoneTheme.warn
                    font.weight: Font.Medium
                }
            }
            // Disconnect (Cancel, Stop reconnecting) in the danger's fill
            Button {
                // the one button that says what Connect does now: this one while a link is wanted, else the new address's
                objectName: drawer.linkUp ? "connectButton" : "disconnectButton"
                Material.roundedScale: Material.SmallScale
                Layout.fillWidth: true
                Layout.topMargin: 4
                implicitHeight: 52
                visible: drawer.linkUp
                highlighted: true
                Material.accent: PhoneTheme.badFill
                text: PhoneSession.connectText
                font.pixelSize: 15
                onClicked: PhoneSession.disconnectLink()
            }
        },
        // the USB devices on the phone
        DrawerPage.Group {
            objectName: "usbPanel"
            visible: !drawer.linkUp
            bare: true
            text: qsTr("Plugged in now")
            Repeater {
                model: PhoneSession.ports
                DeviceRow {
                    id: portRow
                    required property string name
                    required property string product
                    required property string ids
                    required property string mapped
                    objectName: "portRow"
                    lit: true
                    title: mapped.length > 0 ? mapped : product.length > 0 ? product : qsTr("USB device")
                    detail: mapped.length > 0 ? qsTr("USB %1, found by its map").arg(ids) : qsTr("USB %1").arg(ids)
                    onChosen: {
                        drawer.askedHere = true
                        PhoneSession.connectUsb(name, PhoneSession.baudRates[baudBox.currentIndex])
                    }
                }
            }
            DrawerPage.Note {
                objectName: "noPorts"
                visible: PhoneSession.ports.count === 0
                text: qsTr("No USB device found: plug the board in (through a USB OTG adapter).")
            }
            RowLayout {
                Layout.fillWidth: true
                visible: PhoneSession.ports.count > 0
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignLeft
                        text: qsTr("Baud rate")
                        color: PhoneTheme.text
                        font.pixelSize: 15
                        elide: Text.ElideRight
                    }
                    DrawerPage.Note { text: qsTr("A USB CDC board ignores the baud rate.") }
                }
                ChoiceBox {
                    id: baudBox
                    title: qsTr("Baud rate")
                    note: qsTr("A USB CDC board ignores the baud rate.")
                    tiles: true
                    objectName: "baudBox"
                    Layout.preferredWidth: 136
                    model: PhoneSession.baudRates
                    currentIndex: Math.max(0, PhoneSession.baudRates.indexOf(PhoneSession.baud))
                }
            }
        },
        // the devices that answered before
        DrawerPage.Group {
            objectName: "recentPanel"
            visible: !drawer.linkUp && PhoneSession.recents.length > 0
            bare: true
            text: qsTr("Recent")
            Repeater {
                id: recentRows
                model: PhoneSession.recents
                DeviceRow {
                    id: recentRow
                    required property var modelData
                    required property int index
                    objectName: "recentRow"
                    glyph: modelData.usb ? "usb" : "network"
                    usable: !modelData.usb || modelData.plugged
                    title: modelData.name
                    detail: modelData.usb ? (modelData.plugged ? qsTr("USB %1").arg(modelData.ids)
                                                               : qsTr("USB %1, not plugged in").arg(modelData.ids))
                                          : qsTr("%1, port %2").arg(modelData.host).arg(modelData.port)
                    forgettable: true
                    onChosen: drawer.connectRecent(modelData, index)
                    onForgotten: PhoneSession.forgetRecent(index)
                }
            }
        }
    ]

    endColumn: [
        // a host, a port and a token, the map and Connect; with a link wanted the map alone
        DrawerPage.Group {
            objectName: "tcpPanel"
            text: drawer.linkUp ? qsTr("Map") : qsTr("New address")
            RowLayout {
                Layout.fillWidth: true
                visible: !drawer.linkUp
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    DrawerPage.Caption { text: qsTr("Host") }
                    Field {
                        id: hostField
                        objectName: "hostField"
                        text: PhoneSession.host
                        inputMethodHints: Qt.ImhUrlCharacters | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                        onAccepted: drawer.connectTyped()
                    }
                }
                ColumnLayout {
                    Layout.preferredWidth: 104
                    Layout.fillWidth: false
                    spacing: 6
                    DrawerPage.Caption { text: qsTr("Port") }
                    Field {
                        id: portField
                        objectName: "portField"
                        text: PhoneSession.port
                        inputMethodHints: Qt.ImhDigitsOnly
                        validator: IntValidator { bottom: 1; top: 65535 }
                        onAccepted: drawer.connectTyped()
                    }
                }
            }
            DrawerPage.Caption {
                // across it is in the field itself: Connect in sight under it in the 356 dp a phone has there
                visible: !drawer.linkUp && !drawer.low && drawer.askedFor.length === 0
                text: qsTr("Token, only if the device asks for one")
            }
            DrawerPage.Note {
                objectName: "tokenAsked"
                visible: !drawer.linkUp && drawer.askedFor.length > 0
                text: qsTr("%1 wants its token: type it, then Connect.").arg(drawer.askedFor)
                color: PhoneTheme.warn
            }
            // the token, and Remember beside it: a row more would push Connect out of sight across
            RowLayout {
                Layout.fillWidth: true
                visible: !drawer.linkUp
                spacing: 8
                Field {
                    id: tokenField
                    objectName: "tokenField"
                    echoMode: TextInput.Password
                    Accessible.name: qsTr("Token, only if the device asks for one")
                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                    onAccepted: drawer.connectTyped()
                    // that one is kept for this address, or its caption where the page is low, only while the field is empty.
                    // Not Material's placeholder: that one came with the keyboard (the page is low then) and was drawn over
                    // the token typed already
                    Label {
                        objectName: "tokenHint"
                        anchors.fill: parent
                        leftPadding: 16
                        rightPadding: 8
                        verticalAlignment: Text.AlignVCenter
                        horizontalAlignment: Text.AlignLeft
                        visible: tokenField.length === 0 && tokenField.preeditText.length === 0 && text.length > 0
                        text: remember.kept ? qsTr("Saved") : drawer.low && drawer.askedFor.length === 0 ? qsTr("Token, if asked for") : ""
                        color: PhoneTheme.muted
                        font.pixelSize: 15
                        elide: Text.ElideRight
                    }
                }
                // kept for this address once the device has taken it (PhoneSession, TokenVault); unticked, forgotten at once
                AbstractButton {
                    id: remember
                    objectName: "tokenRemember"
                    property bool kept: false
                    function look() {
                        const had = kept
                        kept = PhoneSession.tokenKept(hostField.text, parseInt(portField.text))
                        // a tick set for an address still being typed stays
                        if (kept !== had) checked = kept
                    }
                    Component.onCompleted: look()
                    Connections {
                        target: PhoneSession
                        function onTokensChanged() { remember.look() }
                    }
                    Connections {
                        target: hostField
                        function onTextChanged() { remember.look() }
                    }
                    Connections {
                        target: portField
                        function onTextChanged() { remember.look() }
                    }
                    visible: PhoneSession.canRemember
                    checkable: true
                    focusPolicy: Qt.NoFocus
                    implicitHeight: 48
                    implicitWidth: rememberRow.implicitWidth + 8
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: qsTr("Remember the token on this phone")
                    Accessible.checked: checked
                    onClicked: if (!checked) PhoneSession.forgetToken(hostField.text, parseInt(portField.text))
                    background: PressTint {
                        radius: 8
                        pressed: remember.pressed
                    }
                    contentItem: Item {
                        Row {
                            id: rememberRow
                            anchors.centerIn: parent
                            spacing: 8
                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                implicitWidth: 22
                                implicitHeight: 22
                                radius: 6
                                color: remember.checked ? PhoneTheme.accentFill : "transparent"
                                border.width: 2
                                border.color: remember.checked ? PhoneTheme.accentFill : PhoneTheme.control
                                PhoneIcon {
                                    anchors.centerIn: parent
                                    visible: remember.checked
                                    kind: "check"
                                    size: 16
                                    color: "white"
                                }
                            }
                            Text {
                                objectName: "tokenRememberText"
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("Remember")
                                color: PhoneTheme.text
                                font.pixelSize: 14
                            }
                        }
                    }
                }
            }
            // the map: one of the app's, or a file
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    visible: !drawer.linkUp
                    text: qsTr("Map")
                    color: PhoneTheme.muted
                    font.pixelSize: 13
                }
                ChoiceBox {
                    id: mapBox
                    title: qsTr("Map")
                    // each map's file, without its folder
                    notes: PhoneSession.mapFiles.map(file => String(file).replace(/^.*[\/\\]/, ""))
                    footText: qsTr("Open a file…")
                    onFootAsked: mapDialog.open()
                    objectName: "mapBox"
                    textName: "mapText"
                    Layout.fillWidth: true
                    model: PhoneSession.mapNames
                    currentIndex: PhoneSession.mapFiles.indexOf(PhoneSession.mapFile)
                    displayText: PhoneSession.mapName
                    onActivated: index => PhoneSession.loadMap(PhoneSession.mapFiles[index])
                }
            }
            DrawerPage.Note {
                objectName: "mapError"
                visible: PhoneSession.mapError.length > 0
                text: PhoneSession.mapError
                color: PhoneTheme.bad
            }
            Button {
                id: connectNew
                objectName: drawer.linkUp ? "connectNewButton" : "connectButton"
                Material.roundedScale: Material.SmallScale
                Layout.fillWidth: true
                implicitHeight: drawer.low ? 48 : 52
                visible: !drawer.linkUp
                highlighted: true
                Material.accent: PhoneTheme.accentFill
                text: PhoneSession.connectText
                font.pixelSize: 15
                onClicked: drawer.connectTyped()
            }
        }
    ]
}
