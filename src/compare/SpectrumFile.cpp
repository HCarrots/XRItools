#include "SpectrumFile.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace compare {
namespace {
QString columnKey(QString name) {
    static const QRegularExpression spaces(QStringLiteral("\\s+"));
    return name.remove(spaces).toCaseFolded();
}

bool isEnergyKey(const QString &key) {
    return key == QStringLiteral("energytransfer(ev)") || key == QStringLiteral("energy(ev)") ||
        key == QStringLiteral("energytransfer") || key == QStringLiteral("energy") ||
        key == QStringLiteral("能量") || key == QStringLiteral("能量(ev)") || key == QStringLiteral("能量损失(ev)");
}

QStringList readHeader(QFile &file) {
    constexpr qint64 maximumHeader = 65536;
    const auto prefix = file.peek(maximumHeader);
    const auto newline = prefix.indexOf('\n');
    const auto nul = prefix.indexOf('\0');
    if ((nul >= 0 && (newline < 0 || nul < newline)) || (newline < 0 && prefix.size() == maximumHeader))
        return {};
    auto header = QString::fromUtf8(file.readLine()).split(QLatin1Char('\t'));
    if (header.first().startsWith(QChar::ByteOrderMark))
        header.first().remove(0, 1);
    return header;
}
}

bool SpectrumFile::hasHeader(const QString &path) {
    const auto fields = header(path);
    return std::any_of(fields.cbegin(), fields.cend(), isEnergyColumn);
}

QStringList SpectrumFile::header(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    auto fields = readHeader(file);
    for (auto &field : fields)
        field = field.trimmed();
    return fields;
}

bool SpectrumFile::isEnergyColumn(const QString &name) {
    return isEnergyKey(columnKey(name));
}

