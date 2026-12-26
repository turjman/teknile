// SPDX-License-Identifier: Apache-2.0
// The phone's small icons, drawn from rectangles on a grid of 24 (scaled to `size`): no icon font and no symbol
// character, which a phone's font may not have ("☰" showed as a box on a Samsung phone). The tab bar's four
// (registers, chart, monitor, log), the header's settings (two sliders), Connect's devices (usb: the plug's trident; network), the search field's magnifier and its clear cross, the register sheet's warning
// and Copy (copy: two sheets), its Pin (a drawing pin), the chevrons (back and next: the Help and a register's row; down: the link's pill), the
// Log's levels (info: a filled rounded square with an i; warn: a triangle with an exclamation mark; error: a filled
// rounded square with a cross: their marks and the triangle tell a level without its colour too) and the Chart's: its full screen (expand: four corners out,
// the bars hidden; shrink: four corners in, the bars back), Hold (pause), lanes, cursors, measure, turn (the phone across)
// and more; and the menus' (eye, range, remove, bin, fast, folder); add: a plus.
// The strokes are 2 units wide with round ends (a line's ends, not a shape); a stroke at an angle is a turned
// rectangle, smoothed. The shapes are rounded squares (the owner: no circles), but for the magnifier's lens, which is
// round because a magnifier is.
import QtQuick

