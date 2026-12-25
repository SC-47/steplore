import QtQuick
import QtQuick.Controls

// A button drawn from the theme alone, so its caption reads on any accent.
Rectangle {
    id: pill
    property string text
    property bool active: false
    signal clicked()

    implicitWidth: caption.implicitWidth + 28
    implicitHeight: 36
    radius: Math.min(theme.radius, height / 2)
    color: active ? theme.accent
         : hover.hovered ? Qt.alpha(theme.foreground, 0.08)
         : "transparent"
    activeFocusOnTab: true
    border.width: activeFocus ? 2 : 1
    border.color: active ? (activeFocus ? theme.accentForeground : theme.accent)
                         : (activeFocus ? theme.accent : theme.colors.selection)

    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    Label {
        id: caption
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        text: pill.text
        color: pill.active ? theme.accentForeground : theme.foreground
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    HoverHandler { id: hover }
    TapHandler {
        onTapped: {
            pill.forceActiveFocus()
            pill.clicked()
        }
    }
}
