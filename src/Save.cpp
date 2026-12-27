#include "Save.h"
#include "save/ArtifactCatalogQt.h"
#include "ImagingIO.h"
#include "UiLanguage.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDirIterator>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMessageBox>
#include <QLockFile>
#include <QMap>
#include <QMutex>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>
#include <exception>

namespace {
using ImageUtil::fail;
enum class Scope { Global, Workflow };
struct Setting {
    const char *key;
    QMetaType::Type type;
    const char *defaultString;
    Scope scope;
    const char *owner;
    const char *legacy = nullptr;
};
constexpr Setting settingsTable[]{
    {"geometry", QMetaType::QByteArray, nullptr, Scope::Global, "Browser"},
    {"browser/splitterState", QMetaType::QByteArray, nullptr, Scope::Global, "Browser"},
    {"workspace/root", QMetaType::QString, "", Scope::Global, "Workspace"},
    {"spectroscopy/hfTable", QMetaType::QString, "", Scope::Workflow, "Spectroscopy"},
    {"spectroscopy/hfComposition", QMetaType::QString, "", Scope::Workflow, "Spectroscopy"},
    {"ui/language", QMetaType::QString, "zh_CN", Scope::Global, "Language", "language"},
    {"paths/last/data", QMetaType::QString, "", Scope::Global, "Browser", "lastDirectory"},
    {"paths/last/database", QMetaType::QString, "", Scope::Global, "Browser", "databaseDirectory"},
    {"paths/last/roi-input", QMetaType::QString, "", Scope::Workflow, "ROI", "roi/textImportDirectory"},
    {"paths/last/roi-schema", QMetaType::QString, "", Scope::Workflow, "ROI", "roi/jsonExportSourceDirectory"},
    {"paths/last/roi-output", QMetaType::QString, "", Scope::Workflow, "ROI", "roi/textExportDirectory"},
    {"paths/last/comparison", QMetaType::QString, "", Scope::Workflow, "Comparison"},
};
const Setting &setting(StateStore::Key key) { return settingsTable[int(key)]; }
const Setting &setting(StateStore::Directory directory) {
    return settingsTable[int(StateStore::Key::Language) + 1 + int(directory)];
}
QVariant readSetting(QSettings &store, const Setting &entry, const QVariant &fallback) {
    auto current = store.value(entry.key);
    if (entry.legacy && store.contains(entry.legacy)) {
        if (!current.isValid())
            current = store.value(entry.legacy);
        if (current.convert(QMetaType(entry.type))) {
            if (!store.contains(entry.key))
                store.setValue(entry.key, current);
            store.sync();
            if (store.status() == QSettings::NoError)
                store.remove(entry.legacy);
        }
    }
    if (current.isValid() && current.convert(QMetaType(entry.type)))
        return current;
    if (fallback.isValid())
        return fallback;
    return entry.type == QMetaType::QByteArray ? QVariant(QByteArray{}) : QVariant(QString::fromLatin1(entry.defaultString));
}
bool writeSetting(QSettings &store, const Setting &entry, QVariant value) {
    if (!store.isWritable() || !value.convert(QMetaType(entry.type)))
        return false;
    store.setValue(entry.key, value);
    store.sync();
    return store.status() == QSettings::NoError;
}
QSettings portableLanguage() {
    return QSettings(QDir(QCoreApplication::applicationDirPath())
                         .filePath(QCoreApplication::applicationName() + ".language.ini"), QSettings::IniFormat);
}
QSettings userLanguageIni() {
    return QSettings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(),
                     QCoreApplication::applicationName());
}
bool supportedLanguage(const QString &value) { return value == "zh_CN" || value == "en"; }
QString readLanguage(QSettings &store) {
    const auto value = readSetting(store, setting(StateStore::Key::Language), QString{}).toString();
    return supportedLanguage(value) ? value : QString{};
}
QMutex sampleMutex;
QString activeSampleFolder;
QString activeProjectFolder;
bool projectActive = false;
const void *sampleOwner = nullptr;

