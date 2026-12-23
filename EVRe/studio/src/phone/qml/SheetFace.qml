// SPDX-License-Identifier: Apache-2.0
// The face of a sheet that comes from the window's foot: its top corners round, its drag handle.
import QtQuick
import EVRe.Phone

Rectangle {
    color: PhoneTheme.surface
    topLeftRadius: 16
    topRightRadius: 16
    border.color: PhoneTheme.border
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 10
        width: 32
        height: 4
        radius: 1
        color: PhoneTheme.control
    }
}
