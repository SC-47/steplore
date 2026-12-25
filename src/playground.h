#pragma once

#include "backend.h"

#include <QProcess>
#include <QTemporaryDir>
#include <memory>

class Playground : public QObject {
    Q_OBJECT
    Q_PROPERTY(Backend *player READ player CONSTANT)
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QString example READ example NOTIFY exerciseChanged)
    Q_PROPERTY(QString input READ input NOTIFY inputChanged)
    Q_PROPERTY(QString target READ target NOTIFY inputChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(QString summary READ summary NOTIFY stateChanged)
    Q_PROPERTY(QString diagnostics READ diagnostics NOTIFY stateChanged)
    Q_PROPERTY(int errorLine READ errorLine NOTIFY stateChanged)

public:
    explicit Playground(QObject *parent = nullptr, const QString &settingsFile = {});
    ~Playground() override;

    Backend *player() { return &m_player; }
    QString source() const { return m_source; }
    void setSource(const QString &source);
    QString example() const;
    QString input() const;
    QString target() const { return QString::number(m_target); }
    bool busy() const { return m_stage != Idle; }
    QString summary() const { return m_summary; }
    QString diagnostics() const { return m_diagnostics; }
    int errorLine() const { return m_errorLine; }

    Q_INVOKABLE void select(int algorithm, int language = Backend::Python);
    Q_INVOKABLE void run(const QString &input, const QString &target);
    Q_INVOKABLE void shuffle();
    Q_INVOKABLE void stop();

signals:
    void exerciseChanged();
    void inputChanged();
    void sourceChanged();
    void stateChanged();

private:
    enum Stage { Idle, Version, Build, Execute };

    void saveDraft();
    void preview();
    void clearResult();
    QString draftKey() const;
    QString methodName() const;
    bool writeCases() const;
    void start(Stage stage, const QString &program, const QStringList &arguments, int timeout);
    void execute();
    void readOutput();
    void processFinished(int code, QProcess::ExitStatus status);
    void buildCSharp(const QString &framework);
    void buildSubmission(const QString &compiler);
    void readErrorLine();
    void loadRecording(bool completed);
    void finish(const QString &summary);
    void interrupt(const QString &reason);

    // It only replays recordings, so it never runs an algorithm itself.
    Backend m_player{nullptr, {}, Backend::NoAlgorithm};
    QProcess m_process;
    QTimer m_timeout;
    QTimer m_draftDelay;
    std::unique_ptr<QTemporaryDir> m_directory;
    QString m_settingsFile;
    QString m_source;
    bool m_draftUnsaved = false;
    QString m_tool;
    QString m_summary;
    QString m_diagnostics;
    QString m_interruption;
    QByteArray m_output;
    QList<int> m_values{9, 4, 1, 7, 3, 8, 2, 6, 5};
    int m_target = 7;
    int m_algorithm = -1;
    int m_language = Backend::Python;
    int m_errorLine = 0;
    Stage m_stage = Idle;
};
