#include "playground.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>
#include <csignal>
#include <unistd.h>

namespace {

const QStringList names{"BubbleSort", "SelectionSort", "InsertionSort", "MergeSort", "QuickSort", "BinarySearch"};
const QStringList snakeNames{"bubble_sort", "selection_sort", "insertion_sort", "merge_sort", "quick_sort", "binary_search"};
constexpr int maxOutput = 128 * 1024;

QString numbers(const QList<int> &values) {
    QStringList words;
    for (const int value : values)
        words << QString::number(value);
    return words.join(", ");
}

QString json(const QJsonArray &array) {
    return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
}

bool writeFile(const QString &path, const QByteArray &content) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size() && file.flush();
}

bool copyResource(const QString &name, const QString &destination) {
    QFile file(":/PlaygroundRunner." + name);
    return file.open(QIODevice::ReadOnly) && writeFile(destination, file.readAll());
}

QString executable(const QString &name, const QString &fallback = {}) {
    const QString found = QStandardPaths::findExecutable(name);
    if (!found.isEmpty())
        return found;
    return !fallback.isEmpty() && QFileInfo(fallback).isExecutable() ? fallback : QString();
}

void terminate(QProcess &process) {
    const auto pid = process.processId();
    if (pid > 0)
        ::kill(-pid, SIGKILL);
    process.kill();
}

} // namespace

Playground::Playground(QObject *parent, const QString &settingsFile)
    : QObject(parent), m_settingsFile(settingsFile) {
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    m_process.setChildProcessModifier([] { ::setsid(); });
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] { interrupt(tr("The run timed out.")); });
    connect(&m_process, &QProcess::readyRead, this, &Playground::readOutput);
    connect(&m_process, &QProcess::finished, this, &Playground::processFinished);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_diagnostics = m_process.errorString();
            finish(tr("Could not start %1.").arg(QFileInfo(m_process.program()).fileName()));
        }
    });
    select(Backend::Bubble);
}

Playground::~Playground() {
    if (m_process.state() != QProcess::NotRunning) {
        m_process.disconnect(this);
        terminate(m_process);
        m_process.waitForFinished(1000);
    }
}

QString Playground::draftKey() const {
    const QString folder = m_language == Backend::CSharp ? QString() : Backend::languageKey(m_language) + "/";
    return "playground/" + folder + names.at(m_algorithm);
}

QString Playground::methodName() const {
    if (m_language == Backend::Python || m_language == Backend::Rust)
        return snakeNames.at(m_algorithm);
    QString name = names.at(m_algorithm);
    if (m_language != Backend::CSharp)
        name[0] = name.at(0).toLower();
    return name;
}

void Playground::select(int algorithm, int language) {
    if (busy() || algorithm < 0 || algorithm >= Backend::AlgorithmCount
        || language < 0 || language >= Backend::LanguageCount
        || (algorithm == m_algorithm && language == m_language))
        return;

    const bool changedAlgorithm = algorithm != m_algorithm;
    m_algorithm = algorithm;
    m_language = language;
    const QString exampleCode = example();
    QString signature;
    for (const QString &line : exampleCode.split('\n')) {
        if (line.contains(methodName() + "(")) {
            signature = line;
            break;
        }
    }
    QString starter;
    if (language == Backend::Python) {
        starter = signature + "\n    pass\n";
    } else if (language == Backend::CSharp) {
        starter = signature + "\n{\n    \n}\n";
    } else {
        const QString indent = language == Backend::Rust ? "    " : "  ";
        starter = signature + "\n" + indent + "\n}\n";
    }
    m_source = m_settingsFile.isEmpty() ? starter
        : QSettings(m_settingsFile, QSettings::IniFormat).value(draftKey(), starter).toString();
    m_player.setAlgorithm(algorithm);
    clearResult();
    if (changedAlgorithm)
        emit inputChanged();
    emit exerciseChanged();
    emit sourceChanged();
}

void Playground::setSource(const QString &source) {
    if (busy() || source == m_source)
        return;
    m_source = source;
    if (!m_settingsFile.isEmpty())
        QSettings(m_settingsFile, QSettings::IniFormat).setValue(draftKey(), source);
    if (!m_summary.isEmpty())
        clearResult();
    emit sourceChanged();
}

