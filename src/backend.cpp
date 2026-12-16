#include "backend.h"

#include <QSettings>

#include <algorithm>
#include <array>
#include <numeric>

namespace {

const int kSize = 16;
const int kSpeeds[] = {900, 450, 220, 110, 45};
const int kSpeedCount = sizeof(kSpeeds) / sizeof(kSpeeds[0]);

// How the settings file names each language, in the order of
// Backend::Language, so reordering the languages keeps what was picked.
const QStringList kLanguageKeys{"python", "csharp", "typescript", "javascript", "rust"};

using TreeShape = Backend::TreeShape;
const std::array<QList<int>, int(TreeShape::Irregular)> kMorrisInsertionOrders{{
    {4, 2, 6, 1, 3, 5, 7},       // Perfectly balanced, and the initial sample.
    {9, 8, 7, 6, 5, 4, 3, 2, 1}, // Left chain.
    {1, 2, 3, 4, 5, 6, 7, 8, 9}, // Right chain.
    {6, 1, 5, 2, 4, 3},          // Zigzag.
    {7, 5, 8, 3, 6, 2, 4, 1},    // Deep left subtree.
    {2, 1, 4, 3, 5, 7, 6}       // Deep right subtree.
}};

// Records an algorithm's run. The algorithm works on `a` and calls step() at
// every moment worth showing; `state` is how each position looks between
// steps (done, or outside the part being worked on).
struct Recorder {
    QList<int> a;
    QList<int> state;
    QList<TraceStep> steps;
    int comparisons = 0;
    int writes = 0;

    explicit Recorder(const QList<int> &values) : a(values), state(values.size(), Backend::Plain) {}

    void step(int line, int note, int noteA = 0, int noteB = 0,
              std::initializer_list<std::pair<int, int>> marks = {}) {
        TraceStep s;
        s.values = a;
        s.marks = state;
        for (const auto &[index, mark] : marks)
            if (index >= 0 && index < s.marks.size())
                s.marks[index] = mark;
        s.line = line;
        s.comparisons = comparisons;
        s.writes = writes;
        s.note = note;
        s.noteA = noteA;
        s.noteB = noteB;
        steps << s;
    }

    // Dims everything outside lo..hi, leaving finished positions as they are.
    void focus(int lo, int hi) {
        for (int i = 0; i < state.size(); ++i)
            if (state[i] != Backend::Sorted)
                state[i] = i >= lo && i <= hi ? Backend::Plain : Backend::Dimmed;
    }

    void swap(int i, int j) {
        if (i == j)
            return;
        std::swap(a[i], a[j]);
        writes += 2;
    }