QString workspaceSubdirectory(SavePaths::Workflow workflow, SavePaths::Kind kind) {
    constexpr const char *folders[] = {"ROI", "spectroscopy", "imaging", "ixs"};
    return QString::fromLatin1(folders[int(workflow)]) + (kind == SavePaths::Kind::Config ? "/config" : "/results");
}
void makeDirectory(const QString &path) {
    if (!QDir().mkpath(path))
        fail(QCoreApplication::translate("WorkspacePaths", "无法创建工作区目录 %1。").arg(QDir::toNativeSeparators(path)));
}
bool exists(const QString &path) {
    const QFileInfo info(path);
    return info.exists() || info.isSymLink();
}
void requireNew(const QString &path) {
    if (path.trimmed().isEmpty() || exists(path))
        fail(QCoreApplication::translate("SavePaths", "输出已存在或路径无效，请选择新路径。\n%1").arg(path));
}
QString uuid() { return QUuid::createUuid().toString(QUuid::Id128); }
QString uniqueName(const QDir &folder, const QString &base, const QString &suffix) {
    const auto time = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz");
    QString name;
    do {
        name = base + '_' + time + '_' + uuid() + suffix;
    } while (exists(folder.filePath(name)));
    return name;
}
QString allocated(SavePaths::Workflow workflow, SavePaths::Kind kind, const QString &source, const QString &base,
                  const QString &suffix) {
    const auto workspace = SavePaths::outputRoot();
    if (workspace.isEmpty())
        return {};
    const auto root = SavePaths::root();
    if (!root.isEmpty() && !QFileInfo(root).isDir())
        fail(QCoreApplication::translate("WorkspacePaths", "工作文件夹不可用，请重新指定工作区。"));
    const auto folder = workspaceSubdirectory(workflow, kind);
    makeDirectory(QDir(workspace).filePath(folder));
    const auto stem = SavePaths::token(source, 52);
    const auto prefix = stem.isEmpty() ? QString{} : stem + '_';
    return folder + '/' + uniqueName(QDir(QDir(workspace).filePath(folder)), prefix + base, suffix);
}
QString savedPath(QWidget *parent, SavePaths::Workflow workflow, SavePaths::Kind kind, const QString &source,
                  const QString &title, const QString &name, const QString &filter, const QString &suggestion) {
    const QFileInfo info(name);
    const auto suffix = info.completeSuffix();
    try {
        const auto relative = SavePaths::uniqueFile(workflow, kind, QFileInfo(source.trimmed()).completeBaseName(),
                                                    info.baseName(), suffix);
        if (!relative.isEmpty())
            return QDir(SavePaths::outputRoot()).filePath(relative);
        return SavePaths::manualFile(parent, title, filter, suggestion.isEmpty() ? name : suggestion, suffix,
                                     kind == SavePaths::Kind::Config ? SavePaths::Existing::Confirm
                                                                     : SavePaths::Existing::Reject);
    } catch (const std::exception &error) {
        QMessageBox::warning(parent, title, QString::fromUtf8(error.what()));
        return {};
    }
}

using ConfigDoc::Type;
// Version 1 contains rectangular ROIs. Version 2 additionally admits pixel mask rows.
void migrateRectangularRois(QJsonObject &, int) {}
// v1 workspaces only contain a browser session. The UI opens that session
// as an unnamed sample without touching the original file.
void migrateBrowserSession(QJsonObject &, int) {}
void migrateSpectroscopy(QJsonObject &payload, int inputVersion) {
    if (inputVersion == 1) {
        auto group = payload;
        group["id"] = "legacy-default";
        group["name"] = "Default";
        payload["groups"] = QJsonArray{group};
        payload["active_group_id"] = "legacy-default";
        payload["sample_name"] = payload["sample_name"].toString();
    }
    auto groups = payload["groups"].toArray();
    for (qsizetype index = 0; index < groups.size(); ++index) {
        auto group = groups[index].toObject();
        if (!group.contains("scan_type"))
            group["scan_type"] = "xrs";
        groups[index] = group;
    }
    payload["groups"] = groups;
}
using Migration = void (*)(QJsonObject &, int);
constexpr Migration migration(Type type) {
    switch (type) {
    case Type::SpectroscopyConfig: return migrateSpectroscopy;
    case Type::RoiPlan: return migrateRectangularRois;
    case Type::Workspace: return migrateBrowserSession;
    default: return nullptr;
    }
}
constexpr auto legacySpectrum = "xri-spectroscopy-config";
constexpr auto legacyWorkspace = "xri-workspace";
void readLegacy() { qInfo("XRI: reading legacy save format (read-only)."); }