QString Playground::example() const {
    QString code = Backend::listing(m_algorithm, m_language).lines.join('\n');
    if (m_language == Backend::CSharp) {
        code.replace("ReadOnlySpan<int> a", "TracedArray a")
            .replace("Span<int> a", "TracedArray a")
            .replace("merged.CopyTo(a);", "a.CopyFrom(merged);");
    }
    if (m_language == Backend::Rust) {
        code.replace("a: &mut [i32]", "a: &mut TracedArray")
            .replace("a: &[i32]", "a: &TracedArray")
            .replace("&mut a[..mid]", "&mut a.slice(..mid)")
            .replace("&mut a[mid..]", "&mut a.slice(mid..)")
            .replace("&mut a[..i]", "&mut a.slice(..i)")
            .replace("&mut a[i + 1..]", "&mut a.slice(i + 1..)")
            .replace("&a[i..mid]", "&a.as_slice()[i..mid]")
            .replace("&a[j..]", "&a.as_slice()[j..]");
    }
    return code;
}

QString Playground::input() const {
    QList<int> values = m_values;
    if (m_algorithm == Backend::BinarySearch)
        std::sort(values.begin(), values.end());
    return numbers(values);
}

void Playground::preview() {
    TraceStep initial;
    initial.values = m_values;
    if (m_algorithm == Backend::BinarySearch)
        std::sort(initial.values.begin(), initial.values.end());
    initial.marks.fill(Backend::Plain, initial.values.size());
    m_player.setRecording({initial}, m_target);
}

void Playground::clearResult() {
    m_summary.clear();
    m_diagnostics.clear();
    m_errorLine = 0;
    preview();
    emit stateChanged();
}

void Playground::shuffle() {
    if (busy())
        return;
    m_values = Backend::randomInput(m_algorithm, &m_target);
    clearResult();
    emit inputChanged();
}

void Playground::run(const QString &input, const QString &target) {
    if (busy())
        return;
    m_diagnostics.clear();
    m_errorLine = 0;
    m_interruption.clear();
    preview();

    if (m_source.size() > 64 * 1024 || input.size() > 1024) {
        finish(tr("The code or input is too long."));
        return;
    }
    static const QRegularExpression separator("[,\\s]+");
    const QStringList fields = input.split(separator, Qt::SkipEmptyParts);
    QList<int> values;
    for (const QString &field : fields) {
        bool ok;
        const int value = field.toInt(&ok);
        if (!ok) {
            finish(tr("Enter up to 32 integers separated by commas or spaces."));
            return;
        }
        values << value;
    }
    if (values.size() > 32) {
        finish(tr("Enter up to 32 integers separated by commas or spaces."));
        return;
    }
    if (m_algorithm == Backend::BinarySearch) {
        bool ok;
        const int value = target.trimmed().toInt(&ok);
        if (!ok) {
            finish(tr("Enter an integer search target."));
            return;
        }
        m_target = value;
    }
    m_values = values;
    preview();
    emit inputChanged();

    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QString home = QDir::homePath();
    QString compiler;
    switch (m_language) {
    case Backend::CSharp:
        m_tool = executable("dotnet", data + "/mise/dotnet-root/dotnet");
        if (m_tool.isEmpty()) {
            finish(tr("Install the .NET SDK (8 or later) to run C#."));
            return;
        }
        break;
    case Backend::Python:
        m_tool = executable("python3");
        if (m_tool.isEmpty()) {
            finish(tr("Install Python 3 to run Python."));
            return;
        }
        break;
    case Backend::TypeScript:
    case Backend::JavaScript:
        m_tool = executable("node", data + "/mise/installs/node/latest/bin/node");
        if (m_tool.isEmpty()) {
            finish(tr("Install Node.js to run JavaScript or TypeScript."));
            return;
        }
        if (m_language == Backend::TypeScript) {
            compiler = executable("tsc", home + "/.local/bin/tsc");
            if (compiler.isEmpty()) {
                finish(tr("Install the TypeScript compiler (tsc) to run TypeScript."));
                return;
            }
        }
        break;
    case Backend::Rust:
        m_tool = executable("rustc", home + "/.cargo/bin/rustc");
        if (m_tool.isEmpty()) {
            finish(tr("Install rustc to run Rust."));
            return;
        }
        break;
    }

    m_directory = std::make_unique<QTemporaryDir>();
    if (!m_directory->isValid()) {
        finish(tr("Could not create the build directory."));
        return;
    }
    if (!writeCases()) {
        finish(tr("Could not write the build files."));
        return;
    }

    m_process.setWorkingDirectory(m_directory->path());
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("DOTNET_CLI_TELEMETRY_OPTOUT", "1");
    environment.insert("DOTNET_NOLOGO", "1");
    // A TypeScript compiler installed by npm uses node in its shebang.
    environment.insert("PATH", QFileInfo(m_tool).path() + ':' + environment.value("PATH"));
    m_process.setProcessEnvironment(environment);
    m_summary = tr("Compiling…");
    if (m_language == Backend::CSharp)
        start(Version, m_tool, {"--version"}, 10000);
    else
        buildSubmission(compiler);
}

