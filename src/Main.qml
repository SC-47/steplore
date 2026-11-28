import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1100
    height: 720
    minimumWidth: 920
    minimumHeight: 560
    visible: true
    title: "Steplore"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    property bool practiceMode: false
    property bool showingExample: false
    readonly property var player: practiceMode ? playground.player : backend
    readonly property bool textFocused: practiceMode && (practiceEditor.activeFocus || exampleEditor.activeFocus
        || practiceInput.activeFocus || practiceTarget.activeFocus || diagnostics.activeFocus)
    readonly property bool playbackKeys: !help.visible && !textFocused

    function setPracticeMode(practice) {
        if (practice === practiceMode)
            return
        const speed = player.speed
        player.seek(player.step)
        practiceMode = practice
        player.speed = speed
        showingExample = false
        if (practice)
            playground.select(backend.algorithm, backend.language)
        bars.forceActiveFocus()
    }

    function cycleFocus(direction) {
        const zones = [bars, showingExample ? exampleEditor : practiceEditor, practiceInput]
        if (backend.algorithm === 5)
            zones.push(practiceTarget)
        const index = zones.findIndex(zone => zone.activeFocus)
        const next = index < 0 ? 0 : (index + direction + zones.length) % zones.length
        zones[next].forceActiveFocus()
    }

    function toggleExample() {
        showingExample = !showingExample
        if (showingExample)
            exampleEditor.forceActiveFocus()
        else
            practiceEditor.forceActiveFocus()
    }

    function runPractice() {
        if (playground.busy) {
            playground.stop()
            return
        }
        showingExample = false
        bars.forceActiveFocus()
        playground.run(practiceInput.text, practiceTarget.text)
    }

    function shuffleInput() {
        bars.forceActiveFocus()
        if (practiceMode)
            playground.shuffle()
        else
            backend.shuffle()
    }

    Connections {
        target: backend
        function onAlgorithmChanged() {
            if (win.practiceMode)
                playground.select(backend.algorithm, backend.language)
            win.showingExample = false
        }
        function onLanguageChanged() {
            if (win.practiceMode)
                playground.select(backend.algorithm, backend.language)
        }
    }

    // In the order of Backend::Algorithm.
    readonly property var names: [
        qsTr("Bubble sort"), qsTr("Selection sort"), qsTr("Insertion sort"),
        qsTr("Merge sort"), qsTr("Quick sort"), qsTr("Binary search")
    ]
    readonly property var ideas: [
        qsTr("Swap neighbours that are out of order, from right to left, so the smallest values settle at the front first."),
        qsTr("Find the smallest value that is left and put it at the front."),
        qsTr("Take the next value and slide it left into the sorted part."),
        qsTr("Split the list in half, sort each half, then merge the two sorted halves."),
        qsTr("Pick a pivot, move smaller values to its left, then sort each side."),
        qsTr("Look at the middle of a sorted list and throw away the half that cannot hold the target.")
    ]
    // In the order of Backend::Language. Names of languages stay as they are.
    readonly property var languages: ["C#", "Python", "TypeScript", "JavaScript", "Rust"]
    // Each algorithm's cost as the list grows, for the code as it is shown:
    // the bubble sort here never stops early, so even its best case is n².
    readonly property var complexities: [
        { best: "O(n²)", average: "O(n²)", worst: "O(n²)", space: "O(1)" },
        { best: "O(n²)", average: "O(n²)", worst: "O(n²)", space: "O(1)" },
        { best: "O(n)", average: "O(n²)", worst: "O(n²)", space: "O(1)" },
        { best: "O(n log n)", average: "O(n log n)", worst: "O(n log n)", space: "O(n)" },
        { best: "O(n log n)", average: "O(n log n)", worst: "O(n²)", space: "O(log n)" },
        { best: "O(1)", average: "O(log n)", worst: "O(log n)", space: "O(1)" }
    ]

    function fade(color, alpha) {
        return Qt.rgba(color.r, color.g, color.b, alpha)
    }

    // In the order of Backend::Mark.
    function markColor(mark) {
        switch (mark) {
        case 1: return theme.accent
        case 2: return theme.colors.red
        case 3: return theme.colors.green
        case 4: return theme.colors.magenta
        case 5: return fade(theme.foreground, 0.14)
        default: return fade(theme.foreground, 0.5)
        }
    }

    // What the current step did, in the order of Backend::Note.
    function noteText() {
        const a = player.noteA, b = player.noteB
        switch (player.note) {
        case 0:
            if (practiceMode) {
                if (player.stepCount < 2)
                    return qsTr("Run your code to record a replay.")
                return qsTr("Press Space to replay your run.")
            }
            return player.target >= 0
                ? qsTr("Find %1 in the sorted list. Press Space to play, or → for one step.").arg(player.target)
                : qsTr("Press Space to play, or → for one step.")
        case 1: return qsTr("Compare %1 and %2.").arg(a).arg(b)
        case 2: return qsTr("Swap %1 and %2.").arg(a).arg(b)
        case 3: return qsTr("Sorted.")
        case 4: return qsTr("%1 is the smallest so far.").arg(a)
        case 5: return qsTr("%1 is already in its place.").arg(a)
        case 6: return qsTr("Take %1 as the key.").arg(a)
        case 7: return qsTr("Move %1 one place to the right.").arg(a)
        case 8: return qsTr("Put the key %1 into the gap.").arg(a)
        case 9: return qsTr("Work on positions %1 to %2.").arg(a).arg(b)
        case 10: return qsTr("Write %1 back at position %2.").arg(a).arg(b)
        case 11: return qsTr("Use %1 as the pivot.").arg(a)
        case 12: return qsTr("Put the pivot %1 in its final place.").arg(a)
        case 13: return qsTr("The middle value is %1. Is it %2?").arg(a).arg(b)
        case 14: return qsTr("%1 is too small, so search the right half.").arg(a)
        case 15: return qsTr("%1 is too big, so search the left half.").arg(a)
        case 16: return qsTr("Found %1 at position %2.").arg(a).arg(b)
        case 17: return qsTr("%1 is not in the list.").arg(a)
        case 18: return qsTr("Read %1 at index %2.").arg(a).arg(b)
        case 19: return qsTr("Finished running your code.")
        case 20: return qsTr("Execution ended before returning a result.")
        }
        return ""
    }

    function toggleHelp() {
        if (help.opened)
            help.close()
        else
            help.open()
    }

    Shortcut { sequence: "F1"; onActivated: win.toggleHelp() }
    Shortcut { enabled: win.playbackKeys || help.opened; sequence: "?"; onActivated: win.toggleHelp() }
    Shortcut { enabled: !help.visible && !playground.busy; sequence: "F2"; onActivated: win.setPracticeMode(!win.practiceMode) }
    Shortcut { enabled: win.practiceMode && !help.visible; sequence: "F3"; onActivated: win.toggleExample() }
    Shortcut { enabled: win.practiceMode && !help.visible; sequence: "F6"; onActivated: win.cycleFocus(1) }
    Shortcut { enabled: win.practiceMode && !help.visible; sequence: "Shift+F6"; onActivated: win.cycleFocus(-1) }
    Shortcut { enabled: win.practiceMode && !help.visible; sequence: "Escape"; onActivated: bars.forceActiveFocus() }
    Shortcut {
        enabled: win.practiceMode && !help.visible
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        onActivated: win.runPractice()
    }
    Shortcut { enabled: win.playbackKeys; sequence: "Q"; onActivated: Qt.quit() }
    Shortcut { enabled: win.playbackKeys; sequence: "Space"; onActivated: win.player.toggle() }
    Shortcut { enabled: win.playbackKeys; sequences: ["Right", "L"]; onActivated: win.player.next() }
    Shortcut { enabled: win.playbackKeys; sequences: ["Left", "H"]; onActivated: win.player.previous() }
    Shortcut { enabled: win.playbackKeys; sequence: "Home"; onActivated: win.player.seek(0) }
    Shortcut { enabled: win.playbackKeys; sequence: "End"; onActivated: win.player.seek(win.player.stepCount - 1) }
    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "R"; onActivated: win.shuffleInput() }
    Shortcut { enabled: win.playbackKeys; sequences: ["+", "="]; onActivated: win.player.faster() }
    Shortcut { enabled: win.playbackKeys; sequence: "-"; onActivated: win.player.slower() }
    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "T"; onActivated: backend.cycleLanguage(1) }
    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "Shift+T"; onActivated: backend.cycleLanguage(-1) }

    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "1"; onActivated: backend.algorithm = 0 }
    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "2"; onActivated: backend.algorithm = 1 }
    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "3"; onActivated: backend.algorithm = 2 }
    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "4"; onActivated: backend.algorithm = 3 }
    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "5"; onActivated: backend.algorithm = 4 }
    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "6"; onActivated: backend.algorithm = 5 }

    // A button drawn from the theme alone, so its caption reads on any accent.
    component Pill: Rectangle {
        id: pill
        property string text
        property bool active: false
        signal clicked()

        implicitWidth: caption.implicitWidth + 28
        implicitHeight: 36
        radius: Math.min(theme.radius, height / 2)
        color: active ? theme.accent
             : hover.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)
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

    component CodeScroll: ScrollView {
        contentWidth: availableWidth
        clip: true
        background: Rectangle {
            color: win.fade(theme.foreground, 0.05)
            border.color: theme.colors.selection
            radius: theme.radius
        }
    }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Pill {
                    objectName: "exampleTab"
                    text: qsTr("View examples")
                    active: !win.practiceMode
                    enabled: !playground.busy
                    onClicked: win.setPracticeMode(false)
                }

                Pill {
                    objectName: "practiceTab"
                    text: qsTr("Write code")
                    active: win.practiceMode
                    enabled: !playground.busy
                    onClicked: win.setPracticeMode(true)
                }

                Item { Layout.fillWidth: true }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Repeater {
                    model: win.names
                    delegate: Pill {
                        required property int index
                        required property string modelData
                        enabled: !playground.busy
                        objectName: "tab" + index
                        Layout.fillWidth: true
                        // The search is not one of the sorts, so it stands apart.
                        Layout.leftMargin: index === 5 ? 20 : 0
                        text: (index + 1) + "  " + modelData
                        active: backend.algorithm === index
                        onClicked: backend.algorithm = index
                    }
                }
            }

            Label {
                objectName: "idea"
                Layout.fillWidth: true
                visible: !win.practiceMode
                text: win.ideas[backend.algorithm]
                wrapMode: Text.WordWrap
                opacity: 0.8
            }

            Flow {
                Layout.fillWidth: true
                visible: !win.practiceMode
                spacing: 28

                Repeater {
                    model: [
                        { name: qsTr("Best time"), value: win.complexities[backend.algorithm].best },
                        { name: qsTr("Average time"), value: win.complexities[backend.algorithm].average },
                        { name: qsTr("Worst time"), value: win.complexities[backend.algorithm].worst },
                        { name: qsTr("Extra space"), value: win.complexities[backend.algorithm].space }
                    ]
                    delegate: Row {
                        required property int index
                        required property var modelData
                        spacing: 8

                        Label {
                            text: modelData.name
                            opacity: 0.7
                        }
                        Label {
                            objectName: "complexity" + index
                            text: modelData.value
                            color: theme.accent
                            font.bold: true
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 20

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 10

                    ColumnLayout {
                        visible: win.practiceMode
                        Layout.fillWidth: true
                        spacing: 4

                        Label {
                            text: backend.algorithm === 5 ? qsTr("Input (sorted before search)") : qsTr("Input")
                        }
                        TextField {
                            id: practiceInput
                            objectName: "practiceInput"
                            Layout.fillWidth: true
                            text: playground.input
                            readOnly: playground.busy
                            maximumLength: 1024
                            selectByMouse: true
                            Accessible.name: backend.algorithm === 5 ? qsTr("Input (sorted before search)") : qsTr("Input")
                        }
                        RowLayout {
                            visible: backend.algorithm === 5
                            Label { text: qsTr("Search target") }
                            TextField {
                                id: practiceTarget
                                objectName: "practiceTarget"
                                Layout.preferredWidth: 130
                                text: playground.target
                                readOnly: playground.busy
                                maximumLength: 12
                                Accessible.name: qsTr("Search target")
                            }
                        }
                    }

                    // Position 0 stays on the left in every language, as the
                    // code beside it counts, so the bars are placed by x.
                    Item {
                        id: bars
                        objectName: "bars"
                        focus: true
                        TapHandler { onTapped: bars.forceActiveFocus() }
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        readonly property real slot: width / Math.max(1, win.player.size)
                        readonly property real floor: height - 26
                        readonly property real tallest: Math.max(0, floor - 28)
                        readonly property real pixelsPerUnit: tallest / (win.player.maxValue - win.player.minValue)
                        readonly property real zeroLine: floor + win.player.minValue * pixelsPerUnit

                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: -4
                            radius: theme.radius
                            color: "transparent"
                            border.color: win.fade(theme.accent, 0.45)
                            visible: win.practiceMode && bars.activeFocus
                        }

                        Repeater {
                            model: win.player.size
                            delegate: Item {
                                id: column
                                required property int index
                                readonly property int value: win.player.values[index] ?? 0
                                readonly property int mark: win.player.marks[index] ?? 0

                                x: index * bars.slot
                                width: bars.slot
                                height: bars.height

                                Rectangle {
                                    objectName: "bar" + column.index
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    y: column.value < 0 ? bars.zeroLine : bars.zeroLine - height
                                    width: parent.width * 0.74
                                    height: Math.abs(column.value) * bars.pixelsPerUnit
                                    radius: Math.min(4, theme.radius)
                                    color: win.markColor(column.mark)
                                    Behavior on height { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
                                    Behavior on color { ColorAnimation { duration: 90 } }
                                }
                                Label {
                                    anchors.bottom: parent.bottom
                                    width: parent.width
                                    text: column.value
                                    horizontalAlignment: Text.AlignHCenter
                                    elide: Text.ElideRight
                                    font.pixelSize: 13
                                    opacity: column.mark === 5 ? 0.35 : 0.9
                                }
                                HoverHandler { id: columnHover }
                                ToolTip.visible: win.practiceMode && columnHover.hovered
                                ToolTip.text: String(column.value)
                            }
                        }

                        // The height the search is looking for.
                        Rectangle {
                            objectName: "targetLine"
                            visible: backend.algorithm === 5
                            x: 0
                            y: Math.min(bars.floor, Math.max(28, bars.zeroLine - win.player.target * bars.pixelsPerUnit))
                            width: parent.width
                            height: 1
                            color: theme.accent

                            Label {
                                anchors.bottom: parent.top
                                anchors.bottomMargin: 2
                                text: qsTr("Target: %1").arg(win.player.target)
                                color: theme.accent
                                font.bold: true
                            }
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 18

                        Repeater {
                            model: [
                                { mark: 1, name: win.practiceMode ? qsTr("Reading") : qsTr("Comparing") },
                                { mark: 2, name: qsTr("Writing") },
                                { mark: 4, name: qsTr("Pivot or key") },
                                { mark: 3, name: qsTr("Done") }
                            ]
                            delegate: Row {
                                required property var modelData
                                visible: !win.practiceMode || modelData.mark !== 4
                                spacing: 6

                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 12
                                    height: 12
                                    radius: Math.min(4, theme.radius)
                                    color: win.markColor(modelData.mark)
                                }
                                Label {
                                    text: modelData.name
                                    font.pixelSize: 13
                                    opacity: 0.8
                                }
                            }
                        }
                    }
                }

                // Code reads left to right in every language.
                ColumnLayout {
                    Layout.preferredWidth: 540
                    Layout.maximumWidth: 540
                    Layout.fillHeight: true
                    spacing: 8
                    LayoutMirroring.enabled: false
                    LayoutMirroring.childrenInherit: true

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Repeater {
                            model: win.languages
                            delegate: Pill {
                                required property int index
                                required property string modelData
                                objectName: "language" + index
                                enabled: !playground.busy
                                Layout.fillWidth: true
                                Layout.preferredHeight: 30
                                text: modelData
                                active: backend.language === index
                                onClicked: backend.language = index
                            }
                        }
                    }

                    RowLayout {
                        visible: win.practiceMode
                        Layout.fillWidth: true
                        Item { Layout.fillWidth: true }
                        Button {
                            text: (win.showingExample ? qsTr("Back to my code") : qsTr("Show example")) + " (F3)"
                            onClicked: win.toggleExample()
                        }
                        Button {
                            objectName: "practiceRun"
                            text: (playground.busy ? qsTr("Stop") : qsTr("Run")) + " (Ctrl+Enter)"
                            highlighted: true
                            onClicked: win.runPractice()
                        }
                    }

                    Label {
                        visible: win.practiceMode && (backend.language === 0 || backend.language === 4)
                        Layout.fillWidth: true
                        text: backend.language === 4
                            ? qsTr("TracedArray supports indexing and swap. Use a.slice(range) for a tracked mutable slice.")
                            : qsTr("TracedArray supports Length, indexing and slices. Use CopyFrom to copy results back.")
                        wrapMode: Text.WordWrap
                        opacity: 0.8
                    }

                    CodeScroll {
                        visible: win.practiceMode && !win.showingExample
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        TextArea {
                            id: practiceEditor
                            objectName: "practiceEditor"
                            text: playground.source
                            background: null
                            readOnly: playground.busy
                            wrapMode: TextEdit.WrapAnywhere
                            font.family: "monospace"
                            font.pixelSize: 14
                            font.features: { "liga": 0, "calt": 0 }
                            selectByMouse: true
                            Accessible.name: qsTr("Your code in %1").arg(win.languages[backend.language])
                            onTextChanged: {
                                if (text !== playground.source)
                                    playground.source = text
                            }
                        }
                    }

                    CodeScroll {
                        visible: win.practiceMode && win.showingExample
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        TextArea {
                            id: exampleEditor
                            objectName: "practiceExample"
                            text: playground.example
                            background: null
                            readOnly: true
                            wrapMode: TextEdit.WrapAnywhere
                            font.family: "monospace"
                            font.pixelSize: 14
                            selectByMouse: true
                        }
                    }

                    RowLayout {
                        visible: win.practiceMode && playground.summary.length > 0
                        Layout.fillWidth: true

                        Label {
                            objectName: "practiceSummary"
                            text: playground.summary
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                        }
                        Button {
                            visible: playground.errorLine > 0
                            text: qsTr("Go to line %1").arg(playground.errorLine)
                            onClicked: {
                                win.showingExample = false
                                const lines = practiceEditor.text.split("\n")
                                const line = Math.min(playground.errorLine - 1, lines.length - 1)
                                let offset = 0
                                for (let i = 0; i < line; ++i)
                                    offset += lines[i].length + 1
                                practiceEditor.forceActiveFocus()
                                practiceEditor.select(offset, offset + lines[line].length)
                            }
                        }
                    }

                    ScrollView {
                        visible: win.practiceMode && playground.diagnostics.length > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: 100
                        contentWidth: availableWidth
                        clip: true

                        TextArea {
                            id: diagnostics
                            text: playground.diagnostics
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.WrapAnywhere
                            font.family: "monospace"
                            font.pixelSize: 12
                            readOnly: true
                            selectByMouse: true
                        }
                    }

                    Rectangle {
                        id: codePanel
                        visible: !win.practiceMode
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: win.fade(theme.foreground, 0.05)
                        border.color: theme.colors.selection
                        radius: theme.radius
                        clip: true

                        // A long listing, or one with long lines, shrinks to
                        // fit rather than being cut off.
                        readonly property int longest: backend.code.reduce((most, line) => Math.max(most, line.length), 1)
                        readonly property real rowHeight: Math.max(10, Math.min(26, (height - 28) / Math.max(1, backend.code.length)))
                        readonly property int codeSize: Math.max(8, Math.floor(Math.min(14, rowHeight * 0.72, (width - 76) / (longest * 0.61))))

                        Column {
                            x: 12
                            y: 14
                            width: parent.width - 24

                            Repeater {
                                model: backend.code
                                delegate: Rectangle {
                                    required property int index
                                    required property string modelData
                                    readonly property bool current: backend.line === index
                                    objectName: "line" + index
                                    width: parent.width
                                    height: codePanel.rowHeight
                                    radius: Math.min(4, theme.radius)
                                    color: current ? win.fade(theme.accent, 0.28) : "transparent"

                                    Label {
                                        x: 6
                                        width: 22
                                        anchors.verticalCenter: parent.verticalCenter
                                        horizontalAlignment: Text.AlignRight
                                        text: index + 1
                                        font.family: "monospace"
                                        font.pixelSize: Math.max(8, codePanel.codeSize - 1)
                                        opacity: 0.4
                                    }
                                    Label {
                                        objectName: "code" + index
                                        x: 40
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: modelData
                                        textFormat: Text.PlainText
                                        font.family: "monospace"
                                        font.pixelSize: codePanel.codeSize
                                        // A learner types >= and ==, so show the
                                        // characters, not the font's ligatures.
                                        font.features: { "liga": 0, "calt": 0 }
                                        font.bold: parent.current
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Label {
                objectName: "note"
                Layout.fillWidth: true
                text: win.noteText()
                font.pixelSize: 20
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Pill {
                    objectName: "previous"
                    text: "←"
                    onClicked: win.player.previous()
                }
                Pill {
                    objectName: "play"
                    Layout.minimumWidth: 140
                    // Each button names its key; a key is spelled the same in every language.
                    enabled: !win.practiceMode || win.player.stepCount > 1
                    text: (win.player.playing ? qsTr("Pause") : qsTr("Play")) + " (Space)"
                    active: true
                    onClicked: win.player.toggle()
                }
                Pill {
                    objectName: "next"
                    text: "→"
                    onClicked: win.player.next()
                }
                Pill {
                    objectName: "shuffle"
                    enabled: !playground.busy
                    text: (win.practiceMode ? qsTr("New input") : qsTr("Shuffle")) + " (R)"
                    onClicked: win.shuffleInput()
                }

                Slider {
                    objectName: "progress"
                    Layout.fillWidth: true
                    // The arrow keys step the algorithm, so the slider never takes focus.
                    focusPolicy: Qt.NoFocus
                    from: 0
                    to: Math.max(1, win.player.stepCount - 1)
                    stepSize: 1
                    value: win.player.step
                    onMoved: win.player.seek(Math.round(value))
                }

                Label {
                    objectName: "stepLabel"
                    text: qsTr("Step %1 of %2").arg(win.player.step + 1).arg(win.player.stepCount)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 24

                Label {
                    objectName: "comparisons"
                    visible: !win.practiceMode || backend.algorithm === 5
                    text: win.practiceMode ? qsTr("Reads: %1").arg(win.player.comparisons)
                                           : qsTr("Comparisons: %1").arg(win.player.comparisons)
                    opacity: 0.8
                }
                Label {
                    objectName: "writes"
                    visible: !win.practiceMode || backend.algorithm !== 5
                    text: qsTr("Writes: %1").arg(win.player.writes)
                    opacity: 0.8
                }
                Item { Layout.fillWidth: true }
                // The speed has five steps; a button fades at the end it can't pass.
                Pill {
                    objectName: "slower"
                    implicitWidth: 36
                    text: "-"
                    opacity: win.player.speed > 1 ? 1 : 0.35
                    onClicked: win.player.slower()
                }
                Label {
                    objectName: "speed"
                    text: qsTr("Speed: %1").arg(win.player.speed)
                    opacity: 0.8
                }
                Pill {
                    objectName: "faster"
                    implicitWidth: 36
                    text: "+"
                    opacity: win.player.speed < 5 ? 1 : 0.35
                    onClicked: win.player.faster()
                }
                Item { implicitWidth: 8 }
                // The way in to the shortcuts for whoever doesn't know the key yet.
                Pill {
                    objectName: "helpButton"
                    implicitWidth: 36
                    text: "?"
                    onClicked: help.open()
                }
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            // A popup is not an Item and doesn't inherit the window's
            // mirroring, so its content opts in.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Play or pause") },
                    { keys: "→  L", action: qsTr("One step forward") },
                    { keys: "←  H", action: qsTr("One step back") },
                    { keys: "Home  End", action: qsTr("Jump to the start or the end") },
                    { keys: "1 – 6", action: qsTr("Choose an algorithm") },
                    { keys: "T  Shift+T", action: qsTr("Next or previous programming language") },
                    { keys: "R", action: qsTr("Shuffle new numbers") },
                    { keys: "+  -", action: qsTr("Faster or slower") },
                    { keys: "F1  ?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "F2", action: qsTr("Switch between View examples and Write code") },
                    { keys: "Q", action: qsTr("Quit") }
                ].concat(win.practiceMode ? [
                    { keys: "F6  Shift+F6", action: qsTr("Cycle through playback, code and input") },
                    { keys: "Esc", action: qsTr("Focus playback") },
                    { keys: "Ctrl+Enter", action: qsTr("Run again or stop the current run") },
                    { keys: "F3", action: qsTr("Show example or return to your code") }
                ] : [])
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 96
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