QString artifactSchema(const QString &path, ArtifactCatalog::Format format) {
    if (format == ArtifactCatalog::Format::Hdf5) {
        ImagingH5 file(path);
        for (const auto &group : {QStringLiteral("/"), QStringLiteral("/entry/bond/direct"),
                                  QStringLiteral("/entry/spectrum")}) {
            if (group != "/" && !file.contains(group))
                continue;
            for (const auto &[name, value] : HdfFile::inspect(path, group).attributes)
                if (name == "schema")
                    return value;
        }
        return {};
    }
    if (format != ArtifactCatalog::Format::Json)
        return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        fail(file.errorString());
    return QJsonDocument::fromJson(file.readAll()).object().value("schema").toString();
}
QString hashFile(const QString &path, const std::atomic_bool *stop) {
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly))
        fail(input.errorString());
    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!input.atEnd()) {
        if (stop)
            ImageUtil::cancel(*stop);
        const auto chunk = input.read(1024 * 1024);
        if (chunk.isEmpty() && input.error() != QFileDevice::NoError)
            fail(input.errorString());
        hash.addData(chunk);
    }
    return QString::fromLatin1(hash.result().toHex());
}
} // namespace

void StateStore::useIsolatedSettings(const QString &directory) {
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory);
}
QVariant StateStore::value(Key key, const QVariant &fallback) {
    QSettings store;
    return readSetting(store, setting(key), fallback);
}
bool StateStore::set(Key key, const QVariant &value) {
    QSettings store;
    return writeSetting(store, setting(key), value);
}
QString StateStore::lastDirectory(Directory key, const QString &fallback) {
    QSettings store;
    return readSetting(store, setting(key), fallback).toString();
}
void StateStore::setLastDirectory(Directory key, const QString &value) {
    QSettings store;
    writeSetting(store, setting(key), value);
}
QString StateStore::language() {
    auto portable = portableLanguage();
    auto ini = userLanguageIni();
    QSettings native;
    for (auto *store : {&portable, &ini, &native}) {
        const auto value = readLanguage(*store);
        if (!value.isEmpty())
            return value;
    }
    return QString::fromLatin1(setting(Key::Language).defaultString);
}
bool StateStore::saveLanguage(const QString &language) {
    if (!supportedLanguage(language))
        return false;
    const auto &entry = setting(Key::Language);
    auto portable = portableLanguage();
    if (!readLanguage(portable).isEmpty())
        return writeSetting(portable, entry, language);
    auto ini = userLanguageIni();
    if (readLanguage(ini).isEmpty()) {
        QSettings native;
        if (writeSetting(native, entry, language))
            return true;
    }
    return writeSetting(ini, entry, language) || writeSetting(portable, entry, language);
}

QString UiLanguage::preference() { return StateStore::language(); }
bool UiLanguage::savePreference(const QString &language) { return StateStore::saveLanguage(language); }

