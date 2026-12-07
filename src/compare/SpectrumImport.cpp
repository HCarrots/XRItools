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
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace compare {
namespace {
const QRegularExpression nearColumn(QStringLiteral("^([A-Z]{2})_(input|background_polynomial|background_total|corrected)$"));
const QString infoName = QStringLiteral("spectrum_info.json");
const QString runName = QStringLiteral("run.json");
const QString stackName = QStringLiteral("spectrum_data.txt");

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
}

struct Candidate { QFileInfo file; bool direct; };

void enumerate(const QDir &dir, int depth, QVector<Candidate> &files) {
    for (const auto &file : dir.entryInfoList(QDir::Files | QDir::NoSymLinks, QDir::Name))
        files.append({file, false});
    if (depth > 0)
        for (const auto &sub : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name))
            enumerate(QDir(sub.absoluteFilePath()), depth - 1, files);
}

QString sampleFrom(const QFileInfo &file, Product product) {
    if (product == Product::Stack && file.fileName().compare(stackName, Qt::CaseInsensitive) == 0)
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

QVector<ImportRow> inspect(const Candidate &candidate) {
    const auto &file = candidate.file;
    ImportRow row;
    row.name = file.fileName();
    row.source.path = file.absoluteFilePath();
    if (!file.isFile()) {
        row.error = QCoreApplication::translate("SpectrumImport", "源文件缺失。");
        return {row};
    }
    if (file.fileName().compare(infoName, Qt::CaseInsensitive) == 0 ||
        file.fileName().compare(runName, Qt::CaseInsensitive) == 0)
        return {};
    const auto header = SpectrumFile::header(file.absoluteFilePath());
    const bool energyFirst = !header.isEmpty() && SpectrumFile::isEnergyColumn(header.front());
    const bool near = file.suffix().compare("txt", Qt::CaseInsensitive) == 0 && energyFirst && header.size() > 1 &&
        std::all_of(header.cbegin() + 1, header.cend(), [](const QString &field) { return nearColumn.match(field).hasMatch(); });
    if (near) {
        row.product = Product::NearEdge;
    } else if ((energyFirst && file.fileName().compare(stackName, Qt::CaseInsensitive) == 0) ||
               (candidate.direct && std::any_of(header.cbegin(), header.cend(), SpectrumFile::isEnergyColumn))) {
        row.product = Product::Stack;
    } else if (file.suffix().compare("json", Qt::CaseInsensitive) == 0 || file.suffix().compare("h5", Qt::CaseInsensitive) == 0) {
        row.product = Product::Attachment;
        row.source.path = file.canonicalFilePath();
        row.source.modified = file.lastModified();
        row.source.size = file.size();
        return {row};
    } else {
        return {row};
    }

    row.source = sourceSnapshot(file.absoluteFilePath());
    readMetadata(file.absoluteDir(), row.source);
    row.spectrum = SpectrumFile::read(row.source.path, true);
    row.error = row.spectrum.error;
    if (row.error.isEmpty() && row.source.sha256.isEmpty())
        row.error = QCoreApplication::translate("SpectrumImport", "无法计算来源文件的 SHA256。");
    const QFileInfo finished(row.source.path);
    if (row.error.isEmpty() && (row.source.modified != finished.lastModified() || row.source.size != finished.size()))
        row.error = QCoreApplication::translate("SpectrumImport", "读取期间来源文件已变化，请重新导入。");
    if (row.error.isEmpty() && row.product == Product::Stack) {
        const auto intensity = row.spectrum.channels.indexOf(row.spectrum.defaultChannel);
        QList<int> modules;
        static const QRegularExpression moduleName(QStringLiteral("^[A-Z]{2}$"));
        for (int i = 0; i < row.spectrum.channels.size(); ++i) {
            const auto &channel = row.spectrum.channels[i];
            if (moduleName.match(channel).hasMatch())
                modules.append(i);
        }
        if (!modules.isEmpty()) {
            if (intensity < 0) {
                row.error = QCoreApplication::translate("SpectrumImport", "有模组列但缺少 Intensity。");
            } else for (qsizetype i = 0; i < row.spectrum.energy.size(); ++i) {
                double sum = 0;
                for (const int column : modules)
                    sum += row.spectrum.values[column][i];
                const double total = row.spectrum.values[intensity][i];
                if (!std::isfinite(sum) || std::abs(sum - total) > 1e-7 * std::max({1., std::abs(sum), std::abs(total)})) {
                    row.error = QCoreApplication::translate("SpectrumImport", "模组强度之和与 Intensity 不一致（%1 eV）。")
                        .arg(row.spectrum.energy[i], 0, 'g', 10);
                    break;
                }
            }
        }
    }
    const QString base = sampleFrom(file, row.product);
    row.sampleHint = row.source.sample.isEmpty() ? base : row.source.sample;
    if (const auto range = row.range())
        row.edgeHint = inferredEdge(base, *range);
    if (row.product == Product::Stack) {
        row.name = row.source.sample.isEmpty() ? SpectrumFile::displayName(file.absoluteFilePath()) : row.source.sample;
        row.columns = row.spectrum.channels;
        row.column = row.spectrum.defaultChannel.isEmpty() ? row.columns.value(0) : row.spectrum.defaultChannel;
        return {row};
    }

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
        for (const auto &field : row.spectrum.channels)
            if (groupFor(field) == group)
                series.columns.append(field);
        const auto corrected = group + "_corrected";
        const auto input = group + "_input";
        series.column = series.columns.contains(corrected) ? corrected : series.columns.contains(input) ? input : QString{};
        if (series.column.isEmpty() && series.error.isEmpty())
            series.error = QCoreApplication::translate("SpectrumImport", "缺少 corrected 和 input 列。");
        series.source.quantity = quantityFor(series.column);
        series.name = QStringLiteral("%1 · %2 %3").arg(series.sampleHint, group, series.source.quantity).trimmed();
        result.append(std::move(series));
    }
    return result;
}
}

SourceSnapshot sourceSnapshot(const QString &path) {
    const QFileInfo file(path);
    SourceSnapshot source;
    source.path = file.canonicalFilePath();
    if (source.path.isEmpty())
        source.path = file.absoluteFilePath();
    source.modified = file.lastModified();
    source.size = file.size();
    QFile input(source.path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (input.open(QIODevice::ReadOnly) && hash.addData(&input))
        source.sha256 = hash.result().toHex();
    return source;
}

QVector<ImportRow> inspectImports(const QStringList &paths, const std::function<void(int, int)> &progress) {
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
    QVector<ImportRow> rows;
    for (int i = 0; i < unique.size(); ++i) {
        rows.append(inspect(unique[i]));
        if (progress)
            progress(i + 1, int(unique.size()));
    }
    return rows;
}

std::optional<Range> ImportRow::range() const {
    if (spectrum.energy.size() > 1)
        return Range{spectrum.energy.first(), spectrum.energy.last()};
    return {};
}

QByteArray fingerprint(const SpectrumFile &spectrum, const QString &channel) {
    const auto column = spectrum.channels.indexOf(channel);
    if (column < 0 || spectrum.energy.size() != spectrum.values[column].size())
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
