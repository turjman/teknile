// SPDX-License-Identifier: Apache-2.0
// The scroll bar of a sheet that holds more than the window: a slim bar at its edge that stays, so a row cut at the
// foot reads as more to scroll. It takes no touch (a phone's list is dragged itself) and lies beside the content, in the
// margin: Material's is a grey block over it.
import QtQuick
import QtQuick.Controls
import EVRe.Phone

ScrollBar {
    id: slim
    property Flickable of
    policy: of && of.contentHeight > of.height + 0.5 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
    interactive: false
    minimumSize: 0.08
    padding: 3
    implicitWidth: 10
    // an empty one: Material's motion of the bar's opacity looks for it
    background: Item {}
    contentItem: Rectangle {
        objectName: "slimBar"
        implicitWidth: 4
        radius: 1 // a rounded rectangle, no pill (the owner's rule)
        color: PhoneTheme.control
        visible: slim.policy === ScrollBar.AlwaysOn
    }
}