    void finish() {
        state.fill(Backend::Sorted);
        step(-1, Backend::Done);
    }
};

// Each pass bubbles the smallest remaining value to the front.
void bubble(Recorder &r) {
    const int n = r.a.size();
    for (int i = 0; i < n - 1; ++i) {
        for (int j = n - 1; j > i; --j) {
            ++r.comparisons;
            r.step(4, Backend::Compare, r.a[j - 1], r.a[j], {{j - 1, Backend::Comparing}, {j, Backend::Comparing}});
            if (r.a[j - 1] > r.a[j]) {
                r.swap(j - 1, j);
                r.step(5, Backend::Swap, r.a[j], r.a[j - 1], {{j - 1, Backend::Writing}, {j, Backend::Writing}});
            }
        }
        r.state[i] = Backend::Sorted;
    }
}

// Each pass finds the smallest remaining value and puts it at the front.
void selection(Recorder &r) {
    const int n = r.a.size();
    for (int i = 0; i < n - 1; ++i) {
        int low = i;
        r.step(2, Backend::Smallest, r.a[low], 0, {{low, Backend::Pivot}});
        for (int j = i + 1; j < n; ++j) {
            ++r.comparisons;
            r.step(4, Backend::Compare, r.a[j], r.a[low], {{j, Backend::Comparing}, {low, Backend::Pivot}});
            if (r.a[j] < r.a[low]) {
                low = j;
                r.step(5, Backend::Smallest, r.a[low], 0, {{low, Backend::Pivot}});
            }
        }
        if (low == i) {
            r.step(7, Backend::InPlace, r.a[i], 0, {{i, Backend::Pivot}});
        } else {
            r.swap(i, low);
            r.step(6, Backend::Swap, r.a[low], r.a[i], {{i, Backend::Writing}, {low, Backend::Writing}});
        }
        r.state[i] = Backend::Sorted;
    }
}

void insertion(Recorder &r) {
    const int n = r.a.size();
    for (int i = 1; i < n; ++i) {
        const int key = r.a[i];
        r.step(2, Backend::TakeKey, key, 0, {{i, Backend::Pivot}});
        int j = i - 1;
        while (j >= 0) {
            ++r.comparisons;
            // Position j + 1 is the gap the key will drop into.
            r.step(4, Backend::Compare, r.a[j], key, {{j, Backend::Comparing}, {j + 1, Backend::Pivot}});
            if (r.a[j] <= key)
                break;
            r.a[j + 1] = r.a[j];
            ++r.writes;
            r.step(5, Backend::Shift, r.a[j], 0, {{j + 1, Backend::Writing}});
            --j;
        }
        r.a[j + 1] = key;
        ++r.writes;
        r.step(7, Backend::InsertKey, key, 0, {{j + 1, Backend::Writing}});
    }
}

// Sorts positions lo up to, but not including, hi, as the Python on screen does.
void mergeSort(Recorder &r, int lo, int hi) {
    if (hi - lo < 2)
        return;
    r.focus(lo, hi - 1);
    r.step(3, Backend::Split, lo, hi - 1);
    const int mid = (lo + hi) / 2;
    mergeSort(r, lo, mid);
    mergeSort(r, mid, hi);

    r.focus(lo, hi - 1);
    QList<int> merged;
    int i = lo, j = mid;
    while (i < mid && j < hi) {
        ++r.comparisons;
        r.step(9, Backend::Compare, r.a[i], r.a[j], {{i, Backend::Comparing}, {j, Backend::Comparing}});
        merged << (r.a[i] <= r.a[j] ? r.a[i++] : r.a[j++]);
    }
    while (i < mid)
        merged << r.a[i++];
    while (j < hi)
        merged << r.a[j++];
    for (int k = 0; k < merged.size(); ++k) {
        r.a[lo + k] = merged[k];
        ++r.writes;
        r.step(14, Backend::WriteBack, merged[k], lo + k, {{lo + k, Backend::Writing}});
    }
}

// Sorts positions lo to hi, both included.
void quickSort(Recorder &r, int lo, int hi) {
    if (lo > hi)
        return;
    if (lo == hi) {
        r.state[lo] = Backend::Sorted;
        return;
    }
    r.focus(lo, hi);
    const int pivot = r.a[hi];
    r.step(3, Backend::ChoosePivot, pivot, 0, {{hi, Backend::Pivot}});
    int i = lo;
    for (int j = lo; j < hi; ++j) {
        ++r.comparisons;
        r.step(6, Backend::Compare, r.a[j], pivot, {{j, Backend::Comparing}, {hi, Backend::Pivot}});
        if (r.a[j] < pivot) {
            if (i != j) {
                r.swap(i, j);
                r.step(7, Backend::Swap, r.a[j], r.a[i],
                       {{i, Backend::Writing}, {j, Backend::Writing}, {hi, Backend::Pivot}});
            }
            ++i;
        }
    }
    r.swap(i, hi);
    r.state[i] = Backend::Sorted;
    r.step(9, Backend::PlacePivot, pivot, 0, {{i, Backend::Writing}});
    quickSort(r, lo, i - 1);
    quickSort(r, i + 1, hi);
}

// Looks in positions lo up to, but not including, hi, as the code on screen does.
void binarySearch(Recorder &r, int target) {
    int lo = 0, hi = r.a.size();
    while (lo < hi) {
        const int mid = lo + (hi - lo) / 2;
        r.focus(lo, hi - 1);
        ++r.comparisons;
        r.step(4, Backend::Look, r.a[mid], target, {{mid, Backend::Comparing}});
        if (r.a[mid] == target) {
            r.state[mid] = Backend::Sorted;
            r.step(5, Backend::Found, target, mid);
            return;
        }
        if (r.a[mid] < target) {
            lo = mid + 1;
            r.step(7, Backend::GoRight, r.a[mid], target, {{mid, Backend::Comparing}});
        } else {
            hi = mid;
            r.step(9, Backend::GoLeft, r.a[mid], target, {{mid, Backend::Comparing}});
        }
    }
    r.state.fill(Backend::Dimmed);
    r.step(10, Backend::NotFound, target);
}

TraceStep treeFromInsertionOrder(const QList<int> &values) {
    TraceStep tree;
    tree.values = values;
    tree.treeLeft.fill(-1, values.size());
    tree.treeRight.fill(-1, values.size());
    for (int node = 1; node < values.size(); ++node) {
        int parent = 0;
        while (true) {
            int &child = values.at(node) < values.at(parent) ? tree.treeLeft[parent] : tree.treeRight[parent];
            if (child == -1) {
                child = node;
                break;
            }
            parent = child;
        }
    }
    return tree;
}

TraceStep makeMorrisTree(TreeShape shape, QRandomGenerator &random) {
    if (shape != TreeShape::Irregular)
        return treeFromInsertionOrder(kMorrisInsertionOrders.at(int(shape)));

    QList<int> values(random.bounded(5, 10));
    std::iota(values.begin(), values.end(), 1);
    while (true) {
        std::shuffle(values.begin(), values.end(), random);
        auto tree = treeFromInsertionOrder(values);
        bool hasFork = false;
        bool hasSingleChild = false;
        for (int node = 0; node < values.size(); ++node) {
            const bool hasLeft = tree.treeLeft.at(node) >= 0;
            const bool hasRight = tree.treeRight.at(node) >= 0;
            hasFork |= hasLeft && hasRight;
            hasSingleChild |= hasLeft != hasRight;
        }
        if (hasFork && hasSingleChild)
            return tree;
    }
}

bool sameTreeShape(const TraceStep &first, const TraceStep &second, int a = 0, int b = 0) {
    if (a == -1 || b == -1)
        return a == b;
    return sameTreeShape(first, second, first.treeLeft.at(a), second.treeLeft.at(b))
        && sameTreeShape(first, second, first.treeRight.at(a), second.treeRight.at(b));
}

QList<TraceStep> morrisTraversal(TraceStep frame) {
    QList<TraceStep> steps;
    const auto record = [&](int line, Backend::Note note, int current = -1, int predecessor = -1) {
        frame.line = line;
        frame.note = note;
        frame.treeCurrent = current;
        frame.treePredecessor = predecessor;
        frame.noteA = current < 0 ? 0 : frame.values.at(current);
        frame.noteB = predecessor < 0 ? 0 : frame.values.at(predecessor);
        steps << frame;
    };

    int current = 0;
    record(0, Backend::Start, current);
    while (current != -1) {
        const int left = frame.treeLeft.at(current);
        if (left == -1) {
            frame.output << frame.values.at(current);
            record(1, Backend::VisitWithoutLeft, current);
        } else {
            int predecessor = left;
            record(2, Backend::FindPredecessor, current, predecessor);
            while (frame.treeRight.at(predecessor) != -1 && frame.treeRight.at(predecessor) != current) {
                predecessor = frame.treeRight.at(predecessor);
                record(3, Backend::CheckPredecessor, current, predecessor);
            }
            if (frame.treeRight.at(predecessor) == -1) {
                frame.treeRight[predecessor] = current;
                record(4, Backend::CreateThread, current, predecessor);
                current = left;
                continue;
            }
            frame.treeRight[predecessor] = -1;
            record(5, Backend::RemoveThread, current, predecessor);
            frame.output << frame.values.at(current);
            record(6, Backend::VisitAfterLeft, current);
        }
        const int right = frame.treeRight.at(current);
        if (right != -1 && steps.first().treeRight.at(current) == -1) {
            record(7, Backend::FollowThread, current);
            steps.last().noteB = frame.values.at(right);
        }
        current = right;
    }
    record(-1, Backend::TraversalDone);
    return steps;
}

// Breadth-first and recursive depth-first steps map their notes directly to listing lines.
struct TreeRecorder {
    TraceStep frame;
    QList<TraceStep> steps;

