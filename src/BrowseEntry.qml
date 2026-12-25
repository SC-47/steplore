import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A category card or an algorithm row on the pages before a demo.
Button {
    id: entry
    property string detail
    property string names
    property bool card: false

    Layout.fillWidth: true
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    leftPadding: 20
    rightPadding: 20
    topPadding: card ? 14 : 9
    bottomPadding: topPadding
    Accessible.description: [detail, names].filter(Boolean).join(". ")
    Keys.onSpacePressed: event => { event.accepted = true }
    Keys.onReturnPressed: event => { if (!event.isAutoRepeat) clicked() }
    Keys.onEnterPressed: event => { if (!event.isAutoRepeat) clicked() }

    background: Rectangle {
        radius: theme.radius
        color: Qt.alpha(theme.foreground, entry.hovered ? 0.09 : 0.04)
        border.width: entry.activeFocus ? 2 : 1
        border.color: entry.activeFocus ? theme.accent : theme.colors.selection
    }

    contentItem: ColumnLayout {
        spacing: 2

        Label {
            Layout.fillWidth: true
            text: entry.text
            font.pixelSize: entry.card ? 22 : 17
            font.bold: true
        }
        Label {
            Layout.fillWidth: true
            text: entry.detail
            color: entry.card ? theme.accent : theme.foreground
            wrapMode: Text.WordWrap
        }
        Label {
            visible: entry.card
            Layout.fillWidth: true
            text: entry.names
            wrapMode: Text.WordWrap
        }
    }
}