bool Playground::writeCases() const {
    const auto row = [](int target, const QList<int> &values) {
        QByteArray line = QByteArray::number(target);
        for (int value : values)
            line += ' ' + QByteArray::number(value);
        return line + '\n';
    };
    QByteArray cases = row(m_target, m_player.values());
    if (m_algorithm == Backend::BinarySearch) {
        cases += row(1, {}) + row(8, {8}) + row(9, {8});
        cases += row(-2, {-5, -2, -2, 0, 4, 9});
        for (int target : {3, -5, 9})
            cases += row(target, {-5, -2, 0, 4, 9});
    } else {
        const QList<QList<int>> inputs{
            {}, {1}, {-3, -1, 0, 2, 8}, {9, 7, 5, 3, 1},
            {3, 0, -2, 3, 1, -2}, {8, 8, 8}, {2, 5, -1, 7, 4, 9, 0}};
        for (const auto &input : inputs)
            cases += row(0, input);
    }
    return writeFile(m_directory->filePath("cases.txt"), cases);
}

void Playground::start(Stage stage, const QString &program, const QStringList &arguments, int timeout) {
    m_output.clear();
    m_stage = stage;
    m_timeout.start(timeout);
    m_process.start(program, arguments);
    emit stateChanged();
}

void Playground::readOutput() {
    const QByteArray bytes = m_process.readAll();
    const qsizetype remaining = maxOutput - m_output.size();
    m_output.append(bytes.constData(), std::min(remaining, bytes.size()));
    if (bytes.size() > remaining)
        interrupt(tr("The run produced too much output."));
}

void Playground::buildCSharp(const QString &framework) {
    const bool search = m_algorithm == Backend::BinarySearch;
    const QString driver = search ? "return BinarySearch(a, target);" : names.at(m_algorithm) + "(a); return 0;";
    const QString source = "using System;\nusing System.Collections.Generic;\nusing System.Linq;\n"
        "internal static partial class PlaygroundRunner {\n"
        "private static int Invoke(TracedArray a, int target) { " + driver + " }\n"
        "#line 1 \"Submission.cs\"\n" + m_source + "\n#line default\n}\n";
    const QByteArray project = "<Project Sdk=\"Microsoft.NET.Sdk\"><PropertyGroup>"
        "<OutputType>Exe</OutputType><TargetFramework>" + framework.toUtf8() +
        "</TargetFramework><DebugType>portable</DebugType><NuGetAudit>false</NuGetAudit>"
        "</PropertyGroup></Project>";
    const QString path = m_directory->path() + "/";
    if (!writeFile(path + "Playground.csproj", project)
        || !copyResource("cs", path + "Runner.cs")
        || !writeFile(path + "Submission.cs", source.toUtf8())
        || !writeFile(path + "NuGet.Config", "<configuration><packageSources><clear /></packageSources></configuration>")) {
        finish(tr("Could not write the build files."));
        return;
    }
    start(Build, m_tool, {"build", "Playground.csproj", "--disable-build-servers", "--nologo", "-v:q", "-o", "out"}, 45000);
}