    void record(Backend::Note note, int current = -1, int a = -1, int b = -1) {
        frame.line = note;
        frame.note = note;
        frame.treeCurrent = current;
        frame.noteA = frame.values.value(a < 0 ? current : a);
        frame.noteB = frame.values.value(b);
        steps << frame;
    }

    void visit(int node) {
        frame.output << frame.values.at(node);
        record(Backend::VisitNode, node);
    }
};

void breadthFirst(TreeRecorder &r) {
    auto &queue = r.frame.waiting;
    queue << 0;
    r.record(Backend::EnqueueRoot, -1, 0);
    while (!queue.isEmpty()) {
        const int node = queue.takeFirst();
        r.record(Backend::DequeueNode, node);
        r.visit(node);
        const int left = r.frame.treeLeft.at(node);
        const int right = r.frame.treeRight.at(node);
        if (left >= 0) {
            queue << left;
            r.record(Backend::EnqueueLeft, node, node, left);
        }
        if (right >= 0) {
            queue << right;
            r.record(Backend::EnqueueRight, node, node, right);
        }
    }
}

void depthFirst(TreeRecorder &r, int node) {
    if (node < 0)
        return;
    auto &stack = r.frame.waiting;
    stack << node;
    r.record(Backend::CallNode, node);
    r.visit(node);

    // Empty-child calls return immediately, between recorded steps.
    const int left = r.frame.treeLeft.at(node);
    if (left >= 0)
        r.record(Backend::CallLeft, node, node, left);
    depthFirst(r, left);
    const int right = r.frame.treeRight.at(node);
    if (right >= 0)
        r.record(Backend::CallRight, node, node, right);
    depthFirst(r, right);

    stack.removeLast();
    const int caller = stack.isEmpty() ? -1 : stack.last();
    r.record(Backend::ReturnNode, caller, node, caller);
}

bool isTreeDemo(int algorithm) {
    return algorithm >= Backend::Morris && algorithm < Backend::AlgorithmCount;
}

QList<TraceStep> treeTraversal(int algorithm, TraceStep tree) {
    switch (algorithm) {
    case Backend::Morris:
        return morrisTraversal(std::move(tree));
    case Backend::BreadthFirst:
    case Backend::DepthFirst: {
        TreeRecorder recorder{std::move(tree), {}};
        if (algorithm == Backend::BreadthFirst)
            breadthFirst(recorder);
        else
            depthFirst(recorder, 0);
        recorder.record(Backend::TreeWalkDone);
        return recorder.steps;
    }
    default:
        return {};
    }
}

} // namespace