QString SavePaths::root() {
    QMutexLocker lock(&sampleMutex);
    return projectActive ? activeProjectFolder : StateStore::value(StateStore::Key::Workspace).toString();
}
QString SavePaths::outputRoot() {
    QMutexLocker lock(&sampleMutex);
    return sampleOwner ? activeSampleFolder : StateStore::value(StateStore::Key::Workspace).toString();
}
void SavePaths::setSampleDirectory(const void *owner, const QString &path) {
    QMutexLocker lock(&sampleMutex);
    projectActive = false;
    activeProjectFolder.clear();
    sampleOwner = owner;
    activeSampleFolder = path;
}
void SavePaths::setProjectDirectories(const void *owner, const QString &workspace, const QString &sample) {
    QMutexLocker lock(&sampleMutex);
    projectActive = true;
    activeProjectFolder = workspace;
    sampleOwner = owner;
    activeSampleFolder = sample;
}
void SavePaths::releaseSampleDirectory(const void *owner) {
    QMutexLocker lock(&sampleMutex);
    if (sampleOwner == owner) {
        projectActive = false;
        activeProjectFolder.clear();
        sampleOwner = nullptr;
        activeSampleFolder.clear();
    }
}
void SavePaths::setRoot(const QString &path) {
    const QFileInfo location(path);
    const auto folder = path.isEmpty() ? QString{} : location.canonicalFilePath();
    if (!path.isEmpty() && (!location.isDir() || folder.isEmpty()))
        fail(QCoreApplication::translate("WorkspacePaths", "请选择一个可用的工作文件夹。"));
    if (!StateStore::set(StateStore::Key::Workspace, folder))
        fail(QCoreApplication::translate("WorkspacePaths", "无法保存工作区设置。"));
    setSampleDirectory(nullptr, {});
}
QString SavePaths::directory(Workflow workflow, Kind kind) {
    const auto workspace = outputRoot();
    return workspace.isEmpty() ? QString{} : QDir(workspace).filePath(workspaceSubdirectory(workflow, kind));
}
QString SavePaths::token(QString text, qsizetype maxLength) {
    static const QRegularExpression unsafeName(QStringLiteral("[^\\p{L}\\p{M}\\p{N}_-]+"));
    static const QRegularExpression edges(QStringLiteral("^_+|_+$"));
    text.replace(unsafeName, "_").truncate(maxLength);
    if (!text.isEmpty() && text.back().isHighSurrogate())
        text.chop(1);
    return text.remove(edges);
}
QString SavePaths::uniqueFile(Workflow workflow, Kind kind, const QString &source, const QString &base,
                              const QString &suffix) {
    return allocated(workflow, kind, source, base, suffix.isEmpty() ? QString{} : '.' + suffix);
}
QString SavePaths::uniqueDirectory(Workflow workflow, Kind kind, const QString &source, const QString &role) {
    return allocated(workflow, kind, source, role, {});
}
QString SavePaths::derivedRoot(Derived kind) {
    constexpr const char *names[]{"roi-drafts", "calibration-cache", "geometry-cache"};
    const auto workspace = kind == Derived::RoiDraft ? outputRoot() : root();
    if (kind == Derived::RoiDraft && !workspace.isEmpty() &&
        (root().isEmpty() || QFileInfo(root()).isDir()) && QDir().mkpath(workspace))
        return QDir(workspace).filePath(QString::fromLatin1(names[int(kind)]));
    const auto base = QFileInfo(workspace).isDir() ? workspace
                                                   : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return base.isEmpty() ? QString{} : QDir(base).filePath(QString::fromLatin1(names[int(kind)]));
}
QString SavePaths::roiDraftPath(const QString &file, const QString &sampleId) {
    const auto directory = derivedRoot(Derived::RoiDraft);
    auto key = QFileInfo(file).canonicalFilePath().toUtf8();
    if (directory.isEmpty() || key.isEmpty())
        return {};
    // Unsaved samples can share a scan and the local draft directory.
    if (!sampleId.isEmpty() && outputRoot().isEmpty())
        key = sampleId.toUtf8() + '\0' + key;
    const auto hash = QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex();
    return QDir(directory).filePath(QString::fromLatin1(hash) + ".json");
}
QString SavePaths::spectrumPreviewDirectory() {
    static const FileCommit::ScratchDirectory previews;
    if (!previews.isValid())
        fail(QCoreApplication::translate("SampleCatalog", "无法创建项目谱线预览目录。"));
    return previews.path();
}
QString SavePaths::manualFile(QWidget *parent, const QString &title, const QString &filter,
                              const QString &suggestion, const QString &suffix, Existing existing) {
    QFileDialog picker(parent, title, suggestion, filter);
    picker.setAcceptMode(QFileDialog::AcceptSave);
    picker.setOption(QFileDialog::DontConfirmOverwrite, existing == Existing::Reject);
    picker.setDefaultSuffix(suffix);
    if (picker.exec() != QDialog::Accepted)
        return {};
    const auto path = picker.selectedFiles().constFirst();
    if (existing == Existing::Reject && exists(path)) {
        QMessageBox::critical(parent, title, QCoreApplication::translate("SavePaths", "输出已存在，请选择新路径。"));
        return {};
    }
    return path;
}
QString SavePaths::manualDirectory(QWidget *parent, const QString &title, const QString &suggestion) {
    return QFileDialog::getExistingDirectory(parent, title, suggestion);
}
QString SavePaths::saveConfigDialog(QWidget *parent, Workflow workflow, const QString &source, const QString &title,
                                    const QString &name, const QString &filter, const QString &suggestion) {
    return savedPath(parent, workflow, Kind::Config, source, title, name, filter, suggestion);
}
QString SavePaths::saveResultPath(QWidget *parent, Workflow workflow, const QString &source, const QString &title,
                                  const QString &name, const QString &filter, const QString &suggestion) {
    return savedPath(parent, workflow, Kind::Result, source, title, name, filter, suggestion);
}
QString SavePaths::newResultDirectory(const QString &parent, const QString &stem) {
    const QDir folder(parent);
    return folder.absoluteFilePath(uniqueName(folder, stem, {}));
}
QString SavePaths::saveResultDirectory(QWidget *parent, Workflow workflow, const QString &stem,
                                       const QString &title, const QString &parentSuggestion) {
    const auto relative = uniqueDirectory(workflow, Kind::Result, {}, stem);
    if (!relative.isEmpty())
        return QDir(outputRoot()).filePath(relative);
    const auto chosen = manualDirectory(parent, title, parentSuggestion);
    return chosen.isEmpty() ? QString{} : newResultDirectory(chosen, stem);
}
QString SavePaths::openResultDirectory(QWidget *parent, Workflow workflow, const QString &title, const QString &last) {
    return manualDirectory(parent, title, QFileInfo(last).isDir() ? last : directory(workflow, Kind::Result));
}