void Playground::buildSubmission(const QString &compiler) {
    const QString path = m_directory->path() + "/";
    QString program = m_tool;
    QStringList arguments;
    if (m_language == Backend::Python) {
        if (writeFile(path + "Submission.py", m_source.toUtf8())
            && copyResource("py", path + "Runner.py"))
            arguments = {"-m", "py_compile", "Submission.py"};
    } else if (m_language == Backend::Rust) {
        QFile runner(":/PlaygroundRunner.rs");
        if (writeFile(path + "Submission.rs", m_source.toUtf8()) && runner.open(QIODevice::ReadOnly)) {
            const bool search = m_algorithm == Backend::BinarySearch;
            const QString invoke = search
                ? methodName() + "(a, _target).map_or(-1, |index| i32::try_from(index).unwrap_or(i32::MIN))"
                : methodName() + "(a); 0";
            QByteArray driver = runner.readAll().replace("@SEARCH@", search ? "true" : "false")
                .replace("@INVOKE@", invoke.toUtf8());
            if (writeFile(path + "Runner.rs", driver))
                arguments = {"--edition=2021", "Runner.rs", "-o", "submission"};
        }
    } else {
        const bool typed = m_language == Backend::TypeScript;
        const QString filename = typed ? "Submission.mts" : "Submission.mjs";
        const QString source = m_source + "\nexport { " + methodName() + " };\n";
        if (writeFile(path + filename, source.toUtf8()) && copyResource("mjs", path + "Runner.mjs")) {
            if (typed) {
                program = compiler;
                arguments = {"--strict", "--target", "ES2022", "--module", "NodeNext",
                             "--pretty", "false", "--noEmitOnError", "--sourceMap", filename};
            } else {
                arguments = {"--check", filename};
            }
        }
    }
    if (arguments.isEmpty()) {
        finish(tr("Could not write the build files."));
        return;
    }
    start(Build, program, arguments, 45000);
}

void Playground::execute() {
    QString mode = "sort";
    if (m_algorithm == Backend::BinarySearch)
        mode = "search";
    if (m_algorithm == Backend::Merge)
        mode = "merge";
    if (m_algorithm == Backend::Quick)
        mode = "quick";

    m_summary = tr("Running…");
    switch (m_language) {
    case Backend::CSharp:
        start(Execute, m_tool, {"out/Playground.dll", mode}, 5000);
        break;
    case Backend::Python:
        start(Execute, m_tool, {"Runner.py", methodName(), mode}, 5000);
        break;
    case Backend::TypeScript:
    case Backend::JavaScript:
        start(Execute, m_tool, {"--enable-source-maps", "Runner.mjs", methodName(), mode}, 5000);
        break;
    case Backend::Rust:
        start(Execute, m_directory->filePath("submission"), {}, 5000);
        break;
    }
}

void Playground::readErrorLine() {
    static const QRegularExpression sourceLine(
        "Submission\\.(?:cs|mts|mjs|rs|py)(?:\\((\\d+),\\d+\\)|:(?:line )?(\\d+)|\", line (\\d+))");
    const auto match = sourceLine.match(m_diagnostics);
    for (int group = 1; group <= 3; ++group) {
        if (match.hasCaptured(group)) {
            const int line = match.captured(group).toInt();
            m_errorLine = line <= m_source.count('\n') + 1 ? line : 0;
            break;
        }
    }
}

void Playground::processFinished(int code, QProcess::ExitStatus status) {
    m_timeout.stop();
    readOutput();
    const bool completed = !code && status == QProcess::NormalExit && m_interruption.isEmpty();
    if (m_stage == Execute) {
        m_diagnostics = QString::fromUtf8(m_output).trimmed();
        loadRecording(completed);
        return;
    }
    if (!m_interruption.isEmpty()) {
        m_diagnostics = QString::fromUtf8(m_output).trimmed();
        finish(m_interruption);
        return;
    }
    if (m_stage == Version) {
        static const QRegularExpression sdkVersion("^([1-9][0-9]*)\\.", QRegularExpression::MultilineOption);
        const int major = sdkVersion.match(QString::fromUtf8(m_output)).captured(1).toInt();
        if (!completed || major < 8) {
            m_diagnostics = QString::fromUtf8(m_output).trimmed();
            finish(tr("Install the .NET SDK (8 or later) to run C#."));
            return;
        }
        buildCSharp("net" + QString::number(major) + ".0");
        return;
    }
    if (!completed) {
        m_diagnostics = QString::fromUtf8(m_output).trimmed();
        readErrorLine();
        finish(tr("Compilation failed."));
        return;
    }
    execute();
}