SpectrumFile SpectrumFile::read(const QString &path, bool strict) {
    SpectrumFile data;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        data.error = file.errorString();
        return data;
    }
    const auto header = readHeader(file);
    QList<qsizetype> candidates;
    qsizetype energyColumn = -1;
    qsizetype intensityColumn = -1;
    for (qsizetype i = 0; i < header.size(); ++i) {
        const auto key = columnKey(header[i]);
        if (isEnergyKey(key)) {
            if (energyColumn >= 0) {
                data.error = QCoreApplication::translate("SpectrumFile", "能量列表头重复。");
                return data;
            }
            energyColumn = i;
        } else if (!key.isEmpty()) {
            candidates.append(i);
            if (key == QStringLiteral("intensity"))
                intensityColumn = i;
        }
    }
    if (energyColumn < 0) {
        data.error = QCoreApplication::translate("SpectrumFile", "缺少 Energy Transfer (eV) 或 Energy(eV) 列。");
        return data;
    }

    struct Row {
        double energy;
        QVector<double> values;
    };
    QVector<Row> rows;
    QVector<bool> numeric(candidates.size(), false);
    const auto missing = std::numeric_limits<double>::quiet_NaN();
    while (!file.atEnd()) {
        const auto line = file.readLine();
        if (line.trimmed().isEmpty())
            continue;
        const auto cells = line.split('\t');
        bool ok = false;
        const double energy = cells.value(energyColumn).toDouble(&ok);
        Row row{ok ? energy : missing, {}};
        row.values.reserve(candidates.size());
        for (qsizetype i = 0; i < candidates.size(); ++i) {
            const double value = cells.value(candidates[i]).toDouble(&ok);
            numeric[i] = numeric[i] || ok || candidates[i] == intensityColumn;
            row.values.append(ok ? value : missing);
        }
        rows.append(std::move(row));
    }
    if (file.error() != QFileDevice::NoError) {
        data.error = file.errorString();
        return data;
    }
    QList<qsizetype> selected;
    for (qsizetype i = 0; i < numeric.size(); ++i) {
        if (!strict && !numeric[i])
            continue;
        const auto name = header[candidates[i]].trimmed();
        if (data.channels.contains(name, Qt::CaseInsensitive)) {
            data.error = QCoreApplication::translate("SpectrumFile", "通道表头重复：%1").arg(name);
            return data;
        }
        selected.append(i);
        data.channels.append(name);
        if (candidates[i] == intensityColumn)
            data.defaultChannel = name;
    }
    if (data.channels.isEmpty()) {
        data.error = QCoreApplication::translate("SpectrumFile", "文件中没有数值强度通道。");
        return data;
    }
    if (data.defaultChannel.isEmpty())
        data.warnings.append(QCoreApplication::translate("SpectrumFile", "缺少 Intensity，请选择数值通道。"));

    const qsizetype total = rows.size();
    if (strict) {
        std::optional<double> previous;
        for (const auto &row : rows) {
            if (!std::isfinite(row.energy))
                continue;
            if (previous && row.energy <= *previous) {
                data.error = QCoreApplication::translate("SpectrumFile", "能量列必须严格递增。");
                return data;
            }
            previous = row.energy;
        }
    }
    rows.erase(std::remove_if(rows.begin(), rows.end(), [&](const Row &row) {
        return !std::isfinite(row.energy) || std::any_of(selected.begin(), selected.end(),
            [&](qsizetype i) { return !std::isfinite(row.values[i]); });
    }), rows.end());
    data.skipped = total - rows.size();
    if (data.skipped > total / 100) {
        data.error = QCoreApplication::translate("SpectrumFile", "跳过 %1/%2 行，非数值或非有限数据超过 1%。").arg(data.skipped).arg(total);
        return data;
    }
    if (data.skipped)
        data.warnings.append(QCoreApplication::translate("SpectrumFile", "已跳过 %1 行无效数据。").arg(data.skipped));
    const auto ascending = [](const Row &a, const Row &b) { return a.energy < b.energy; };
    if (!std::is_sorted(rows.begin(), rows.end(), ascending)) {
        std::stable_sort(rows.begin(), rows.end(), ascending);
        data.warnings.append(QCoreApplication::translate("SpectrumFile", "能量已按升序排序。"));
    }
    const auto distinct = std::unique(rows.begin(), rows.end(),
        [](const Row &a, const Row &b) { return a.energy == b.energy; });
    if (distinct != rows.end()) {
        rows.erase(distinct, rows.end());
        data.warnings.append(QCoreApplication::translate("SpectrumFile", "重复能量点保留首行。"));
    }
    if (rows.size() < 2) {
        data.error = QCoreApplication::translate("SpectrumFile", "至少需要两个不同的有效能量点。");
        return data;
    }
    data.values.resize(selected.size());
    QVector<double> spacing;
    for (const auto &row : rows) {
        if (!data.energy.isEmpty())
            spacing.append(row.energy - data.energy.last());
        data.energy.append(row.energy);
        for (qsizetype i = 0; i < selected.size(); ++i)
            data.values[i].append(row.values[selected[i]]);
    }
    std::sort(spacing.begin(), spacing.end());
    data.step = spacing[spacing.size() / 2];
    if (spacing.size() % 2 == 0)
        data.step = 0.5 * spacing[spacing.size() / 2 - 1] + 0.5 * data.step;
    return data;
}

QString SpectrumFile::displayName(const QString &path) {
    static const QRegularExpression suffix(QStringLiteral("_\\d{8}_\\d{6}_\\d{3}_[0-9a-fA-F]{8,}$"));
    const QFileInfo file(path);
    if (file.fileName().compare(QStringLiteral("spectrum_data.txt"), Qt::CaseInsensitive) == 0) {
        const auto name = file.dir().dirName().remove(suffix);
        if (!name.isEmpty())
            return name;
    }
    return file.fileName();
}

double interpolate(const QVector<double> &x, const QVector<double> &y, double position) {
    if (x.isEmpty() || x.size() != y.size() || !std::isfinite(position)
        || position < x.first() || position > x.last())
        return std::numeric_limits<double>::quiet_NaN();
    const auto i = std::lower_bound(x.begin(), x.end(), position) - x.begin();
    if (x[i] == position)
        return y[i];
    const double fraction = (position - x[i - 1]) / (x[i] - x[i - 1]);
    return y[i - 1] + fraction * (y[i] - y[i - 1]);
}
} // namespace compare
