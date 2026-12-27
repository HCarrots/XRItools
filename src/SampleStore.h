#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <functional>

namespace SampleStore {
// A project owns all samples. path and revision on a sample are only used by
// the legacy document reader/writer. Project samples have an output directory.
struct Sample {
    QString id, name, path;
    QJsonObject state;
    QByteArray revision;
    QString folder;
    static Sample create(const QString &name);
    QString outputFolder() const;
};

struct Book {
    QList<Sample> samples;
    int active = 0;
    QString root, path;
    QByteArray revision;
    QJsonObject comparison;
    QString comparisonDirectory;
    bool browsing = false;
    bool comparing = false;
    bool legacy = false;
    QString projectId, projectName;
    QJsonObject workspace;
    QJsonArray log;
    QString logWarning;
    bool isProject() const { return !projectId.isEmpty(); }
    void startProject(const QString &name);
    // prepare writes new artifacts to the supplied directory and stores
    // references relative to the sample's final directory.
    using Prepare = std::function<void(Sample &, const QString &)>;
    void saveProject(const QString &file, const Prepare &prepare = {});
    QStringList previousRoots;
    void record(const QString &message, const QString &sampleId = {});
    QString logText() const;
    static QString suggestedRoot(const QString &file);

    bool isWorkspace() const {
        return isProject() || !root.isEmpty() || samples.size() > 1;
    }
    void assignPaths();
    void relocate(const QString &newRoot);
    void validate() const;
    static Book open(const QString &file);
    // Persist samples first, then publish the index. An explicit single-file
    // copy never changes the location of a workspace sample.
    void saveWorkspace(const QString &file);
    void saveSingle(const QString &file);
};
QString fileStem(const QString &name);
} // namespace SampleStore
