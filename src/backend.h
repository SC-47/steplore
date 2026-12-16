#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QRandomGenerator>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

// One moment of an algorithm's run, including the code line and caption.
struct TraceStep {
    QList<int> values;
    QList<int> marks;
    int line = -1;
    int comparisons = 0;
    int writes = 0;
    int note = 0;
    int noteA = 0;
    int noteB = 0;
    // Tree links are node indices, with -1 for a missing child. During Morris
    // traversal treeRight includes any temporary links installed in the tree.
    QList<int> treeLeft;
    QList<int> treeRight;
    QList<int> output;
    QList<int> waiting; // Node indices, from queue front to back or stack bottom to top.
    int treeCurrent = -1;
    int treePredecessor = -1;
};

// An algorithm's code in one language. A step names a moment of the
// algorithm by number; `at` says which line here is that moment.
struct Listing {
    QStringList lines;
    QHash<int, int> at;
};

// Runs the chosen algorithm once, up front, and records every step, so the
// window can walk the recording forwards and backwards.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(int algorithm READ algorithm WRITE setAlgorithm NOTIFY algorithmChanged)
    Q_PROPERTY(bool practiceAvailable READ practiceAvailable NOTIFY algorithmChanged)
    Q_PROPERTY(int language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QStringList code READ code NOTIFY codeChanged)
    Q_PROPERTY(int size READ size NOTIFY dataChanged)
    Q_PROPERTY(int maxValue READ maxValue NOTIFY dataChanged)
    Q_PROPERTY(int minValue READ minValue NOTIFY dataChanged)
    Q_PROPERTY(int target READ target NOTIFY dataChanged)
    Q_PROPERTY(int stepCount READ stepCount NOTIFY dataChanged)
    Q_PROPERTY(int step READ step NOTIFY stepChanged)
    Q_PROPERTY(QList<int> values READ values NOTIFY stepChanged)
    Q_PROPERTY(QList<int> marks READ marks NOTIFY stepChanged)
    Q_PROPERTY(QList<int> treeLeft READ treeLeft NOTIFY dataChanged)
    Q_PROPERTY(QList<int> treeRight READ treeRight NOTIFY stepChanged)
    Q_PROPERTY(QList<int> originalRight READ originalRight NOTIFY dataChanged)
    Q_PROPERTY(QList<int> waiting READ waiting NOTIFY stepChanged)
    Q_PROPERTY(QList<int> output READ output NOTIFY stepChanged)
    Q_PROPERTY(int treeCurrent READ treeCurrent NOTIFY stepChanged)
    Q_PROPERTY(int treePredecessor READ treePredecessor NOTIFY stepChanged)
    Q_PROPERTY(int line READ line NOTIFY stepChanged)
    Q_PROPERTY(int comparisons READ comparisons NOTIFY stepChanged)
    Q_PROPERTY(int writes READ writes NOTIFY stepChanged)
    Q_PROPERTY(int note READ note NOTIFY stepChanged)
    Q_PROPERTY(int noteA READ noteA NOTIFY stepChanged)
    Q_PROPERTY(int noteB READ noteB NOTIFY stepChanged)
    Q_PROPERTY(bool finished READ finished NOTIFY stepChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(int speed READ speed WRITE setSpeed NOTIFY speedChanged)

public:
    // Main.qml follows this order in both views.
    enum Language { Python, CSharp, TypeScript, JavaScript, Rust, LanguageCount };
    enum Algorithm { NoAlgorithm = -1, Bubble, Selection, Insertion, Merge, Quick, BinarySearch, Morris, BreadthFirst, DepthFirst, AlgorithmCount };
    enum class TreeShape { Balanced, LeftChain, RightChain, Zigzag, LeftHeavy, RightHeavy, Irregular, Count };
    enum Mark { Plain, Comparing, Writing, Sorted, Pivot, Dimmed };
    enum Note {
        Start, Compare, Swap, Done, Smallest, InPlace, TakeKey, Shift, InsertKey, Split, WriteBack,
        ChoosePivot, PlacePivot, Look, GoRight, GoLeft, Found, NotFound, ReadValue, RunFinished, RunStopped,
        FindPredecessor, CheckPredecessor, CreateThread, RemoveThread, VisitWithoutLeft, VisitAfterLeft,
        FollowThread, TraversalDone, EnqueueRoot, DequeueNode, VisitNode, EnqueueLeft, EnqueueRight,
        CallNode, CallLeft, CallRight, ReturnNode, TreeWalkDone
    };

    // The language picked is remembered in settingsFile, when there is one.
    explicit Backend(QObject *parent = nullptr, const QString &settingsFile = {}, int initialAlgorithm = Bubble);

    int algorithm() const { return m_algorithm; }
    void setAlgorithm(int algorithm);
    bool practiceAvailable() const { return supportsPractice(m_algorithm); }
    int language() const { return m_language; }
    void setLanguage(int language);
    QStringList code() const { return m_listing.lines; }
    int size() const { return current().values.size(); }
    int maxValue() const { return m_maxValue; }
    int minValue() const { return m_minValue; }
    int target() const { return m_algorithm == BinarySearch ? m_target : -1; }
    int stepCount() const { return m_steps.size(); }
    int step() const { return m_step; }
    QList<int> values() const { return current().values; }
    QList<int> marks() const { return current().marks; }
    QList<int> treeLeft() const { return m_steps.value(0).treeLeft; }
    QList<int> treeRight() const { return current().treeRight; }
    QList<int> originalRight() const { return m_steps.value(0).treeRight; }
    QList<int> waiting() const { return current().waiting; }
    QList<int> output() const { return current().output; }
    int treeCurrent() const { return current().treeCurrent; }
    int treePredecessor() const { return current().treePredecessor; }
    // The line of the code on screen, in whichever language that is.
    int line() const { return m_listing.at.value(current().line, -1); }
    int comparisons() const { return current().comparisons; }
    int writes() const { return current().writes; }
    int note() const { return current().note; }
    int noteA() const { return current().noteA; }
    int noteB() const { return current().noteB; }
    bool finished() const { return m_step >= m_steps.size() - 1; }
    bool playing() const { return m_timer.isActive(); }
    int speed() const { return m_speed; }
    void setSpeed(int speed);

    Q_INVOKABLE void toggle();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seek(int step);
    Q_INVOKABLE void shuffle();
    Q_INVOKABLE void faster() { setSpeed(m_speed + 1); }
    Q_INVOKABLE void slower() { setSpeed(m_speed - 1); }
    Q_INVOKABLE void cycleLanguage(int by);
    Q_INVOKABLE void clearAlgorithm() { setAlgorithm(NoAlgorithm); }
    Q_INVOKABLE QVariantMap algorithmInfo(int algorithm) const;

    // Tests choose the numbers; the search runs on them sorted.
    void setData(const QList<int> &values, int target = -1);
    void setRecording(QList<TraceStep> steps, int target);

    static Listing listing(int algorithm, int language);
    static QString languageKey(int language);
    static bool supportsPractice(int algorithm) {
        return algorithm >= 0 && algorithm < Morris;
    }
    static QList<TraceStep> trace(int algorithm, const QList<int> &values, int target);
    static QList<TraceStep> traceTree(int algorithm, TreeShape shape, QRandomGenerator &random);
    static QList<TraceStep> traceMorris(TreeShape shape, QRandomGenerator &random);
    static QList<int> randomInput(int algorithm, int *target = nullptr);

signals:
    void algorithmChanged();
    void languageChanged();
    void codeChanged();
    void dataChanged();
    void stepChanged();
    void playingChanged();
    void speedChanged();

private:
    const TraceStep &current() const;
    void rebuild();
    void moveTo(int step);
    void setPlaying(bool playing);

    QString m_settingsFile;
    int m_algorithm;
    int m_language = Python;
    Listing m_listing;
    QList<int> m_data;
    QList<int> m_sorted;
    TraceStep m_tree;
    int m_target = -1;
    QList<TraceStep> m_steps;
    int m_step = 0;
    int m_maxValue = 1;
    int m_minValue = 0;
    int m_speed = 3;
    QTimer m_timer;
};