struct FileCommit::ScratchDirectory::Storage {
    explicit Storage(const QString &nameTemplate) : directory(nameTemplate) {}
    QTemporaryDir directory;
};
FileCommit::ScratchDirectory::ScratchDirectory(const QString &nameTemplate)
    : m_storage(std::make_unique<Storage>(nameTemplate.isEmpty() ? QDir::temp().filePath("xri-XXXXXX") : nameTemplate)) {
    // Some restricted Windows environments allow ordinary file writes to
    // TEMP but reject QTemporaryDir's private permissions. Only fall back for
    // transient work. Atomic output stages must stay beside their destination.
    if (nameTemplate.isEmpty() && !isValid()) {
        const auto cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        if (!cache.isEmpty() && QDir().mkpath(cache))
            m_storage = std::make_unique<Storage>(QDir(cache).filePath("xri-XXXXXX"));
    }
}
FileCommit::ScratchDirectory::~ScratchDirectory() = default;
bool FileCommit::ScratchDirectory::isValid() const { return m_storage->directory.isValid(); }
QString FileCommit::ScratchDirectory::filePath(const QString &name) const { return m_storage->directory.filePath(name); }
QString FileCommit::ScratchDirectory::path() const { return m_storage->directory.path(); }

void FileCommit::commitFile(const QString &finalPath, const Writer &writer) {
    commitBundle(finalPath, {}, [&](const QString &path, const QString &) { writer(path); });
}
void FileCommit::commitBundle(const QString &file, const QString &directory,
                              const std::function<void(const QString &, const QString &)> &writer) {
    const QFileInfo target(file);
    requireNew(file);
    if (!directory.isEmpty())
        requireNew(directory);
    makeDirectory(target.absolutePath());
    ScratchDirectory stage(target.absoluteDir().filePath(".staging-XXXXXX"));
    if (!stage.isValid())
        fail("Cannot stage output: " + file);
    const auto stagedFile = stage.filePath(target.fileName());
    const auto stagedDirectory = stage.filePath("artifacts");
    writer(stagedFile, stagedDirectory);
    if (!QFileInfo(stagedFile).isFile() || QFileInfo(stagedFile).isSymLink())
        fail("Writer did not produce the staged file: " + file);
    if (!directory.isEmpty() && (!QFileInfo(stagedDirectory).isDir() ||
                                  !QDir().rename(stagedDirectory, directory)))
        fail("Cannot publish result artifacts: " + directory);
    if (!QFile::rename(stagedFile, target.absoluteFilePath())) {
        if (!directory.isEmpty() && !QDir().rename(directory, stagedDirectory))
            QDir(directory).removeRecursively();
        fail("Cannot publish output: " + file);
    }
}
void FileCommit::commitDirectory(const QString &finalPath, const Writer &writer) {
    requireNew(finalPath);
    const QFileInfo target(QDir::cleanPath(finalPath));
    const auto final = target.absoluteFilePath();
    makeDirectory(target.absolutePath());
    QTemporaryDir stage(final + ".staging-XXXXXX");
    if (!stage.isValid())
        fail(stage.errorString());
    writer(stage.path());
    if (!QFileInfo(stage.path()).isDir() || !QDir().rename(stage.path(), final))
        fail("Cannot publish output directory: " + final);
    stage.setAutoRemove(false);
}
void FileCommit::writeBytes(const QString &path, const QByteArray &bytes) {
    replaceFile(path, [&](QIODevice &staged) {
        if (staged.write(bytes) != bytes.size())
            fail(path + ": " + staged.errorString());
    });
}
void FileCommit::replaceFile(const QString &path, const std::function<void(QIODevice &)> &writer) {
    QSaveFile staged(path);
    if (!staged.open(QIODevice::WriteOnly))
        fail(path + ": " + staged.errorString());
    writer(staged);
    if (!staged.commit())
        fail(path + ": " + staged.errorString());
}
void FileCommit::removeInvalidDirectory(const QString &path) {
    const QFileInfo info(path);
    ScratchDirectory obsolete(info.absoluteDir().filePath(".staging-XXXXXX"));
    if (!obsolete.isValid() || !QDir().rename(info.absoluteFilePath(), obsolete.filePath("invalid")))
        fail("Cannot remove invalid cached output: " + path);
}

