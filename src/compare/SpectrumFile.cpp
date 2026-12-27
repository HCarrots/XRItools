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
    static const QRegularExpression energy(
        QStringLiteral("^(e|energy|omega|loss|energyloss|photonenergy|energytransfer|能量|能量损失)(?:\\(k?ev\\)|\\[k?ev\\]|_k?ev)?$"));
    if (energy.match(key).hasMatch())
        return true;
    return key == QStringLiteral("incident_ev") || key == QStringLiteral("incident_kev") ||
        key == QStringLiteral("loss_ev") || key == QStringLiteral("#loss_ev") ||
        key == QStringLiteral("energy_transfer_ev") || key == QStringLiteral("energy_ev") ||
        key == QStringLiteral("energytransfer(ev)") || key == QStringLiteral("energy(ev)") ||
        key == QStringLiteral("energy[ev]") || key == QStringLiteral("energyloss(ev)") ||
        key == QStringLiteral("photonenergy(ev)") ||
        key == QStringLiteral("energytransfer") || key == QStringLiteral("energy") ||
        key == QStringLiteral("能量") || key == QStringLiteral("能量(ev)") || key == QStringLiteral("能量损失(ev)");
}

// A CSV record must fit on one physical line. An empty list means malformed quoting.
QList<QByteArray> csvFields(const QByteArray &line) {
    if (!line.contains('"'))
        return line.split(',');
    enum class State { Start, Plain, Quoted, Closed };
    auto state = State::Start;
    QList<QByteArray> fields;
    QByteArray value;
    for (qsizetype i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (state == State::Quoted) {
            if (c != '"') {
                value += c;
            } else if (i + 1 < line.size() && line[i + 1] == '"') {
                value += '"';
                ++i;
            } else {
                state = State::Closed;
            }
        } else if (c == ',') {
            fields.append(value);
            value.clear();
            state = State::Start;
        } else if (state == State::Start && c == '"') {
            state = State::Quoted;
        } else if (state != State::Plain && (c == ' ' || c == '\t' || c == '\r' || c == '\n')) {
            continue;
        } else if (c == '"' || state == State::Closed) {
            return {};
        } else {
            state = State::Plain;
            value += c;
        }
    }
    if (state == State::Quoted)
        return {};
    fields.append(value);
    return fields;
}

QString csvError(qsizetype line) {
    return QCoreApplication::translate("SpectrumFile", "CSV 第 %1 行引号格式错误或列数与表头不一致。").arg(line);
}

enum class Delimiter { Tab, Space, Csv };
struct Layout {
    Delimiter separator = Delimiter::Tab;
    qsizetype lines = 0;
    bool implicitEnergy = false;
};

bool comment(const QByteArray &line) {
    return line.startsWith('#') || line.startsWith('!') || line.startsWith(';') || line.startsWith("//");
}

double number(QByteArray field, bool *ok) {
    // Calculation programs often write floating point values in Fortran D format.
    if (field.contains('D') || field.contains('d'))
        field.replace('D', 'E').replace('d', 'e');
    return field.toDouble(ok);
}

QList<QByteArray> splitLine(const QByteArray &line, Delimiter separator) {
    if (separator == Delimiter::Csv)
        return csvFields(line);
    if (separator == Delimiter::Space)
        return line.simplified().split(' ');
    return line.split('\t');
}

QStringList readHeader(QFile &file, Layout &layout) {
    constexpr qint64 maximumHeader = 65536;
    QStringList commentedNames;
    while (!file.atEnd() && file.pos() < maximumHeader) {
        const auto start = file.pos();
        auto line = file.readLine(maximumHeader + 1);
        if (line.contains('\0') || line.size() >= maximumHeader)
            return {};
        ++layout.lines;
        if (line.startsWith("\xef\xbb\xbf"))
            line.remove(0, 3);
        line = line.trimmed();
        if (line.isEmpty())
            continue;
        const bool annotation = comment(line);
        if (annotation)
            line = line.mid(line.startsWith("//") ? 2 : 1).trimmed();
        layout.separator = line.contains('\t') ? Delimiter::Tab :
                           line.contains(',') ? Delimiter::Csv : Delimiter::Space;
        auto cells = splitLine(line, layout.separator);
        if (cells.isEmpty() && !annotation)
            return {};
        bool numeric = false;
        number(cells.value(0), &numeric);
        if (numeric && !annotation) {
            if (cells.size() < 2 || cells.size() > 1024 || !file.seek(start))
                return {};
            --layout.lines;
            if (commentedNames.size() == cells.size())
                return commentedNames;
            // Don't reinterpret an unrecognised named column (e.g. time or angle) as eV.
            if (!commentedNames.isEmpty())
                return {};
            for (const auto &cell : std::as_const(cells)) {
                number(cell, &numeric);
                if (!numeric)
                    return {};
            }
            layout.implicitEnergy = true;
            QStringList fields{QStringLiteral("Energy (eV)")};
            for (int i = 1; i < cells.size(); ++i)
                fields.append(cells.size() == 2 ? QStringLiteral("Intensity") : QStringLiteral("Column %1").arg(i + 1));
            return fields;
        }
        if (layout.separator == Delimiter::Space && cells.size() > 2) {
            if (cells[0].toLower() == "energy" && (cells[1].toLower() == "transfer" || cells[1].toLower() == "loss"))
                cells[0] += ' ' + cells.takeAt(1);
            const auto unit = cells.value(1).toLower();
            if (unit == "(ev)" || unit == "[ev]" || unit == "(kev)" || unit == "[kev]")
                cells[0] += ' ' + cells.takeAt(1);
        }
        QStringList fields;
        for (const auto &field : std::as_const(cells))
            fields.append(QString::fromUtf8(field).trimmed());
        // FEFF xmu tables list absolute photon energy, relative energy and k before mu.
        if (columnKey(fields.value(0)) == "omega" && columnKey(fields.value(1)) == "e")
            fields[1] = QStringLiteral("relative_eV");
        if (fields.size() > 1 && std::any_of(fields.cbegin(), fields.cend(), SpectrumFile::isEnergyColumn)) {
            if (!annotation)
                return fields;
            // Free-form comments often contain the word "energy". A space-
            // separated comment is a header only when it starts with an axis.
            if (layout.separator != Delimiter::Space || SpectrumFile::isEnergyColumn(fields.first()))
                commentedNames = fields;
        } else if (!annotation) {
            // A named table without a valid axis is not a spectrum. In
            // particular, detector row E must not become an energy header.
            return {};
        }
    }
    return commentedNames;
}
}