Backend::Backend(QObject *parent, const QString &settingsFile, int initialAlgorithm)
    : QObject(parent), m_settingsFile(settingsFile), m_algorithm(initialAlgorithm),
      m_tree(treeFromInsertionOrder(kMorrisInsertionOrders.front())) {
    if (!m_settingsFile.isEmpty()) {
        const int language
            = kLanguageKeys.indexOf(QSettings(m_settingsFile, QSettings::IniFormat).value("language").toString());
        if (language >= 0)
            m_language = language;
    }
    // The timer is the playback itself, running only while the user plays.
    connect(&m_timer, &QTimer::timeout, this, [this] {
        moveTo(m_step + 1);
        if (finished())
            setPlaying(false);
    });
    m_timer.setInterval(kSpeeds[m_speed - 1]);
    shuffle();
}

QVariantMap Backend::algorithmInfo(int algorithm) const {
    QString category = isTreeDemo(algorithm) ? "traversal" : "sorting";
    QString visualization = isTreeDemo(algorithm) ? "tree" : "bars";
    QString description;
    switch (algorithm) {
    case Bubble:
        description = tr("Swap out-of-order neighbors in O(n²) time.");
        break;
    case Selection:
        description = tr("Move the smallest remaining value into place in O(n²) time.");
        break;
    case Insertion:
        description = tr("Insert each value into the sorted prefix in O(n²) worst-case time.");
        break;
    case Merge:
        description = tr("Split and merge sorted halves in O(n log n) time.");
        break;
    case Quick:
        description = tr("Sort by partitioning around a pivot in O(n log n) average time.");
        break;
    case BinarySearch:
        category = "search";
        visualization = "search";
        description = tr("Halve the search range in a sorted array in O(log n) time.");
        break;
    case Morris:
        description = tr("Visit a tree in inorder using temporary links in O(n) time.");
        break;
    case BreadthFirst:
        description = tr("Visit a tree level by level with a queue in O(n) time.");
        break;
    case DepthFirst:
        description = tr("Visit a tree in preorder using recursion in O(n) time.");
        break;
    default:
        return {};
    }
    return {{"category", category}, {"visualization", visualization}, {"description", description}};
}

