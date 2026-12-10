import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes

ColumnLayout {
    id: tree
    required property var player
    objectName: "traversalTree"
    spacing: 10

    Item {
        id: diagram
        Layout.fillWidth: true
        Layout.fillHeight: true
        LayoutMirroring.enabled: false
        LayoutMirroring.childrenInherit: true

        readonly property var positions: positionNodes(tree.player.treeLeft, tree.player.originalRight)
        readonly property real columnWidth: width / Math.max(1, positions.ranks.length)
        readonly property real rowHeight: height / (positions.maxDepth + 1)
        readonly property real nodeSize: Math.min(46, columnWidth * 0.78, rowHeight * 0.78)
        readonly property color edgeColor: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.4)
        readonly property color threadColor: theme.colors.cyan

        // Inorder ranks give every node its own column. Use the original
        // links so temporary threads never move the nodes.
        function positionNodes(left, right) {
            const ranks = []
            const depths = []
            let rank = 0
            let maxDepth = 0
            function walk(node, depth) {
                if (node < 0)
                    return
                walk(left[node], depth + 1)
                ranks[node] = rank++
                depths[node] = depth
                maxDepth = Math.max(maxDepth, depth)
                walk(right[node], depth + 1)
            }
            if (left.length > 0)
                walk(0, 0)
            return { ranks, depths, maxDepth }
        }

        function centerX(node) {
            return ((positions.ranks[node] ?? 0) + 0.5) * columnWidth
        }

        function centerY(node) {
            return ((positions.depths[node] ?? 0) + 0.5) * rowHeight
        }

        Repeater {
            model: tree.player.treeLeft.length
            delegate: Shape {
                id: edges
                required property int index
                readonly property int leftChild: tree.player.treeLeft[index] ?? -1
                readonly property int rightChild: tree.player.originalRight[index] ?? -1
                anchors.fill: parent
                visible: leftChild >= 0 || rightChild >= 0

                ShapePath {
                    fillColor: "transparent"
                    strokeColor: edges.leftChild >= 0 ? diagram.edgeColor : "transparent"
                    strokeWidth: 2
                    startX: diagram.centerX(edges.index)
                    startY: diagram.centerY(edges.index)
                    PathLine {
                        x: diagram.centerX(Math.max(0, edges.leftChild))
                        y: diagram.centerY(Math.max(0, edges.leftChild))
                    }
                }
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: edges.rightChild >= 0 ? diagram.edgeColor : "transparent"
                    strokeWidth: 2
                    startX: diagram.centerX(edges.index)
                    startY: diagram.centerY(edges.index)
                    PathLine {
                        x: diagram.centerX(Math.max(0, edges.rightChild))
                        y: diagram.centerY(Math.max(0, edges.rightChild))
                    }
                }
            }
        }

        Repeater {
            model: tree.player.treeLeft.length
            delegate: Shape {
                id: thread
                required property int index
                readonly property int destination: tree.player.treeRight[index] ?? -1
                readonly property int target: Math.max(0, destination)
                readonly property real targetX: diagram.centerX(target)
                readonly property real targetY: diagram.centerY(target)
                readonly property real bendX: Math.min(targetX + diagram.columnWidth * 0.7, diagram.width - 2)
                readonly property real bendY: (targetY + diagram.centerY(index)) / 2
                readonly property real angle: Math.atan2(bendY - targetY, bendX - targetX)
                readonly property real tipX: targetX + Math.cos(angle) * diagram.nodeSize / 2
                readonly property real tipY: targetY + Math.sin(angle) * diagram.nodeSize / 2
                readonly property real arrowSize: Math.min(10, diagram.nodeSize * 0.3)

                objectName: "thread" + index
                anchors.fill: parent
                visible: destination >= 0 && destination !== tree.player.originalRight[index]

                ShapePath {
                    fillColor: "transparent"
                    strokeColor: diagram.threadColor
                    strokeWidth: 2
                    strokeStyle: ShapePath.DashLine
                    dashPattern: [3, 3]
                    startX: diagram.centerX(thread.index)
                    startY: diagram.centerY(thread.index)
                    PathQuad {
                        x: thread.tipX
                        y: thread.tipY
                        controlX: thread.bendX
                        controlY: thread.bendY
                    }
                }
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: diagram.threadColor
                    strokeWidth: 2
                    startX: thread.tipX + thread.arrowSize * Math.cos(thread.angle - 0.45)
                    startY: thread.tipY + thread.arrowSize * Math.sin(thread.angle - 0.45)
                    PathLine { x: thread.tipX; y: thread.tipY }
                    PathLine {
                        x: thread.tipX + thread.arrowSize * Math.cos(thread.angle + 0.45)
                        y: thread.tipY + thread.arrowSize * Math.sin(thread.angle + 0.45)
                    }
                }
            }
        }

        Repeater {
            model: tree.player.treeLeft.length
            delegate: Rectangle {
                id: node
                required property int index
                readonly property int value: tree.player.values[index] ?? 0
                readonly property bool current: index === tree.player.treeCurrent
                readonly property bool predecessor: index === tree.player.treePredecessor
                readonly property bool visited: Array.from(tree.player.output).includes(value)
                objectName: "treeNode" + index

                x: diagram.centerX(index) - width / 2
                y: diagram.centerY(index) - height / 2
                width: diagram.nodeSize
                height: width
                radius: width / 2
                color: current ? theme.accent : theme.background
                border.width: current || predecessor ? 3 : 2
                border.color: current ? theme.accent : predecessor ? theme.colors.magenta
                                                   : visited ? theme.colors.green : diagram.edgeColor

                Label {
                    anchors.centerIn: parent
                    text: node.value
                    color: node.current ? theme.accentForeground : theme.foreground
                    font.bold: node.current || node.predecessor
                    font.pixelSize: Math.max(1, Math.min(18, node.width / 2))
                }
            }
        }
    }

    Flow {
        Layout.fillWidth: true
        spacing: 12

        Repeater {
            model: [
                { color: theme.accent, name: qsTr("Current node") },
                { color: theme.colors.magenta, name: qsTr("Predecessor candidate") },
                { color: diagram.threadColor, name: qsTr("Temporary thread") },
                { color: theme.colors.green, name: qsTr("Visited") }
            ]
            delegate: Label {
                required property var modelData
                text: modelData.name
                color: modelData.color
                font.pixelSize: 13
            }
        }
    }

    Label {
        objectName: "inorderOutput"
        Layout.fillWidth: true
        text: qsTr("Inorder output: %1").arg(Array.from(tree.player.output).join(" → ") || "—")
        wrapMode: Text.WordWrap
        font.bold: true
    }
}