QString ConfigDoc::schema(Type type) { return QString::fromLatin1(info(type).name); }
int ConfigDoc::version(Type type) { return info(type).version; }
QJsonObject ConfigDoc::envelope(Type type, QJsonObject payload) {
    if (type == Type::ImagingConfig || type == Type::ImagingResolved || type == Type::IxsConfig) {
        auto runtime = payload["runtime"].toObject();
        runtime.remove("output_dir");
        if (runtime.isEmpty())
            payload.remove("runtime");
        else
            payload["runtime"] = runtime;
    }
    payload["schema"] = schema(type);
    payload["version"] = version(type);
    return payload;
}
ConfigDoc::Document ConfigDoc::load(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        fail(path + ": " + file.errorString());
    auto data = file.readAll();
    if (data.startsWith("\xEF\xBB\xBF"))
        data.remove(0, 3);
    QJsonParseError error;
    const auto json = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError || !json.isObject())
        fail(path + ": " + error.errorString());
    return decode(json.object());
}
ConfigDoc::Document ConfigDoc::decode(QJsonObject payload) {
    const auto identifier = payload.take("schema");
    int inputVersion = payload.take("version").toInt();
    Type type = Type::ImagingConfig;
    bool legacy = false, found = false;
    for (int index = 0; index < int(Type::Count); ++index) {
        if (identifier == QLatin1String(info(Type(index)).name)) {
            type = Type(index);
            found = true;
            break;
        }
    }
    if (!found) {
        // TODO(v0.7): retire pre-envelope documents after configurations have been re-saved with their schemas.
        legacy = true;
        if (identifier == QLatin1String(legacySpectrum) && inputVersion >= 1 && inputVersion <= 3)
            type = Type::SpectroscopyConfig;
        else if (identifier.isUndefined() && payload.take("format") == QLatin1String(legacyWorkspace))
            type = Type::Workspace;
        else if (identifier.isUndefined() && payload["input"].isObject()) {
            type = payload.contains("direct") || payload.contains("bond_output_file") ||
                           payload.contains("bond_contrast_output_file") ? Type::IxsConfig : Type::ImagingConfig;
            inputVersion = 1;
        } else {
            fail("Unrecognized XRI configuration schema.");
        }
    }
    const auto rule = info(type);
    const auto migrate = migration(type);
    if (inputVersion < 1 || inputVersion > rule.version || (inputVersion != rule.version && !migrate))
        fail("Unsupported version for " + schema(type));
    if (inputVersion != rule.version)
        migrate(payload, inputVersion);
    if (legacy || inputVersion != rule.version)
        readLegacy();
    return {type, payload, legacy || inputVersion != rule.version};
}
void ConfigDoc::save(const QString &path, Type type, const QJsonObject &payload) {
    FileCommit::writeBytes(path, QJsonDocument(envelope(type, payload)).toJson());
}
QJsonObject ConfigDoc::resultPaths(const QJsonObject &payload, const QString &baseDirectory) {
    const auto records = payload["last_saved_results"].toObject();
    const QDir base(baseDirectory);
    QJsonObject absolute;
    for (auto it = records.constBegin(); it != records.constEnd(); ++it) {
        const auto path = it.value().toString().trimmed();
        if (!path.isEmpty())
            absolute[it.key()] = QDir::cleanPath(base.absoluteFilePath(path));
    }
    return absolute;
}

