#include "SampleStore.h"

#include "ImagingIO.h"
#include "Save.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QRegularExpression>
#include <QSet>
#include <QUuid>
#include <algorithm>
#include <memory>
#include <vector>

namespace SampleStore {
namespace {
using ImageUtil::fail;
QString tr(const char *text) {
    return QCoreApplication::translate("SampleStore", text);
}
QString key(const QString &path) {
    const auto normalized =
        QDir::cleanPath(QFileInfo(path).absoluteFilePath()).normalized(QString::NormalizationForm_C);
#ifdef Q_OS_WIN
    return normalized.toCaseFolded();
#else
    return normalized;
#endif
}
bool inside(const QString &folder, const QString &path) {
    const auto relative = QDir(folder).relativeFilePath(path);
    return !QDir::isAbsolutePath(relative) && !relative.startsWith("../") && relative != "..";
}
QByteArray digest(const QByteArray &bytes) {
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}
QByteArray read(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        fail(path + ": " + file.errorString());
    const auto bytes = file.readAll();
    if (file.error() != QFile::NoError)
        fail(path + ": " + file.errorString());
    return bytes;
}
ConfigDoc::Document load(const QString &path, QByteArray &revision) {
    const auto bytes = read(path);
    revision = digest(bytes);
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(bytes, &error);
    if (!doc.isObject())
        fail(tr("无法读取 JSON 文件 %1。").arg(path));
    return ConfigDoc::decode(doc.object());
}
struct Paths {
    QDir base;
    QString root;
    bool writing;
    QStringList sourceRoots;
    QString convert(const QString &value) const {
        if (value.isEmpty() || value.startsWith(":/"))
            return value;
        const auto path = QDir::fromNativeSeparators(value);
        if (writing && QDir::isAbsolutePath(path)) {
            for (const auto &source : sourceRoots) {
                const auto relative = QDir(source).relativeFilePath(path);
                if (relative == "." || relative.startsWith("samples/") || relative.startsWith("Data/"))
                    return base.relativeFilePath(QDir(root).filePath(relative));
            }
        }
        if (writing)
            return QDir::isAbsolutePath(path) && (inside(root, path) || inside(base.absolutePath(), path))
                       ? base.relativeFilePath(path)
                       : path;
        return QDir::cleanPath(base.absoluteFilePath(path));
    }
    QJsonValue map(const QJsonValue &value, const QString &field = {}, bool result = false) const {
        if (value.isArray()) {
            QJsonArray output;
            for (const auto &element : value.toArray())
                output.append(map(element, field, result));
            return output;
        }
        if (value.isObject()) {
            auto output = value.toObject();
            const bool plan = output.value("schema").toString() == ConfigDoc::schema(ConfigDoc::Type::RoiPlan);
            for (auto it = output.begin(); it != output.end(); ++it) {
                const bool reference = field == "last_saved_results" || (plan && it.key() == "source");
                it.value() = map(it.value(), it.key(), reference);
            }
            return output;
        }
        static const QSet<QString> paths{"path",
                                         "activeFile",
                                         "file",
                                         "elastic_file",
                                         "roi_file",
                                         "wide_file",
                                         "matrix_reference_file",
                                         "target_reference_file",
                                         "hf_table",
                                         "transmission_table",
                                         "air_blank_file",
                                         "sample_nxs",
                                         "calibration_nxs",
                                         "roi_table",
                                         "absolute_path",
                                         "archive_files",
                                         "scheme_path",
                                         "scan_path",
                                         "legacy_source_files",
                                         "detection_path",
                                         "geometry_table",
                                         "q_geometry",
                                         "elastic_scan_nxs",
                                         "verification_nxs",
                                         "blank_nxs",
                                         "cache_directory",
                                         "result_directory",
                                         "result_file",
                                         "volume_file",
                                         "active_roi",
                                         "source_path",
                                         "output_dir",
                                         "bond_output_file",
                                         "bond_contrast_output_file",
                                         "comparison_directory"};
        if (value.isString() && (result || paths.contains(field)))
            return convert(value.toString());
        return value;
    }
};
void checkBrowser(const QJsonValue &value) {
    const auto files = value.toObject().value("files");
    if (!files.isArray())
        fail(tr("数据浏览器的扫描清单无效。"));
    for (const auto &entry : files.toArray())
        if (entry.toObject().value("path").toString().trimmed().isEmpty())
            fail(tr("数据浏览器的扫描清单无效。"));
}

// Older projects stored a separate browser under each sample. Merge only
// imported files, never measurement inputs, and keep offline paths and views.
void collectProjectBrowser(Book &book) {
    if (std::none_of(book.samples.cbegin(), book.samples.cend(),
                     [](const Sample &sample) { return sample.state.contains("browser"); }))
        return;
    auto project = book.workspace.value("browser").toObject();
    QJsonArray files;
    QHash<QString, qsizetype> indices;
    auto active = project.value("activeFile").toString();
    const auto merge = [&](const QJsonObject &browser, bool prefer) {
        const auto current = browser.value("activeFile").toString();
        if (!current.isEmpty() && (prefer || active.isEmpty()))
            active = current;
        for (const auto &entry : browser.value("files").toArray()) {
            const auto item = entry.toObject();
            const auto id = key(item.value("path").toString());
            const auto found = indices.constFind(id);
            if (found == indices.cend()) {
                indices.insert(id, files.size());
                files.append(item);
            } else if (item.contains("view") && (prefer || !files.at(*found).toObject().contains("view"))) {
                files.replace(*found, item);
            }
        }
    };
    // A project edited by an older application may contain both layouts.
    // Keep the project order and views, then append previously unseen paths.
    merge(project, false);
    for (qsizetype i = 0; i < book.samples.size(); ++i)
        merge(book.samples[i].state.take("browser").toObject(), project.isEmpty() && i == book.active);
    project["files"] = files;
    project["activeFile"] = active;
    book.workspace["browser"] = project;
}

void checkSample(const Sample &sample) {
    if (sample.id.isEmpty() || sample.name.trimmed().isEmpty())
        fail(tr("样品缺少名称或标识。"));
    for (const auto *field : {"browser", "spectroscopy", "imaging", "ixs", "comparison", "air_image", "q_merge"})
        if (sample.state.contains(field) && !sample.state.value(field).isObject())
            fail(tr("样品「%1」中的 %2 数据无效。").arg(sample.name, field));
    if (sample.state.contains("roi") && !sample.state.value("roi").isArray())
        fail(tr("样品的 ROI 清单无效。"));
    for (const auto &item : sample.state.value("roi").toArray()) {
        const auto roi = item.toObject();
        if (roi["scan_path"].toString().trimmed().isEmpty() || !roi["plan"].isObject())
            fail(tr("样品的 ROI 清单无效。"));
    }
    if (sample.state.contains("browser"))
        checkBrowser(sample.state.value("browser"));
    if (sample.state.contains("spectroscopy")) {
        const auto spec = sample.state["spectroscopy"].toObject();
        if (!spec.value("measurements").isArray())
            fail(tr("样品的谱学测量清单无效。"));
        QSet<QString> ids, names;
        for (const auto &item : spec.value("measurements").toArray()) {
            const auto m = item.toObject();
            const auto id = m["id"].toString(), name = m["name"].toString().trimmed().toCaseFolded();
            if (id.isEmpty() || name.isEmpty() || ids.contains(id) || names.contains(name) ||
                !m["scans"].isArray() || !m["parameters"].isObject())
                fail(tr("样品的谱学测量清单无效。"));
            ids.insert(id);
            names.insert(name);
        }
        const auto active = spec["active_measurement_id"].toString();
        if (!active.isEmpty() && !ids.contains(active))
            fail(tr("当前测量不属于这个样品。"));
    }
}
Sample readSample(const QString &path, QJsonObject data, const QByteArray &revision) {
    Sample sample;
    sample.path = path;
    sample.revision = revision;
    sample.id = data.take("id").toString();
    sample.name = data.take("name").toString().trimmed();
    const Paths paths{QFileInfo(path).absoluteDir(), {}, false};
    sample.state = paths.map(data).toObject();
    checkSample(sample);
    return sample;
}
struct Write {
    QString path;
    QByteArray bytes, revision, before;
    bool existed = false;
    bool project = false;
};
Write sampleWrite(const Sample &sample, const QString &root) {
    checkSample(sample);
    auto data = sample.state;
    data["id"] = sample.id;
    data["name"] = sample.name;
    const Paths paths{QFileInfo(sample.path).absoluteDir(), root, true};
    const auto doc = ConfigDoc::envelope(ConfigDoc::Type::Sample, paths.map(data).toObject());
    return {sample.path, QJsonDocument(doc).toJson(), sample.revision, {}};
}
// Check every destination before changing the first file. Keep the original
// bytes for rollback if a later atomic publish fails (e.g. a full disk).
void publish(QList<Write> &writes, const std::function<void()> &commitProject = {}) {
    std::vector<std::unique_ptr<QLockFile>> locks;
    QSet<QString> targets;
    for (auto &item : writes) {
        const QFileInfo file(item.path);
        if (targets.contains(key(item.path)) || file.isSymLink() ||
            file.suffix().compare(item.project ? "xri" : "json", Qt::CaseInsensitive) != 0 ||
            !QDir().mkpath(file.absolutePath()))
            fail(tr("不能写入这个位置：%1").arg(item.path));
        targets.insert(key(item.path));
        auto lock = std::make_unique<QLockFile>(item.path + ".lock");
        if (!lock->tryLock(0))
            fail(tr("文件正被使用，请稍后再试：%1").arg(item.path));
        locks.push_back(std::move(lock));
        item.existed = QFileInfo::exists(item.path);
        if (item.existed) {
            if (item.revision.isEmpty())
                fail(tr("目标已存在，请选择新文件名：%1").arg(item.path));
            item.before = read(item.path);
            if (digest(item.before) != item.revision)
                fail(tr("文件已在其他窗口中更改，请另存副本：%1").arg(item.path));
        } else if (!item.revision.isEmpty()) {
            fail(tr("原文件已移动，请另存副本：%1").arg(item.path));
        }
    }
    if (commitProject) {
        commitProject();
        return;
    }
    qsizetype count = 0;
    try {
        for (auto &item : writes) {
            if (item.before != item.bytes)
                FileCommit::writeBytes(item.path, item.bytes);
            ++count;
        }
    } catch (...) {
        QStringList errors;
        while (count > 0) {
            const auto &item = writes.at(--count);
            if (item.before == item.bytes)
                continue;
            try {
                if (item.existed)
                    FileCommit::writeBytes(item.path, item.before);
                else if (!QFile::remove(item.path))
                    errors.append(item.path);
            } catch (...) {
                errors.append(item.path);
            }
        }
        if (!errors.isEmpty())
            fail(tr("保存失败，以下文件未能恢复：%1").arg(errors.join(", ")));
        throw;
    }
}
} // namespace

QString fileStem(const QString &name) {
    auto stem = SavePaths::token(name.normalized(QString::NormalizationForm_C), 48);
    static const QRegularExpression reserved("^(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])$",
                                             QRegularExpression::CaseInsensitiveOption);
    if (stem.isEmpty())
        stem = "sample";
    if (reserved.match(stem).hasMatch())
        stem.prepend('_');
    return stem;
}

Sample Sample::create(const QString &name) {
    return {QUuid::createUuid().toString(QUuid::Id128), name.trimmed(), {}, {}, {}, {}};
}
QString Sample::outputFolder() const {
    if (!folder.isEmpty())
        return folder;
    if (path.isEmpty())
        return {};
    const QFileInfo file(path);
    auto stem = file.completeBaseName();
    if (stem.endsWith(".sample", Qt::CaseInsensitive))
        stem.chop(7);
    if (stem.trimmed().isEmpty() || stem == "." || stem == "..")
        fail(tr("样品文件名无效。"));
    return file.absoluteDir().filePath(stem);
}
void Book::validate() const {
    if (samples.isEmpty() || active < 0 || active >= samples.size())
        fail(tr("缺少当前样品。"));
    if (workspace.contains("browser"))
        checkBrowser(workspace.value("browser"));
    QSet<QString> names, ids, files;
    if (!path.isEmpty())
        files.insert(key(path));
    for (const auto &sample : samples) {
        checkSample(sample);
        const auto name = sample.name.trimmed().normalized(QString::NormalizationForm_C).toCaseFolded();
        if (names.contains(name) || ids.contains(sample.id) ||
            (!sample.path.isEmpty() && files.contains(key(sample.path))))
            fail(tr("样品名称、标识或保存路径重复：%1").arg(sample.name));
        ids.insert(sample.id);
        names.insert(name);
        if (isProject() && !root.isEmpty()) {
            const auto directory = QDir(root).filePath("samples");
            const QFileInfo output(sample.folder);
            if (sample.folder.isEmpty() || key(output.absolutePath()) != key(directory) ||
                files.contains(key(sample.folder)) || QFileInfo(directory).isSymLink() || QFileInfo(directory).isJunction() ||
                output.isSymLink() || output.isJunction() ||
                (output.exists() && !output.isDir()))
                fail(tr("项目中的样品目录无效：%1").arg(sample.folder));
            files.insert(key(sample.folder));
        }
        if (!sample.path.isEmpty()) {
            files.insert(key(sample.path));
            const QFileInfo folder(sample.outputFolder());
            if (folder.isSymLink() || (folder.exists() && !folder.isDir()))
                fail(tr("样品结果目录不可用：%1").arg(folder.filePath()));
        }
    }
}

void Book::assignPaths() {
    if (root.isEmpty())
        return;
    if (isProject()) {
        const QDir directory(QDir(root).filePath("samples"));
        for (auto &sample : samples) {
            const auto leaf = sample.folder.isEmpty()
                ? fileStem(sample.name) + "_" + QString::fromLatin1(digest(sample.id.toUtf8()).toHex().left(8))
                : QFileInfo(sample.folder).fileName();
            sample.folder = directory.absoluteFilePath(leaf);
            sample.path.clear();
            sample.revision.clear();
        }
        return;
    }
    QSet<QString> taken;
    for (const auto &sample : std::as_const(samples))
        if (!sample.path.isEmpty())
            taken.insert(key(sample.path));
    const QDir folder(QDir(root).filePath("samples"));
    for (auto &sample : samples) {
        if (!sample.path.isEmpty())
            continue;
        const auto stem = fileStem(sample.name);
        for (int n = 1;; ++n) {
            const auto label = n == 1 ? stem : stem + "_" + QString::number(n);
            const auto candidate = folder.absoluteFilePath(label + ".sample.json");
            if (taken.contains(key(candidate)) || QFileInfo::exists(candidate) ||
                QFileInfo::exists(folder.filePath(label)))
                continue;
            sample.path = candidate;
            taken.insert(key(candidate));
            break;
        }
    }
}
void Book::relocate(const QString &newRoot) {
    if (!root.isEmpty() && !newRoot.isEmpty() && key(root) == key(newRoot))
        return;
    root = newRoot;
    path.clear();
    revision.clear();
    for (auto &sample : samples) {
        sample.path.clear();
        sample.revision.clear();
    }
    assignPaths();
}

Book Book::open(const QString &file) {
    Book book;
    const auto path = QFileInfo(file).absoluteFilePath();
    const QDir parent = QFileInfo(path).absoluteDir();
    QByteArray revision;
    auto doc = load(path, revision);
    auto &data = doc.payload;
    const Paths paths{parent, {}, false};
    const auto readComparison = [&] {
        if ((data.contains("comparison") && !data.value("comparison").isObject()) ||
            (data.contains("comparison_directory") && !data.value("comparison_directory").isString()))
            fail(tr("数据比较记录无效。"));
        book.comparison = paths.map(data.take("comparison")).toObject();
        // Opening the old project overview could insert a lone null "groups"
        // into an otherwise absent comparison. Never discard real comparison data.
        if (book.comparison.size() == 1 && book.comparison.value("groups").isNull())
            book.comparison = {};
        book.comparisonDirectory = paths.convert(data.take("comparison_directory").toString());
        book.comparing = data.take("show_comparison").toBool();
        book.browsing = data.take("browse_samples").toBool();
    };
    if (doc.type == ConfigDoc::Type::Project) {
        book.projectId = data.value("id").toString();
        book.projectName = data.value("name").toString().trimmed();
        if (book.projectId.isEmpty() || book.projectName.isEmpty() || !data["workspace"].isObject() ||
            !data["samples"].isArray() || !data["log"].isArray())
            fail(tr("项目清单不完整。"));
        book.path = path;
        book.revision = revision;
        book.workspace = paths.map(data["workspace"]).toObject();
        const auto leaf = book.workspace.take("directory").toString();
        const auto validLeaf = [](const QString &value) {
            return !value.isEmpty() && value != "." && value != ".." && !value.contains('/') &&
                   !value.contains('\\') && !value.contains(':') && !value.endsWith('.') &&
                   !value.endsWith(' ') && !value.contains(QChar::Null);
        };
        if (!validLeaf(leaf) || !leaf.endsWith(".data", Qt::CaseInsensitive))
            fail(tr("项目工作区目录无效。"));
        book.root = parent.absoluteFilePath(leaf);
        const QFileInfo rootInfo(book.root);
        if (rootInfo.isSymLink() || rootInfo.isJunction() || (rootInfo.exists() && !rootInfo.isDir()))
            fail(tr("项目工作区目录无效。"));
        book.log = data.value("log").toArray();
        for (const auto &event : std::as_const(book.log))
            if (!event.toObject()["message"].isString() || !event.toObject()["time"].isString())
                fail(tr("项目日志无效。"));
        const auto activeId = book.workspace["active_sample_id"].toString();
        book.active = -1;
        for (const auto &record : data.value("samples").toArray()) {
            auto entry = record.toObject();
            Sample sample;
            sample.id = entry.take("id").toString();
            sample.name = entry.take("name").toString().trimmed();
            const auto folder = entry.take("folder").toString();
            if (!validLeaf(folder))
                fail(tr("项目中的样品目录无效：%1").arg(folder));
            sample.folder = QDir(book.root).filePath("samples/" + folder);
            sample.state = paths.map(entry).toObject();
            if (sample.id == activeId)
                book.active = int(book.samples.size());
            book.samples.append(std::move(sample));
        }
        readComparison();
    } else if (doc.type == ConfigDoc::Type::Sample) {
        readComparison();
        book.samples.append(readSample(path, data, revision));
    } else if (doc.type == ConfigDoc::Type::Workspace && doc.legacy) {
        book.legacy = true;
        book.root = paths.convert(data.take("root").toString());
        if (book.root.isEmpty() || !QFileInfo(book.root).isDir())
            book.root = parent.absolutePath();
        auto sample = Sample::create(tr("样品 1"));
        sample.state["browser"] = paths.map(data);
        book.samples.append(sample);
        book.assignPaths();
    } else if (doc.type == ConfigDoc::Type::Workspace) {
        book.path = path;
        book.revision = revision;
        book.root = paths.convert(data["root"].toString());
        if (book.root.isEmpty())
            book.root = parent.absolutePath();
        book.active = -1;
        const auto activeId = data.value("active_sample_id").toString();
        const auto folder = QDir(book.root).filePath("samples");
        for (const auto &record : data.value("samples").toArray()) {
            const auto entry = record.toObject();
            const auto source = paths.convert(entry["path"].toString());
            const QFileInfo info(source);
            if (!source.endsWith(".sample.json", Qt::CaseInsensitive) || info.isSymLink() ||
                key(info.absolutePath()) != key(folder) || QFileInfo(folder).isSymLink())
                fail(tr("工作区中的样品路径无效：%1").arg(source));
            QByteArray stamp;
            const auto child = load(source, stamp);
            if (child.type != ConfigDoc::Type::Sample || child.payload.value("id") != entry.value("id"))
                fail(tr("工作区中的样品与文件不匹配：%1").arg(source));
            auto sample = readSample(source, child.payload, stamp);
            if (sample.id == activeId)
                book.active = int(book.samples.size());
            book.samples.append(std::move(sample));
        }
        readComparison();
    } else {
        fail(tr("请选择 XRI 项目或旧版工作区文件。"));
    }
    book.validate();
    if (book.isProject())
        collectProjectBrowser(book);
    return book;
}

void Book::startProject(const QString &name) {
    collectProjectBrowser(*this);
    previousRoots.clear();
    projectId = QUuid::createUuid().toString(QUuid::Id128);
    projectName = name.trimmed();
    path.clear();
    root.clear();
    revision.clear();
    for (auto &sample : samples) {
        sample.path.clear();
        sample.folder.clear();
        sample.revision.clear();
    }
}

void Book::record(const QString &message, const QString &sampleId) {
    const auto content = message.trimmed();
    if (content.isEmpty())
        return;
    QJsonObject item{{"time", QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
                     {"message", content}};
    if (!sampleId.isEmpty()) {
        item["sample_id"] = sampleId;
        for (const auto &sample : std::as_const(samples))
            if (sample.id == sampleId)
                item["sample"] = sample.name;
    }
    log.append(item);
}

QString Book::logText() const {
    QString result;
    for (const auto &value : log) {
        const auto item = value.toObject();
        const auto name = item["sample"].toString();
        result += item["time"].toString() + "  " + (name.isEmpty() ? QString{} : "[" + name + "]  ") +
                  item["message"].toString() + '\n';
    }
    return result;
}

QString Book::suggestedRoot(const QString &file) {
    const QFileInfo info(file);
    return info.absoluteDir().filePath(info.completeBaseName() + ".data");
}

namespace {
void copyWorkspace(const QDir &source, const QDir &target) {
    // Copy only project-managed outputs. Never follow links into beamline data.
    if (!source.exists() || QFileInfo(source.absolutePath()).isSymLink() || QFileInfo(source.absolutePath()).isJunction())
        return;
    if (!QDir().mkpath(target.absolutePath()))
        fail(tr("无法创建项目工作区：%1").arg(target.absolutePath()));
    for (const auto &item : source.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
        if (item.isSymLink() || item.isJunction() || item.fileName().endsWith(".lock"))
            continue;
        const auto to = target.filePath(item.fileName());
        if (item.isDir())
            copyWorkspace(QDir(item.absoluteFilePath()), QDir(to));
        else if (item.isFile() && !QFile::copy(item.absoluteFilePath(), to))
            fail(tr("无法复制项目结果：%1").arg(item.absoluteFilePath()));
    }
}
} // namespace

void Book::saveProject(const QString &file, const Prepare &prepare) {
    const QFileInfo target(file);
    if (file.trimmed().isEmpty() || target.suffix().compare("xri", Qt::CaseInsensitive) ||
        target.completeBaseName().trimmed().isEmpty() || target.isSymLink())
        fail(tr("请选择扩展名为 .xri 的项目文件。"));
    Book staged = *this;
    const bool existing = isProject() && !path.isEmpty() && key(path) == key(target.absoluteFilePath());
    if (!existing && target.exists())
        fail(tr("目标已存在，请选择新文件名：%1").arg(file));
    const QString oldRoot = !existing && isProject() ? root : QString{};
    if (!existing) {
        staged.projectId = QUuid::createUuid().toString(QUuid::Id128);
        staged.projectName = target.completeBaseName();
        staged.revision.clear();
        staged.root = suggestedRoot(file);
        if (QFileInfo::exists(staged.root) || QFileInfo(staged.root).isSymLink() ||
            (!oldRoot.isEmpty() && inside(oldRoot, staged.root)))
            fail(tr("请为新项目选择独立的工作区位置：%1").arg(staged.root));
    }
    staged.legacy = false;
    staged.path = target.absoluteFilePath();
    staged.assignPaths();
    staged.validate();
    collectProjectBrowser(staged);
    if (QFileInfo(staged.root).isSymLink() || QFileInfo(staged.root).isJunction())
        fail(tr("项目工作区目录无效。"));
    staged.workspace["active_sample_id"] = staged.samples.at(staged.active).id;
    staged.record(tr("保存项目 %1").arg(staged.projectName));
    if (!oldRoot.isEmpty())
        staged.previousRoots.prepend(oldRoot);
    QList<Write> writes{{staged.path, {}, staged.revision, {}, false, true}};
    const auto write = [&](const QString &manifest, const QString &work) {
        if (!QDir().mkpath(work))
            fail(tr("无法创建项目工作区：%1").arg(work));
        if (!oldRoot.isEmpty()) {
            for (const auto *folder : {"samples", "Data"})
                copyWorkspace(QDir(QDir(oldRoot).filePath(folder)), QDir(QDir(work).filePath(folder)));
        }
        if (prepare) {
            for (auto &sample : staged.samples)
                prepare(sample, QDir(work).filePath(QDir(staged.root).relativeFilePath(sample.outputFolder())));
            staged.validate();
        }
        QJsonObject layout = staged.workspace;
        layout["directory"] = QFileInfo(staged.root).fileName();
        QJsonArray records;
        for (const auto &sample : std::as_const(staged.samples)) {
            auto row = sample.state;
            row["id"] = sample.id;
            row["name"] = sample.name;
            row["folder"] = QFileInfo(sample.folder).fileName();
            records.append(row);
        }
        const QJsonObject project{{"id", staged.projectId}, {"name", staged.projectName},
                                  {"workspace", layout}, {"samples", records}, {"log", staged.log},
                                  {"comparison", staged.comparison}, {"comparison_directory", staged.comparisonDirectory},
                                  {"show_comparison", staged.comparing}, {"browse_samples", staged.browsing}};
        const Paths paths{target.absoluteDir(), staged.root, true, staged.previousRoots};
        const auto doc = ConfigDoc::envelope(ConfigDoc::Type::Project, paths.map(project).toObject());
        writes.front().bytes = QJsonDocument(doc).toJson(QJsonDocument::Compact);
        FileCommit::writeBytes(manifest, writes.front().bytes);
    };
    // Check for concurrent edits under the same lock before creating any
    // side files. New projects and copies stage both parts as one bundle.
    publish(writes, [&] {
        if (existing)
            write(staged.path, staged.root);
        else
            FileCommit::commitBundle(staged.path, staged.root, write);
        staged.logWarning.clear();
        // The embedded log is authoritative. A failed text export must never
        // invalidate a successful atomic project save.
        try {
            const auto logFile = QDir(staged.root).filePath("project.log");
            const auto heading = QByteArray("# XRI ") + staged.projectId.toUtf8() + '\n';
            if (QFileInfo(logFile).isSymLink() || (QFileInfo::exists(logFile) && !read(logFile).startsWith(heading)))
                fail(tr("项目已保存，未覆盖工作区内的其他日志文件。"));
            FileCommit::writeBytes(logFile, heading + staged.logText().toUtf8());
        } catch (const std::exception &error) {
            staged.logWarning = QString::fromUtf8(error.what());
        }
    });
    staged.revision = digest(writes.front().bytes);
    *this = std::move(staged);
}

void Book::saveWorkspace(const QString &file) {
    auto next = *this;
    const auto target = QFileInfo(file).absoluteFilePath();
    if (next.root.isEmpty() || (!next.path.isEmpty() && key(target) != key(next.path)))
        next.relocate(QFileInfo(target).absolutePath());
    if (next.path.isEmpty() || key(target) != key(next.path))
        next.revision.clear();
    next.path = target;
    next.assignPaths();
    next.validate();
    const Paths paths{QFileInfo(target).absoluteDir(), next.root, true};
    QList<Write> writes;
    QJsonArray index;
    const auto folder = QDir(next.root).filePath("samples");
    if (QFileInfo(folder).isSymLink())
        fail(tr("样品目录不能是链接。"));
    for (const auto &sample : std::as_const(next.samples)) {
        if (key(QFileInfo(sample.path).absolutePath()) != key(folder))
            fail(tr("样品文件必须放在工作区的 samples 目录内。"));
        writes.append(sampleWrite(sample, next.root));
        index.append(QJsonObject{{"id", sample.id}, {"path", paths.convert(sample.path)}});
    }
    QJsonObject manifest{{"root", paths.convert(next.root)},
                         {"samples", index},
                         {"active_sample_id", next.samples.at(next.active).id},
                         {"show_comparison", next.comparing}};
    if (!next.comparison.isEmpty())
        manifest["comparison"] = paths.map(next.comparison);
    if (!next.comparisonDirectory.isEmpty())
        manifest["comparison_directory"] = paths.convert(next.comparisonDirectory);
    if (next.browsing)
        manifest["browse_samples"] = true;
    const auto json = ConfigDoc::envelope(ConfigDoc::Type::Workspace, manifest);
    writes.append({target, QJsonDocument(json).toJson(), next.revision, {}});
    publish(writes);
    for (qsizetype i = 0; i < next.samples.size(); ++i)
        next.samples[i].revision = digest(writes.at(i).bytes);
    next.revision = digest(writes.last().bytes);
    next.legacy = false;
    *this = std::move(next);
}

void Book::saveSingle(const QString &file) {
    validate();
    auto sample = samples.at(active);
    const auto target = QFileInfo(file).absoluteFilePath();
    if (sample.path.isEmpty() || key(target) != key(sample.path))
        sample.revision.clear();
    sample.path = target;
    const QFileInfo folder(sample.outputFolder());
    if (folder.isSymLink() || (folder.exists() && !folder.isDir()))
        fail(tr("样品结果目录不可用：%1").arg(folder.filePath()));
    // A cross-sample comparison belongs to the workspace, not a sample copy.
    if (!isWorkspace()) {
        if (!comparison.isEmpty())
            sample.state["comparison"] = comparison;
        sample.state["show_comparison"] = comparing;
        if (!comparisonDirectory.isEmpty())
            sample.state["comparison_directory"] = comparisonDirectory;
        if (browsing)
            sample.state["browse_samples"] = true;
    }
    QList<Write> writes{sampleWrite(sample, QFileInfo(target).absolutePath())};
    publish(writes);
    if (!isWorkspace() || key(samples.at(active).path) == key(target)) {
        sample.revision = digest(writes.first().bytes);
        if (!isWorkspace()) {
            sample.state.remove("comparison");
            sample.state.remove("show_comparison");
            sample.state.remove("comparison_directory");
            sample.state.remove("browse_samples");
        }
        samples[active] = std::move(sample);
    }
}
} // namespace SampleStore
