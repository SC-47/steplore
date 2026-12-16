import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes

ColumnLayout {
    id: tree
    required property var player
    required property int textSize
    property string waitingStructure: ""
    readonly property var waiting: Array.from(player.waiting)
    readonly property color waitingColor: theme.colors.magenta
    objectName: "traversalTree"
    spacing: 6

    Item {
        id: diagram
        Layout.fillWidth: true
        Layout.fillHeight: true
        LayoutMirroring.enabled: false
        LayoutMirroring.childrenInherit: true

        readonly property var positions: positionNodes(tree.player.treeLeft, tree.player.originalRight)
        // Every demo leaves room for the stack and the queue, so switching
        // between them never moves the tree.
        readonly property real columnWidth: (width - stack.width - 8) / Math.max(1, positions.ranks.length)
        readonly property real rowHeight: height / (positions.maxDepth + 1)
        readonly property real nodeSize: Math.min(60, columnWidth * 0.85, rowHeight * 0.9)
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
                readonly property bool waiting: tree.waiting.includes(index)
                readonly property bool visited: Array.from(tree.player.output).includes(value)
                objectName: "treeNode" + index

                x: diagram.centerX(index) - width / 2
                y: diagram.centerY(index) - height / 2
                width: diagram.nodeSize
                height: width
                radius: width / 2
                color: current ? theme.accent : theme.background
                border.width: current || predecessor ? 3 : 2
                border.color: current ? theme.accent : predecessor || waiting ? tree.waitingColor
                                                   : visited ? theme.colors.green : diagram.edgeColor

                Label {
                    anchors.centerIn: parent
                    text: node.value
                    color: node.current ? theme.accentForeground : theme.foreground
                    font.bold: node.current || node.predecessor
                    font.pixelSize: Math.max(1, Math.floor(Math.min(tree.textSize === 18 ? 24 : tree.textSize, node.width * 0.66)))
                }
            }
        }

        Item {
            id: stack
            objectName: "traversalStack"
            visible: tree.waitingStructure === "stack"
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.bottomMargin: -queueSlot.height
            width: Math.max(stackTitle.implicitWidth, stackTop.implicitWidth, 48)
            readonly property int frameCount: diagram.positions.maxDepth + 1

            Column {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 1

                Label {
                    id: stackTitle
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("CALL STACK")
                    font.pixelSize: tree.textSize
                    font.bold: true
                }

                Label {
                    id: stackTop
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Top frame")
                    font.pixelSize: tree.textSize
                    opacity: 0.7
                }

                Repeater {
                    model: stack.visible ? (tree.waiting.length ? tree.waiting.slice().reverse() : [-1]) : []
                    delegate: WaitingNode {
                        anchors.horizontalCenter: parent.horizontalCenter
                        height: Math.max(1, Math.min(28,
                            Math.floor((stack.height - stackTitle.height - stackTop.height - 1) / stack.frameCount) - 1))
                    }
                }
            }
        }
    }

    Item {
        id: queueSlot
        Layout.fillWidth: true
        Layout.preferredHeight: tree.textSize + 8

        RowLayout {
            id: queue
            objectName: "traversalQueue"
            visible: tree.waitingStructure === "queue"
            anchors.fill: parent
            spacing: 8
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true

            Label {
                id: queueTitle
                text: qsTr("QUEUE")
                font.pixelSize: tree.textSize
                font.bold: true
            }
            Label {
                text: qsTr("Front")
                font.pixelSize: tree.textSize
                opacity: 0.7
            }
            Repeater {
                model: queue.visible ? (tree.waiting.length ? tree.waiting : [-1]) : []
                delegate: WaitingNode {}
            }
            Label {
                text: qsTr("Back")
                font.pixelSize: tree.textSize
                opacity: 0.7
            }
            Item { Layout.fillWidth: true }
        }
    }

    component WaitingNode: Rectangle {
        required property int modelData
        readonly property int node: modelData
        readonly property bool current: node >= 0 && node === tree.player.treeCurrent
        objectName: "waitingNode" + node
        implicitWidth: tree.textSize + 12
        implicitHeight: tree.textSize + 8
        radius: theme.radius
        color: current ? theme.accent : theme.background
        border.color: node < 0 ? diagram.edgeColor : tree.waitingColor
        border.width: 1

        Label {
            anchors.centerIn: parent
            text: node < 0 ? "—" : tree.player.values[node] ?? ""
            color: parent.current ? theme.accentForeground : theme.foreground
            font.pixelSize: Math.max(1, Math.floor(Math.min(tree.textSize, parent.height * 0.8)))
        }
    }

    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: childrenRect.height

        Repeater {
            model: ["", "queue", "stack"]
            delegate: Flow {
                id: legend
                required property string modelData
                width: parent.width
                visible: modelData === tree.waitingStructure
                spacing: 10

                Repeater {
                    model: [{ color: theme.accent, name: qsTr("Current node") }].concat(
                        legend.modelData ? [
                            { color: tree.waitingColor, name: legend.modelData === "queue"
                                ? qsTr("In queue") : qsTr("On call stack") }
                        ] : [
                            { color: theme.colors.magenta, name: qsTr("Predecessor candidate") },
                            { color: diagram.threadColor, name: qsTr("Temporary thread") }
                        ], [{ color: theme.colors.green, name: qsTr("Visited") }])
                    delegate: Label {
                        required property var modelData
                        text: modelData.name
                        color: modelData.color
                        font.pixelSize: tree.textSize
                    }
                }
            }
        }
    }

    Label {
        id: visitOutput
        objectName: tree.waitingStructure ? "visitOutput" : "inorderOutput"
        Layout.fillWidth: true
        text: (tree.waitingStructure ? qsTr("Visit order: %1") : qsTr("Inorder output: %1"))
            .arg(Array.from(tree.player.output).join(" → ") || "—")
        wrapMode: Text.WordWrap
        Layout.preferredHeight: outputFont.lineSpacing
            * (Math.max(fullVisitOrder.width, fullInorder.width) > width ? 2 : 1)
        font.bold: true
        font.pixelSize: tree.textSize

        FontMetrics { id: outputFont; font: visitOutput.font }
        TextMetrics {
            id: fullVisitOrder
            font: visitOutput.font
            text: qsTr("Visit order: %1").arg(Array.from(tree.player.values).join(" → "))
        }
        TextMetrics {
            id: fullInorder
            font: visitOutput.font
            text: qsTr("Inorder output: %1").arg(Array.from(tree.player.values).join(" → "))
        }
    }
}
