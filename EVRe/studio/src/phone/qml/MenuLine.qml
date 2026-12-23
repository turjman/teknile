// SPDX-License-Identifier: Apache-2.0
// The thin line between two rows of a menu or of a list of choices: at the top of its row, from edge to edge, the
// control colour at a third (the border colour is lost on a menu's raised face).
import QtQuick
import EVRe.Phone

Rectangle {
    objectName: "menuLine"
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    height: 1
    color: Qt.alpha(PhoneTheme.control, 0.4)
}
