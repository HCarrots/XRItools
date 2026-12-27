#include "SampleCatalog.h"
#include "HdfFile.h"
#include "ImagingIO.h"
#include "SpectrumProcessing.h"
#include "SpectroscopySession.h"
#include "Save.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <algorithm>

namespace {
using Kind = SampleCatalog::Kind;
QString tr(const char *message) {
    return QCoreApplication::translate("SampleCatalog", message);
}
QString pathKey(const QString &path) {
    auto name = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
#ifdef Q_OS_WIN
    name = name.toCaseFolded();
#endif
    return name;
}
struct Hint {
    QString sample, measurement;
};
struct HdfInfo {
    Hint hint;
    int channels = 0;
    bool corrected = false, background = false;
};
// Only inspect the small header and labels here. Detector frames and spectral
// matrices are never read during a directory scan.
std::optional<HdfInfo> hdfInfo(const QString &path) {
    const SpectrumHdfLayout layout;
    ImagingH5 file(path);
    if (!file.contains(layout.energy) || !file.contains(layout.labels) || !file.contains(layout.intensity))
        return std::nullopt;
    HdfInfo info;
    info.corrected = file.contains("/entry/spectrum/corrected");
    info.background = info.corrected && file.contains("/entry/spectrum/background");
    info.channels =
        int(file.strings(layout.labels, 256).size()) * (1 + int(info.corrected) + int(info.background));
    if (file.contains("/entry/spectrum/processing_json")) {
        const auto object =
            QJsonDocument::fromJson(file.text("/entry/spectrum/processing_json").toUtf8()).object();
        info.hint = {object.value("sample_name").toString().trimmed(),
                     object.value("edge_group").toString().trimmed()};
    }
    return info;
}
Hint filenameHint(const QFileInfo &file, Kind kind) {
    static const QRegularExpression stamp("_\\d{8}_\\d{6}_\\d{3}_[a-fA-F0-9]{8,}$");
    static const QRegularExpression suffix("_(?:raw|near_edge|spectrum)$",
                                           QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression edge("^(.+)_([A-Z][a-z]?_(?:K|[LMNOP][1-9]{1,3}))$");
    const bool standard = kind == Kind::Crystals || kind == Kind::Total || kind == Kind::Air;
    auto name = standard ? file.dir().dirName() : file.completeBaseName();
    if (standard && name.compare("stack", Qt::CaseInsensitive) == 0) {
        auto parent = file.dir();
        if (parent.cdUp())
            name = parent.dirName();
    }
    name.remove(stamp).remove(suffix);
    const auto match = edge.match(name);
    if (match.hasMatch())
        return {match.captured(1), match.captured(2)};
    return {name, {}};
}
} // namespace

std::optional<compare::SpectrumFile> SampleCatalog::readHdf(const QString &path,
                                                            compare::SourceSnapshot &source) {
    compare::SpectrumFile file;
    try {
        const auto info = hdfInfo(path);
        if (!info)
            return std::nullopt;
        source.sample = info->hint.sample;
        source.edge = info->hint.measurement;
        if (!source.sample.isEmpty() || !source.edge.isEmpty())
            source.level = compare::MetadataLevel::Partial;
        SpectrumHdfLayout layout;
        const auto input = SpectrumProcessing::load(path, layout);
        file.energy = input.energyEv;
        const auto append = [&](const ProcessedSpectrum &spectrum, const QString &suffix) {
            if (file.energy != spectrum.energyEv || input.crystals.keys() != spectrum.crystals.keys())
                throw std::runtime_error(tr("读取期间能量轴或晶体列表发生变化。").toStdString());
            for (auto it = spectrum.crystals.cbegin(); it != spectrum.crystals.cend(); ++it) {
                file.channels.append(it.key() + suffix);
                file.values.append(it.value());
            }
        };
        if (info->corrected) {
            layout.intensity = "/entry/spectrum/corrected";
            append(SpectrumProcessing::load(path, layout), "_corrected");
            append(input, "_input");
            if (info->background) {
                layout.intensity = "/entry/spectrum/background";
                append(SpectrumProcessing::load(path, layout), "_background_total");
            }
            // Match the components available in the text export, including
            // different models used by different measurements.
            static const QRegularExpression component("^background_[A-Za-z0-9_]+$");
            const auto children = HdfFile::children(path, "/entry/spectrum");
            for (const auto &node : children) {
                if (!node.numeric || node.dims.size() != 2 || node.name == "background_total" ||
                    !component.match(node.name).hasMatch())
                    continue;
                layout.intensity = node.path;
                append(SpectrumProcessing::load(path, layout), "_" + node.name);
            }
        } else {
            append(input, {});
        }
        file.defaultChannel = file.channels.value(0);
        QVector<double> spacing;
        for (qsizetype i = 1; i < file.energy.size(); ++i)
            spacing.append(file.energy[i] - file.energy[i - 1]);
        std::sort(spacing.begin(), spacing.end());
        if (!spacing.isEmpty())
            file.step = 0.5 * spacing[(spacing.size() - 1) / 2] + 0.5 * spacing[spacing.size() / 2];
    } catch (const std::exception &error) {
        file = {};
        file.error = QString::fromUtf8(error.what());
    }
    return file;
}

SampleCatalog SampleCatalog::scan(const QString &root, const QList<SampleStore::Sample> &active,
                                  const std::atomic_bool &cancel) {
    SampleCatalog catalog;
    QSet<QString> files, names, ids, documents;
    QSet<QString> embedded;
    QHash<QString, Hint> hints;
    QHash<QString, QString> folders;
    QHash<QString, compare::SourceSnapshot> metadata;
    const auto remember = [&](const SampleStore::Sample &sample) {
        if (ids.contains(sample.id))
            return;
        ids.insert(sample.id);
        names.insert(sample.name);
        if (!sample.path.isEmpty())
            documents.insert(pathKey(sample.path));
        if (!sample.outputFolder().isEmpty())
            folders.insert(pathKey(sample.outputFolder()), sample.name);
        const auto spec = sample.state.value("spectroscopy").toObject();
        for (const auto &measurement : spec.value("measurements").toArray()) {
            const auto record = measurement.toObject();
            const auto results = record.value("last_saved_results").toObject();
            const Hint hint{sample.name, record.value("name").toString()};
            const auto add = [&](const QString &path) {
                if (path.isEmpty())
                    return;
                files.insert(path);
                if (!hints.contains(pathKey(path)))
                    hints.insert(pathKey(path), hint);
            };
            const auto raw = results.value("raw").toString();
            if (!raw.isEmpty())
                add(QDir(raw).filePath("spectrum_data.txt"));
            add(results.value("near_edge_text").toString());
            add(results.value("near_edge_hdf5").toString());
            const auto session = record["session"].toObject();
            if (session.value("has_raw").toBool() && !cancel.load()) {
                try {
                    const auto identity = sample.id.toUtf8() + '\0' + record["id"].toString().toUtf8();
                    const auto suffix = QCryptographicHash::hash(identity, QCryptographicHash::Sha256).toHex().left(16);
                    const auto cache = SavePaths::spectrumPreviewDirectory();
                    const auto tables = SpectroscopySession::comparisonTables(session, QDir(cache).filePath(suffix));
                    for (const auto &table : tables) {
                        embedded.insert(pathKey(table));
                        add(table);
                    }
                } catch (const std::exception &error) {
                    catalog.warnings.append(hint.sample + " · " + hint.measurement + " · " + QString::fromUtf8(error.what()));
                }
            }
        }
    };
    for (const auto &sample : active)
        remember(sample);

    if (!root.isEmpty()) {
        const QFileInfo folder(root);
        if (!folder.isDir() || !folder.isReadable())
            catalog.warnings.append(tr("目录不可用：%1").arg(QDir::toNativeSeparators(root)));
        else {
            const QStringList patterns{"*.xri", "*.sample.json", "*.txt", "*.csv", "*.tsv",
                                       "*.dat", "*.xy", "*.xmu", "*.xdi", "*.spec", "*.out", "*.h5", "*.hdf5"};
            catalog.directories.append(folder.absoluteFilePath());
            QDirIterator it(root, patterns,
                            QDir::Files | QDir::AllDirs | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                            QDirIterator::Subdirectories);
            while (!cancel.load() && it.hasNext()) {
                const auto file = it.nextFileInfo();
                if (file.isDir()) {
                    // Bound OS notification handles on large beamline archives.
                    // F5 and every visit still enumerate the whole tree.
                    if (catalog.directories.size() < 256)
                        catalog.directories.append(file.absoluteFilePath());
                    continue;
                }
                if (!file.fileName().endsWith(".sample.json", Qt::CaseInsensitive) &&
                    !file.fileName().endsWith(".xri", Qt::CaseInsensitive)) {
                    files.insert(file.absoluteFilePath());
                    continue;
                }
                if (documents.contains(pathKey(file.absoluteFilePath())))
                    continue;
                try {
                    const auto book = SampleStore::Book::open(file.absoluteFilePath());
                    if (book.isProject() || !book.isWorkspace())
                        for (const auto &sample : book.samples)
                            remember(sample);
                } catch (const std::exception &error) {
                    catalog.warnings.append(file.fileName() + " · " + QString::fromUtf8(error.what()));
                }
            }
        }
    }

    static const QRegularExpression crystal("^[a-z]{2}-[a-e][123]_data\\.txt$",
                                            QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression corrected("^[A-Z]{2}(?:-[A-E][1-3])?_(?:input|corrected|background_.+)$");
    QSet<QString> seen;
    for (const auto &path : std::as_const(files)) {
        if (cancel.load())
            return {};
        const QFileInfo file(path);
        const auto key = pathKey(path);
        if (seen.contains(key))
            continue;
        seen.insert(key);
        const auto name = file.fileName().toLower();
        const bool total = name == "spectrum_data.txt";
        const bool hdf = name.endsWith(".h5") || name.endsWith(".hdf5");
        std::optional<HdfInfo> info;
        QString hdfError;
        if (hdf) {
            // The raw export contains the same crystal matrix in two formats.
            if (name == "spectra.h5" && file.dir().exists("spectrum_all_data.txt") && !hints.contains(key))
                continue;
            if (file.isFile()) {
                try {
                    info = hdfInfo(path);
                } catch (const std::exception &error) {
                    hdfError = QString::fromUtf8(error.what());
                }
            }
            if (!info && !hints.contains(key) && !name.contains("_near_edge") && name != "spectra.h5")
                continue;
        }
        const bool crystals =
            name == "spectrum_all_data.txt" || crystal.match(name).hasMatch() || (info && !info->corrected);
        const bool nearEdge = name.contains("_near_edge") || (info && info->corrected);
        const auto header = hdf ? QStringList{} : compare::SpectrumFile::header(path);
        const bool spectrum =
            info ? info->channels > 0
                 : (header.size() >= 2 &&
                    std::any_of(header.cbegin(), header.cend(), compare::SpectrumFile::isEnergyColumn));
        if (!spectrum && !total && !crystals && !nearEdge && !hints.contains(key))
            continue;
        Entry entry;
        entry.embedded = embedded.contains(key);
        entry.path = file.absoluteFilePath();
        entry.kind = total                        ? Kind::Total
                     : crystals                   ? Kind::Crystals
                     : name == "spectrum_air.txt" ? Kind::Air
                     : (nearEdge || (header.size() > 1 && corrected.match(header.at(1)).hasMatch()))
                         ? Kind::NearEdge
                         : Kind::Reference;
        entry.modified = file.lastModified();
        if (!file.isFile())
            entry.issue = tr("文件缺失");
        else if (!file.isReadable())
            entry.issue = tr("无法读取");
        else if (!hdfError.isEmpty())
            entry.issue = hdfError;
        else if (!spectrum)
            entry.issue = tr("缺少能量列或信号列");
        else
            entry.channels = info ? info->channels : int(header.size()) - 1;
        auto hint = hints.value(key);
        if (hint.sample.isEmpty()) {
            auto parent = file.absoluteDir();
            while (!folders.isEmpty()) {
                hint.sample = folders.value(pathKey(parent.absolutePath()));
                if (!hint.sample.isEmpty() || !parent.cdUp())
                    break;
            }
        }
        if (info) {
            if (hint.sample.isEmpty())
                hint.sample = info->hint.sample;
            if (hint.measurement.isEmpty())
                hint.measurement = info->hint.measurement;
        }
        if (entry.kind != Kind::Reference && (!hdf || name == "spectra.h5")) {
            const auto dir = file.absolutePath();
            if (!metadata.contains(dir))
                metadata.insert(dir, compare::resultMetadata(dir));
            const auto &result = metadata[dir];
            if (hint.sample.isEmpty())
                hint.sample = result.sample;
            if (hint.measurement.isEmpty())
                hint.measurement = result.edge;
            entry.scan = result.scans.join(", ");
        }
        const auto fallback = filenameHint(file, entry.kind);
        entry.sample = hint.sample.isEmpty() ? fallback.sample : hint.sample;
        entry.measurement = hint.measurement.isEmpty() ? fallback.measurement : hint.measurement;
        if (entry.sample.isEmpty())
            entry.sample = file.completeBaseName();
        names.insert(entry.sample);
        catalog.entries.append(std::move(entry));
    }
    catalog.samples = names.values();
    catalog.samples.sort(Qt::CaseInsensitive);
    // Repeated processing of the same scan often writes identical filenames
    // to different subfolders. Show the shortest distinguishing directory suffix.
    QHash<QString, QList<int>> repeats;
    for (int i = 0; i < catalog.entries.size(); ++i) {
        const auto &e = catalog.entries.at(i);
        if (e.embedded)
            continue;
        repeats[QStringList{e.sample, e.measurement, e.scan, QFileInfo(e.path).fileName()}.join(QChar(0))]
            .append(i);
    }
    for (const auto &group : std::as_const(repeats)) {
        if (group.size() < 2)
            continue;
        auto pending = group;
        for (int depth = 1; !pending.isEmpty() && !cancel.load(); ++depth) {
            QHash<QString, int> counts;
            for (const int i : std::as_const(pending)) {
                auto &e = catalog.entries[i];
                e.variant = e.path.section('/', -depth - 1, -2);
                ++counts[e.variant];
            }
            pending.removeIf([&](int i) {
                const auto &e = catalog.entries.at(i);
                return counts.value(e.variant) == 1 || depth >= e.path.count('/');
            });
        }
    }
    std::sort(catalog.entries.begin(), catalog.entries.end(), [](const Entry &a, const Entry &b) {
        if (a.kind != b.kind)
            return a.kind < b.kind;
        if (a.modified != b.modified)
            return a.modified > b.modified;
        return a.path < b.path;
    });
    return catalog;
}
