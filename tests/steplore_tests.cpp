#include <algorithm>
#include <functional>

#include <QDir>
#include <QFile>
#include <QJSValue>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <QtTest>

#include "backend.h"
#include "codeedit.h"
#include "playground.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

// An item by its objectName, searched through what is on screen: a Repeater's
// delegates are children of the item they show in, not of the QObject tree
// that findChild() walks.
QQuickItem *shown(QQuickItem *root, const QString &name) {
    if (root->objectName() == name)
        return root;
    for (QQuickItem *child : root->childItems())
        if (QQuickItem *found = shown(child, name))
            return found;
    return nullptr;
}

QList<int> treePreorder(const QList<int> &values, const QList<int> &left, const QList<int> &right, int node = 0) {
    if (node < 0)
        return {};
    return QList<int>{values.at(node)} + treePreorder(values, left, right, left.at(node))
                                      + treePreorder(values, left, right, right.at(node));
}

} // namespace

class SteploreTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void codeEditing_data() {
        QTest::addColumn<int>("language");
        QTest::addColumn<int>("key");
        QTest::addColumn<QString>("typed");
        QTest::addColumn<QString>("before");
        QTest::addColumn<QString>("after");

        for (int language = 0; language < Backend::LanguageCount; ++language) {
            const auto row = [language](const QString &name, int key, const QString &before,
                                        const QString &after, const QString &typed = {}) {
                QTest::newRow(qPrintable(Backend::languageKey(language) + '-' + name))
                    << language << key << typed << before << after;
            };
            const int unit = language == Backend::TypeScript || language == Backend::JavaScript ? 2 : 4;
            const QString indent(unit, ' ');
            row("keep-indent", Qt::Key_Return, indent + "value|", indent + "value\n" + indent + "|");
            row("enter-over-selection", Qt::Key_Enter, indent + "a|delete\nthis|b",
                indent + "a\n" + indent + "|b");
            row("tab-next-stop", Qt::Key_Tab, "x|y", "x" + indent.mid(1) + "|y");
            row("tab-lines", Qt::Key_Tab, "a|bc\nde|f", indent + "a|bc\n" + indent + "de|f");
            row("tab-full-line", Qt::Key_Tab, "|abc\n|def", "|" + indent + "abc\n|def");
            row("backtab-lines", Qt::Key_Backtab, indent + "a|bc\n" + indent + "de|f", "a|bc\nde|f");
            row("backtab-current-line", Qt::Key_Backtab, indent + "a|bc", "a|bc");
            row("backspace-indent", Qt::Key_Backspace, indent + " | x", indent + "| x");
            row("backspace-selection", Qt::Key_Backspace, "|abc|", {});
            row("native-backspace", Qt::Key_Backspace, "a|bc", {});
            row("legacy-tab-indent", Qt::Key_Return, "\tx|", "\tx\n" + indent + "|");

            for (const QString &pair : {QString("()"), QString("[]"), QString("{}")}) {
                const QString open = pair.left(1);
                const QString close = pair.right(1);
                const QString between = open + '|' + close;
                row(pair + "-dedent", 0, indent + indent + '|', indent + close + '|', close);
                row(pair + "-dedent-from-mid-indent", 0, indent + '|' + indent, indent + close + '|', close);
                row(pair + "-close-at-end", 0, "x|\ny", "x" + between + "\ny", open);
                row(pair + "-close-before-space", 0, "| x", between + " x", open);
                row(pair + "-close-before-closer", 0, "|]", between + ']', open);
                row(pair + "-native-before-word", 0, "|x", {}, open);
                row(pair + "-step-over", 0, between, pair + '|', close);
                row(pair + "-delete-pair", Qt::Key_Backspace, between, "|");
                if (language != Backend::CSharp || open == "{") {
                    row(pair + "-enter-split", Qt::Key_Return, indent + between,
                        indent + open + "\n" + indent + indent + "|\n" + indent + close);
                }
                if (language == Backend::TypeScript || language == Backend::JavaScript || language == Backend::Rust) {
                    row(pair + "-enter-indent", Qt::Key_Return, indent + "x" + open + '|',
                        indent + "x" + open + "\n" + indent + indent + '|');
                }
            }
            for (const QString &typed : {QString("'"), QString("\""), QString("|"), QString("<")})
                row("native-" + typed, 0, "|", {}, typed);

            if (language == Backend::CSharp) {
                const QStringList headers{"if (x)", "for (;;)", "foreach (var x in xs)", "while (x)",
                                          "else if (x)", "using (x)", "lock (x)", "else",
                                          "static void Sort(Span<int> a)", "public List<int> Sort<T>(T value)",
                                          "public (int, int) Find()", "while /* retry */ (x)"};
                for (const QString &header : headers) {
                    row("header-" + header, Qt::Key_Return, indent + header + '|',
                        indent + header + "\n" + indent + indent + '|');
                    row("snap-" + header, 0, indent + header + "\n\n" + indent + indent + '|',
                        indent + header + "\n\n" + indent + "{|}", "{");
                }
                row("allman-lone-brace", Qt::Key_Return, indent + "{|",
                    indent + "{\n" + indent + indent + "|\n" + indent + '}');
                row("allman-existing-brace", Qt::Key_Return, indent + "{|\n" + indent + '}',
                    indent + "{\n" + indent + indent + "|\n" + indent + '}');
                row("allman-existing-body", Qt::Key_Return, indent + "{|\n" + indent + indent + "Work();\n" + indent + '}',
                    indent + "{\n" + indent + indent + "|\n" + indent + indent + "Work();\n" + indent + '}');
                row("call-is-not-header", Qt::Key_Return, indent + "Sort(a)|", indent + "Sort(a)\n" + indent + '|');
                row("return-is-not-header", Qt::Key_Return, indent + "return Sort(a)|",
                    indent + "return Sort(a)\n" + indent + '|');
            } else if (language == Backend::Python) {
                row("colon-with-comment", Qt::Key_Return, "    if x == '#':  # comment  |",
                    "    if x == '#':  # comment  \n        |");
                row("colon-in-comment", Qt::Key_Return, "    work()  # note:|", "    work()  # note:\n    |");
                for (const QString &statement : {QString("return value"), QString("pass"), QString("break"),
                                                 QString("continue"), QString("raise Error()  # explanation")})
                    row("dedent-" + statement, Qt::Key_Return, "        " + statement + '|',
                        "        " + statement + "\n    |");
                row("terminal-name-prefix", Qt::Key_Return, "    return_value|", "    return_value\n    |");
                row("terminal-at-root", Qt::Key_Return, "raise|", "raise\n|");
            } else {
                row("brace-less-if", Qt::Key_Return, indent + "if (x)|", indent + "if (x)\n" + indent + '|');
            }
        }
    }

    void codeEditing() {
        QFETCH(int, language);
        QFETCH(int, key);
        QFETCH(QString, typed);
        QFETCH(QString, before);
        QFETCH(QString, after);

        const auto positions = [](QString &text) {
            const int anchor = text.indexOf('|');
            text.remove(anchor, 1);
            const int cursor = text.indexOf('|');
            if (cursor >= 0)
                text.remove(cursor, 1);
            return qMakePair(anchor, cursor < 0 ? anchor : cursor);
        };
        const auto [anchor, cursor] = positions(before);
        const auto edit = CodeEdit::edit(before, anchor, cursor, key, typed, language);
        if (after.isNull()) {
            QVERIFY(!edit);
            return;
        }
        QVERIFY(edit);
        const auto [expectedAnchor, expectedCursor] = positions(after);
        QCOMPARE(before.replace(edit->from, edit->to - edit->from, edit->replacement), after);
        QCOMPARE(edit->anchor, expectedAnchor);
        QCOMPARE(edit->cursor, expectedCursor);
    }

    void bubbleSortRecordsEveryStep() {
        Backend backend;
        backend.setData({3, 2, 1});
        QCOMPARE(backend.note(), int(Backend::Start));
        QCOMPARE(backend.values(), (QList<int>{3, 2, 1}));

        backend.next();
        QCOMPARE(backend.note(), int(Backend::Compare));
        QCOMPARE(backend.noteA(), 2);
        QCOMPARE(backend.noteB(), 1);
        QCOMPARE(backend.marks(), (QList<int>{Backend::Plain, Backend::Comparing, Backend::Comparing}));
        QCOMPARE(backend.code().at(backend.line()), QString("            if a[j - 1] > a[j]:"));

        backend.next();
        QCOMPARE(backend.note(), int(Backend::Swap));
        QCOMPARE(backend.values(), (QList<int>{3, 1, 2}));

        // The first comparison of the second pass shows index 0 as settled.
        backend.seek(5);
        QCOMPARE(backend.note(), int(Backend::Compare));
        QCOMPARE(backend.values(), (QList<int>{1, 3, 2}));
        QCOMPARE(backend.marks(), (QList<int>{Backend::Sorted, Backend::Comparing, Backend::Comparing}));

        backend.seek(backend.stepCount() - 1);
        QVERIFY(backend.finished());
        QCOMPARE(backend.values(), (QList<int>{1, 2, 3}));
        QCOMPARE(backend.comparisons(), 3);
        QCOMPARE(backend.writes(), 6);
    }

    void everySortEndsSorted() {
        const QList<QList<int>> inputs{{5, 2, 9, 1, 7, 3, 8, 6, 4}, {1, 2, 3, 4}, {4, 3, 2, 1}, {2, 2, 1, 1}, {7}};
        for (int algorithm = Backend::Bubble; algorithm <= Backend::Quick; ++algorithm) {
            for (const QList<int> &input : inputs) {
                QList<int> sorted = input;
                std::sort(sorted.begin(), sorted.end());
                const QList<TraceStep> steps = Backend::trace(algorithm, input, -1);
                QCOMPARE(steps.first().values, input);
                QCOMPARE(steps.last().values, sorted);
                QCOMPARE(steps.last().note, int(Backend::Done));
                QCOMPARE(steps.last().marks, QList<int>(input.size(), Backend::Sorted));
            }
        }
    }

    void selectionSortPutsTheSmallestAtTheFront() {
        const QList<TraceStep> steps = Backend::trace(Backend::Selection, {2, 3, 1}, -1);
        // The first pass compares 3 and then 1 with the smallest so far,
        // then swaps 1 into the first place.
        QCOMPARE(steps.at(1).note, int(Backend::Smallest));
        QCOMPARE(steps.at(1).noteA, 2);
        QCOMPARE(steps.at(2).note, int(Backend::Compare));
        QCOMPARE(steps.at(3).note, int(Backend::Compare));
        QCOMPARE(steps.at(4).note, int(Backend::Smallest));
        QCOMPARE(steps.at(4).noteA, 1);
        QCOMPARE(steps.at(5).note, int(Backend::Swap));
        QCOMPARE(steps.at(6).values, (QList<int>{1, 3, 2}));
        QCOMPARE(steps.at(6).marks, (QList<int>{Backend::Sorted, Backend::Pivot, Backend::Plain}));
        QCOMPARE(steps.last().values, (QList<int>{1, 2, 3}));
        QCOMPARE(steps.last().comparisons, 3);
        QCOMPARE(steps.last().writes, 4);

        const QList<TraceStep> sorted = Backend::trace(Backend::Selection, {1, 2}, -1);
        QCOMPARE(sorted.at(3).note, int(Backend::InPlace));
        QCOMPARE(sorted.last().writes, 0);
    }

    void morrisTraversalRestoresTheTree() {
        const auto steps = Backend::trace(Backend::Morris, {}, -1);
        QVERIFY(steps.size() > 1);
        const auto &first = steps.first();
        const auto &last = steps.last();
        QVERIFY(first.output.isEmpty());
        QCOMPARE(last.output, (QList<int>{1, 2, 3, 4, 5, 6, 7}));
        QCOMPARE(last.treeLeft, first.treeLeft);
        QCOMPARE(last.treeRight, first.treeRight);
        QCOMPARE(last.values, first.values);

        int created = 0;
        int removed = 0;
        for (int i = 1; i < steps.size(); ++i) {
            const auto &step = steps.at(i);
            const auto &previous = steps.at(i - 1);
            if (step.note == Backend::CreateThread || step.note == Backend::RemoveThread) {
                QVERIFY(step.treePredecessor >= 0);
                QVERIFY(step.treeCurrent >= 0);
                auto expected = previous.treeRight;
                if (step.note == Backend::CreateThread) {
                    QCOMPARE(expected.at(step.treePredecessor), -1);
                    expected[step.treePredecessor] = step.treeCurrent;
                    ++created;
                } else {
                    QCOMPARE(expected.at(step.treePredecessor), step.treeCurrent);
                    expected[step.treePredecessor] = -1;
                    ++removed;
                }
                QCOMPARE(step.treeRight, expected);
            } else {
                QCOMPARE(step.treeRight, previous.treeRight);
            }
            QCOMPARE(step.treeLeft, first.treeLeft);
            QCOMPARE(step.output, last.output.first(step.output.size()));
            const bool visited = step.note == Backend::VisitWithoutLeft || step.note == Backend::VisitAfterLeft;
            QCOMPARE(step.output.size(), previous.output.size() + (visited ? 1 : 0));
        }
        QCOMPARE(created, 3);
        QCOMPARE(removed, created);
    }

    void morrisShapesAreValidAndRestoreTheirLinks() {
        using Shape = Backend::TreeShape;
        const QList<QList<int>> presetPreorders{
            {4, 2, 1, 3, 6, 5, 7},
            {9, 8, 7, 6, 5, 4, 3, 2, 1},
            {1, 2, 3, 4, 5, 6, 7, 8, 9},
            {6, 1, 5, 2, 4, 3},
            {7, 5, 3, 2, 1, 4, 6, 8},
            {2, 1, 4, 3, 5, 7, 6}
        };
        QSet<QList<int>> irregularTrees;
        QSet<int> irregularSizes;
        const auto verify = [&](Shape shape, quint32 seed) {
            QRandomGenerator random(seed);
            const auto steps = Backend::traceMorris(shape, random);
            QVERIFY(steps.size() > 1);
            const auto &first = steps.first();
            const auto &last = steps.last();
            const int size = first.values.size();
            QVERIFY(size >= 5 && size <= 9);
            QCOMPARE(first.treeLeft.size(), size);
            QCOMPARE(first.treeRight.size(), size);
            QList<int> inorder;
            QSet<int> visited;
            const std::function<void(int)> walk = [&](int node) {
                if (node == -1)
                    return;
                QVERIFY(node >= 0 && node < size);
                QVERIFY(!visited.contains(node));
                visited.insert(node);
                walk(first.treeLeft.at(node));
                inorder << first.values.at(node);
                walk(first.treeRight.at(node));
            };
            walk(0);
            QCOMPARE(visited.size(), size);
            for (int i = 1; i < size; ++i)
                QVERIFY(inorder.at(i - 1) < inorder.at(i));
            QCOMPARE(last.output, inorder);
            QCOMPARE(last.treeLeft, first.treeLeft);
            QCOMPARE(last.treeRight, first.treeRight);
            QCOMPARE(last.note, int(Backend::TraversalDone));
            for (const auto &step : steps) {
                if (step.treeCurrent >= 0)
                    QCOMPARE(step.noteA, first.values.at(step.treeCurrent));
                if (step.treePredecessor >= 0)
                    QCOMPARE(step.noteB, first.values.at(step.treePredecessor));
                if (step.note == Backend::FollowThread)
                    QCOMPARE(step.noteB, first.values.at(step.treeRight.at(step.treeCurrent)));
            }

            const auto preorder = treePreorder(first.values, first.treeLeft, first.treeRight);
            if (shape == Shape::Irregular) {
                QRandomGenerator sameSeed(seed);
                const auto repeated = Backend::traceMorris(shape, sameSeed).first();
                QCOMPARE(repeated.values, first.values);
                QCOMPARE(repeated.treeLeft, first.treeLeft);
                QCOMPARE(repeated.treeRight, first.treeRight);
                irregularTrees.insert(preorder);
                irregularSizes.insert(size);
            } else {
                QCOMPARE(preorder, presetPreorders.at(int(shape)));
            }
        };
        for (int shape = int(Shape::Balanced); shape < int(Shape::Irregular); ++shape)
            verify(Shape(shape), 0);
        for (quint32 seed = 0; seed < 100; ++seed)
            verify(Shape::Irregular, seed);
        QVERIFY(irregularTrees.size() > 20);
        QCOMPARE(irregularSizes, (QSet<int>{5, 6, 7, 8, 9}));
    }

    void shufflingMorrisChangesTheShapeAndRestartsPlayback() {
        Backend backend;
        backend.setAlgorithm(Backend::Morris);
        QCOMPARE(backend.values(), (QList<int>{4, 2, 6, 1, 3, 5, 7}));
        for (int i = 0; i < 50; ++i) {
            const auto oldShape = treePreorder(backend.values(), backend.treeLeft(), backend.originalRight());
            backend.next();
            backend.toggle();
            QVERIFY(backend.playing());
            backend.shuffle();
            QVERIFY(!backend.playing());
            QCOMPARE(backend.step(), 0);
            QCOMPARE(backend.note(), int(Backend::Start));
            QCOMPARE(backend.treeRight(), backend.originalRight());
            QVERIFY(backend.output().isEmpty());
            QVERIFY(treePreorder(backend.values(), backend.treeLeft(), backend.originalRight()) != oldShape);
        }
        const auto lastShape = treePreorder(backend.values(), backend.treeLeft(), backend.originalRight());
        backend.setAlgorithm(Backend::Bubble);
        backend.shuffle();
        backend.setAlgorithm(Backend::Morris);
        QCOMPARE(treePreorder(backend.values(), backend.treeLeft(), backend.originalRight()), lastShape);
    }

    void breadthFirstRecordsItsQueue() {
        using Shape = Backend::TreeShape;
        const auto verify = [&](Shape shape, quint32 seed) {
            QRandomGenerator random(seed);
            const auto tree = Backend::traceMorris(shape, random).first();
            QList<QList<int>> levels;
            const std::function<void(int, int)> collect = [&](int node, int depth) {
                if (node < 0)
                    return;
                if (levels.size() == depth)
                    levels.append(QList<int>{});
                levels[depth] << tree.values.at(node);
                collect(tree.treeLeft.at(node), depth + 1);
                collect(tree.treeRight.at(node), depth + 1);
            };
            collect(0, 0);
            QList<int> levelOrder;
            for (const auto &level : levels)
                levelOrder += level;

            QRandomGenerator sameSeed(seed);
            const auto steps = Backend::traceTree(Backend::BreadthFirst, shape, sameSeed);
            QVERIFY(steps.size() > 1);
            QList<int> waiting;
            QList<int> output;
            int current = -1;
            for (const auto &step : steps) {
                QCOMPARE(step.values, tree.values);
                QCOMPARE(step.treeLeft, tree.treeLeft);
                QCOMPARE(step.treeRight, tree.treeRight);
                switch (step.note) {
                case Backend::EnqueueRoot:
                    QVERIFY(waiting.isEmpty() && output.isEmpty());
                    waiting << 0;
                    break;
                case Backend::DequeueNode:
                    QVERIFY(!waiting.isEmpty());
                    current = waiting.takeFirst();
                    break;
                case Backend::VisitNode:
                    QVERIFY(current >= 0);
                    output << tree.values.at(current);
                    break;
                case Backend::EnqueueLeft:
                case Backend::EnqueueRight: {
                    QVERIFY(current >= 0);
                    const int child = (step.note == Backend::EnqueueLeft ? tree.treeLeft : tree.treeRight).at(current);
                    QVERIFY(child >= 0);
                    waiting << child;
                    break;
                }
                case Backend::TreeWalkDone:
                    current = -1;
                    QVERIFY(waiting.isEmpty());
                    break;
                default:
                    QFAIL("Unexpected traversal note");
                }
                QCOMPARE(step.waiting, waiting);
                QCOMPARE(step.treeCurrent, current);
                QCOMPARE(step.output, output);
                QCOMPARE(output, levelOrder.first(output.size()));
                for (int language = 0; language < Backend::LanguageCount; ++language) {
                    const auto listing = Backend::listing(Backend::BreadthFirst, language);
                    QVERIFY(listing.at.contains(step.line));
                    QVERIFY(listing.at.value(step.line) >= 0);
                    QVERIFY(listing.at.value(step.line) < listing.lines.size());
                }
            }
            QCOMPARE(steps.last().note, int(Backend::TreeWalkDone));
            QCOMPARE(steps.last().output, levelOrder);
        };
        for (int shape = 0; shape < int(Shape::Irregular); ++shape)
            verify(Shape(shape), 0);
        for (quint32 seed = 0; seed < 100; ++seed)
            verify(Shape::Irregular, seed);
    }

    void depthFirstRecordsItsStack() {
        using Shape = Backend::TreeShape;
        enum Action { Root, Pop, Visit, Right, Left, Done };
        const Backend::Note notes[] = {
            Backend::PushRoot, Backend::PopNode, Backend::VisitNode,
            Backend::PushRight, Backend::PushLeft, Backend::TreeWalkDone
        };
        const QString lines[][Backend::LanguageCount] = {
            {"stack = [root]", "stack.Push(root)", "stack: TreeNode[] = [root]", "stack = [root]", "vec![root]"},
            {"stack.pop()", "stack.Pop()", "stack.pop()", "stack.pop()", "stack.pop()"},
            {"visit(node.value)", "visit(node.Value)", "visit(node.value)", "visit(node.value)", "visit(node.value)"},
            {"stack.append(node.right)", "stack.Push(node.Right)", "stack.push(node.right)", "stack.push(node.right)", "stack.push(right)"},
            {"stack.append(node.left)", "stack.Push(node.Left)", "stack.push(node.left)", "stack.push(node.left)", "stack.push(left)"},
            {"while stack:", "while (stack.Count > 0)", "while (stack.length > 0)", "while (stack.length > 0)", "while let Some(index) = stack.pop()"}
        };
        const auto verify = [&](Shape shape, quint32 seed) {
            QRandomGenerator random(seed);
            const auto tree = Backend::traceMorris(shape, random).first();
            random.seed(seed);
            const auto steps = Backend::traceTree(Backend::DepthFirst, shape, random);
            QCOMPARE(steps.size(), 3 * tree.values.size() + 1);

            QList<int> output;
            qsizetype index = 0;
            const auto check = [&](Action action, const QList<int> &waiting, int current) {
                const auto &step = steps.at(index++);
                QCOMPARE(step.values, tree.values);
                QCOMPARE(step.treeLeft, tree.treeLeft);
                QCOMPARE(step.treeRight, tree.treeRight);
                QCOMPARE(step.waiting, waiting);
                QCOMPARE(step.treeCurrent, current);
                QCOMPARE(step.output, output);
                QCOMPARE(step.note, int(notes[action]));
                if (action != Done)
                    QCOMPARE(step.noteA, tree.values.at(action == Root ? 0 : current));
                if (action == Right || action == Left)
                    QCOMPARE(step.noteB, tree.values.at(waiting.last()));
                for (int language = 0; language < Backend::LanguageCount; ++language) {
                    const auto listing = Backend::listing(Backend::DepthFirst, language);
                    const int line = listing.at.value(step.line, -1);
                    QVERIFY(line >= 0 && line < listing.lines.size());
                    QVERIFY2(listing.lines.at(line).contains(lines[action][language]),
                             qPrintable(listing.lines.at(line)));
                }
            };

            // Recursion gives the preorder independently. Pending right siblings
            // are inherited from ancestors, in order from the bottom of the stack.
            const std::function<void(int, QList<int>)> walk = [&](int node, QList<int> siblings) {
                check(Pop, siblings, node);
                output << tree.values.at(node);
                check(Visit, siblings, node);
                const int right = tree.treeRight.at(node);
                const int left = tree.treeLeft.at(node);
                if (right >= 0) {
                    siblings << right;
                    check(Right, siblings, node);
                }
                if (left >= 0) {
                    check(Left, siblings + QList<int>{left}, node);
                    walk(left, siblings);
                }
                if (right >= 0) {
                    siblings.removeLast();
                    walk(right, siblings);
                }
            };
            check(Root, {0}, -1);
            walk(0, {});
            check(Done, {}, -1);
            QCOMPARE(index, steps.size());
            QCOMPARE(steps.last().output, treePreorder(tree.values, tree.treeLeft, tree.treeRight));
        };
        for (int shape = 0; shape < int(Shape::Irregular); ++shape)
            verify(Shape(shape), 0);
        for (quint32 seed = 0; seed < 100; ++seed)
            verify(Shape::Irregular, seed);
    }

    void treeDemosShareTheTreeAndShuffleRestartsPlayback() {
        Backend backend;
        backend.setAlgorithm(Backend::Morris);
        const auto shape = [&] { return treePreorder(backend.values(), backend.treeLeft(), backend.originalRight()); };
        for (int algorithm : {Backend::BreadthFirst, Backend::DepthFirst, Backend::Morris}) {
            const auto before = shape();
            const auto values = backend.values();
            backend.next();
            backend.toggle();
            backend.setAlgorithm(algorithm);
            QCOMPARE(shape(), before);
            QCOMPARE(backend.values(), values);
            QCOMPARE(backend.step(), 0);
            QVERIFY(!backend.playing());
            QVERIFY(!backend.practiceAvailable());

            backend.next();
            backend.toggle();
            QVERIFY(backend.playing());
            backend.shuffle();
            QVERIFY(shape() != before);
            QVERIFY(!backend.playing());
            QCOMPARE(backend.step(), 0);
            QVERIFY(backend.output().isEmpty());
        }
    }

    void everyLanguageHasALineForEveryStep() {
        // Whatever line of the Python a step names, each other language shows
        // a line of its own for it, so the highlight never goes missing.
        const QList<int> numbers{5, 2, 9, 1, 7, 3, 8, 6, 4};
        for (int algorithm = 0; algorithm < Backend::AlgorithmCount; ++algorithm) {
            // The search is run twice, to reach both of its endings.
            const QList<TraceStep> steps = algorithm == Backend::BinarySearch
                ? Backend::trace(algorithm, {1, 3, 5, 7, 9}, 9) + Backend::trace(algorithm, {1, 3, 5, 7, 9}, 4)
                : Backend::trace(algorithm, numbers, -1);
            for (int language = 0; language < Backend::LanguageCount; ++language) {
                const Listing listing = Backend::listing(algorithm, language);
                const QString where = QString("algorithm %1, language %2").arg(algorithm).arg(language);
                QVERIFY2(!listing.lines.isEmpty(), qPrintable(where));
                for (const TraceStep &step : steps) {
                    if (step.line < 0)
                        continue;
                    QVERIFY2(listing.at.contains(step.line), qPrintable(where + QString(", line %1").arg(step.line)));
                    const int shown = listing.at.value(step.line);
                    QVERIFY2(shown >= 0 && shown < listing.lines.size(), qPrintable(where));
                }
            }
        }
    }

    void languageChangesTheCodeNotTheRun() {
        Backend backend;
        backend.setData({3, 1, 2});
        backend.next();
        QCOMPARE(backend.language(), int(Backend::Python));
        QCOMPARE(backend.code().at(backend.line()), QString("            if a[j - 1] > a[j]:"));
        backend.setLanguage(Backend::CSharp);
        QCOMPARE(backend.step(), 1);
        QCOMPARE(backend.code().at(backend.line()), QString("            if (a[j - 1] > a[j])"));
        backend.setLanguage(Backend::Rust);
        QCOMPARE(backend.code().at(backend.line()), QString("            if a[j - 1] > a[j] {"));
        backend.setLanguage(Backend::TypeScript);
        QCOMPARE(backend.code().first(), QString("function bubbleSort(a: number[]): void {"));
        QCOMPARE(backend.code().at(backend.line()), QString("      if (a[j - 1] > a[j]) {"));
        // JavaScript is the same code without the types.
        backend.setLanguage(Backend::JavaScript);
        QCOMPARE(backend.code().first(), QString("function bubbleSort(a) {"));
        QCOMPARE(backend.code().at(backend.line()), QString("      if (a[j - 1] > a[j]) {"));

        backend.setAlgorithm(Backend::Quick);
        backend.next();
        QCOMPARE(backend.note(), int(Backend::ChoosePivot));
        QCOMPARE(backend.code().at(backend.line()), QString("  const pivot = a[hi];"));
        backend.setLanguage(Backend::CSharp);
        QCOMPARE(backend.code().at(backend.line()), QString("    var pivot = a[^1];"));

        backend.cycleLanguage(-1);
        const QList<int> order{Backend::Python, Backend::CSharp, Backend::TypeScript, Backend::JavaScript, Backend::Rust};
        const QStringList keys{"python", "csharp", "typescript", "javascript", "rust"};
        for (int i = 0; i < order.size(); ++i) {
            QCOMPARE(backend.language(), order.at(i));
            QCOMPARE(Backend::languageKey(i), keys.at(i));
            backend.cycleLanguage(1);
        }
        QCOMPARE(backend.language(), int(Backend::Python));
        backend.cycleLanguage(-1);
        QCOMPARE(backend.language(), int(Backend::Rust));
    }

    void languageIsRemembered() {
        QTemporaryDir dir;
        const QString settings = dir.filePath("steplore/settings.ini");
        {
            Backend backend(nullptr, settings);
            QCOMPARE(backend.language(), int(Backend::Python));
            backend.setLanguage(Backend::Rust);
        }
        {
            Backend backend(nullptr, settings);
            QCOMPARE(backend.language(), int(Backend::Rust));
            QVERIFY(backend.code().first().startsWith("fn bubble_sort"));
        }
        const QString savedCSharp = dir.filePath("saved-csharp.ini");
        const QString savedPython = dir.filePath("saved-python.ini");
        const QString unknown = dir.filePath("unknown.ini");
        QVERIFY(write(savedCSharp, "[General]\nlanguage=csharp\n"));
        QCOMPARE(Backend(nullptr, savedCSharp).language(), int(Backend::CSharp));
        QVERIFY(write(savedPython, "[General]\nlanguage=python\n"));
        QCOMPARE(Backend(nullptr, savedPython).language(), int(Backend::Python));
        QVERIFY(write(unknown, "[General]\nlanguage=cobol\n"));
        QCOMPARE(Backend(nullptr, unknown).language(), int(Backend::Python));
    }

    void playgroundDefaultsToPythonAndReadsExistingDrafts() {
        QTemporaryDir dir;
        const QString settings = dir.filePath("settings.ini");
        QVERIFY(write(settings, "[playground]\nBubbleSort=csharp draft\npython\\BubbleSort=python draft\n"));
        Playground playground(nullptr, settings);
        QVERIFY(playground.example().startsWith("def bubble_sort("));
        QCOMPARE(playground.source(), QString("python draft"));
        playground.select(Backend::Bubble, Backend::CSharp);
        QCOMPARE(playground.source(), QString("csharp draft"));
        playground.select(Backend::Bubble);
        QCOMPARE(playground.source(), QString("python draft"));
    }

    void binarySearchFindsTheTarget() {
        Backend backend;
        backend.setAlgorithm(Backend::BinarySearch);
        backend.setData({9, 1, 7, 3, 5}, 7);
        // It searches the numbers sorted, and shows the target only then.
        QCOMPARE(backend.values(), (QList<int>{1, 3, 5, 7, 9}));
        QCOMPARE(backend.target(), 7);
        backend.seek(backend.stepCount() - 1);
        QCOMPARE(backend.note(), int(Backend::Found));
        QCOMPARE(backend.noteB(), 3);
        QCOMPARE(backend.marks().at(3), int(Backend::Sorted));
        // It looks at 5, then 9, then 7.
        QCOMPARE(backend.comparisons(), 3);

        backend.setAlgorithm(Backend::Bubble);
        QCOMPARE(backend.target(), -1);
        QCOMPARE(backend.values(), (QList<int>{9, 1, 7, 3, 5}));
    }

    void binarySearchSaysWhenTheTargetIsMissing() {
        const QList<TraceStep> steps = Backend::trace(Backend::BinarySearch, {1, 3, 5, 7, 9}, 4);
        QCOMPARE(steps.last().note, int(Backend::NotFound));
        QCOMPARE(steps.last().noteA, 4);
        QCOMPARE(steps.last().line, 10);
    }

    void shuffleGivesEverySortTheSameNumbers() {
        Backend backend;
        QCOMPARE(backend.size(), 16);
        QCOMPARE(backend.maxValue(), 16);
        const QList<int> numbers = backend.values();
        backend.setAlgorithm(Backend::Quick);
        QCOMPARE(backend.values(), numbers);
        QCOMPARE(backend.step(), 0);
    }

    void steppingStaysInsideTheRun() {
        Backend backend;
        backend.setData({2, 1});
        backend.previous();
        QCOMPARE(backend.step(), 0);
        backend.seek(1000);
        QCOMPARE(backend.step(), backend.stepCount() - 1);
        backend.next();
        QCOMPARE(backend.step(), backend.stepCount() - 1);
    }

    void playingRunsToTheEndAndStops() {
        Backend backend;
        backend.setData({3, 1, 2});
        for (int i = 0; i < 10; ++i)
            backend.faster();
        QCOMPARE(backend.speed(), 5);
        backend.toggle();
        QVERIFY(backend.playing());
        QTRY_VERIFY(backend.finished());
        QVERIFY(!backend.playing());

        // Space on a finished run starts it over; a step by hand pauses it.
        backend.toggle();
        QVERIFY(backend.playing());
        QCOMPARE(backend.step(), 0);
        backend.next();
        QVERIFY(!backend.playing());
        QCOMPARE(backend.step(), 1);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void playgroundRunsTheSixCSharpExercises() {
        if (QStandardPaths::findExecutable("dotnet").isEmpty())
            QSKIP("These integration checks require the .NET SDK.");

        Playground playground;
        for (int algorithm = 0; algorithm < Backend::AlgorithmCount; ++algorithm) {
            if (!Backend::supportsPractice(algorithm))
                continue;
            playground.select(algorithm, Backend::CSharp);
            playground.setSource(playground.example());
            playground.run("4, -3, 2, 9, -3, 0", "-3");
            QTRY_VERIFY_WITH_TIMEOUT(!playground.busy(), 30000);
            QVERIFY2(playground.summary() == "8 / 8 cases passed.",
                     qPrintable(playground.summary() + '\n' + playground.diagnostics()));

            auto *player = playground.player();
            QVERIFY(player->stepCount() > 2);
            player->next();
            QCOMPARE(player->note(), int(algorithm == Backend::BinarySearch ? Backend::ReadValue : Backend::WriteBack));
            if (algorithm != Backend::BinarySearch) {
                QVERIFY(!player->marks().contains(Backend::Sorted));
                player->seek(player->stepCount() - 2);
                QVERIFY(player->marks().contains(Backend::Sorted));
                QVERIFY(player->marks().contains(Backend::Writing));
            }
            player->seek(player->stepCount() - 1);
            QCOMPARE(player->values(), (QList<int>{-3, -3, 0, 2, 4, 9}));
            QCOMPARE(player->note(), int(algorithm == Backend::BinarySearch ? Backend::Found : Backend::Done));
        }

        playground.select(Backend::Bubble, Backend::CSharp);
        playground.setSource("static void BubbleSort(TracedArray a) { a[0] = 7; }");
        playground.run("3 1 2", "");
        QTRY_VERIFY_WITH_TIMEOUT(!playground.busy(), 30000);
        QCOMPARE(playground.summary(), QString("0 / 8 cases passed."));
        QVERIFY(playground.diagnostics().contains("Expected [1,2,3]"));
        playground.player()->next();
        QCOMPARE(playground.player()->values(), (QList<int>{7, 1, 2}));
        QVERIFY(!playground.player()->marks().contains(Backend::Sorted));

        playground.setSource("static void BubbleSort(TracedArray a)\n{\n    unknown = 1;\n}");
        playground.run("3 1 2", "");
        QTRY_VERIFY_WITH_TIMEOUT(!playground.busy(), 30000);
        QCOMPARE(playground.summary(), QString("Compilation failed."));
        QVERIFY(playground.diagnostics().contains("CS0103"));
        QCOMPARE(playground.errorLine(), 3);
        QCOMPARE(playground.player()->stepCount(), 1);

        playground.setSource("static void BubbleSort(TracedArray a)\n{\n    a[0] = 7;\n    a[10] = 8;\n}");
        playground.run("3 1 2", "");
        QTRY_VERIFY_WITH_TIMEOUT(!playground.busy(), 30000);
        QCOMPARE(playground.summary(), QString("Execution failed."));
        QVERIFY(playground.diagnostics().contains("IndexOutOfRangeException"));
        QCOMPARE(playground.errorLine(), 4);
        playground.player()->next();
        QCOMPARE(playground.player()->values(), (QList<int>{7, 1, 2}));
    }

    void playgroundRunsAdditionalLanguages_data() {
        QTest::addColumn<int>("language");
        QTest::addColumn<QStringList>("tools");
        QTest::addColumn<QString>("brokenCode");
        QTest::addColumn<QString>("diagnostic");
        QTest::newRow("Python") << int(Backend::Python) << QStringList{"python3"}
            << QString("def bubble_sort(a):\n    if:\n        pass\n") << QString("SyntaxError");
        QTest::newRow("TypeScript") << int(Backend::TypeScript) << QStringList{"node", "tsc"}
            << QString("function bubbleSort(a: number[]): void {\n  a[0] = 'bad';\n}\n") << QString("TS2322");
        QTest::newRow("JavaScript") << int(Backend::JavaScript) << QStringList{"node"}
            << QString("function bubbleSort(a) {\n  const = 1;\n}\n") << QString("SyntaxError");
        QTest::newRow("Rust") << int(Backend::Rust) << QStringList{"rustc"}
            << QString("fn bubble_sort(a: &mut TracedArray) {\n    a[0] = false;\n}\n") << QString("E0308");
    }

    void playgroundRunsAdditionalLanguages() {
        QFETCH(int, language);
        QFETCH(QStringList, tools);
        QFETCH(QString, brokenCode);
        QFETCH(QString, diagnostic);
        for (const QString &tool : tools) {
            if (QStandardPaths::findExecutable(tool).isEmpty())
                QSKIP(qPrintable("These integration checks require " + tool + '.'));
        }

        Playground playground;
        for (int algorithm = 0; algorithm < Backend::AlgorithmCount; ++algorithm) {
            if (!Backend::supportsPractice(algorithm))
                continue;
            playground.select(algorithm, language);
            playground.setSource(playground.example());
            playground.run("4, -3, 2, 9, -3, 0", "-3");
            QTRY_VERIFY_WITH_TIMEOUT(!playground.busy(), 30000);
            QVERIFY2(playground.summary() == "8 / 8 cases passed.",
                     qPrintable(playground.summary() + '\n' + playground.diagnostics()));
            Backend *player = playground.player();
            QVERIFY(player->stepCount() > 2);
            player->next();
            QCOMPARE(player->note(), int(algorithm == Backend::BinarySearch ? Backend::ReadValue : Backend::WriteBack));
            player->seek(player->stepCount() - 1);
            QCOMPARE(player->values(), (QList<int>{-3, -3, 0, 2, 4, 9}));
            QCOMPARE(player->note(), int(algorithm == Backend::BinarySearch ? Backend::Found : Backend::Done));
        }

        playground.select(Backend::Bubble, language);
        playground.setSource(brokenCode);
        playground.run("3, 1, 2", "");
        QTRY_VERIFY_WITH_TIMEOUT(!playground.busy(), 30000);
        QCOMPARE(playground.summary(), QString("Compilation failed."));
        QVERIFY2(playground.diagnostics().contains(diagnostic), qPrintable(playground.diagnostics()));
        QCOMPARE(playground.errorLine(), 2);
    }

    void codePanelGeometry_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<int>("fontSize");
        QTest::newRow("minimum") << QSize(920, 560) << 14;
        QTest::newRow("default") << QSize(1100, 720) << 16;
        QTest::newRow("large") << QSize(1886, 951) << 18;
    }

    void codePanelGeometry() {
        QFETCH(QSize, size);
        QFETCH(int, fontSize);
        QTemporaryDir dir;
        Theme theme(dir.path());
        Backend backend(nullptr, {}, Backend::NoAlgorithm);
        Playground playground(nullptr, dir.filePath("practice.ini"));
        CodeEdit codeEdit;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("playground", &playground);
        engine.rootContext()->setContextProperty("codeEdit", &codeEdit);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(size);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        const auto item = [&](const QString &name) { return shown(window->contentItem(), name); };
        const auto rect = [](QQuickItem *item) {
            return QRectF(item->mapToScene(QPointF()), item->size());
        };
        const auto frame = [&] {
            QSignalSpy painted(window, &QQuickWindow::afterRendering);
            window->update();
            return painted.wait();
        };
        const auto algorithms = window->property("algorithms").value<QJSValue>().toVariant().toList();
        QRectF expected;
        for (int algorithm = 0; algorithm < Backend::AlgorithmCount; ++algorithm) {
            window->setProperty("selectedCategory", algorithms.at(algorithm).toMap().value("category"));
            backend.setAlgorithm(algorithm);
            for (int language = 0; language < Backend::LanguageCount; ++language) {
                const int middle = backend.stepCount() / 2;
                backend.seek(middle);
                backend.setLanguage(language);
                for (int step : {middle, 0, backend.stepCount() - 1}) {
                    backend.seek(step);
                    QVERIFY(frame());
                    auto *panel = item("codePanel");
                    QVERIFY(panel);
                    const QRectF bounds = rect(panel);
                    QCOMPARE(bounds.width(), (size.width() - 40 - 20) / 2.0);
                    if (expected.isNull())
                        expected = bounds;
                    QCOMPARE(bounds, expected);
                    for (int i = 0; i < backend.code().size(); ++i) {
                        auto *label = item(QString("code%1").arg(i));
                        QVERIFY(label);
                        QCOMPARE(label->property("font").value<QFont>().pixelSize(), fontSize);
                        QVERIFY(rect(label).right() <= bounds.right());
                        QVERIFY(label->property("contentWidth").toReal() <= label->width() + 1);
                    }
                    if (backend.line() >= 0) {
                        auto *line = item(QString("line%1").arg(backend.line()));
                        QVERIFY(line);
                        auto *viewport = item("codeViewport");
                        QVERIFY(viewport);
                        QTRY_VERIFY(rect(viewport).contains(rect(line)));
                    }
                }
                if (backend.practiceAvailable()) {
                    QVERIFY(QMetaObject::invokeMethod(window, "setPracticeMode", Q_ARG(QVariant, true)));
                    QVERIFY(frame());
                    auto *editor = item("practiceEditor");
                    QVERIFY(editor);
                    QCOMPARE(rect(editor->parentItem()->parentItem()).left(), expected.left());
                    QCOMPARE(editor->parentItem()->parentItem()->width(), expected.width());
                    QCOMPARE(editor->property("font").value<QFont>().pixelSize(), fontSize);
                    QVERIFY(QMetaObject::invokeMethod(window, "toggleExample"));
                    QVERIFY(frame());
                    auto *example = item("practiceExample");
                    QVERIFY(example);
                    QCOMPARE(rect(example->parentItem()->parentItem()).left(), expected.left());
                    QCOMPARE(example->parentItem()->parentItem()->width(), expected.width());
                    QCOMPARE(example->property("font").value<QFont>().pixelSize(), fontSize);
                    QVERIFY(QMetaObject::invokeMethod(window, "setPracticeMode", Q_ARG(QVariant, false)));
                }
            }
        }

        window->resize(size + QSize(1, 0));
        QVERIFY(frame());
        QCOMPARE(item("codePanel")->width(), expected.width() + 0.5);
        QCOMPARE(rect(item("codePanel")).left(), expected.left() + 0.5);

        if (fontSize == 14) {
            backend.setAlgorithm(Backend::Morris);
            backend.setLanguage(Backend::CSharp);
            auto *viewport = item("codeViewport");
            QVERIFY(viewport);
            QVERIFY(frame());
            QCOMPARE(viewport->property("contentY").toReal(), 0);
            const QPointF position = viewport->mapToScene(QPointF(50, 50));
            QWheelEvent wheel(position, window->mapToGlobal(position.toPoint()), {}, {0, -120},
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &wheel);
            QTRY_VERIFY(viewport->property("contentY").toReal() > 0);
            backend.setAlgorithm(Backend::DepthFirst);
            QCOMPARE(viewport->property("contentY").toReal(), 0);
        }
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(nullptr, {}, Backend::NoAlgorithm);
        Playground playground(nullptr, dir.filePath("practice.ini"));
        CodeEdit codeEdit;

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("playground", &playground);
        engine.rootContext()->setContextProperty("codeEdit", &codeEdit);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        QTest::failOnWarning(QRegularExpression(".*Ambiguous shortcut.*"));

        const auto categories = window->property("categories").value<QJSValue>().toVariant().toMap();
        const auto algorithms = window->property("algorithms").value<QJSValue>().toVariant().toList();
        QCOMPARE(algorithms.size(), Backend::AlgorithmCount);
        for (const auto &algorithm : algorithms) {
            const auto category = algorithm.toMap().value("category").toString();
            QVERIFY(!category.isEmpty());
            QVERIFY(categories.contains(category));
            QVERIFY(!algorithm.toMap().value("description").toString().trimmed().isEmpty());
        }
        const auto item = [&](const QString &name) { return shown(window->contentItem(), name); };
        const auto focused = [&](const QString &name) {
            auto *target = item(name);
            return target && target->hasActiveFocus();
        };
        const auto click = [&](const QString &name) {
            // Navigation swaps the visible layouts before Qt polishes their geometry.
            QSignalSpy frame(window, &QQuickWindow::afterAnimating);
            window->update();
            QVERIFY(frame.wait());
            auto *target = item(name);
            QVERIFY(target && target->isVisible());
            QTest::mouseClick(window, Qt::LeftButton, {},
                              target->mapToScene(QPointF(target->width() / 2, target->height() / 2)).toPoint());
        };
        const auto key = [&](Qt::Key k, Qt::KeyboardModifiers mods = Qt::NoModifier) {
            QTest::keyClick(window, k, mods);
        };
        const auto verifyCategory = [&](const QString &category, const QString &row) {
            QCOMPARE(window->property("selectedCategory").toString(), category);
            QCOMPARE(backend.algorithm(), int(Backend::NoAlgorithm));
            QCOMPARE(backend.stepCount(), 0);
            QVERIFY(!backend.playing());
            QVERIFY(!item("note")->isVisible());
            QVERIFY(focused(row));
        };
        const auto verifyCategoryShortcutsRemoved = [&] {
            const auto category = window->property("selectedCategory").toString();
            const int algorithm = backend.algorithm();
            const int language = backend.language();
            const auto *focus = window->activeFocusItem();
            const auto verifyNavigation = [&] {
                QCOMPARE(window->property("selectedCategory").toString(), category);
                QCOMPARE(backend.algorithm(), algorithm);
                QCOMPARE(window->activeFocusItem(), focus);
                QVERIFY(window->property("keyPrefix").toString().isEmpty());
            };

            key(Qt::Key_BracketRight);
            verifyNavigation();
            key(Qt::Key_BracketLeft);
            verifyNavigation();
            QCOMPARE(backend.language(), language);
            key(Qt::Key_G);
            key(Qt::Key_T);
            verifyNavigation();
            QCOMPARE(backend.language(), algorithm == Backend::NoAlgorithm
                                             ? language : (language + 1) % Backend::LanguageCount);
            key(Qt::Key_G);
            key(Qt::Key_T, Qt::ShiftModifier);
            verifyNavigation();
            QCOMPARE(backend.language(), language);
        };

        verifyCategory({}, "category-sorting");
        QCOMPARE(item("category-sorting")->property("text").toString(), QString("Sorting"));
        QCOMPARE(item("category-sorting")->property("detail").toString(), QString("Bars  ·  5 algorithms"));
        QVERIFY(item("category-sorting")->property("names").toString().contains("Quick sort"));
        QCOMPARE(item("category-search")->property("detail").toString(), QString("Array and pointers  ·  1 algorithm"));
        key(Qt::Key_Space);
        key(Qt::Key_F2);
        verifyCategory({}, "category-sorting");

        key(Qt::Key_J);
        QVERIFY(focused("category-search"));
        key(Qt::Key_Right);
        QVERIFY(focused("category-traversal"));
        key(Qt::Key_G);
        key(Qt::Key_G);
        QVERIFY(focused("category-sorting"));
        const auto layoutDirection = QGuiApplication::layoutDirection();
        QGuiApplication::setLayoutDirection(Qt::RightToLeft);
        key(Qt::Key_Left);
        const bool movedLeft = focused("category-search");
        key(Qt::Key_Right);
        QGuiApplication::setLayoutDirection(layoutDirection);
        QVERIFY(movedLeft);
        QVERIFY(focused("category-sorting"));
        key(Qt::Key_G, Qt::ShiftModifier);
        QVERIFY(focused("category-traversal"));
        verifyCategoryShortcutsRemoved();
        key(Qt::Key_K);
        QVERIFY(focused("category-search"));
        key(Qt::Key_K);
        verifyCategory({}, "category-sorting");

        key(Qt::Key_2);
        verifyCategory("search", "tab5");
        QVERIFY(!item("tab0"));
        QVERIFY(item("tab5")->property("detail").toString().contains("O(log n)"));
        key(Qt::Key_2);
        verifyCategory("search", "tab5");
        verifyCategoryShortcutsRemoved();
        key(Qt::Key_1);
        QCOMPARE(backend.algorithm(), int(Backend::BinarySearch));
        QCOMPARE(item("breadcrumb")->property("text").toString(), QString("Binary search › Binary search"));
        key(Qt::Key_Escape);
        verifyCategory("search", "tab5");
        key(Qt::Key_Escape);
        verifyCategory({}, "category-search");

        key(Qt::Key_K);
        key(Qt::Key_L);
        verifyCategory("sorting", "tab0");
        key(Qt::Key_Return);
        QCOMPARE(backend.algorithm(), int(Backend::Bubble));
        backend.setData({2, 3, 1}, 2);
        QVERIFY(shown(window->contentItem(), "note"));
        auto *note = shown(window->contentItem(), "note");
        QCOMPARE(note->property("text").toString(), QString("Press Space to play, or → for one step."));

        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(note->property("text").toString(), QString("Compare 3 and 1."));
        QCOMPARE(shown(window->contentItem(), "stepLabel")->property("text").toString(),
                 QString("Step 2 of %1").arg(backend.stepCount()));
        QCOMPARE(backend.line(), 3);
        QVERIFY(shown(window->contentItem(), "line3")->property("current").toBool());
        QTest::keyClick(window, Qt::Key_L);
        QCOMPARE(note->property("text").toString(), QString("Swap 3 and 1."));
        QCOMPARE(shown(window->contentItem(), "writes")->property("text").toString(), QString("Writes: 2"));
        QTest::keyClick(window, Qt::Key_Left);
        QTest::keyClick(window, Qt::Key_H);
        QCOMPARE(backend.step(), 0);

        // Space plays and pauses, and the button says which it would do.
        auto *play = shown(window->contentItem(), "play");
        QCOMPARE(play->property("text").toString(), QString("Play (Space)"));
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(backend.playing());
        QCOMPARE(play->property("text").toString(), QString("Pause (Space)"));
        QCOMPARE(shown(window->contentItem(), "shuffle")->property("text").toString(), QString("Shuffle (R)"));
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!backend.playing());

        QTest::keyClick(window, Qt::Key_End);
        QVERIFY(backend.finished());
        QCOMPARE(note->property("text").toString(), QString("Sorted."));
        QTest::keyClick(window, Qt::Key_Home);
        QCOMPARE(backend.step(), 0);

        QTest::keyClick(window, Qt::Key_D, Qt::ControlModifier);
        QCOMPARE(backend.step(), 5);
        QTest::keyClick(window, Qt::Key_U, Qt::ControlModifier);
        QCOMPARE(backend.step(), 0);
        QTest::keyClick(window, Qt::Key_U, Qt::ControlModifier);
        QCOMPARE(backend.step(), 0);
        QTest::keyClick(window, Qt::Key_G, Qt::ShiftModifier);
        QVERIFY(backend.finished());
        QTest::keyClick(window, Qt::Key_G);
        QVERIFY(backend.finished());
        QTest::keyClick(window, Qt::Key_G);
        QCOMPARE(backend.step(), 0);
        QTest::keyClick(window, Qt::Key_Dollar, Qt::ShiftModifier);
        QVERIFY(backend.finished());
        QTest::keyClick(window, Qt::Key_0);
        QCOMPARE(backend.step(), 0);

        QTest::keyClick(window, '+');
        QCOMPARE(backend.speed(), 4);
        QTest::keyClick(window, '-');
        QCOMPARE(backend.speed(), 3);

        // T walks through the languages, and a click picks one.
        QCOMPARE(shown(window->contentItem(), "code0")->property("text").toString(),
                 QString("def bubble_sort(a: list[int]) -> None:"));
        QTest::keyClick(window, Qt::Key_T);
        QCOMPARE(backend.language(), int(Backend::CSharp));
        QCOMPARE(shown(window->contentItem(), "code0")->property("text").toString(),
                 QString("static void BubbleSort(Span<int> a)"));
        QTest::keyClick(window, Qt::Key_T, Qt::ShiftModifier);
        QCOMPARE(backend.language(), int(Backend::Python));
        QTest::keyClick(window, Qt::Key_G);
        QTest::keyClick(window, Qt::Key_L);
        QTest::keyClick(window, Qt::Key_T);
        QCOMPARE(backend.language(), int(Backend::CSharp));
        QCOMPARE(backend.algorithm(), int(Backend::Bubble));
        QTest::keyClick(window, Qt::Key_G);
        QTRY_VERIFY_WITH_TIMEOUT(window->property("keyPrefix").toString().isEmpty(), 1500);
        QTest::keyClick(window, Qt::Key_T, Qt::ShiftModifier);
        QCOMPARE(backend.language(), int(Backend::Python));
        QCOMPARE(backend.algorithm(), int(Backend::Bubble));

        key(Qt::Key_J);
        QCOMPARE(backend.algorithm(), int(Backend::Selection));
        key(Qt::Key_Space);
        QVERIFY(backend.playing());
        verifyCategoryShortcutsRemoved();
        QVERIFY(backend.playing());
        key(Qt::Key_Escape);
        verifyCategory("sorting", "tab1");
        key(Qt::Key_Escape);
        verifyCategory({}, "category-sorting");
        key(Qt::Key_2);
        verifyCategory("search", "tab5");
        key(Qt::Key_Escape);
        key(Qt::Key_3);
        verifyCategory("traversal", "tab6");
        key(Qt::Key_Escape);
        key(Qt::Key_1);
        verifyCategory("sorting", "tab1");
        QCOMPARE(backend.language(), int(Backend::Python));
        key(Qt::Key_G, Qt::ShiftModifier);
        QVERIFY(focused("tab4"));
        key(Qt::Key_G);
        key(Qt::Key_G);
        QVERIFY(focused("tab0"));
        key(Qt::Key_G, Qt::ShiftModifier);
        key(Qt::Key_Up);
        QVERIFY(focused("tab3"));
        key(Qt::Key_H);
        verifyCategory({}, "category-sorting");
        key(Qt::Key_Return);
        verifyCategory("sorting", "tab1");
        key(Qt::Key_Up);
        key(Qt::Key_Down);
        key(Qt::Key_L);
        QCOMPARE(backend.algorithm(), int(Backend::Selection));
        key(Qt::Key_K);
        QCOMPARE(backend.algorithm(), int(Backend::Bubble));

        auto *rust = shown(window->contentItem(), "language4");
        QVERIFY(rust);
        QCOMPARE(rust->property("text").toString(), QString("Rust"));
        QTest::mouseClick(window, Qt::LeftButton, {}, rust->mapToScene(QPointF(rust->width() / 2, rust->height() / 2)).toPoint());
        QTRY_COMPARE(backend.language(), int(Backend::Rust));
        QVERIFY(rust->property("active").toBool());

        // Numbers address the current category, and the search shows its target.
        auto *target = item("targetLine");
        QVERIFY(!target->isVisible());
        key(Qt::Key_6);
        QCOMPARE(backend.algorithm(), int(Backend::Bubble));
        key(Qt::Key_Escape);
        key(Qt::Key_Escape);
        key(Qt::Key_2);
        verifyCategory("search", "tab5");
        key(Qt::Key_1);
        QCOMPARE(backend.algorithm(), int(Backend::BinarySearch));
        QVERIFY(target->isVisible());
        QCOMPARE(note->property("text").toString(),
                 QString("Find 2 in the sorted list. Press Space to play, or → for one step."));
        QCOMPARE(item("complexity0")->property("text").toString(), QString("O(1)"));
        QCOMPARE(item("complexity2")->property("text").toString(), QString("O(log n)"));
        key(Qt::Key_Escape);
        key(Qt::Key_Escape);
        key(Qt::Key_1);
        verifyCategory("sorting", "tab0");
        key(Qt::Key_5);
        QCOMPARE(backend.algorithm(), int(Backend::Quick));
        QCOMPARE(item("complexity1")->property("text").toString(), QString("O(n log n)"));
        QCOMPARE(item("complexity2")->property("text").toString(), QString("O(n²)"));
        QCOMPARE(item("complexity3")->property("text").toString(), QString("O(log n)"));
        key(Qt::Key_2);
        QCOMPARE(backend.algorithm(), int(Backend::Selection));
        key(Qt::Key_5);
        QCOMPARE(backend.algorithm(), int(Backend::Quick));

        // The breadcrumb's back button returns to the category, where rows are clickable.
        QTRY_VERIFY(item("demoBack")->width() > 0);
        click("demoBack");
        verifyCategory("sorting", "tab4");
        QTRY_VERIFY(item("tab1")->width() > 0 && item("tab1")->y() > item("tab0")->y());
        click("tab1");
        QTRY_COMPARE(backend.algorithm(), int(Backend::Selection));
        key(Qt::Key_R);
        QCOMPARE(backend.size(), 16);
        QVERIFY(item("bar15"));

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        // The buttons beside the speed change it, and stop at its two ends.
        QVERIFY(shown(window->contentItem(), "faster") && shown(window->contentItem(), "slower"));
        QCOMPARE(backend.speed(), 3);
        click("faster");
        QTRY_COMPARE(backend.speed(), 4);
        QCOMPARE(shown(window->contentItem(), "speed")->property("text").toString(), QString("Speed: 4"));
        click("faster");
        click("faster");
        QTRY_COMPARE(backend.speed(), 5);
        for (int i = 0; i < 6; ++i)
            click("slower");
        QTRY_COMPARE(backend.speed(), 1);

        // The ? in the corner opens the same list for the mouse.
        auto *helpButton = shown(window->contentItem(), "helpButton");
        QVERIFY(helpButton);
        QTest::mouseClick(window, Qt::LeftButton, {},
                          helpButton->mapToScene(QPointF(helpButton->width() / 2, helpButton->height() / 2)).toPoint());
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        auto *exampleTab = shown(window->contentItem(), "exampleTab");
        auto *practiceTab = shown(window->contentItem(), "practiceTab");
        QCOMPARE(exampleTab->property("text").toString(), QString("View examples"));
        QCOMPARE(practiceTab->property("text").toString(), QString("Write code"));
        QVERIFY(exampleTab->property("active").toBool());
        click("language1");
        click("practiceTab");
        QTRY_VERIFY(shown(window->contentItem(), "practiceEditor"));
        QVERIFY(practiceTab->property("active").toBool());
        QVERIFY(!exampleTab->property("active").toBool());
        auto *editor = shown(window->contentItem(), "practiceEditor");
        QVERIFY(editor->property("text").toString().startsWith("static void SelectionSort(TracedArray a)"));
        auto *input = shown(window->contentItem(), "practiceInput");
        auto *bars = shown(window->contentItem(), "bars");
        QVERIFY(bars->hasActiveFocus());
        QCOMPARE(playground.player()->speed(), backend.speed());
        QTest::keyClick(window, Qt::Key_A);
        QVERIFY(editor->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::keyClick(window, Qt::Key_I);
        QVERIFY(editor->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_W);
        QVERIFY(editor->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QVERIFY(input->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_H);
        QVERIFY(input->hasActiveFocus());
        QCOMPARE(input->property("text").toString(), QString("h"));
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QVERIFY(input->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_P);
        QVERIFY(input->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);

        QTest::keyClick(window, Qt::Key_F6);
        QVERIFY(editor->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F6);
        QVERIFY(input->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_5);
        QCOMPARE(input->property("text").toString(), QString("5"));
        QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
        QVERIFY(editor->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_End);
        const int cursor = editor->property("cursorPosition").toInt();
        QTest::keyClick(window, Qt::Key_Left);
        QCOMPARE(editor->property("cursorPosition").toInt(), cursor - 1);
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(editor->property("cursorPosition").toInt(), cursor);
        QTest::keyClick(window, Qt::Key_Space);
        QTest::keyClick(window, Qt::Key_R);
        QVERIFY(playground.source().contains(" r"));
        QCOMPARE(input->property("text").toString(), QString("5"));

        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(bars->hasActiveFocus());
        const QString csharpDraft = playground.source();
        auto *arrayHint = shown(window->contentItem(), "practiceArrayHint");
        QVERIFY(arrayHint && arrayHint->isVisible());
        QVERIFY(arrayHint->property("text").toString().contains("CopyFrom"));
        const QStringList labels{"Python", "C#", "TypeScript", "JavaScript", "Rust"};
        for (int language = 0; language < labels.size(); ++language)
            QCOMPARE(shown(window->contentItem(), QString("language%1").arg(language))->property("text").toString(), labels.at(language));
        QTest::keyClick(window, Qt::Key_T, Qt::ShiftModifier);
        QCOMPARE(backend.language(), int(Backend::Python));
        QVERIFY(editor->property("text").toString().startsWith("def selection_sort("));
        QVERIFY(!arrayHint->isVisible());
        click("language2");
        QCOMPARE(backend.language(), int(Backend::TypeScript));
        QVERIFY(editor->property("text").toString().startsWith("function selectionSort(a: number[])"));
        click("language1");
        QCOMPARE(editor->property("text").toString(), csharpDraft);
        QCOMPARE(input->property("text").toString(), QString("5"));
        Backend *practicePlayer = playground.player();
        practicePlayer->setRecording(Backend::trace(Backend::Selection, {3, 2, 1}, -1), -1);
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(practicePlayer->step(), 1);
        QTest::keyClick(window, Qt::Key_Left);
        QCOMPARE(practicePlayer->step(), 0);
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(practicePlayer->playing());
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!practicePlayer->playing());
        QTest::keyClick(window, Qt::Key_End);
        QVERIFY(practicePlayer->finished());
        QTest::keyClick(window, Qt::Key_Space);
        QCOMPARE(practicePlayer->step(), 0);
        QVERIFY(practicePlayer->playing());

        const QString draft = playground.source();
        QTest::keyClick(window, Qt::Key_R);
        QCOMPARE(practicePlayer->size(), 16);
        QCOMPARE(practicePlayer->stepCount(), 1);
        QCOMPARE(playground.source(), draft);
        QCOMPARE(input->property("text").toString(), playground.input());

        key(Qt::Key_Escape);
        verifyCategory("sorting", "tab1");
        key(Qt::Key_Escape);
        key(Qt::Key_2);
        verifyCategory("search", "tab5");
        key(Qt::Key_1);
        key(Qt::Key_F2);
        QTRY_VERIFY(editor->property("text").toString().startsWith("static int BinarySearch(TracedArray a, int target)"));
        QTest::keyClick(window, Qt::Key_F3);
        auto *example = shown(window->contentItem(), "practiceExample");
        QVERIFY(example && example->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F3);
        QVERIFY(editor->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F6);
        QVERIFY(input->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F6);
        auto *targetInput = shown(window->contentItem(), "practiceTarget");
        QVERIFY(targetInput && targetInput->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
        QVERIFY(input->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_X);
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        QVERIFY(bars->hasActiveFocus());
        QCOMPARE(playground.summary(), QString("Enter up to 32 integers separated by commas or spaces."));
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_F2);
        QTRY_VERIFY(shown(window->contentItem(), "code0"));
        QVERIFY(exampleTab->property("active").toBool());
        QVERIFY(!practiceTab->property("active").toBool());

        QTest::keyClick(window, Qt::Key_F2);
        QTest::keyClick(window, Qt::Key_F6);
        QVERIFY(editor->hasActiveFocus());
        playground.setSource("a\nb");
        QVERIFY(QMetaObject::invokeMethod(editor, "select", Q_ARG(int, 3), Q_ARG(int, 0)));
        QTest::keyClick(window, Qt::Key_Tab);
        const QString indent = backend.language() == Backend::TypeScript || backend.language() == Backend::JavaScript
            ? "  " : "    ";
        QCOMPARE(playground.source(), indent + "a\n" + indent + "b");
        QCOMPARE(editor->property("selectedText").toString(), playground.source());
        QCOMPARE(editor->property("cursorPosition").toInt(), 0);
        QVERIFY(editor->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
        QCOMPARE(playground.source(), QString("a\nb"));
        QCOMPARE(editor->property("selectedText").toString(), playground.source());
        QVERIFY(editor->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(playground.source(), indent + "a\n" + indent + "b");
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(playground.source(), QString("a\nb"));

        playground.setSource("a");
        editor->setProperty("cursorPosition", 1);
        QTest::keyClick(window, 'x');
        QTest::keyClick(window, '{');
        QCOMPARE(playground.source(), QString("ax{}"));
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(playground.source(), "ax{\n" + indent + "\n}");
        QCOMPARE(editor->property("cursorPosition").toInt(), 4 + indent.size());
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(playground.source(), QString("ax{}"));
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(playground.source(), QString("ax"));
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(playground.source(), QString("a"));

        const QString longLine(300, 'x');
        playground.setSource(longLine);
        auto *practiceFlickable = editor->parentItem()->parentItem();
        QTRY_VERIFY(practiceFlickable->property("contentWidth").toReal() > practiceFlickable->width());
        QCOMPARE(editor->property("lineCount").toInt(), 1);
        QTest::keyClick(window, Qt::Key_End);
        QTRY_VERIFY(practiceFlickable->property("contentX").toReal() > 0);
        QTest::keyClick(window, Qt::Key_F3);
        QVERIFY(example->hasActiveFocus());
        example->setProperty("text", longLine);
        auto *exampleFlickable = example->parentItem()->parentItem();
        QTRY_VERIFY(exampleFlickable->property("contentWidth").toReal() > exampleFlickable->width());
        QCOMPARE(example->property("lineCount").toInt(), 1);
        // A pending layout resize can stop the wheel flick before its first tick.
        QSignalSpy rendered(window, &QQuickWindow::afterRendering);
        window->update();
        QVERIFY(rendered.wait());
        const QPointF wheelPosition = exampleFlickable->mapToScene(QPointF(50, 50));
        QWheelEvent wheel(wheelPosition, window->mapToGlobal(wheelPosition.toPoint()), {}, {-120, 0},
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &wheel);
        QTRY_VERIFY(exampleFlickable->property("contentX").toReal() > 0);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(example->property("text").toString(), longLine);
        QCOMPARE(playground.source(), longLine);

        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(bars->hasActiveFocus());
        key(Qt::Key_Escape);
        verifyCategory("search", "tab5");
        key(Qt::Key_Escape);
        verifyCategory({}, "category-search");
        QTRY_VERIFY(item("category-traversal")->width() > 0);
        click("category-traversal");
        verifyCategory("traversal", "tab6");
        QVERIFY(!item("tab1"));
        QTRY_VERIFY(item("categoryBack")->width() > 0);
        click("categoryBack");
        verifyCategory({}, "category-traversal");
        key(Qt::Key_Enter);
        verifyCategory("traversal", "tab6");
        QTRY_VERIFY(item("tab6")->width() > 0 && item("tab6")->y() > 0);
        click("tab6");
        QCOMPARE(backend.algorithm(), int(Backend::Morris));
        QCOMPARE(window->property("selectedCategory").toString(), QString("traversal"));
        QVERIFY(!practiceTab->isEnabled());
        QVERIFY(!shown(window->contentItem(), "bar0"));
        auto *tree = shown(window->contentItem(), "traversalTree");
        QVERIFY(tree && tree->isVisible());
        auto *thread = shown(tree, "thread4");
        QVERIFY(thread && !thread->isVisible());
        QCOMPARE(backend.step(), 0);
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(backend.step(), 1);
        QCOMPARE(backend.treePredecessor(), 1);
        QVERIFY(shown(tree, "treeNode0")->property("current").toBool());
        QVERIFY(shown(tree, "treeNode1")->property("predecessor").toBool());
        QTest::keyClick(window, Qt::Key_Right);
        QTest::keyClick(window, Qt::Key_Right);
        QVERIFY(thread->isVisible());
        QVERIFY(note->property("text").toString().contains("Make a thread from 3 back to 4"));
        while (!backend.finished() && backend.note() != Backend::RemoveThread)
            backend.next();
        auto *firstRemoved = shown(tree, "thread" + QString::number(backend.treePredecessor()));
        QVERIFY(firstRemoved && !firstRemoved->isVisible());
        QVERIFY(note->property("text").toString().contains("Remove it."));
        QTest::keyClick(window, Qt::Key_End);
        QVERIFY(!thread->isVisible());
        QCOMPARE(shown(tree, "inorderOutput")->property("text").toString(),
                 QString("Inorder output: 1 → 2 → 3 → 4 → 5 → 6 → 7"));
        key(Qt::Key_Escape);
        key(Qt::Key_Escape);
        key(Qt::Key_1);
        verifyCategory("sorting", "tab1");
        key(Qt::Key_1);
        QCOMPARE(backend.algorithm(), int(Backend::Bubble));
        key(Qt::Key_Escape);
        key(Qt::Key_Escape);
        key(Qt::Key_3);
        verifyCategory("traversal", "tab6");
        key(Qt::Key_1);
        QCOMPARE(backend.algorithm(), int(Backend::Morris));
        tree = shown(window->contentItem(), "traversalTree");
        QVERIFY(tree && tree->isVisible());

        const auto treeLinks = [&] { return qMakePair(backend.treeLeft(), backend.originalRight()); };
        const auto initialLinks = treeLinks();
        QTest::keyClick(window, Qt::Key_R);
        QVERIFY(treeLinks() != initialLinks);
        QCOMPARE(backend.step(), 0);
        const auto shuffledLinks = treeLinks();
        QVERIFY(shown(window->contentItem(), "shuffle")->isVisible());
        click("shuffle");
        QVERIFY(treeLinks() != shuffledLinks);
        QCOMPARE(backend.step(), 0);

        // Every preset and a seeded irregular tree fit at the minimum window size.
        const QSizeF originalTreeSize = tree->size();
        window->resize(window->minimumWidth(), window->minimumHeight());
        QTRY_VERIFY(tree->width() < originalTreeSize.width() && tree->height() < originalTreeSize.height());
        QRandomGenerator random(42);
        for (int shape = 0; shape < int(Backend::TreeShape::Count); ++shape) {
            const auto steps = Backend::traceMorris(Backend::TreeShape(shape), random);
            backend.setRecording(steps, -1);
            QList<QRectF> bounds;
            QList<QQuickItem *> nodes;
            QList<QQuickItem *> threads;
            for (int i = 0; i < backend.size(); ++i) {
                auto *node = shown(tree, "treeNode" + QString::number(i));
                auto *link = shown(tree, "thread" + QString::number(i));
                QVERIFY(node && link);
                QTRY_VERIFY(node->width() > 0);
                const QRectF box(node->position(), node->size());
                QVERIFY(QRectF(QPointF(), node->parentItem()->size()).contains(box));
                for (const QRectF &other : bounds)
                    QVERIFY(!other.intersects(box));
                bounds << box;
                nodes << node;
                threads << link;
            }
            for (int step = 0; step < steps.size(); ++step) {
                backend.seek(step);
                for (int i = 0; i < nodes.size(); ++i) {
                    QCOMPARE(QRectF(nodes.at(i)->position(), nodes.at(i)->size()), bounds.at(i));
                    const int destination = steps.at(step).treeRight.at(i);
                    const bool threaded = destination >= 0 && destination != steps.first().treeRight.at(i);
                    QCOMPARE(threads.at(i)->isVisible(), threaded);
                }
                if (backend.line() >= 0) {
                    auto *line = shown(window->contentItem(), "line" + QString::number(backend.line()));
                    QVERIFY(line && line->property("current").toBool());
                }
            }
        }

        QVERIFY(!shown(tree, "traversalQueue")->isVisible());
        QVERIFY(!shown(tree, "traversalStack")->isVisible());
        const auto verifyPanel = [&](QQuickItem *panel, const QList<TraceStep> &steps, int capacity, bool vertical) {
            backend.setRecording(steps, -1);
            auto *root = shown(tree, "treeNode0");
            QTRY_VERIFY(root && root->width() > 0);
            QSignalSpy frame(window, &QQuickWindow::afterAnimating);
            window->update();
            QVERIFY(frame.wait());
            const QPointF rootPosition = root->mapToItem(tree, QPointF());
            const auto widest = std::find_if(steps.begin(), steps.end(), [=](const TraceStep &step) {
                return step.waiting.size() == capacity;
            });
            QVERIFY(widest != steps.end());
            backend.seek(widest - steps.begin());
            window->update();
            QVERIFY(frame.wait());
            const QRectF panelBounds(QPointF(), panel->size());
            QPointF previous(-1, -1);
            for (int i = 0; i < capacity; ++i) {
                const int node = widest->waiting.at(vertical ? capacity - 1 - i : i);
                const QString name = "waitingNode" + QString::number(node);
                QTRY_VERIFY(shown(panel, name));
                auto *chip = shown(panel, name);
                const auto position = chip->mapToItem(panel, QPointF());
                QVERIFY(panelBounds.contains(QRectF(position, chip->size())));
                QVERIFY(vertical ? position.y() > previous.y() : position.x() > previous.x());
                previous = position;
            }
            QCOMPARE(root->mapToItem(tree, QPointF()), rootPosition);
            backend.seek(steps.size() - 1);
            window->update();
            QVERIFY(frame.wait());
            QVERIFY(shown(panel, "waitingNode-1"));
            QCOMPARE(root->mapToItem(tree, QPointF()), rootPosition);
        };

        key(Qt::Key_J);
        QCOMPARE(backend.algorithm(), int(Backend::BreadthFirst));
        auto *queue = shown(tree, "traversalQueue");
        QVERIFY(queue && queue->isVisible());
        QVERIFY(!shown(tree, "traversalStack")->isVisible());
        QVERIFY(!practiceTab->isEnabled());
        // Five pending nodes would require a full nine-node tree. The generator's
        // irregular trees have a single-child node, so the balanced preset is as wide as it gets.
        verifyPanel(queue, Backend::traceTree(Backend::BreadthFirst, Backend::TreeShape::Balanced, random), 4, false);

        key(Qt::Key_J);
        QCOMPARE(backend.algorithm(), int(Backend::DepthFirst));
        auto *stack = shown(tree, "traversalStack");
        QVERIFY(stack && stack->isVisible());
        QVERIFY(!queue->isVisible());
        QVERIFY(!practiceTab->isEnabled());
        // The left-heavy preset reaches four pending nodes. Five would need
        // four forks and five leaves, with no room for a single-child node.
        verifyPanel(stack, Backend::traceTree(Backend::DepthFirst, Backend::TreeShape::LeftHeavy, random), 4, true);

        // Switching demos must leave every node exactly where it was.
        const QSize originalSize = window->size();
        for (const QSize &size : {window->minimumSize(), QSize(1100, 720)}) {
            window->resize(size);
            QList<QRectF> expected;
            for (const int algorithm : {Backend::Morris, Backend::BreadthFirst, Backend::DepthFirst}) {
                backend.setAlgorithm(algorithm);
                QTRY_COMPARE(window->size(), size);
                QSignalSpy frame(window, &QQuickWindow::afterAnimating);
                for (int i = 0; i < 2; ++i) {
                    window->update();
                    QVERIFY(frame.wait());
                }
                QList<QRectF> nodes;
                for (int i = 0; i < backend.treeLeft().size(); ++i) {
                    auto *node = shown(window->contentItem(), "treeNode" + QString::number(i));
                    QVERIFY(node);
                    nodes << node->mapRectToScene(QRectF(QPointF(), node->size()));
                }
                if (expected.isEmpty())
                    expected = nodes;
                QCOMPARE(nodes, expected);
            }
        }
        window->resize(originalSize);

        QSignalSpy quit(&engine, &QQmlEngine::quit);
        QTest::keyClick(window, Qt::Key_Z, Qt::ShiftModifier);
        QCOMPARE(quit.count(), 0);
        QTest::keyClick(window, Qt::Key_Z, Qt::ShiftModifier);
        QTRY_COMPARE(quit.count(), 1);
        QTest::keyClick(window, Qt::Key_Q);
        QTRY_COMPARE(quit.count(), 2);

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(SteploreTests)
#include "steplore_tests.moc"