void Playground::loadRecording(bool completed) {
    TraceStep current;
    current.values = m_player.values();
    current.marks.fill(Backend::Plain, current.values.size());
    QList<TraceStep> steps{current};
    QJsonObject verdict, solution;
    QFile file(m_directory->filePath("trace.jsonl"));
    if (file.open(QIODevice::ReadOnly)) {
        for (int records = 0; records < 5002 && !file.atEnd(); ++records) {
            const QByteArray line = file.readLine(4096);
            const QJsonObject entry = QJsonDocument::fromJson(line).object();
            if (entry.contains("verdict")) {
                verdict = entry;
                continue;
            }
            if (entry.contains("primary")) {
                solution = entry;
                continue;
            }
            const int index = entry.value("index").toInt(-1);
            if (index < 0 || index >= current.values.size())
                continue;
            current.marks.fill(Backend::Plain);
            current.noteB = index;
            if (entry.value("value").isDouble()) {
                current.values[index] = entry.value("value").toInt();
                current.note = Backend::WriteBack;
                current.marks[index] = Backend::Writing;
                ++current.writes;
            } else {
                current.note = Backend::ReadValue;
                current.marks[index] = Backend::Comparing;
                ++current.comparisons;
            }
            current.noteA = current.values[index];
            steps << current;
        }
    }

    current.marks.fill(Backend::Plain);
    current.note = solution.isEmpty() ? Backend::RunStopped : Backend::RunFinished;
    if (solution.value("valid").toBool()) {
        if (m_algorithm == Backend::BinarySearch) {
            const int found = solution.value("result").toInt(-1);
            current.noteA = m_target;
            current.noteB = found;
            current.note = Backend::NotFound;
            if (found >= 0 && found < current.marks.size()) {
                current.marks[found] = Backend::Sorted;
                current.note = Backend::Found;
            }
        } else {
            const QJsonArray finalValues = solution.value("values").toArray();
            if (finalValues.size() == current.values.size()) {
                for (qsizetype index = 0; index < finalValues.size(); ++index)
                    current.values[index] = finalValues.at(index).toInt();
            }
            // A replay knows which writes were final. Leave the write itself
            // highlighted, then mark the position as settled on later steps.
            QList<qsizetype> lastWrite(current.values.size(), 0);
            for (qsizetype step = 1; step < steps.size(); ++step) {
                const TraceStep &frame = steps.at(step);
                if (frame.note == Backend::WriteBack)
                    lastWrite[frame.noteB] = step;
            }
            for (qsizetype step = 1; step < steps.size(); ++step) {
                for (qsizetype index = 0; index < lastWrite.size(); ++index) {
                    if (lastWrite.at(index) > 0 && lastWrite.at(index) < step
                        && steps.at(step).values.at(index) == current.values.at(index))
                        steps[step].marks[index] = Backend::Sorted;
                }
            }
            current.marks.fill(Backend::Sorted);
            current.note = Backend::Done;
        }
    }
    steps << current;
    m_player.setRecording(std::move(steps), m_target);

    readErrorLine();
    if (!completed || verdict.isEmpty()) {
        finish(m_interruption.isEmpty() ? tr("Execution failed.") : m_interruption);
        return;
    }
    const int passed = verdict.value("passed").toInt();
    const int total = verdict.value("total").toInt();
    const QString score = tr("%1 / %2 cases passed.").arg(passed).arg(total);
    if (passed != total) {
        QString input = json(verdict.value("input").toArray());
        if (m_algorithm == Backend::BinarySearch)
            input += " · " + tr("Target: %1").arg(verdict.value("target").toInt());
        if (!m_diagnostics.isEmpty())
            m_diagnostics += "\n\n";
        m_diagnostics += tr("Input %1\nExpected %2\nActual %3")
            .arg(input, verdict.value("expected").toString(), verdict.value("actual").toString());
    }
    finish(score);
}

void Playground::finish(const QString &summary) {
    m_summary = summary;
    m_stage = Idle;
    m_timeout.stop();
    m_directory.reset();
    emit stateChanged();
}

void Playground::interrupt(const QString &reason) {
    if (!busy() || !m_interruption.isEmpty())
        return;
    m_interruption = reason;
    terminate(m_process);
}

void Playground::stop() {
    interrupt(tr("Run stopped."));
}