bool SpectrumFile::hasHeader(const QString &path) {
    const auto fields = header(path);
    return std::any_of(fields.cbegin(), fields.cend(), isEnergyColumn);
}

QStringList SpectrumFile::header(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    Layout layout;
    return readHeader(file, layout);
}

bool SpectrumFile::isEnergyColumn(const QString &name) {
    return isEnergyKey(columnKey(name));
}

SpectrumFile SpectrumFile::read(const QString &path, bool strict) {
    SpectrumFile data;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        data.error = file.errorString();
        return data;
    }
    Layout layout;
    const auto header = readHeader(file, layout);
    const bool csv = layout.separator == Delimiter::Csv;
    if (csv && header.isEmpty()) {
        data.error = csvError(layout.lines);
        return data;
    }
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
        data.error = QCoreApplication::translate("SpectrumFile", "未找到能量列。请标注 Energy (eV)，或使用第一列为 eV 的无表头数值表。");
        return data;
    }
    const bool kev = columnKey(header.at(energyColumn)).contains("kev");
    if (layout.implicitEnergy)
        data.warnings.append(QCoreApplication::translate("SpectrumFile", "无表头，按首列为能量 (eV) 读取。"));
    if (kev)
        data.warnings.append(QCoreApplication::translate("SpectrumFile", "已将能量从 keV 换算为 eV。"));

    struct Row {
        double energy;
        QVector<double> values;
    };
    QVector<Row> rows;
    QVector<bool> numeric(candidates.size(), false);
    const auto missing = std::numeric_limits<double>::quiet_NaN();
    qsizetype lineNumber = layout.lines;
    while (!file.atEnd()) {
        auto line = file.readLine();
        ++lineNumber;
        if (lineNumber == 1 && line.startsWith("\xef\xbb\xbf"))
            line.remove(0, 3);
        if (line.trimmed().isEmpty() || comment(line.trimmed()))
            continue;
        const auto cells = splitLine(line, layout.separator);
        if (csv && cells.size() != header.size()) {
            data.error = csvError(lineNumber);
            return data;
        }
        bool ok = false;
        const double energy = number(cells.value(energyColumn), &ok) * (kev ? 1000. : 1.);
        Row row{ok ? energy : missing, {}};
        row.values.reserve(candidates.size());
        for (qsizetype i = 0; i < candidates.size(); ++i) {
            const double value = number(cells.value(candidates[i]), &ok);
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
    if (data.defaultChannel.isEmpty() && data.channels.contains("mu", Qt::CaseInsensitive))
        for (const auto &channel : std::as_const(data.channels))
            if (channel.compare("mu", Qt::CaseInsensitive) == 0)
                data.defaultChannel = channel;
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
    for (const auto &row : rows) {
        data.energy.append(row.energy);
        for (qsizetype i = 0; i < selected.size(); ++i)
            data.values[i].append(row.values[selected[i]]);
    }
    data.step = medianStep(data.energy);
    return data;
}

double SpectrumFile::medianStep(const QVector<double> &ascendingEnergy) {
    if (ascendingEnergy.size() < 2)
        return 0.;
    QVector<double> spacing;
    spacing.reserve(ascendingEnergy.size() - 1);
    for (qsizetype i = 1; i < ascendingEnergy.size(); ++i)
        spacing.append(ascendingEnergy[i] - ascendingEnergy[i - 1]);
    std::sort(spacing.begin(), spacing.end());
    const auto mid = spacing.size() / 2;
    return spacing.size() % 2 ? spacing[mid] : 0.5 * spacing[mid - 1] + 0.5 * spacing[mid];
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