QList<TraceStep> Backend::trace(int algorithm, const QList<int> &values, int target) {
    if (isTreeDemo(algorithm))
        return treeTraversal(algorithm, treeFromInsertionOrder(kMorrisInsertionOrders.front()));
    Recorder r(values);
    r.step(0, Start);
    switch (algorithm) {
    case Bubble: bubble(r); r.finish(); break;
    case Selection: selection(r); r.finish(); break;
    case Insertion: insertion(r); r.finish(); break;
    case Merge: mergeSort(r, 0, r.a.size()); r.finish(); break;
    case Quick: quickSort(r, 0, r.a.size() - 1); r.finish(); break;
    case BinarySearch: binarySearch(r, target); break;
    }
    return r.steps;
}

QList<TraceStep> Backend::traceTree(int algorithm, TreeShape shape, QRandomGenerator &random) {
    return treeTraversal(algorithm, makeMorrisTree(shape, random));
}

QList<TraceStep> Backend::traceMorris(TreeShape shape, QRandomGenerator &random) {
    return traceTree(Morris, shape, random);
}

void Backend::setAlgorithm(int algorithm) {
    if (algorithm < NoAlgorithm || algorithm >= AlgorithmCount || algorithm == m_algorithm)
        return;
    setPlaying(false);
    m_algorithm = algorithm;
    emit algorithmChanged();
    rebuild();
}

// The run stays where it is: the same step, shown in another language.
void Backend::setLanguage(int language) {
    if (language < 0 || language >= LanguageCount || language == m_language)
        return;
    m_language = language;
    m_listing = listing(m_algorithm, m_language);
    if (!m_settingsFile.isEmpty())
        QSettings(m_settingsFile, QSettings::IniFormat).setValue("language", kLanguageKeys.at(m_language));
    emit languageChanged();
    emit codeChanged();
    emit stepChanged();
}

void Backend::cycleLanguage(int by) {
    setLanguage(((m_language + by) % LanguageCount + LanguageCount) % LanguageCount);
}

QString Backend::languageKey(int language) {
    return kLanguageKeys.value(language);
}