QString RunDirectory::manifestName() { return QStringLiteral("run.json"); }
QString RunDirectory::startedUtc() { return QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs); }
namespace {
const ArtifactCatalog::Artifact &runArtifact(const QString &workflow, const QString &relative,
                                             bool explicitBundleOutput = false) {
    if (const auto *entry = ArtifactCatalog::matchResultPath(workflow, relative, explicitBundleOutput))
        return *entry;
    fail(QCoreApplication::translate("RunDirectory", "未登记的产物 %1，请在 ArtifactCatalog 登记。").arg(relative));
}

QJsonObject artifactRecord(const QString &file, const QString &relative, const ArtifactCatalog::Artifact &entry,
                           const std::atomic_bool *stop) {
    const QFileInfo info(file);
    return {{"role", QString::fromLatin1(entry.role)}, {"path", relative},
            {"schema", artifactSchema(file, entry.format)}, {"bytes", info.size()}, {"sha256", hashFile(file, stop)}};
}

QJsonArray manifestFiles(const QString &directory, const QString &workflow, const QString &prefix,
                         const std::atomic_bool *stop) {
    const QDir root(directory);
    QStringList paths;
    QDirIterator files(directory, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (files.hasNext())
        paths.append(root.relativeFilePath(files.next()));
    paths.sort();
    QJsonArray artifacts;
    for (const auto &path : paths) {
        const auto relative = prefix + path;
        const auto &entry = runArtifact(workflow, relative);
        if (entry.manifest != ArtifactCatalog::Manifest::Excluded)
            artifacts.append(artifactRecord(root.filePath(path), relative, entry, stop));
    }
    return artifacts;
}

QJsonObject runRecord(const QString &workflow, const QString &started, RunDirectory::Status status,
                      const QString &error, const QJsonArray &artifacts) {
    constexpr const char *states[]{"completed", "failed", "cancelled"};
    return ConfigDoc::envelope(Type::Run, {{"workflow", workflow}, {"status", states[int(status)]},
                                           {"started_utc", started}, {"finished_utc", RunDirectory::startedUtc()},
                                           {"error", error}, {"artifacts", artifacts}});
}
} // namespace

QJsonObject RunDirectory::manifest(const QString &directory, const QString &workflow, const QString &started,
                                    Status status, const QString &error, const std::atomic_bool *stop) {
    const auto artifacts = status == Status::Completed ? manifestFiles(directory, workflow, {}, stop) : QJsonArray{};
    return runRecord(workflow, started, status, error, artifacts);
}

void RunDirectory::appendArtifacts(const QString &directory, const QStringList &relativePaths, const std::atomic_bool *stop) {
    if (relativePaths.isEmpty())
        return;
    const QDir root(directory);
    const auto manifestPath = root.filePath(manifestName());
    QLockFile lock(manifestPath + ".lock");
    if (!lock.tryLock(5000))
        fail("Could not lock run manifest: " + manifestPath);
    if (stop)
        ImageUtil::cancel(*stop);

    const auto doc = ConfigDoc::load(manifestPath);
    auto payload = doc.payload;
    if (doc.type != Type::Run || payload["status"] != "completed" || !payload["artifacts"].isArray())
        fail("Cannot append artifacts to an incomplete or invalid run: " + manifestPath);
    const auto workflow = payload["workflow"].toString();
    const auto previous = payload["artifacts"].toArray();
    QMap<QString, QJsonObject> records;
    for (const auto &value : previous) {
        const auto record = value.toObject();
        const auto relative = record["path"].toString();
        if (!ArtifactCatalog::validRelativePath(relative) || records.contains(relative))
            fail("Invalid result artifact path: " + relative);
        records.insert(relative, record);
    }
    auto prefix = root.canonicalPath();
    if (!prefix.endsWith('/'))
        prefix += '/';
    for (const auto &relative : relativePaths) {
        const auto &entry = runArtifact(workflow, relative);
        if (entry.manifest == ArtifactCatalog::Manifest::Excluded)
            fail("Cannot append excluded artifact: " + relative);
        const QFileInfo info(root.filePath(relative));
        if (!info.isFile() || info.isSymLink() || !info.canonicalFilePath().startsWith(prefix))
            fail("Missing or invalid result artifact: " + relative);
        records.insert(relative, artifactRecord(info.filePath(), relative, entry, stop));
    }
    QJsonArray updated;
    for (const auto &record : records)
        updated.append(record);
    if (stop)
        ImageUtil::cancel(*stop);
    if (updated != previous) {
        payload["artifacts"] = updated;
        ConfigDoc::save(manifestPath, Type::Run, payload);
    }
}

void RunDirectory::commit(const QString &destination, const QString &workflow, const FileCommit::Writer &writer,
                          const std::atomic_bool *stop) {
    const auto started = startedUtc();
    bool entered = false;
    try {
        FileCommit::commitDirectory(destination, [&](const QString &staged) {
            entered = true;
            writer(staged);
            if (stop)
                ImageUtil::cancel(*stop);
            const auto record = manifest(staged, workflow, started, Status::Completed, {}, stop);
            FileCommit::writeBytes(QDir(staged).filePath(manifestName()), QJsonDocument(record).toJson());
        });
    } catch (const std::exception &error) {
        if (entered && !exists(destination)) {
            try {
                FileCommit::commitDirectory(destination, [&](const QString &staged) {
                    const auto status = stop && stop->load() ? Status::Cancelled : Status::Failed;
                    const auto record = manifest(staged, workflow, started, status, QString::fromUtf8(error.what()));
                    FileCommit::writeBytes(QDir(staged).filePath(manifestName()), QJsonDocument(record).toJson());
                });
            } catch (const std::exception &manifestError) {
                qWarning("Could not write run failure manifest: %s", manifestError.what());
            }
        }
        throw;
    }
}

void RunDirectory::commitBundle(const QString &file, const QString &directory, const QString &workflow,
                                const std::function<void(const QString &, const QString &)> &writer,
                                const std::atomic_bool *stop) {
    const auto started = startedUtc();
    const auto finalFolder = QFileInfo(directory).fileName();
    bool entered = false;
    try {
        FileCommit::commitBundle(file, directory, [&](const QString &stagedFile, const QString &stagedDirectory) {
            entered = true;
            makeDirectory(stagedDirectory);
            writer(stagedFile, stagedDirectory);
            if (stop)
                ImageUtil::cancel(*stop);
            const auto relative = QFileInfo(file).fileName();
            const auto &entry = runArtifact(workflow, relative, true);
            QJsonArray artifacts{artifactRecord(stagedFile, relative, entry, stop)};
            const auto companions = manifestFiles(stagedDirectory, workflow, finalFolder + '/', stop);
            for (const auto &companion : companions)
                artifacts.append(companion);
            const auto record = runRecord(workflow, started, Status::Completed, {}, artifacts);
            FileCommit::writeBytes(QDir(stagedDirectory).filePath(manifestName()), QJsonDocument(record).toJson());
        });
    } catch (const std::exception &error) {
        if (entered && !exists(file) && !exists(directory)) {
            try {
                FileCommit::commitDirectory(directory, [&](const QString &staged) {
                    const auto status = stop && stop->load() ? Status::Cancelled : Status::Failed;
                    const auto record = manifest(staged, workflow, started, status, QString::fromUtf8(error.what()));
                    FileCommit::writeBytes(QDir(staged).filePath(manifestName()), QJsonDocument(record).toJson());
                });
            } catch (const std::exception &manifestError) {
                qWarning("Could not write run failure manifest: %s", manifestError.what());
            }
        }
        throw;
    }
}
QString RunDirectory::Result::path(const QString &relative, bool required) const {
    const auto full = QDir(directory).filePath(relative);
    if (legacy ? QFileInfo(full).isFile() : artifacts.contains(relative))
        return full;
    if (required)
        fail("Missing result artifact: " + relative);
    return {};
}
RunDirectory::Result RunDirectory::open(const QString &directory, const QString &workflow,
                                         const QString &legacyStatus) {
    return openAt(directory, manifestName(), workflow, legacyStatus);
}
RunDirectory::Result RunDirectory::openAt(const QString &directory, const QString &manifestPath,
                                           const QString &workflow, const QString &legacyStatus) {
    const QDir root(directory);
    const auto path = root.filePath(manifestPath);
    Result result{root.absolutePath(), {}, false};
    if (!exists(path)) {
        // TODO(v0.7): remove legacy probing once pre-manifest results are migrated.
        result.legacy = true;
        if (!legacyStatus.isEmpty()) {
            QFile legacy(root.filePath(legacyStatus));
            if (legacy.open(QIODevice::ReadOnly) &&
                !QJsonDocument::fromJson(legacy.readAll()).object()["completed"].toBool())
                fail("Legacy output is marked incomplete: " + directory);
        }
        readLegacy();
        return result;
    }
    const auto doc = ConfigDoc::load(path);
    const auto &record = doc.payload;
    if (doc.type != Type::Run || record["workflow"] != workflow || record["status"] != "completed" ||
        !record["artifacts"].isArray())
        fail("Run is incomplete or has an invalid manifest: " + path);
    const auto entries = record["artifacts"].toArray();
    for (const auto &value : entries) {
        const auto item = value.toObject();
        const auto name = item["path"].toString();
        if (name.isEmpty() || name == "." || name == ".." || name.startsWith("../") ||
            name.contains('\\') || QDir::isAbsolutePath(name) ||
            QDir::cleanPath(name) != name || result.artifacts.contains(name))
            fail("Invalid result artifact path: " + name);
        const QFileInfo artifact(root.filePath(name));
        if (!artifact.isFile() || artifact.isSymLink() || artifact.size() != item["bytes"].toInteger(-1) ||
            item["sha256"].toString().size() != 64)
            fail("Missing or invalid result artifact: " + name);
        result.artifacts[name] = item;
    }
    return result;
}
