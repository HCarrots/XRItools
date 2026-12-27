#pragma once

#include "save/ConfigType.h"

#include <QJsonObject>
#include <QString>
#include <QVariant>
#include <atomic>
#include <functional>
#include <memory>

class QWidget;
class QIODevice;

namespace StateStore {
enum class Key { Geometry, Splitter, Workspace, HfTable, HfComposition, Language };
enum class Directory { Data, Database, RoiInput, RoiSchema, RoiOutput, Comparison };
void useIsolatedSettings(const QString &directory);
QVariant value(Key, const QVariant &fallback = {});
bool set(Key, const QVariant &);
QString lastDirectory(Directory, const QString &fallback = {});
void setLastDirectory(Directory, const QString &);
QString language();
bool saveLanguage(const QString &);
} // namespace StateStore

namespace SavePaths {
enum class Workflow { Roi, Spectroscopy, Imaging, Ixs };
enum class Kind { Config, Result };
enum class Derived { RoiDraft, CalibrationCache, GeometryCache };
enum class Existing { Reject, Confirm };
QString root();
void setRoot(const QString &);
// Active sample folder for the desktop session. Worker jobs may read it.
QString outputRoot();
void setSampleDirectory(const void *owner, const QString &path);
void setProjectDirectories(const void *owner, const QString &workspace, const QString &sample);
void releaseSampleDirectory(const void *owner);
QString directory(Workflow, Kind);
QString token(QString, qsizetype);
QString uniqueFile(Workflow, Kind, const QString &sourceStem, const QString &baseName, const QString &suffix);
QString uniqueDirectory(Workflow, Kind, const QString &sourceStem, const QString &role);
QString derivedRoot(Derived);
QString roiDraftPath(const QString &file, const QString &sampleId);
QString spectrumPreviewDirectory();
QString manualFile(QWidget *, const QString &title, const QString &filter, const QString &suggestion,
                   const QString &suffix = {}, Existing = Existing::Confirm);
QString manualDirectory(QWidget *, const QString &title, const QString &suggestion);
QString saveConfigDialog(QWidget *, Workflow, const QString &source, const QString &title, const QString &name,
                         const QString &filter, const QString &suggestion = {});
QString saveResultPath(QWidget *, Workflow, const QString &source, const QString &title,
                       const QString &name, const QString &filter, const QString &suggestion = {});
QString saveResultDirectory(QWidget *, Workflow, const QString &stem, const QString &title,
                            const QString &parentSuggestion);
QString newResultDirectory(const QString &parent, const QString &stem);
QString openResultDirectory(QWidget *, Workflow, const QString &title, const QString &last = {});
} // namespace SavePaths

namespace FileCommit {
using Writer = std::function<void(const QString &stagedPath)>;
class ScratchDirectory {
  public:
    explicit ScratchDirectory(const QString &nameTemplate = {});
    ~ScratchDirectory();
    bool isValid() const;
    QString filePath(const QString &name) const;
    QString path() const;

  private:
    struct Storage;
    std::unique_ptr<Storage> m_storage;
};
void commitFile(const QString &finalPath, const Writer &);
void commitDirectory(const QString &finalPath, const Writer &);
// Compatibility entry point for a result consisting of a file and its companion directory.
void commitBundle(const QString &file, const QString &directory,
                  const std::function<void(const QString &, const QString &)> &writer);
void writeBytes(const QString &path, const QByteArray &bytes); // Atomic replacement for config and state.
void replaceFile(const QString &path, const std::function<void(QIODevice &)> &);
void removeInvalidDirectory(const QString &path);
} // namespace FileCommit

namespace ConfigDoc {
struct Document {
    Type type;
    QJsonObject payload;
    bool legacy;
};
QString schema(Type);
int version(Type);
QJsonObject envelope(Type, QJsonObject payload);
Document load(const QString &path);
Document decode(QJsonObject);
void save(const QString &path, Type, const QJsonObject &);
QJsonObject resultPaths(const QJsonObject &, const QString &baseDirectory);
} // namespace ConfigDoc

namespace RunDirectory {
enum class Status { Completed, Failed, Cancelled };
QString manifestName();
void appendArtifacts(const QString &directory, const QStringList &relativePaths, const std::atomic_bool *stop = nullptr);
QJsonObject manifest(const QString &directory, const QString &workflow, const QString &started,
                     Status, const QString &error = {}, const std::atomic_bool *stop = nullptr);
QString startedUtc();
void commit(const QString &destination, const QString &workflow, const FileCommit::Writer &,
            const std::atomic_bool *stop = nullptr);
void commitBundle(const QString &file, const QString &directory, const QString &workflow,
                  const std::function<void(const QString &, const QString &)> &writer,
                  const std::atomic_bool *stop = nullptr);
struct Result {
    QString directory;
    QJsonObject artifacts; // Relative path → manifest record.
    bool legacy = false;
    QString path(const QString &relative, bool required = true) const;
};
Result open(const QString &directory, const QString &expectedWorkflow, const QString &legacyStatus = {});
Result openAt(const QString &directory, const QString &manifest, const QString &expectedWorkflow,
              const QString &legacyStatus = {});
} // namespace RunDirectory