void Backend::setData(const QList<int> &values, int target) {
    setPlaying(false);
    m_data = values;
    m_sorted = values;
    std::sort(m_sorted.begin(), m_sorted.end());
    m_target = target;
    rebuild();
}

// New numbers: 1 to 16 in a random order for the sorts, so every bar has its
// own height, and 16 sorted numbers under 100 for the search, whose target is
// now and then one the list doesn't have.
QList<int> Backend::randomInput(int algorithm, int *target) {
    auto *random = QRandomGenerator::global();
    if (algorithm != BinarySearch) {
        QList<int> data(kSize);
        std::iota(data.begin(), data.end(), 1);
        std::shuffle(data.begin(), data.end(), *random);
        return data;
    }

    QList<int> pool(99);
    std::iota(pool.begin(), pool.end(), 1);
    std::shuffle(pool.begin(), pool.end(), *random);
    if (target) {
        const bool present = random->bounded(5) != 0;
        *target = present ? pool[random->bounded(kSize)] : pool[kSize];
    }
    QList<int> sorted = pool.mid(0, kSize);
    std::sort(sorted.begin(), sorted.end());
    return sorted;
}

void Backend::shuffle() {
    setPlaying(false);
    if (isTreeDemo(m_algorithm)) {
        auto &random = *QRandomGenerator::global();
        TraceStep next;
        do {
            next = makeMorrisTree(TreeShape(random.bounded(int(TreeShape::Count))), random);
        } while (sameTreeShape(m_tree, next));
        m_tree = std::move(next);
    } else {
        m_data = randomInput(Bubble);
        m_sorted = randomInput(BinarySearch, &m_target);
    }
    rebuild();
}

void Backend::rebuild() {
    m_listing = listing(m_algorithm, m_language);
    emit codeChanged();
    if (m_algorithm == NoAlgorithm)
        setRecording({}, m_target);
    else
        setRecording(isTreeDemo(m_algorithm) ? treeTraversal(m_algorithm, m_tree)
            : trace(m_algorithm, m_algorithm == BinarySearch ? m_sorted : m_data, m_target), m_target);
}

const TraceStep &Backend::current() const {
    static const TraceStep empty;
    return m_steps.isEmpty() ? empty : m_steps.at(m_step);
}

void Backend::setRecording(QList<TraceStep> steps, int target) {
    setPlaying(false);
    m_steps = std::move(steps);
    m_step = 0;
    m_target = target;
    m_minValue = 0;
    m_maxValue = 1;
    for (const TraceStep &step : m_steps) {
        for (const int value : step.values) {
            m_minValue = std::min(m_minValue, value);
            m_maxValue = std::max(m_maxValue, value);
        }
    }
    emit dataChanged();
    emit stepChanged();
}

void Backend::moveTo(int step) {
    if (m_steps.isEmpty())
        return;
    step = std::clamp(step, 0, int(m_steps.size()) - 1);
    if (step == m_step)
        return;
    m_step = step;
    emit stepChanged();
}

// Space on a finished run plays it again from the start.
void Backend::toggle() {
    if (playing()) {
        setPlaying(false);
        return;
    }
    if (finished())
        moveTo(0);
    setPlaying(!finished());
}

// Stepping by hand takes over from playback.
void Backend::next() {
    setPlaying(false);
    moveTo(m_step + 1);
}

void Backend::previous() {
    setPlaying(false);
    moveTo(m_step - 1);
}

void Backend::seek(int step) {
    setPlaying(false);
    moveTo(step);
}

void Backend::setPlaying(bool playing) {
    if (playing == m_timer.isActive())
        return;
    if (playing)
        m_timer.start();
    else
        m_timer.stop();
    emit playingChanged();
}

void Backend::setSpeed(int speed) {
    speed = std::clamp(speed, 1, kSpeedCount);
    if (speed == m_speed)
        return;
    m_speed = speed;
    m_timer.setInterval(kSpeeds[m_speed - 1]);
    emit speedChanged();
}