Item {
    id: icon
    property string kind: "registers"
    property color color: "black"
    // the warning's mark, on its filled rounded square
    property color markColor: "white"
    property real size: 24
    readonly property real u: size / 24

    implicitWidth: size
    implicitHeight: size

    // a straight stroke from (x1, y1) to (x2, y2), in grid units
    component Stroke: Rectangle {
        objectName: "iconStroke"
        property real x1
        property real y1
        property real x2
        property real y2
        property real weight: 2
        readonly property real length: Math.sqrt((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1))
        width: (length + weight) * icon.u
        height: weight * icon.u
        radius: height / 2
        x: ((x1 + x2) / 2) * icon.u - width / 2
        y: ((y1 + y2) / 2) * icon.u - height / 2
        rotation: Math.atan2(y2 - y1, x2 - x1) * 180 / Math.PI
        antialiasing: true
        color: icon.color
    }
    // an outlined box, in grid units
    component Box: Rectangle {
        property real x1
        property real y1
        property real x2
        property real y2
        x: x1 * icon.u
        y: y1 * icon.u
        width: (x2 - x1) * icon.u
        height: (y2 - y1) * icon.u
        radius: 2.5 * icon.u
        color: "transparent"
        border.width: 2 * icon.u
        border.color: icon.color
        antialiasing: true
    }

    // registers: a list, a dot and a line per row
    Item {
        anchors.fill: parent
        visible: icon.kind === "registers"
        Repeater {
            model: [6, 12, 18]
            Item {
                anchors.fill: parent
                Rectangle {
                    x: 3 * icon.u
                    y: (modelData - 1.75) * icon.u
                    width: 3.5 * icon.u
                    height: 3.5 * icon.u
                    radius: 1 * icon.u
                    color: icon.color
                    antialiasing: true
                }
                Stroke { x1: 10; y1: modelData; x2: 20; y2: modelData }
            }
        }
    }
    // chart: two axes and a line over them
    Item {
        anchors.fill: parent
        visible: icon.kind === "chart"
        Stroke { x1: 4; y1: 3; x2: 4; y2: 20 }
        Stroke { x1: 4; y1: 20; x2: 21; y2: 20 }
        Stroke { x1: 8; y1: 15; x2: 12; y2: 10 }
        Stroke { x1: 12; y1: 10; x2: 15; y2: 13 }
        Stroke { x1: 15; y1: 13; x2: 20; y2: 6 }
    }
    // monitor: a screen with a prompt and a line of text
    Item {
        anchors.fill: parent
        visible: icon.kind === "monitor"
        Box { x1: 2; y1: 4; x2: 22; y2: 20 }
        Stroke { x1: 6.5; y1: 9; x2: 9.5; y2: 12 }
        Stroke { x1: 9.5; y1: 12; x2: 6.5; y2: 15 }
        Stroke { x1: 12; y1: 15; x2: 17; y2: 15 }
    }
    // log: a page of lines
    Item {
        anchors.fill: parent
        visible: icon.kind === "log"
        Box { x1: 4.5; y1: 2.5; x2: 19.5; y2: 21.5 }
        Stroke { x1: 8.5; y1: 8; x2: 15.5; y2: 8 }
        Stroke { x1: 8.5; y1: 12; x2: 15.5; y2: 12 }
        Stroke { x1: 8.5; y1: 16; x2: 12.5; y2: 16 }
    }
    // settings: two sliders, a rounded square knob on each
    Item {
        anchors.fill: parent
        visible: icon.kind === "settings"
        Stroke { x1: 4; y1: 8; x2: 12; y2: 8 }
        Stroke { x1: 19.5; y1: 8; x2: 20; y2: 8 }
        Box { x1: 12.75; y1: 4.75; x2: 19.25; y2: 11.25 }
        Stroke { x1: 4; y1: 16; x2: 4.5; y2: 16 }
        Stroke { x1: 12; y1: 16; x2: 20; y2: 16 }
        Box { x1: 4.75; y1: 12.75; x2: 11.25; y2: 19.25 }
    }
    // usb: the plug's trident, a stem with two branches
    Item {
        anchors.fill: parent
        visible: icon.kind === "usb"
        Stroke { x1: 12; y1: 4; x2: 12; y2: 18 }
        Stroke { x1: 9.5; y1: 6.5; x2: 12; y2: 3.5 }
        Stroke { x1: 14.5; y1: 6.5; x2: 12; y2: 3.5 }
        Stroke { x1: 12; y1: 16; x2: 6.5; y2: 12.5 }
        Stroke { x1: 6.5; y1: 12.5; x2: 6.5; y2: 9.5 }
        Stroke { x1: 12; y1: 13.5; x2: 17.5; y2: 10.5 }
        Stroke { x1: 17.5; y1: 10.5; x2: 17.5; y2: 8 }
        Rectangle {
            x: 9.75 * icon.u
            y: 17.25 * icon.u
            width: 4.5 * icon.u
            height: 4.5 * icon.u
            radius: 1.25 * icon.u
            color: icon.color
            antialiasing: true
        }
    }
    // network: a device over a line to two more
    Item {
        anchors.fill: parent
        visible: icon.kind === "network"
        Box { x1: 8.5; y1: 2.5; x2: 15.5; y2: 8.5 }
        Stroke { x1: 12; y1: 9; x2: 12; y2: 12 }
        Stroke { x1: 5.5; y1: 12; x2: 18.5; y2: 12 }
        Stroke { x1: 5.5; y1: 12; x2: 5.5; y2: 15 }
        Stroke { x1: 18.5; y1: 12; x2: 18.5; y2: 15 }
        Box { x1: 2; y1: 15.5; x2: 9; y2: 21.5 }
        Box { x1: 15; y1: 15.5; x2: 22; y2: 21.5 }
    }
    // pin: a drawing pin
    Item {
        anchors.fill: parent
        visible: icon.kind === "pin"
        Stroke { x1: 8; y1: 3.5; x2: 16; y2: 3.5 }
        Stroke { x1: 9.5; y1: 3.5; x2: 9.5; y2: 9.5 }
        Stroke { x1: 14.5; y1: 3.5; x2: 14.5; y2: 9.5 }
        Stroke { x1: 9.5; y1: 9.5; x2: 6.5; y2: 13.5 }
        Stroke { x1: 14.5; y1: 9.5; x2: 17.5; y2: 13.5 }
        Stroke { x1: 6.5; y1: 13.5; x2: 17.5; y2: 13.5 }
        Stroke { x1: 12; y1: 13.5; x2: 12; y2: 20.5 }
    }
    // search: a magnifier
    Item {
        anchors.fill: parent
        visible: icon.kind === "search"
        Rectangle {
            x: 3.5 * icon.u
            y: 3.5 * icon.u
            objectName: "iconLens"
            width: 13 * icon.u
            height: 13 * icon.u
            radius: width / 2
            color: "transparent"
            border.width: 2 * icon.u
            border.color: icon.color
            antialiasing: true
        }
        Stroke { x1: 15; y1: 15; x2: 20; y2: 20 }
    }
    // clear: a cross
    Item {
        anchors.fill: parent
        visible: icon.kind === "clear"
        Stroke { x1: 6.5; y1: 6.5; x2: 17.5; y2: 17.5 }
        Stroke { x1: 17.5; y1: 6.5; x2: 6.5; y2: 17.5 }
    }
    // add: a plus
    Item {
        anchors.fill: parent
        visible: icon.kind === "add"
        Stroke { x1: 5; y1: 12; x2: 19; y2: 12 }
        Stroke { x1: 12; y1: 5; x2: 12; y2: 19 }
    }
    // back and next: a chevron pointing left or right
    Item {
        anchors.fill: parent
        visible: icon.kind === "back" || icon.kind === "next"
        rotation: icon.kind === "next" ? 180 : 0
        Stroke { x1: 15; y1: 5.5; x2: 8.5; y2: 12 }
        Stroke { x1: 8.5; y1: 12; x2: 15; y2: 18.5 }
    }
    // down: a chevron pointing down
    Item {
        anchors.fill: parent
        visible: icon.kind === "down"
        Stroke { x1: 6; y1: 9.5; x2: 12; y2: 15.5 }
        Stroke { x1: 12; y1: 15.5; x2: 18; y2: 9.5 }
    }
    // check: a tick, the chosen one of a list
    Item {
        anchors.fill: parent
        visible: icon.kind === "check"
        Stroke { x1: 5; y1: 12.5; x2: 10; y2: 17.5 }
        Stroke { x1: 10; y1: 17.5; x2: 19; y2: 7 }
    }
    // copy: a sheet over another
    Item {
        anchors.fill: parent
        visible: icon.kind === "copy"
        Box { x1: 8.5; y1: 8.5; x2: 20.5; y2: 20.5 }
        Stroke { x1: 4.5; y1: 4.5; x2: 4.5; y2: 15 }
        Stroke { x1: 4.5; y1: 4.5; x2: 14; y2: 4.5 }
    }
    // info: a filled rounded square with an i
    Item {
        anchors.fill: parent
        visible: icon.kind === "info"
        Rectangle {
            x: 2 * icon.u
            y: 2 * icon.u
            width: 20 * icon.u
            height: 20 * icon.u
            radius: 5 * icon.u
            color: icon.color
            antialiasing: true
        }
        Rectangle {
            x: 10.75 * icon.u
            y: 6.25 * icon.u
            width: 2.5 * icon.u
            height: 2.5 * icon.u
            radius: width / 4
            color: icon.markColor
            antialiasing: true
        }
        Rectangle {
            x: 10.75 * icon.u
            y: 10 * icon.u
            width: 2.5 * icon.u
            height: 7.75 * icon.u
            radius: width / 4
            color: icon.markColor
            antialiasing: true
        }
    }
    // warn: a triangle drawn round, an exclamation mark in it
    Item {
        anchors.fill: parent
        visible: icon.kind === "warn"
        Stroke { x1: 12; y1: 3.5; x2: 21.5; y2: 20 }
        Stroke { x1: 21.5; y1: 20; x2: 2.5; y2: 20 }
        Stroke { x1: 2.5; y1: 20; x2: 12; y2: 3.5 }
        Stroke { x1: 12; y1: 9; x2: 12; y2: 13.5 }
        Rectangle {
            x: 11 * icon.u
            y: 15.5 * icon.u
            width: 2 * icon.u
            height: 2 * icon.u
            radius: width / 4
            color: icon.color
            antialiasing: true
        }
    }
    // error: a filled rounded square with a cross
    Item {
        anchors.fill: parent
        visible: icon.kind === "error"
        Rectangle {
            x: 2 * icon.u
            y: 2 * icon.u
            width: 20 * icon.u
            height: 20 * icon.u
            radius: 5 * icon.u
            color: icon.color
            antialiasing: true
        }
        Stroke { x1: 8.5; y1: 8.5; x2: 15.5; y2: 15.5; weight: 2.5; color: icon.markColor }
        Stroke { x1: 15.5; y1: 8.5; x2: 8.5; y2: 15.5; weight: 2.5; color: icon.markColor }
    }
    // expand: four corners pointing out (the Chart's full screen)
    Item {
        anchors.fill: parent
        visible: icon.kind === "expand"
        Stroke { x1: 4; y1: 9; x2: 4; y2: 4 }
        Stroke { x1: 4; y1: 4; x2: 9; y2: 4 }
        Stroke { x1: 15; y1: 4; x2: 20; y2: 4 }
        Stroke { x1: 20; y1: 4; x2: 20; y2: 9 }
        Stroke { x1: 20; y1: 15; x2: 20; y2: 20 }
        Stroke { x1: 20; y1: 20; x2: 15; y2: 20 }
        Stroke { x1: 9; y1: 20; x2: 4; y2: 20 }
        Stroke { x1: 4; y1: 20; x2: 4; y2: 15 }
    }
    // shrink: four corners pointing in (the bars back)
    Item {
        anchors.fill: parent
        visible: icon.kind === "shrink"
        Stroke { x1: 4; y1: 9; x2: 9; y2: 9 }
        Stroke { x1: 9; y1: 9; x2: 9; y2: 4 }
        Stroke { x1: 15; y1: 4; x2: 15; y2: 9 }
        Stroke { x1: 15; y1: 9; x2: 20; y2: 9 }
        Stroke { x1: 20; y1: 15; x2: 15; y2: 15 }
        Stroke { x1: 15; y1: 15; x2: 15; y2: 20 }
        Stroke { x1: 9; y1: 20; x2: 9; y2: 15 }
        Stroke { x1: 9; y1: 15; x2: 4; y2: 15 }
    }
    // pause: two bars (the Chart's Hold)
    Item {
        anchors.fill: parent
        visible: icon.kind === "pause"
        Stroke { x1: 8.5; y1: 6; x2: 8.5; y2: 18; weight: 2.5 }
        Stroke { x1: 15.5; y1: 6; x2: 15.5; y2: 18; weight: 2.5 }
    }
    // lanes: two plots, one over the other
    Item {
        anchors.fill: parent
        visible: icon.kind === "lanes"
        Box { x1: 3.5; y1: 4; x2: 20.5; y2: 11 }
        Box { x1: 3.5; y1: 13; x2: 20.5; y2: 20 }
    }
    // eye: a line shown or hidden, an eye drawn from straight strokes, its pupil a rounded square
    Item {
        anchors.fill: parent
        visible: icon.kind === "eye"
        Stroke { x1: 2.5; y1: 12; x2: 7; y2: 7.5 }
        Stroke { x1: 7; y1: 7.5; x2: 12; y2: 6 }
        Stroke { x1: 12; y1: 6; x2: 17; y2: 7.5 }
        Stroke { x1: 17; y1: 7.5; x2: 21.5; y2: 12 }
        Stroke { x1: 2.5; y1: 12; x2: 7; y2: 16.5 }
        Stroke { x1: 7; y1: 16.5; x2: 12; y2: 18 }
        Stroke { x1: 12; y1: 18; x2: 17; y2: 16.5 }
        Stroke { x1: 17; y1: 16.5; x2: 21.5; y2: 12 }
        Rectangle {
            x: 9.75 * icon.u
            y: 9.75 * icon.u
            width: 4.5 * icon.u
            height: 4.5 * icon.u
            radius: 1.25 * icon.u
            color: icon.color
            antialiasing: true
        }
    }
    // range: an arrow up and down (the Y range)
    Item {
        anchors.fill: parent
        visible: icon.kind === "range"
        Stroke { x1: 12; y1: 4; x2: 12; y2: 20 }
        Stroke { x1: 8; y1: 8; x2: 12; y2: 4 }
        Stroke { x1: 16; y1: 8; x2: 12; y2: 4 }
        Stroke { x1: 8; y1: 16; x2: 12; y2: 20 }
        Stroke { x1: 16; y1: 16; x2: 12; y2: 20 }
    }
    // remove: a minus in a rounded square (one line off the chart; the whole chart's Clear is the bin)
    Item {
        anchors.fill: parent
        visible: icon.kind === "remove"
        Box { x1: 3.5; y1: 3.5; x2: 20.5; y2: 20.5; radius: 4 * icon.u }
        Stroke { x1: 8.5; y1: 12; x2: 15.5; y2: 12 }
    }
    // math: a formula's sign, the slanted f, drawn as the others are (no letter of a font)
    Item {
        anchors.fill: parent
        visible: icon.kind === "math"
        Stroke { x1: 17.5; y1: 4.5; x2: 14.5; y2: 5 }
        Stroke { x1: 14.5; y1: 5; x2: 10; y2: 19 }
        Stroke { x1: 10; y1: 19; x2: 7; y2: 19.5 }
        Stroke { x1: 8; y1: 10.5; x2: 16; y2: 10.5 }
    }
    // share: an arrow up out of an open box
    Item {
        anchors.fill: parent
        visible: icon.kind === "share"
        Stroke { x1: 12; y1: 3.5; x2: 12; y2: 15 }
        Stroke { x1: 12; y1: 3.5; x2: 7.8; y2: 7.7 }
        Stroke { x1: 12; y1: 3.5; x2: 16.2; y2: 7.7 }
        Stroke { x1: 5; y1: 11.5; x2: 5; y2: 20.5 }
        Stroke { x1: 19; y1: 11.5; x2: 19; y2: 20.5 }
        Stroke { x1: 5; y1: 20.5; x2: 19; y2: 20.5 }
    }
    // bin: Clear
    Item {
        anchors.fill: parent
        visible: icon.kind === "bin"
        Stroke { x1: 4.5; y1: 7; x2: 19.5; y2: 7 }
        Stroke { x1: 9.5; y1: 3.5; x2: 14.5; y2: 3.5 }
        Stroke { x1: 6.5; y1: 7; x2: 7.5; y2: 20 }
        Stroke { x1: 17.5; y1: 7; x2: 16.5; y2: 20 }
        Stroke { x1: 7.5; y1: 20; x2: 16.5; y2: 20 }
    }
    // fast: a quick signal (Fast lines)
    Item {
        anchors.fill: parent
        visible: icon.kind === "fast"
        Stroke { x1: 2.5; y1: 13; x2: 6; y2: 13 }
        Stroke { x1: 6; y1: 13; x2: 9; y2: 5 }
        Stroke { x1: 9; y1: 5; x2: 13; y2: 19 }
        Stroke { x1: 13; y1: 19; x2: 16; y2: 10 }
        Stroke { x1: 16; y1: 10; x2: 18; y2: 13 }
        Stroke { x1: 18; y1: 13; x2: 21.5; y2: 13 }
    }
    // folder: a file to open
    Item {
        anchors.fill: parent
        visible: icon.kind === "folder"
        Stroke { x1: 3.5; y1: 5; x2: 9; y2: 5 }
        Stroke { x1: 9; y1: 5; x2: 11; y2: 7.5 }
        Stroke { x1: 11; y1: 7.5; x2: 20.5; y2: 7.5 }
        Stroke { x1: 20.5; y1: 7.5; x2: 20.5; y2: 19 }
        Stroke { x1: 20.5; y1: 19; x2: 3.5; y2: 19 }
        Stroke { x1: 3.5; y1: 19; x2: 3.5; y2: 5 }
    }
    // cursors: two upright lines and the span between them
    Item {
        anchors.fill: parent
        visible: icon.kind === "cursors"
        Stroke { x1: 6; y1: 4; x2: 6; y2: 20 }
        Stroke { x1: 18; y1: 4; x2: 18; y2: 20 }
        Stroke { x1: 6; y1: 12; x2: 18; y2: 12 }
    }
    // measure: a ruler with its marks
    Item {
        anchors.fill: parent
        visible: icon.kind === "measure"
        Box { x1: 2; y1: 7; x2: 22; y2: 17 }
        Stroke { x1: 7; y1: 8.5; x2: 7; y2: 11 }
        Stroke { x1: 12; y1: 8.5; x2: 12; y2: 12.5 }
        Stroke { x1: 17; y1: 8.5; x2: 17; y2: 11 }
    }
    // more: three rounded squares in a row (a menu with the rest)
    Item {
        anchors.fill: parent
        visible: icon.kind === "more"
        Repeater {
            model: [5, 12, 19]
            Rectangle {
                x: (modelData - 1.75) * icon.u
                y: 10.25 * icon.u
                width: 3.5 * icon.u
                height: 3.5 * icon.u
                radius: 1 * icon.u
                color: icon.color
                antialiasing: true
            }
        }
    }
    // turn: a phone half turned, a corner's stroke on either side of it on the way round
    Item {
        anchors.fill: parent
        visible: icon.kind === "turn"
        Box { x1: 7.5; y1: 4.5; x2: 16.5; y2: 19.5; rotation: -45 }
        Stroke { x1: 15; y1: 3; x2: 21; y2: 3 }
        Stroke { x1: 21; y1: 3; x2: 21; y2: 9 }
        Stroke { x1: 3; y1: 15; x2: 3; y2: 21 }
        Stroke { x1: 3; y1: 21; x2: 9; y2: 21 }
    }
    // warning: a filled rounded square with an exclamation mark
    Item {
        anchors.fill: parent
        visible: icon.kind === "warning"
        Rectangle {
            x: 2 * icon.u
            y: 2 * icon.u
            width: 20 * icon.u
            height: 20 * icon.u
            radius: 5 * icon.u
            color: icon.color
            antialiasing: true
        }
        Rectangle {
            x: 10.75 * icon.u
            y: 6.5 * icon.u
            width: 2.5 * icon.u
            height: 7.5 * icon.u
            radius: width / 4
            color: icon.markColor
            antialiasing: true
        }
        Rectangle {
            x: 10.75 * icon.u
            y: 15.25 * icon.u
            width: 2.5 * icon.u
            height: 2.5 * icon.u
            radius: width / 4
            color: icon.markColor
            antialiasing: true
        }
    }
}
