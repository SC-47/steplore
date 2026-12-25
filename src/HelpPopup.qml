import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The shortcuts for the current screen.
Popup {
    id: help
    // The window, whose state says which shortcuts apply.
    required property var view

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 24
    width: Math.min(view.width - 40, 720)
    height: Math.min(view.height - 40, helpRows.implicitHeight + topPadding + bottomPadding)
    background: Rectangle {
        color: theme.background
        border.color: theme.colors.selection
        radius: theme.radius
    }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            id: helpRows
            width: parent.width
            spacing: 8
            LayoutMirroring.enabled: view.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                // The rows exist only while they are on screen.
                model: !help.visible ? [] : (view.inDemo ? [
                    { keys: "l  /  →", action: qsTr("One step forward") },
                    { keys: "h  /  ←", action: qsTr("One step back") },
                    { keys: "gg  /  0  /  Home", action: qsTr("First step") },
                    { keys: "G  /  $  /  End", action: qsTr("Last step") },
                    { keys: "Ctrl+D  /  Ctrl+U", action: qsTr("Jump five steps forward or back") },
                    { keys: "Space", action: qsTr("Play or pause") },
                    { keys: "+  =  /  -", action: qsTr("Faster or slower") },
                    { keys: "j  /  k", action: qsTr("Next or previous algorithm in this category") },
                    { keys: "Esc", action: view.practiceMode
                        ? qsTr("Leave the text field or return to the category page")
                        : qsTr("Return to the category page") },
                    { keys: "t  /  T", action: qsTr("Next or previous programming language") },
                    { keys: "r", action: view.treeDemo ? qsTr("Shuffle") : qsTr("Shuffle new numbers") }
                ] : [
                    { keys: "j  /  k  /  ←  →  ↑  ↓", action: qsTr("Move focus") },
                    { keys: "gg  /  G", action: qsTr("Focus the first or last item") },
                    { keys: "l  /  Enter", action: view.onHome ? qsTr("Open the focused category") : qsTr("Open the focused algorithm") }
                ]).concat(!view.inDemo && !view.onHome ? [
                    { keys: "h  /  Esc", action: qsTr("Return to categories") }
                ] : []).concat([
                    { keys: "1–9", action: view.onHome ? qsTr("Open a category by position") : qsTr("Choose an algorithm by position in this category") }
                ]).concat(view.inDemo && !view.treeDemo ? [
                    { keys: "F2", action: qsTr("Switch between View examples and Write code") }
                ] : []).concat(view.practiceMode ? [
                    { keys: "Ctrl+W w  /  Ctrl+W l  /  F6", action: qsTr("Focus the next practice area") },
                    { keys: "Ctrl+W h  /  Ctrl+W p  /  Shift+F6", action: qsTr("Focus the previous practice area") },
                    { keys: "Ctrl+W Ctrl+W", action: qsTr("Focus the next practice area, including while typing") },
                    { keys: "i  /  a", action: qsTr("Focus your code editor") },
                    { keys: "Ctrl+Enter", action: qsTr("Run again or stop the current run") },
                    { keys: "F3", action: qsTr("Show example or return to your code") }
                ] : []).concat([
                    { keys: "?  /  F1", action: qsTr("Show or hide the shortcuts") },
                    { keys: "ZZ  /  q", action: qsTr("Quit") }
                ])
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 244
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: modelData.action
                    }
                }
            }
        }
    }
}
