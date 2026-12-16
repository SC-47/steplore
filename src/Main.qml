import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQml.Models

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

    readonly property int codeSize: width >= 1440 ? 18 : width >= 1100 ? 16 : 14
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    property bool practiceMode: false
    property bool showingExample: false
    property string selectedCategory: ""
    property var lastViewed: ({})
    readonly property var currentAlgorithm: algorithms[backend.algorithm]
    readonly property bool inDemo: currentAlgorithm !== undefined
    readonly property bool onHome: selectedCategory === ""
    readonly property bool treeDemo: currentAlgorithm?.visualization === "tree"
    readonly property bool searchDemo: currentAlgorithm?.visualization === "search"
    readonly property var player: practiceMode ? playground.player : backend
    readonly property bool textFocused: practiceMode && (practiceEditor.activeFocus || exampleEditor.activeFocus
        || practiceInput.activeFocus || practiceTarget.activeFocus || diagnostics.activeFocus)
    readonly property bool navigationKeys: !help.visible && !textFocused
    readonly property bool playbackKeys: inDemo && navigationKeys
    readonly property var browseButtons: onHome ? categoryButtons : algorithmButtons
    property string keyPrefix: ""

    Component.onCompleted: categoryButtons.itemAt(0).forceActiveFocus()

    onActiveFocusItemChanged: clearKeyPrefix()
    onActiveChanged: clearKeyPrefix()

    function setPracticeMode(practice) {
        if (practice === practiceMode || (practice && !backend.practiceAvailable))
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
        if (searchDemo)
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

    function openCategory(category) {
        if (inDemo) {
            if (playground.busy)
                playground.stop()
            if (practiceMode)
                setPracticeMode(false)
            backend.clearAlgorithm()
        }
        selectedCategory = category
        const index = categoryAlgorithms.findIndex(entry => entry.index === lastViewed[category])
        algorithmButtons.itemAt(Math.max(index, 0))?.forceActiveFocus()
    }

    function goUp() {
        if (textFocused) {
            bars.forceActiveFocus()
        } else if (inDemo) {
            openCategory(selectedCategory)
        } else if (!onHome) {
            const index = categoryKeys.indexOf(selectedCategory)
            selectedCategory = ""
            categoryButtons.itemAt(index).forceActiveFocus()
        }
    }

    function chooseAlgorithm(algorithm) {
        if (!algorithm || playground.busy)
            return
        lastViewed[selectedCategory] = algorithm.index
        backend.algorithm = algorithm.index
        bars.forceActiveFocus()
    }

    function focusedEntry() {
        for (let i = 0; i < browseButtons.count; ++i) {
            if (browseButtons.itemAt(i)?.activeFocus)
                return i
        }
        return -1
    }

    function moveBrowseFocus(direction) {
        const index = focusedEntry()
        browseButtons.itemAt(index < 0 ? (direction < 0 ? browseButtons.count - 1 : 0)
                                     : index + direction)?.forceActiveFocus()
    }

    function chooseNumber(index) {
        if (onHome) {
            if (categoryKeys[index] !== undefined)
                openCategory(categoryKeys[index])
        } else {
            chooseAlgorithm(categoryAlgorithms[index])
        }
    }

    function changeAlgorithm(direction) {
        const index = categoryAlgorithms.indexOf(currentAlgorithm)
        chooseAlgorithm(categoryAlgorithms[index + direction])
    }

    function jumpToBoundary(last) {
        if (inDemo)
            player.seek(last ? player.stepCount - 1 : 0)
        else
            browseButtons.itemAt(last ? browseButtons.count - 1 : 0)?.forceActiveFocus()
    }

    function clearKeyPrefix() {
        keyPrefix = ""
        prefixTimeout.stop()
    }

    function startKeyPrefix(prefix) {
        keyPrefix = prefix
        prefixTimeout.restart()
    }

    function cancelUnmatchedPrefix(event) {
        // Check before shortcuts activate, or on key press if a text control
        // claimed ShortcutOverride. Leave matching keys for their handlers.
        const key = event.key
        if (!keyPrefix || [Qt.Key_Shift, Qt.Key_Control, Qt.Key_Alt, Qt.Key_Meta].includes(key))
            return
        const mods = event.modifiers
        const plain = mods === Qt.NoModifier
        const shift = mods === Qt.ShiftModifier
        if (keyPrefix === "g" && plain && key === Qt.Key_G)
            return
        if (keyPrefix === "Z" && shift && key === Qt.Key_Z)
            return
        if (keyPrefix === "Ctrl+W" && ((mods === Qt.ControlModifier && key === Qt.Key_W)
                || (!textFocused && plain && [Qt.Key_W, Qt.Key_H, Qt.Key_L, Qt.Key_P].includes(key))))
            return
        clearKeyPrefix()
    }

    function cycleVimFocus(direction) {
        clearKeyPrefix()
        cycleFocus(direction)
    }

    function vimHorizontal(direction) {
        if (keyPrefix === "Ctrl+W") {
            cycleVimFocus(direction)
        } else if (inDemo) {
            moveHorizontally(direction)
        } else if (direction > 0) {
            browseButtons.itemAt(focusedEntry())?.clicked()
        } else {
            goUp()
        }
    }

    function vimVertical(direction) {
        if (inDemo)
            changeAlgorithm(direction)
        else
            moveBrowseFocus(direction)
    }

    function moveHorizontally(direction) {
        if (!inDemo)
            moveBrowseFocus(rightToLeft ? -direction : direction)
        else if (direction > 0)
            player.next()
        else
            player.previous()
    }

    Timer { id: prefixTimeout; interval: 1000; onTriggered: win.clearKeyPrefix() }

    Connections {
        target: backend
        function onAlgorithmChanged() {
            if (!backend.practiceAvailable)
                win.setPracticeMode(false)
            else if (win.practiceMode)
                playground.select(backend.algorithm, backend.language)
            win.showingExample = false
        }
        function onLanguageChanged() {
            if (win.practiceMode)
                playground.select(backend.algorithm, backend.language)
        }
    }

    readonly property var categories: ({
        sorting: { name: qsTr("Sorting"), hint: qsTr("Bars") },
        search: { name: qsTr("Binary search"), hint: qsTr("Array and pointers") },
        traversal: { name: qsTr("Tree traversal"), hint: qsTr("Tree diagram") }
    })
    readonly property var categoryKeys: Object.keys(categories)
    readonly property var categoryAlgorithms: algorithms.filter(entry => entry.category === selectedCategory)

    // In the order of Backend::Algorithm. Costs describe the listings shown.
    readonly property var algorithms: [
        { name: qsTr("Bubble sort"),
          idea: qsTr("Swap neighbours that are out of order, from right to left, so the smallest values settle at the front first."),
          best: "O(n²)", average: "O(n²)", worst: "O(n²)", space: "O(1)" },
        { name: qsTr("Selection sort"),
          idea: qsTr("Find the smallest value that is left and put it at the front."),
          best: "O(n²)", average: "O(n²)", worst: "O(n²)", space: "O(1)" },
        { name: qsTr("Insertion sort"),
          idea: qsTr("Take the next value and slide it left into the sorted part."),
          best: "O(n)", average: "O(n²)", worst: "O(n²)", space: "O(1)" },
        { name: qsTr("Merge sort"),
          idea: qsTr("Split the list in half, sort each half, then merge the two sorted halves."),
          best: "O(n log n)", average: "O(n log n)", worst: "O(n log n)", space: "O(n)" },
        { name: qsTr("Quick sort"),
          idea: qsTr("Pick a pivot, move smaller values to its left, then sort each side."),
          best: "O(n log n)", average: "O(n log n)", worst: "O(n²)", space: "O(log n)" },
        { name: qsTr("Binary search"),
          idea: qsTr("Look at the middle of a sorted list and throw away the half that cannot hold the target."),
          best: "O(1)", average: "O(log n)", worst: "O(log n)", space: "O(1)" },
        { name: qsTr("Morris traversal"),
          idea: qsTr("Visit the tree in inorder by borrowing empty right links to return from left subtrees."),
          best: "O(n)", average: "O(n)", worst: "O(n)", space: "O(1)" },
        { name: qsTr("Breadth-first search"), waiting: "queue",
          idea: qsTr("Use a queue to visit one level at a time, from left to right."),
          best: "O(n)", average: "O(n)", worst: "O(n)",
          space: qsTr("O(w), w = widest level (worst O(n))") },
        { name: qsTr("Depth-first search"), waiting: "stack",
          idea: qsTr("Visit each node before its children. Calls on empty children return immediately."),
          best: "O(n)", average: "O(n)", worst: "O(n)",
          space: qsTr("O(h), h = tree height (worst O(n))") }
    ].map((entry, index) => Object.assign(entry, backend.algorithmInfo(index), { index: index }))
    // In the order of Backend::Language. Names of languages stay as they are.
    readonly property var languages: ["Python", "C#", "TypeScript", "JavaScript", "Rust"]
    readonly property string languageName: languages[backend.language]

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
        case 21: return qsTr("Start looking for %1’s predecessor at its left child, %2.").arg(a).arg(b)
        case 22: return qsTr("Follow a right child to %2 while looking for %1’s predecessor.").arg(a).arg(b)
        case 23: return qsTr("Make a thread from %2 back to %1, then go left.").arg(a).arg(b)
        case 24: return qsTr("The thread from %2 to %1 leads back here. Remove it.").arg(a).arg(b)
        case 25: return qsTr("%1 has no left child. Visit it, then follow its right link.").arg(a)
        case 26: return qsTr("%1’s left subtree is done. Visit %1, then follow its right link.").arg(a)
        case 27: return qsTr("Follow the thread from %1 back to %2.").arg(a).arg(b)
        case 28: return qsTr("Inorder traversal complete. The original tree is restored.")
        case 29: return qsTr("Put the root %1 in the queue.").arg(a)
        case 30: return qsTr("Take %1 from the front of the queue.").arg(a)
        case 31: return qsTr("Visit %1 and add it to the output.").arg(a)
        case 32: return qsTr("Put %1’s left child, %2, at the back of the queue.").arg(a).arg(b)
        case 33: return qsTr("Put %1’s right child, %2, at the back of the queue.").arg(a).arg(b)
        case 34: return qsTr("Start the call for %1 and push it onto the stack.").arg(a)
        case 35: return qsTr("Call DFS on %1’s left child, %2.").arg(a).arg(b)
        case 36: return qsTr("Call DFS on %1’s right child, %2.").arg(a).arg(b)
        case 37: return player.treeCurrent < 0
            ? qsTr("Return from the root call for %1.").arg(a)
            : qsTr("Return from %1 to its caller, %2.").arg(a).arg(b)
        case 38: return qsTr("Traversal complete.")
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
    Shortcut { enabled: win.navigationKeys || help.opened; sequence: "?"; onActivated: win.toggleHelp() }
    Shortcut {
        enabled: win.inDemo && !help.visible && !playground.busy && backend.practiceAvailable
        sequence: "F2"
        onActivated: win.setPracticeMode(!win.practiceMode)
    }
    Shortcut { enabled: win.practiceMode && !help.visible; sequence: "F3"; onActivated: win.toggleExample() }
    Shortcut { enabled: win.practiceMode && !help.visible; sequence: "F6"; onActivated: win.cycleFocus(1) }
    Shortcut { enabled: win.practiceMode && !help.visible; sequence: "Shift+F6"; onActivated: win.cycleFocus(-1) }
    Shortcut {
        enabled: win.practiceMode && !help.visible
        sequence: "Ctrl+W"
        autoRepeat: false
        onActivated: {
            if (win.keyPrefix === "Ctrl+W")
                win.cycleVimFocus(1)
            else
                win.startKeyPrefix("Ctrl+W")
        }
    }
    Shortcut {
        enabled: win.playbackKeys && win.keyPrefix === "Ctrl+W"
        sequence: "W"
        autoRepeat: false
        onActivated: win.cycleVimFocus(1)
    }
    Shortcut {
        enabled: win.playbackKeys && win.keyPrefix === "Ctrl+W"
        sequence: "P"
        autoRepeat: false
        onActivated: win.cycleVimFocus(-1)
    }
    Shortcut {
        enabled: win.practiceMode && win.playbackKeys
        sequences: ["I", "A"]
        onActivated: {
            win.showingExample = false
            practiceEditor.forceActiveFocus()
        }
    }
    Shortcut {
        enabled: !help.visible && !win.onHome
        sequence: "Escape"
        autoRepeat: false
        onActivated: win.goUp()
    }
    Shortcut {
        enabled: win.practiceMode && !help.visible
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        onActivated: win.runPractice()
    }
    Shortcut { enabled: win.navigationKeys; sequence: "Q"; onActivated: Qt.quit() }
    Shortcut {
        enabled: win.navigationKeys
        sequence: "Shift+Z"
        autoRepeat: false
        onActivated: {
            if (win.keyPrefix === "Z") {
                win.clearKeyPrefix()
                Qt.quit()
            } else {
                win.startKeyPrefix("Z")
            }
        }
    }
    Shortcut { enabled: win.playbackKeys; sequence: "Space"; onActivated: win.player.toggle() }
    Shortcut { enabled: win.navigationKeys; sequence: "L"; autoRepeat: win.inDemo; onActivated: win.vimHorizontal(1) }
    Shortcut { enabled: win.navigationKeys; sequence: "H"; onActivated: win.vimHorizontal(-1) }
    Shortcut { enabled: win.navigationKeys; sequence: "Right"; onActivated: win.moveHorizontally(1) }
    Shortcut { enabled: win.navigationKeys; sequence: "Left"; onActivated: win.moveHorizontally(-1) }
    Shortcut { enabled: win.navigationKeys; sequence: "J"; onActivated: win.vimVertical(1) }
    Shortcut { enabled: win.navigationKeys; sequence: "K"; onActivated: win.vimVertical(-1) }
    Shortcut { enabled: win.navigationKeys && !win.inDemo; sequence: "Down"; onActivated: win.moveBrowseFocus(1) }
    Shortcut { enabled: win.navigationKeys && !win.inDemo; sequence: "Up"; onActivated: win.moveBrowseFocus(-1) }
    Shortcut {
        enabled: win.navigationKeys
        sequence: "G"
        autoRepeat: false
        onActivated: {
            if (win.keyPrefix === "g") {
                win.clearKeyPrefix()
                win.jumpToBoundary(false)
            } else {
                win.startKeyPrefix("g")
            }
        }
    }
    Shortcut { enabled: win.navigationKeys; sequence: "Shift+G"; onActivated: win.jumpToBoundary(true) }
    Shortcut { enabled: win.playbackKeys; sequences: ["0", "Home"]; onActivated: win.player.seek(0) }
    Shortcut {
        enabled: win.playbackKeys
        sequences: ["$", "Shift+$", "End"]
        onActivated: win.player.seek(win.player.stepCount - 1)
    }
    Shortcut {
        enabled: win.playbackKeys
        sequence: "Ctrl+D"
        onActivated: win.player.seek(win.player.step + 5)
    }
    Shortcut {
        enabled: win.playbackKeys
        sequence: "Ctrl+U"
        onActivated: win.player.seek(win.player.step - 5)
    }
    Shortcut {
        enabled: win.playbackKeys && !playground.busy
        sequence: "R"
        onActivated: win.shuffleInput()
    }
    Shortcut { enabled: win.playbackKeys; sequences: ["+", "="]; onActivated: win.player.faster() }
    Shortcut { enabled: win.playbackKeys; sequence: "-"; onActivated: win.player.slower() }
    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "T"; onActivated: backend.cycleLanguage(1) }
    Shortcut { enabled: win.playbackKeys && !playground.busy; sequence: "Shift+T"; onActivated: backend.cycleLanguage(-1) }

    Instantiator {
        model: 9
        delegate: Shortcut {
            required property int index
            enabled: win.navigationKeys && index < (win.onHome ? win.categoryKeys.length : win.categoryAlgorithms.length)
            sequence: String(index + 1)
            autoRepeat: false
            onActivated: win.chooseNumber(index)
        }
    }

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

    component BrowseEntry: Button {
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
            color: win.fade(theme.foreground, entry.hovered ? 0.09 : 0.04)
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

    component CodeScroll: ScrollView {
        // Let the scroll view derive its content size from the unwrapped CodeArea.
        clip: true
        background: Rectangle {
            color: win.fade(theme.foreground, 0.05)
            border.color: theme.colors.selection
            radius: theme.radius
        }
    }

    component CodeArea: TextArea {
        background: null
        textFormat: TextEdit.PlainText
        wrapMode: TextEdit.NoWrap
        font.family: "monospace"
        font.pixelSize: win.codeSize
        font.features: { "liga": 0, "calt": 0 }
        selectByMouse: true
        Keys.onPressed: event => win.cancelUnmatchedPrefix(event)
    }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        Keys.onShortcutOverride: event => win.cancelUnmatchedPrefix(event)
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            visible: !win.inDemo
            anchors.fill: parent
            anchors.margins: 20
            spacing: 10

            RowLayout {
                Layout.fillWidth: true

                Pill {
                    objectName: "categoryBack"
                    visible: !win.onHome
                    text: qsTr("Categories")
                    onClicked: win.goUp()
                }
                Label {
                    Layout.fillWidth: true
                    text: win.onHome ? qsTr("Categories") : win.categories[win.selectedCategory].name
                    font.pixelSize: 26
                    font.bold: true
                }
                Pill {
                    text: "?"
                    onClicked: help.open()
                }
            }

            Repeater {
                id: categoryButtons
                model: win.categoryKeys
                delegate: BrowseEntry {
                    required property string modelData
                    readonly property var category: win.categories[modelData]
                    readonly property var entries: win.algorithms.filter(entry => entry.category === modelData)
                    objectName: "category-" + modelData
                    visible: win.onHome
                    card: true
                    text: category.name
                    detail: category.hint + "  ·  " + qsTr("%n algorithms", "", entries.length)
                    names: entries.map(entry => entry.name).join("  ·  ")
                    onClicked: win.openCategory(modelData)
                }
            }

            Repeater {
                id: algorithmButtons
                model: win.categoryAlgorithms.length
                delegate: BrowseEntry {
                    required property int index
                    readonly property var algorithm: win.categoryAlgorithms[index]
                    objectName: "tab" + algorithm?.index
                    text: algorithm?.name ?? ""
                    detail: algorithm?.description ?? ""
                    onClicked: win.chooseAlgorithm(algorithm)
                }
            }

            Item { Layout.fillHeight: true }
        }

        ColumnLayout {
            visible: win.inDemo
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Pill {
                    objectName: "demoBack"
                    text: qsTr("Back to category")
                    onClicked: win.openCategory(win.selectedCategory)
                }

                Label {
                    objectName: "breadcrumb"
                    Layout.fillWidth: true
                    text: win.inDemo ? win.categories[win.selectedCategory].name + " › " + win.currentAlgorithm.name : ""
                    font.bold: true
                    elide: Text.ElideRight
                }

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
                    enabled: !playground.busy && backend.practiceAvailable
                    opacity: enabled ? 1 : 0.45
                    onClicked: win.setPracticeMode(true)
                }

            }

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: childrenRect.height
                visible: !win.practiceMode

                // Measure every demo's text at this width so the row below stays put.
                Repeater {
                    model: win.algorithms
                    delegate: ColumnLayout {
                        id: details
                        required property int index
                        required property var modelData
                        visible: backend.algorithm === index
                        width: parent.width
                        spacing: 14

                        Label {
                            objectName: details.index === backend.algorithm ? "idea" : ""
                            Layout.fillWidth: true
                            text: details.modelData.idea
                            wrapMode: Text.WordWrap
                            opacity: 0.8
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 28

                            Repeater {
                                model: [
                                    { name: qsTr("Best time"), value: details.modelData.best },
                                    { name: qsTr("Average time"), value: details.modelData.average },
                                    { name: qsTr("Worst time"), value: details.modelData.worst },
                                    { name: qsTr("Extra space"), value: details.modelData.space }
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
                                        objectName: details.index === backend.algorithm ? "complexity" + index : ""
                                        text: modelData.value
                                        color: theme.accent
                                        font.bold: true
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Row {
                id: demoRow
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: 0
                spacing: 20
                readonly property real columnWidth: (width - spacing) / 2

                ColumnLayout {
                    width: demoRow.columnWidth
                    height: demoRow.height
                    spacing: 10

                    ColumnLayout {
                        visible: win.practiceMode
                        Layout.fillWidth: true
                        spacing: 4

                        Label {
                            text: win.searchDemo ? qsTr("Input (sorted before search)") : qsTr("Input")
                        }
                        TextField {
                            id: practiceInput
                            Keys.onPressed: event => win.cancelUnmatchedPrefix(event)
                            objectName: "practiceInput"
                            Layout.fillWidth: true
                            text: playground.input
                            readOnly: playground.busy
                            maximumLength: 1024
                            selectByMouse: true
                            Accessible.name: win.searchDemo ? qsTr("Input (sorted before search)") : qsTr("Input")
                        }
                        RowLayout {
                            visible: win.searchDemo
                            Label { text: qsTr("Search target") }
                            TextField {
                                id: practiceTarget
                                Keys.onPressed: event => win.cancelUnmatchedPrefix(event)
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
                            model: !win.inDemo || win.treeDemo ? 0 : win.player.size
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
                            visible: win.searchDemo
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

                        Loader {
                            anchors.fill: parent
                            active: win.treeDemo
                            sourceComponent: TraversalTree {
                                player: win.player
                                textSize: win.codeSize
                                waitingStructure: win.currentAlgorithm?.waiting ?? ""
                            }
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        visible: !win.treeDemo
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
                    width: demoRow.columnWidth
                    height: demoRow.height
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
                        objectName: "practiceArrayHint"
                        visible: win.practiceMode && (win.languageName === "C#" || win.languageName === "Rust")
                        Layout.fillWidth: true
                        text: win.languageName === "Rust"
                            ? qsTr("TracedArray supports indexing and swap. Use a.slice(range) for a tracked mutable slice.")
                            : qsTr("TracedArray supports Length, indexing and slices. Use CopyFrom to copy results back.")
                        wrapMode: Text.WordWrap
                        opacity: 0.8
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        CodeScroll {
                            visible: win.practiceMode && !win.showingExample
                            width: demoRow.columnWidth
                            height: parent.height

                            CodeArea {
                                id: practiceEditor
                                objectName: "practiceEditor"
                                text: playground.source
                                readOnly: playground.busy
                                Accessible.name: qsTr("Your code in %1").arg(win.languageName)
                                Keys.onPressed: event => {
                                    if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
                                        return
                                    let key = event.key
                                    if (key === Qt.Key_Tab && (event.modifiers & Qt.ShiftModifier))
                                        key = Qt.Key_Backtab
                                    const tab = key === Qt.Key_Tab || key === Qt.Key_Backtab
                                    if (readOnly || inputMethodComposing) {
                                        event.accepted = tab
                                        return
                                    }
                                    if (!tab && key !== Qt.Key_Return && key !== Qt.Key_Enter && key !== Qt.Key_Backspace
                                            && !(event.text.length === 1 && "()[]{}".includes(event.text)))
                                        return
                                    const anchor = cursorPosition === selectionStart ? selectionEnd : selectionStart
                                    const edit = codeEdit.apply(textDocument, text, anchor, cursorPosition,
                                        key, event.text, backend.language)
                                    if (edit.cursor === undefined)
                                        return
                                    select(edit.anchor, edit.cursor)
                                    event.accepted = true
                                }
                                onTextChanged: {
                                    if (text !== playground.source)
                                        playground.source = text
                                }
                            }
                        }

                        CodeScroll {
                            visible: win.practiceMode && win.showingExample
                            width: demoRow.columnWidth
                            height: parent.height

                            CodeArea {
                                id: exampleEditor
                                objectName: "practiceExample"
                                text: playground.example
                                readOnly: true
                            }
                        }

                        Rectangle {
                            id: codePanel
                            objectName: "codePanel"
                            visible: !win.practiceMode
                            width: demoRow.columnWidth
                            height: parent.height
                            color: win.fade(theme.foreground, 0.05)
                            border.color: theme.colors.selection
                            radius: theme.radius
                            clip: true

                            Flickable {
                                id: listingViewport
                                objectName: "codeViewport"
                                anchors.fill: parent
                                anchors.margins: 1
                                clip: true
                                contentWidth: width
                                contentHeight: listing.height + 16
                                flickableDirection: Flickable.VerticalFlick
                                boundsBehavior: Flickable.StopAtBounds

                                function followLine() {
                                    const line = listingLines.itemAt(backend.line)
                                    if (!visible || !line)
                                        return
                                    const top = listing.y + line.y - 6
                                    const bottom = listing.y + line.y + line.height + 6
                                    contentY = Math.max(0, Math.min(contentHeight - height,
                                        Math.min(top, Math.max(contentY, bottom - height))))
                                }

                                onWidthChanged: Qt.callLater(followLine)
                                onHeightChanged: Qt.callLater(followLine)
                                onContentHeightChanged: Qt.callLater(followLine)
                                onVisibleChanged: Qt.callLater(followLine)

                                Connections {
                                    target: backend
                                    function onStepChanged() { Qt.callLater(listingViewport.followLine) }
                                    function onLanguageChanged() { Qt.callLater(listingViewport.followLine) }
                                    function onAlgorithmChanged() {
                                        listingViewport.cancelFlick()
                                        listingViewport.contentY = 0
                                        Qt.callLater(listingViewport.followLine)
                                    }
                                }

                                WheelHandler {
                                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                                    enabled: listingViewport.contentHeight > listingViewport.height
                                    onWheel: event => {
                                        const delta = event.pixelDelta.y || event.angleDelta.y * win.codeSize / 40
                                        listingViewport.cancelFlick()
                                        listingViewport.contentY = Math.max(0, Math.min(
                                            listingViewport.contentHeight - listingViewport.height,
                                            listingViewport.contentY - delta))
                                    }
                                }

                                ScrollBar.vertical: ScrollBar {
                                    policy: listingViewport.contentHeight > listingViewport.height
                                        ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                                }

                                Column {
                                    id: listing
                                    x: 10
                                    y: 8
                                    width: parent.width - 24

                                    Repeater {
                                        id: listingLines
                                        model: backend.code
                                        delegate: Rectangle {
                                            id: codeLine
                                            required property int index
                                            required property string modelData
                                            readonly property bool current: backend.line === index
                                            objectName: "line" + index
                                            width: listing.width
                                            height: codeText.implicitHeight + 4
                                            radius: Math.min(4, theme.radius)
                                            color: current ? win.fade(theme.accent, 0.28) : "transparent"

                                            Label {
                                                x: 4
                                                y: 2
                                                width: 24
                                                horizontalAlignment: Text.AlignRight
                                                text: codeLine.index + 1
                                                font.family: "monospace"
                                                font.pixelSize: win.codeSize - 1
                                                opacity: 0.4
                                            }
                                            Label {
                                                id: codeText
                                                objectName: "code" + codeLine.index
                                                x: 38
                                                y: 2
                                                width: parent.width - x - 4
                                                text: codeLine.modelData
                                                textFormat: Text.PlainText
                                                wrapMode: Text.Wrap
                                                font.family: "monospace"
                                                font.pixelSize: win.codeSize
                                                // A learner types >= and ==, so show the
                                                // characters, not the font's ligatures.
                                                font.features: { "liga": 0, "calt": 0 }
                                                font.bold: codeLine.current

                                                TextMetrics {
                                                    id: continuation
                                                    font: codeText.font
                                                    text: /^\s*/.exec(codeText.text)[0] + "    "
                                                }

                                                onLineLaidOut: line => {
                                                    if (line.number > 0) {
                                                        line.x = Math.min(width / 2, continuation.advanceWidth)
                                                        line.width = width - line.x
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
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
                            Keys.onPressed: event => win.cancelUnmatchedPrefix(event)
                            text: playground.diagnostics
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.WrapAnywhere
                            font.family: "monospace"
                            font.pixelSize: 12
                            readOnly: true
                            selectByMouse: true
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
                    visible: !win.treeDemo && (!win.practiceMode || win.searchDemo)
                    text: win.practiceMode ? qsTr("Reads: %1").arg(win.player.comparisons)
                                           : qsTr("Comparisons: %1").arg(win.player.comparisons)
                    opacity: 0.8
                }
                Label {
                    objectName: "writes"
                    visible: !win.treeDemo && (!win.practiceMode || !win.searchDemo)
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
        width: Math.min(win.width - 40, 720)
        height: Math.min(win.height - 40, helpRows.implicitHeight + topPadding + bottomPadding)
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
                LayoutMirroring.enabled: win.rightToLeft
                LayoutMirroring.childrenInherit: true

                Repeater {
                    model: (win.inDemo ? [
                        { keys: "l  /  →", action: qsTr("One step forward") },
                        { keys: "h  /  ←", action: qsTr("One step back") },
                        { keys: "gg  /  0  /  Home", action: qsTr("First step") },
                        { keys: "G  /  $  /  End", action: qsTr("Last step") },
                        { keys: "Ctrl+D  /  Ctrl+U", action: qsTr("Jump five steps forward or back") },
                        { keys: "Space", action: qsTr("Play or pause") },
                        { keys: "+  =  /  -", action: qsTr("Faster or slower") },
                        { keys: "j  /  k", action: qsTr("Next or previous algorithm in this category") },
                        { keys: "Esc", action: win.practiceMode
                            ? qsTr("Leave the text field or return to the category page")
                            : qsTr("Return to the category page") },
                        { keys: "t  /  T", action: qsTr("Next or previous programming language") },
                        { keys: "r", action: win.treeDemo ? qsTr("Shuffle") : qsTr("Shuffle new numbers") }
                    ] : [
                        { keys: "j  /  k  /  ←  →  ↑  ↓", action: qsTr("Move focus") },
                        { keys: "gg  /  G", action: qsTr("Focus the first or last item") },
                        { keys: "l  /  Enter", action: win.onHome ? qsTr("Open the focused category") : qsTr("Open the focused algorithm") }
                    ]).concat(!win.inDemo && !win.onHome ? [
                        { keys: "h  /  Esc", action: qsTr("Return to categories") }
                    ] : []).concat([
                        { keys: "1–9", action: win.onHome ? qsTr("Open a category by position") : qsTr("Choose an algorithm by position in this category") }
                    ]).concat(win.inDemo && !win.treeDemo ? [
                        { keys: "F2", action: qsTr("Switch between View examples and Write code") }
                    ] : []).concat(win.practiceMode ? [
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
}
