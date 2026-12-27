#include "SpectrumImport.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QHash>
#include <QSet>
#include <QTextStream>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace compare {
namespace {
const QRegularExpression nearColumn(QStringLiteral("^([A-Z]{2}(?:-[A-E][1-3])?)_(input|background_[a-zA-Z0-9_]+|corrected)$"));
const QRegularExpression moduleName(QStringLiteral("^[A-Z]{2}$"));
const QRegularExpression crystalName(QStringLiteral("^[A-Z]{2}-[A-E][1-3]$"));
const QRegularExpression crystalFile(QStringLiteral("^([A-Z]{2}-[A-E][1-3])_data\\.txt$"),
                                     QRegularExpression::CaseInsensitiveOption);
const QString infoName = QStringLiteral("spectrum_info.json");
const QString runName = QStringLiteral("run.json");
const QString stackName = QStringLiteral("spectrum_data.txt");
const QString crystalTable = QStringLiteral("spectrum_all_data.txt");

struct Momentum {
    std::optional<double> q, dq;
};

struct DirectoryInfo {
    SourceSnapshot metadata;
    QHash<QString, Momentum> momentum;
};

QHash<QString, Momentum> readMomentum(const QDir &directory) {
    QFile file(directory.filePath("spectrum_rois.txt"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    QTextStream stream(&file);
    const auto header = stream.readLine().split('\t');
    const auto label = header.indexOf("crystal"), enabled = header.indexOf("add");
    auto q = header.indexOf("q_ave_A^-1"), dq = header.indexOf("dq_ave_A^-1");
    if (q < 0)
        q = header.indexOf("q_ave");
    if (dq < 0)
        dq = header.indexOf("dq_ave");
    if (label < 0 || q < 0)
        return {};
    QHash<QString, Momentum> result;
    QSet<QString> seen;
    while (!stream.atEnd()) {
        const auto fields = stream.readLine().split('\t');
        const auto crystal = fields.value(label).trimmed();
        if (!crystalName.match(crystal).hasMatch() || (enabled >= 0 && fields.value(enabled).trimmed() != "1"))
            continue;
        if (seen.contains(crystal)) {
            result.remove(crystal);
            continue;
        }
        seen.insert(crystal);
        const auto number = [&fields](qsizetype column) -> std::optional<double> {
            bool ok = false;
            const double value = fields.value(column).toDouble(&ok);
            if (ok && std::isfinite(value) && value >= 0)
                return value;
            return {};
        };
        result.insert(crystal, Momentum{number(q), number(dq)});
    }
    return result;
}

QJsonObject readObject(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 16 * 1024 * 1024)
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

void readMetadata(const QDir &directory, SourceSnapshot &source) {
    auto fields = readObject(directory.filePath(infoName));
    const auto run = readObject(directory.filePath(runName));
    if (run.value("schema").toString() == "xri.run" && run.value("status").toString() == "completed") {
        source.level = MetadataLevel::Complete;
        auto metadata = run.value("metadata").toObject();
        for (auto it = metadata.begin(); it != metadata.end(); ++it)
            fields.insert(it.key(), it.value());
        for (auto it = run.begin(); it != run.end(); ++it)
            fields.insert(it.key(), it.value());
    } else if (!fields.isEmpty()) {
        source.level = MetadataLevel::Partial;
    }
    source.edge = fields.value("edge_group").toString().trimmed();
    source.sample = fields.value("sample_name").toString().trimmed();
    const auto step = fields.value("energy_step_eV");
    if (step.isDouble() && step.toDouble() > 0)
        source.step = step.toDouble();
    const auto xrs = fields.value("normalize_xrs"), elastic = fields.value("normalize_elastic");
    if (xrs.isBool())
        source.normalizeXrs = xrs.toBool();
    if (elastic.isBool())
        source.normalizeElastic = elastic.toBool();
    for (const auto &module : fields.value("modules").toArray())
        if (module.isString())
            source.modules.append(module.toString());
    static const QRegularExpression scanName(QStringLiteral("^(\\d+)(?:_scan_\\d{8,})?(?:_(\\d+))?$"),
                                              QRegularExpression::CaseInsensitiveOption);
    for (const auto &scan : fields.value("scans").toArray()) {
        const auto path = scan.toObject().value("file").toString().replace('\\', '/');
        const auto match = scanName.match(QFileInfo(path).completeBaseName().trimmed());
        if (match.hasMatch()) {
            auto id = match.captured(1);
            if (!match.captured(2).isEmpty())
                id += '_' + match.captured(2);
            source.scans.append(id);
        }
    }
}

struct Candidate { QFileInfo file; bool direct; };

void enumerate(const QDir &dir, int depth, QVector<Candidate> &files) {
    for (const auto &file : dir.entryInfoList(QDir::Files | QDir::NoSymLinks, QDir::Name))
        files.append({file, false});
    if (depth > 0)
        for (const auto &sub : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name))
            enumerate(QDir(sub.absoluteFilePath()), depth - 1, files);
}

QString sampleFrom(const QFileInfo &file, const ImportRow &row, bool standard) {
    if (standard) {
        QStringList ids;
        for (const auto &scan : row.source.scans) {
            const auto id = scan.section('_', 0, 0);
            if (!ids.contains(id))
                ids.append(id);
        }
        if (!row.source.sample.isEmpty())
            return ids.size() < 2 ? row.source.sample : row.source.sample + " · " + ids.join('+');
        if (!ids.isEmpty())
            return ids.join('+');
        return SpectrumFile::displayName(file.absoluteDir().filePath(stackName));
    }
    if (!row.source.sample.isEmpty())
        return row.source.sample;
    if (row.product == Product::Stack || row.product == Product::External)
        return SpectrumFile::displayName(file.absoluteFilePath());
    static const QRegularExpression nearSuffix(QStringLiteral("_near_edge(?:_.*)?$"), QRegularExpression::CaseInsensitiveOption);
    return file.completeBaseName().remove(nearSuffix);
}

QString inferredEdge(const QString &name, Range range) {
    static const std::pair<const char *, double> edges[]{
        {"C_K", 284}, {"O_K", 532}, {"N_K", 401}, {"Si_L23", 100}, {"Ni_L23", 853}
    };
    QString closest;
    double distance = 21;
    for (const auto &[edge, energy] : edges) {
        const auto gap = std::max({range.low - energy, energy - range.high, 0.});
        if (gap > 20)
            continue;
        const QRegularExpression named(QStringLiteral("(?:^|[^A-Za-z0-9])%1(?:$|[^A-Za-z0-9])").arg(edge),
            QRegularExpression::CaseInsensitiveOption);
        if (named.match(name).hasMatch())
            return QString::fromLatin1(edge);
        if (gap < distance) {
            closest = QString::fromLatin1(edge);
            distance = gap;
        } else if (gap == distance) {
            closest.clear();
        }
    }
    return closest;
}

void stampSource(SourceSnapshot &source, const QFileInfo &file) {
    source.path = file.canonicalFilePath();
    if (source.path.isEmpty())
        source.path = file.absoluteFilePath();
    source.modified = file.lastModified();
    source.size = file.size();
    QFile input(source.path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (input.open(QIODevice::ReadOnly) && hash.addData(&input))
        source.sha256 = hash.result().toHex();
}

QVector<ImportRow> stackRows(ImportRow row) {
    row.columns = row.spectrum.channels;
    selectImportChannel(row, row.spectrum.defaultChannel.isEmpty() ? row.columns.value(0) : row.spectrum.defaultChannel);
    if (!row.error.isEmpty())
        return {row};
    QList<int> modules;
    for (int i = 0; i < row.columns.size(); ++i)
        if (moduleName.match(row.columns[i]).hasMatch())
            modules.append(i);
    if (modules.isEmpty())
        return {row};
    const auto intensity = row.columns.indexOf(row.spectrum.defaultChannel);
    if (intensity < 0) {
        row.error = QCoreApplication::translate("SpectrumImport", "有模组列但缺少 Intensity。");
        return {row};
    }
    const auto &data = row.spectrum;
    for (qsizetype i = 0; i < data.energy.size(); ++i) {
        double sum = 0;
        for (const int column : modules)
            sum += data.values[column][i];
        const double total = data.values[intensity][i];
        if (!std::isfinite(sum) || std::abs(sum - total) > 1e-7 * std::max({1., std::abs(sum), std::abs(total)})) {
            row.error = QCoreApplication::translate("SpectrumImport", "模组强度之和与 Intensity 不一致（%1 eV）。")
                .arg(data.energy[i], 0, 'g', 10);
            return {row};
        }
    }

    QVector<ImportRow> result{row};
    for (const int index : modules) {
        auto module = row;
        module.product = Product::Module;
        module.defaultChecked = false;
        module.columns = {data.channels[index]};
        selectImportChannel(module, data.channels[index]);
        result.append(std::move(module));
    }
    return result;
}

QVector<ImportRow> externalRows(ImportRow row) {
    if (!row.error.isEmpty())
        return {row};
    const auto &data = row.spectrum;
    const auto primary = data.defaultChannel.isEmpty() ? data.channels.value(0) : data.defaultChannel;
    QVector<ImportRow> result;
    for (const auto &channel : data.channels) {
        auto trace = row;
        trace.columns = {channel};
        trace.column = channel;
        trace.defaultChecked = channel == primary;
        trace.name = data.channels.size() == 1 ? row.sampleHint : QStringLiteral("%1 · %2").arg(row.sampleHint, channel);
        result.append(std::move(trace));
    }
    return result;
}

void setCrystal(ImportRow &row, const QString &label, const DirectoryInfo &directory) {
    row.source.crystal = label;
    row.source.module = moduleFor(label);
    const auto momentum = directory.momentum.value(label);
    row.source.q = momentum.q;
    row.source.dq = momentum.dq;
}

QVector<ImportRow> crystalRows(ImportRow row, const QString &individual, const DirectoryInfo &directory) {
    if (!individual.isEmpty()) {
        setCrystal(row, individual, directory);
        row.columns = {row.spectrum.defaultChannel};
        selectImportChannel(row, row.spectrum.defaultChannel);
        if (row.column.isEmpty() && row.error.isEmpty())
            row.error = QCoreApplication::translate("SpectrumImport", "单晶体谱缺少 Intensity。");
        return {row};
    }
    const auto &channels = row.spectrum.channels;
    if (channels.isEmpty() || !std::all_of(channels.cbegin(), channels.cend(),
                                           [](const QString &label) { return crystalName.match(label).hasMatch(); })) {
        if (row.error.isEmpty())
            row.error = QCoreApplication::translate("SpectrumImport", "逐晶体总表应使用 HB-A1 等晶体列名。");
        return {row};
    }
    QVector<ImportRow> result;
    for (const auto &label : channels) {
        auto crystal = row;
        setCrystal(crystal, label, directory);
        crystal.columns = {label};
        selectImportChannel(crystal, label);
        result.append(std::move(crystal));
    }
    return result;
}

QVector<ImportRow> inspect(const Candidate &candidate, QHash<QString, DirectoryInfo> &directories,
                           const NativeSpectrumReader &nativeReader) {
    const auto &file = candidate.file;
    ImportRow row;
    row.name = file.fileName();
    row.source.path = file.absoluteFilePath();
    if (!file.isFile()) {
        row.error = QCoreApplication::translate("SpectrumImport", "源文件缺失。");
        return {row};
    }
    if (row.name.compare(infoName, Qt::CaseInsensitive) == 0 || row.name.compare(runName, Qt::CaseInsensitive) == 0)
        return {};
    const bool summary = row.name.compare(stackName, Qt::CaseInsensitive) == 0;
    const auto extension = file.suffix().toLower();
    const bool hdf = extension == "h5" || extension == "hdf5";
    SourceSnapshot nativeSource;
    auto native = candidate.direct && hdf && nativeReader
        ? nativeReader(file.absoluteFilePath(), nativeSource) : std::nullopt;
    const bool table = row.name.compare(crystalTable, Qt::CaseInsensitive) == 0 ||
        (native && !native->channels.isEmpty() &&
         std::all_of(native->channels.cbegin(), native->channels.cend(),
                     [](const QString &label) { return crystalName.match(label).hasMatch(); }));
    const auto individual = crystalFile.match(row.name).captured(1).toUpper();
    static const QSet<QString> spectralTables{"txt", "csv", "dat", "tsv", "xy", "xmu", "xdi", "spec", "out"};
    const bool text = spectralTables.contains(extension);
    const auto header = native ? QStringList{"Energy Transfer (eV)"} + native->channels :
        (!hdf && (candidate.direct || text)) ? SpectrumFile::header(file.absoluteFilePath()) : QStringList{};
    const bool energyFirst = !header.isEmpty() && SpectrumFile::isEnergyColumn(header.front());
    const bool near = (text || candidate.direct) && energyFirst && header.size() > 1 &&
        std::all_of(header.cbegin() + 1, header.cend(), [](const QString &field) { return nearColumn.match(field).hasMatch(); });
    if (near) {
        row.product = Product::NearEdge;
    } else if (table || !individual.isEmpty()) {
        row.product = Product::Crystal;
    } else if (summary) {
        row.product = Product::Stack;
    } else if ((candidate.direct || text) && std::any_of(header.cbegin(), header.cend(), SpectrumFile::isEnergyColumn)) {
        row.product = Product::External;
    } else if (extension == "json" || hdf) {
        row.product = Product::Attachment;
        row.source.path = file.canonicalFilePath();
        row.source.modified = file.lastModified();
        row.source.size = file.size();
        return {row};
    } else {
        return {row};
    }

    const auto parent = file.absolutePath();
    auto directory = directories.constFind(parent);
    if (directory == directories.cend()) {
        DirectoryInfo info;
        readMetadata(file.absoluteDir(), info.metadata);
        info.momentum = readMomentum(file.absoluteDir());
        directory = directories.insert(parent, std::move(info));
    }
    // A reference file placed beside an XRI result need not be from the same acquisition.
    if (native) {
        row.source = std::move(nativeSource);
        if (table && row.name.compare("spectra.h5", Qt::CaseInsensitive) == 0) {
            const auto sample = row.source.sample;
            const auto edge = row.source.edge;
            row.source = directory->metadata;
            if (!sample.isEmpty())
                row.source.sample = sample;
            if (!edge.isEmpty())
                row.source.edge = edge;
        }
    } else if (row.product != Product::External)
        row.source = directory->metadata;
    else
        row.source.external = true;
    stampSource(row.source, file);
    row.spectrum = native ? std::move(*native) : SpectrumFile::read(row.source.path, true);
    row.error = row.spectrum.error;
    if (row.error.isEmpty() && row.source.sha256.isEmpty())
        row.error = QCoreApplication::translate("SpectrumImport", "无法计算来源文件的 SHA256。");
    const QFileInfo finished(row.source.path);
    if (row.error.isEmpty() && (row.source.modified != finished.lastModified() || row.source.size != finished.size()))
        row.error = QCoreApplication::translate("SpectrumImport", "读取期间来源文件已变化，请重新导入。");

    row.sampleHint = native && !row.source.sample.isEmpty() ? row.source.sample :
                     sampleFrom(file, row, summary || table || !individual.isEmpty());
    if (const auto range = row.range())
        row.edgeHint = inferredEdge(row.sampleHint, *range);
    if (row.product == Product::Stack)
        return stackRows(std::move(row));
    if (table || near || row.product == Product::External)
        row.spectrum.warnings.removeAll(QCoreApplication::translate("SpectrumFile", "缺少 Intensity，请选择数值通道。"));
    if (row.product == Product::External)
        return externalRows(std::move(row));
    if (row.product == Product::Crystal)
        return crystalRows(std::move(row), individual, *directory);

    QVector<ImportRow> result;
    QStringList groups;
    for (const auto &field : header.mid(1)) {
        const auto group = groupFor(field);
        if (!groups.contains(group))
            groups.append(group);
    }
    for (const auto &group : groups) {
        auto series = row;
        series.source.detectorGroup = group;
        if (crystalName.match(group).hasMatch())
            setCrystal(series, group, *directory);
        for (const auto &field : std::as_const(row.spectrum.channels))
            if (groupFor(field) == group)
                series.columns.append(field);
        const auto corrected = group + "_corrected";
        const auto input = group + "_input";
        selectImportChannel(series, series.columns.contains(corrected) ? corrected : series.columns.contains(input) ? input : QString{});
        if (series.column.isEmpty() && series.error.isEmpty())
            series.error = QCoreApplication::translate("SpectrumImport", "缺少 corrected 和 input 列。");
        result.append(std::move(series));
    }
    return result;
}
}

SourceSnapshot resultMetadata(const QString &directory) {
    SourceSnapshot source;
    readMetadata(QDir(directory), source);
    return source;
}

SourceSnapshot sourceSnapshot(const QString &path) {
    SourceSnapshot source;
    stampSource(source, QFileInfo(path));
    return source;
}

QString sourceWarning(const SourceSnapshot &source) {
    if (source.crystalConflict)
        return QCoreApplication::translate("SpectrumImport", "与 spectrum_all_data.txt 中的同名晶体数据不同。");
    return {};
}

bool sameMetadata(const SourceSnapshot &previous, const SourceSnapshot &current) {
    // Compare the selected channel and sidecar records. A manually assigned edge
    // has no corresponding value in the original metadata.
    const bool sameEdge = previous.edge == current.edge || (previous.edgeConfirmed && current.edge.isEmpty());
    return sameEdge && previous.external == current.external && previous.sample == current.sample && previous.level == current.level &&
           previous.detectorGroup == current.detectorGroup && previous.quantity == current.quantity &&
           previous.module == current.module && previous.crystal == current.crystal &&
           previous.q == current.q && previous.dq == current.dq && previous.step == current.step &&
           previous.normalizeXrs == current.normalizeXrs && previous.normalizeElastic == current.normalizeElastic &&
           previous.modules == current.modules && previous.scans == current.scans;
}

QString moduleFor(const QString &channel) {
    return moduleName.match(channel).hasMatch() || crystalName.match(channel).hasMatch() ? channel.left(2) : QString{};
}

void selectImportChannel(ImportRow &row, const QString &channel) {
    row.column = channel;
    auto &source = row.source;
    source.quantity = quantityFor(channel);
    if (row.product == Product::NearEdge) {
        row.name = QStringLiteral("%1 · %2 %3").arg(row.sampleHint, source.detectorGroup, source.quantity).trimmed();
        return;
    }
    if (row.product != Product::Crystal) {
        source.module = moduleFor(channel);
        source.crystal.clear();
        source.q.reset();
        source.dq.reset();
    }
    const auto &label = source.crystal.isEmpty() ? source.module : source.crystal;
    row.name = label.isEmpty() ? row.sampleHint : QStringLiteral("%1 · %2").arg(row.sampleHint, label);
}

QVector<ImportRow> inspectImports(const QStringList &paths, const std::function<void(int, int)> &progress,
                                  const NativeSpectrumReader &nativeReader) {
    QVector<Candidate> candidates;
    for (const auto &path : paths) {
        const QFileInfo file(path);
        if (file.isDir() && !file.isSymLink())
            enumerate(QDir(file.absoluteFilePath()), 3, candidates);
        else
            candidates.append({file, true});
    }
    QHash<QString, int> indexByPath;
    QVector<Candidate> unique;
    for (const auto &candidate : std::as_const(candidates)) {
        const auto path = candidate.file.canonicalFilePath();
        const auto indexed = indexByPath.constFind(path);
        if (path.isEmpty() || indexed == indexByPath.cend()) {
            if (!path.isEmpty())
                indexByPath.insert(path, int(unique.size()));
            unique.append(candidate);
        } else if (candidate.direct) {
            unique[*indexed].direct = true;
        }
    }
    // Resolve matching exports only within their own result directory. A direct
    // selection never adds unrequested files, even if a sibling table exists.
    QHash<QString, DirectoryInfo> directories;
    QSet<QString> summaries;
    QHash<QString, qsizetype> tableColumns;
    QVector<ImportRow> rows, modules, crystals, individual, other;
    for (int i = 0; i < unique.size(); ++i) {
        const auto &candidate = unique[i];
        const auto name = candidate.file.fileName();
        const auto directory = candidate.file.absolutePath();
        for (auto &row : inspect(candidate, directories, nativeReader)) {
            if (row.product == Product::Stack && name.compare(stackName, Qt::CaseInsensitive) == 0) {
                if (row.error.isEmpty())
                    summaries.insert(directory);
                rows.append(std::move(row));
            } else if (row.product == Product::Module) {
                modules.append(std::move(row));
            } else if (row.product == Product::Crystal) {
                if (name.compare(crystalTable, Qt::CaseInsensitive) == 0) {
                    if (row.error.isEmpty())
                        tableColumns.insert(directory + '/' + row.source.crystal, crystals.size());
                    crystals.append(std::move(row));
                } else {
                    individual.append(std::move(row));
                }
            } else {
                (candidate.direct ? rows : other).append(std::move(row));
            }
        }
        if (progress)
            progress(i + 1, int(unique.size()));
    }
    for (auto &row : individual) {
        const auto directory = QFileInfo(row.source.path).absolutePath();
        const auto match = tableColumns.constFind(directory + '/' + row.source.crystal);
        if (match != tableColumns.cend() && row.error.isEmpty()) {
            const auto &fromTable = crystals.at(*match);
            if (fingerprint(row.spectrum, row.column) == fingerprint(fromTable.spectrum, fromTable.column))
                continue;
            row.source.crystalConflict = true;
            row.name += QCoreApplication::translate("SpectrumImport", "（单文件）");
            row.defaultChecked = false;
        }
        crystals.append(std::move(row));
    }
    for (auto &row : crystals)
        if (summaries.contains(QFileInfo(row.source.path).absolutePath()))
            row.defaultChecked = false;
    rows.append(std::move(modules));
    rows.append(std::move(crystals));
    rows.append(std::move(other));
    return rows;
}

std::optional<Range> ImportRow::range() const {
    if (spectrum.energy.size() > 1)
        return Range{spectrum.energy.first(), spectrum.energy.last()};
    return {};
}

QByteArray fingerprint(const SpectrumFile &spectrum, const QString &channel) {
    const auto column = spectrum.channels.indexOf(channel);
    if (column < 0 || column >= spectrum.values.size() || spectrum.energy.size() != spectrum.values[column].size())
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray block;
    block.reserve(65536);
    const auto append = [&](double number) {
        if (number == 0)
            number = 0;
        quint64 bits = 0;
        static_assert(sizeof(bits) == sizeof(number));
        std::memcpy(&bits, &number, sizeof(bits));
        bits = qToLittleEndian(bits);
        block.append(reinterpret_cast<const char *>(&bits), sizeof(bits));
        if (block.size() >= 65536) {
            hash.addData(block);
            block.clear();
        }
    };
    for (qsizetype row = 0; row < spectrum.energy.size(); ++row) {
        append(spectrum.energy[row]);
        append(spectrum.values[column][row]);
    }
    hash.addData(block);
    return hash.result().toHex();
}

QString quantityFor(const QString &channel) { return nearColumn.match(channel).captured(2); }
QString groupFor(const QString &channel) { return nearColumn.match(channel).captured(1); }

QString metadataLabel(MetadataLevel level) {
    switch (level) {
    case MetadataLevel::Complete: return QCoreApplication::translate("SpectrumImport", "完整");
    case MetadataLevel::Partial: return QCoreApplication::translate("SpectrumImport", "部分");
    case MetadataLevel::Inferred: return QCoreApplication::translate("SpectrumImport", "推断");
    }
    return {};
}

QString i0Warning() {
    return QCoreApplication::translate("SpectrumImport", "组内序列的 I0 归一化设置不同，面积归一化不能消除其形状差异");
}

bool mixedI0(const QVector<SourceSnapshot> &sources) {
    std::optional<bool> xrs, elastic;
    for (const auto &source : sources) {
        if ((xrs && source.normalizeXrs && xrs != source.normalizeXrs) ||
            (elastic && source.normalizeElastic && elastic != source.normalizeElastic))
            return true;
        if (source.normalizeXrs)
            xrs = source.normalizeXrs;
        if (source.normalizeElastic)
            elastic = source.normalizeElastic;
    }
    return false;
}
} // namespace compare
