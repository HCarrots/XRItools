#include "SpectrumProcessing.h"
#include "ScanEnergy.h"
#include "PolynomialBasis.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include "ImagingIO.h"
#include <Eigen/Cholesky>
#include <Eigen/QR>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include "Save.h"
#include <QTextStream>
#include <QUuid>
#include <algorithm>
#include <limits>
#include <numeric>

namespace {
using ImageUtil::fail;
constexpr auto group = "/entry/spectrum/";
constexpr double energyTolerance = 1e-7;
constexpr qsizetype maxPoints = 200000, maxCrystals = 256, maxValues = 20000000;
void checkCancelled(const std::atomic_bool &stop) {
    if (stop.load())
        fail(QCoreApplication::translate("SpectrumProcessing", "数据处理已取消。"));
}
using SpectrumFit::polynomialBasis;
using SpectrumFit::polynomialValue;

// Keep the duplicate-correction guard even after combining files. Preserve a
// single common record verbatim, or the distinct records used by mixed inputs.
void inheritTransmission(QJsonObject &output, const QJsonObject &input) {
    for (const auto &key : {"transmission", "wide_transmission"}) {
        const auto item = input.value(key).toObject();
        if (!item.value("applied").toBool())
            continue;
        const auto previous = output.value(key).toObject();
        if (!previous.value("applied").toBool()) {
            output.insert(key, item);
        } else if (previous != item) {
            auto records = previous.value("records").toArray();
            if (records.isEmpty())
                records.append(previous);
            if (!records.contains(item))
                records.append(item);
            output.insert(key, QJsonObject{{"applied", true}, {"records", records}});
        }
    }
}

void inheritScanMetadata(QJsonObject &output, const QJsonObject &input) {
    const auto filter = input.value("first_frame_filter").toObject();
    if (!filter.isEmpty()) {
        const auto existing = output.value("first_frame_filter").toObject();
        if (existing.isEmpty())
            output["first_frame_filter"] = filter;
        else if (filter != existing) {
            const auto records = [](const QJsonObject &value) {
                return value.contains("records") ? value["records"].toArray() : QJsonArray{value};
            };
            auto merged = records(existing);
            for (const auto &item : records(filter))
                if (!merged.contains(item))
                    merged.append(item);
            output["first_frame_filter"] = QJsonObject{{"records", merged}};
        }
    }
    const auto incoming = input.value("scan_warnings").toArray();
    if (incoming.isEmpty())
        return;
    auto warnings = output.value("scan_warnings").toArray();
    for (const auto &item : incoming)
        if (item.isObject() && !warnings.contains(item))
            warnings.append(item);
    output["scan_warnings"] = warnings;
}

ProcessedSpectrum readSpectrum(const QString &file, const SpectrumHdfLayout &layout) {
    auto axis = HdfFile::inspect(file, layout.energy);
    if (!axis.numeric || axis.dims.size() != 1 || axis.dims[0] < 2 || axis.dims[0] > maxPoints)
        fail(QCoreApplication::translate("SpectrumProcessing", "能量转移数据须为含 2 至 200000 点的一维数值数组。"));
    ImagingH5 hdf(file);
    auto labels = hdf.strings(layout.labels, maxCrystals);
    const auto n = axis.dims[0], rows = quint64(labels.size());
    const auto shape = layout.energyFirst ? QVector<quint64>{n, rows} : QVector<quint64>{rows, n};
    auto intensity = HdfFile::inspect(file, layout.intensity);
    if (!intensity.numeric || intensity.dims != shape || n * rows > maxValues)
        fail(QCoreApplication::translate("SpectrumProcessing", "强度矩阵的维度须与所选排列、能量轴和晶体标签数量匹配。"));
    ProcessedSpectrum out;
    out.sources = {file};
    auto unitPath = QString(group) + "intensity_unit";
    out.intensityUnit = hdf.contains(unitPath) ? hdf.text(unitPath) : layout.externalIntensityUnit;
    const auto metadataPath = QString(group) + "processing_json";
    if ((layout.intensity == SpectrumHdfLayout{}.intensity || layout.intensity == QString(group) + "corrected" ||
         layout.intensity == QString(group) + "compton_wide_intensity") && hdf.contains(metadataPath)) {
        const auto doc = QJsonDocument::fromJson(hdf.text(metadataPath).toUtf8());
        if (!doc.isObject())
            fail(QCoreApplication::translate("SpectrumProcessing", "无法解析 processing_json，无法确认透过率校正状态。"));
        const auto metadata = doc.object();
        if (metadata["scan_warnings"].isArray())
            out.processing["scan_warnings"] = metadata["scan_warnings"];
        for (const auto &key : {"sample_name", "edge_group", "target_element", "target_shell"})
            if (metadata.value(key).isString())
                out.processing.insert(key, metadata.value(key));
        if (metadata["summed_scan_count"].toInt() > 0)
            out.processing["summed_scan_count"] = metadata["summed_scan_count"];
        for (const auto &key : {"air_background", "wide_air_background", "module_angles_degrees",
                                "crystal_dq_inv_angstrom", "first_frame_filter"})
            if (metadata.value(key).isObject())
                out.processing.insert(key, metadata.value(key));
        for (const auto &key : {"transmission", "wide_transmission"}) {
            if (!metadata.contains(key))
                continue;
            if (!metadata.value(key).toObject().value("applied").isBool())
                fail(QCoreApplication::translate("SpectrumProcessing", "无法解析 processing_json，无法确认透过率校正状态。"));
            out.processing.insert(key, metadata.value(key));
        }
    }
    out.intensityUnit = out.intensityUnit.trimmed();
    if (out.intensityUnit.isEmpty())
        fail(QCoreApplication::translate("SpectrumProcessing", "请指定强度单位。"));
    out.energyEv = hdf.read(layout.energy);
    for (double &value : out.energyEv) {
        if (layout.energyInKev)
            value *= 1000;
        if (!std::isfinite(value))
            fail(QCoreApplication::translate("SpectrumProcessing", "能量轴含非有限值。"));
    }
    bool descending = out.energyEv.last() < out.energyEv.first();
    if (descending)
        std::reverse(out.energyEv.begin(), out.energyEv.end());
    for (qsizetype i = 1; i < out.energyEv.size(); ++i)
        if (out.energyEv[i] <= out.energyEv[i - 1])
            fail(QCoreApplication::translate("SpectrumProcessing", "能量轴须严格单调，且同一文件内的能量点不可重复。"));
    const auto values = hdf.read(layout.intensity);
    for (qsizetype r = 0; r < labels.size(); ++r) {
        const auto &label = labels[r];
        if (label.isEmpty() || label.size() > 256 || out.crystals.contains(label))
            fail(QCoreApplication::translate("SpectrumProcessing", "晶体标签须非空且唯一：%1").arg(label));
        QVector<double> row(n);
        for (qsizetype i = 0; i < row.size(); ++i) {
            auto source = descending ? row.size() - 1 - i : i;
            double value = values[layout.energyFirst ? source * labels.size() + r : r * row.size() + source];
            if (std::isinf(value))
                fail(QCoreApplication::translate("SpectrumProcessing", "晶体 %1 的强度含无穷值。").arg(label));
            row[i] = value;
        }
        out.crystals.insert(label, std::move(row));
    }
    QVector<double> geometry[3];
    const QStringList names{"q_mean_inv_angstrom", "analyzer_energy_kev", "two_theta_deg"};
    for (int i = 0; i < 3; ++i) {
        const auto path = QString(group) + names[i];
        if (!hdf.contains(path))
            continue;
        if (HdfFile::inspect(file, path).dims != QVector<quint64>{rows})
            fail(QCoreApplication::translate("SpectrumProcessing", "晶体几何数据集长度不匹配：%1").arg(path));
        geometry[i] = hdf.read(path);
    }
    for (qsizetype i = 0; i < labels.size(); ++i)
        out.geometry.insert(
            labels[i], {geometry[0].value(i, NAN), geometry[1].value(i, NAN), geometry[2].value(i, NAN)});
    const auto widePath = QString(group) + "compton_wide_intensity";
    const auto sourcePath = QString(group) + "source_index";
    if (layout.intensity == SpectrumHdfLayout{}.intensity && !layout.energyFirst && hdf.contains(widePath)) {
        if (HdfFile::inspect(file, widePath).dims != shape ||
            HdfFile::inspect(file, sourcePath).dims != shape)
            fail(QCoreApplication::translate("SpectrumProcessing", "拼接文件中的宽谱或来源索引维度不匹配。"));
        const auto original = hdf.read(widePath), origin = hdf.read(sourcePath);
        out.sources = hdf.strings(QString(group) + "source_files", 256);
        for (qsizetype r = 0; r < labels.size(); ++r) {
            QVector<double> raw(n);
            QVector<int> codes(n);
            for (qsizetype i = 0; i < qsizetype(n); ++i) {
                const auto index = r * qsizetype(n) + (descending ? qsizetype(n) - 1 - i : i);
                raw[i] = original[index];
                const double code = origin[index];
                if (!std::isfinite(code) || code < 0 || code >= out.sources.size() ||
                    std::floor(code) != code)
                    fail(QCoreApplication::translate("SpectrumProcessing", "拼接文件的来源索引无效。"));
                codes[i] = int(code);
            }
            out.wideCrystals.insert(labels[r], std::move(raw));
            if (std::any_of(codes.cbegin(), codes.cend(), [](int code) { return code != 0; }))
                out.pointSources.insert(labels[r], std::move(codes));
        }
    }
    return out;
}

double inferAngle(const QVector<double> &energy, double e0, double q) {
    if (!(e0 > 0 && q > 0) || !std::isfinite(q) || e0 + energy.first() / 1000. <= 0)
        return NAN;
    constexpr double k = 6.283185307179586 / 12.398419297617678;
    auto mean = [&](double sineSquared) {
        double sum = 0;
        for (double loss : energy) {
            double delta = loss / 1000.;
            sum += std::sqrt(delta * delta + 4 * e0 * (e0 + delta) * sineSquared);
        }
        return k * sum / energy.size();
    };
    if (q <= mean(0) || q >= mean(1))
        return NAN;
    double lo = 0, hi = 1;
    for (int i = 0; i < 42; ++i) {
        double mid = (lo + hi) / 2;
        if (mean(mid) < q)
            lo = mid;
        else
            hi = mid;
    }
    return (360. / 3.14159265358979323846) * std::asin(std::sqrt((lo + hi) / 2));
}

ProcessedSpectrum readReducedTable(const QString &file, const SpectrumHdfLayout &layout) {
    QFile input(file);
    if (!input.open(QIODevice::ReadOnly))
        fail(input.errorString());
    QTextStream stream(&input);
    const auto headers = stream.readLine().split('\t');
    auto axis = headers.indexOf("Energy Transfer (eV)");
    if (axis < 0)
        fail(QCoreApplication::translate("SpectrumProcessing", "请选择含 Energy Transfer (eV) 的逐晶体 *_all_data.txt。"));
    ProcessedSpectrum out;
    out.sources = {file};
    out.intensityUnit = layout.externalIntensityUnit;
    QVector<QPair<qsizetype, QString>> columns;
    for (qsizetype i = 0; i < headers.size(); ++i) {
        auto label = headers[i].trimmed();
        if (i == axis || label.isEmpty() || label.startsWith("Unnamed:"))
            continue;
        if (!layout.textSuffix.isEmpty()) {
            if (!label.endsWith(layout.textSuffix))
                continue;
            label.chop(layout.textSuffix.size());
        }
        if (out.crystals.contains(label))
            fail(QCoreApplication::translate("SpectrumProcessing", "强度表含重复晶体标签：%1").arg(label));
        out.crystals.insert(label, {});
        columns.append({i, label});
    }
    if (columns.isEmpty() || columns.size() > maxCrystals)
        fail(QCoreApplication::translate("SpectrumProcessing", "逐晶体强度列数量无效。"));
    while (!stream.atEnd()) {
        auto line = stream.readLine();
        if (line.trimmed().isEmpty())
            continue;
        const auto fields = line.split('\t');
        bool ok;
        const double e = fields.value(axis).toDouble(&ok);
        if (!ok || !std::isfinite(e) || (!out.energyEv.isEmpty() && e <= out.energyEv.last()) ||
            fields.size() != headers.size() || out.energyEv.size() >= maxPoints ||
            (out.energyEv.size() + 1) * columns.size() > maxValues)
            fail(QCoreApplication::translate("SpectrumProcessing", "逐晶体表的列数、能量顺序或大小无效。"));
        out.energyEv.append(e);
        for (const auto &[i, label] : columns) {
            auto field = fields[i].trimmed();
            double value = field.toDouble(&ok);
            if (!ok && !field.isEmpty() && field.compare("nan", Qt::CaseInsensitive) != 0)
                fail(QCoreApplication::translate("SpectrumProcessing", "晶体 %1 含无法读取的强度。").arg(label));
            out.crystals[label].append(ok && std::isfinite(value) ? value : NAN);
        }
    }
    if (out.energyEv.size() < 2)
        fail(QCoreApplication::translate("SpectrumProcessing", "能量点不足。"));
    if (layout.companionGeometry && file.endsWith("_all_data.txt", Qt::CaseInsensitive)) {
        const auto path = file.chopped(13) + "_rois.txt";
        if (QFileInfo::exists(path))
            out.geometry = SpectrumProcessing::loadGeometry(path, out);
    }
    return out;
}

using Parameters = Eigen::Matrix<double, 5, 1>;
double pearsonValue(double x, const Parameters &p, Parameters *jacobian = nullptr) {
    const double width = std::exp(p[3]), m = std::exp(p[4]);
    const double factor = std::expm1(std::log(2.) / m);
    const double u = 2 * (x - p[2]) / width, q = factor * u * u;
    const double logarithm = std::log1p(q), profile = std::exp(-m * logarithm);
    if (jacobian) {
        const double height = p[1] * profile;
        *jacobian << 1., profile, height * 4 * m * factor * u / (width * (1 + q)),
            height * 2 * m * q / (1 + q),
            height * (std::log(2.) * (1 + factor) * u * u / (1 + q) - m * logarithm);
    }
    return p[0] + p[1] * profile;
}
} // namespace

ProcessedSpectrum SpectrumProcessing::fromResult(const SpectrumResult &result, const CrystalRois &rois,
                                                 bool normalized, qsizetype summedScans) {
    ProcessedSpectrum out;
    out.energyEv = result.energyTransferEv;
    if (!result.airProcessing.isEmpty())
        out.processing["air_background"] = result.airProcessing;
    if (summedScans > 0)
        out.processing["summed_scan_count"] = qint64(summedScans);
    QJsonObject angles, widths;
    for (auto it = result.angles.cbegin(); it != result.angles.cend(); ++it)
        if (std::isfinite(it.value()))
            angles[it.key()] = it.value();
    if (!angles.isEmpty())
        out.processing["module_angles_degrees"] = angles;
    out.intensityUnit = normalized ? "Intensity / |I0|" : "Counts";
    for (qsizetype i = 0; i < result.included.size(); ++i)
        if (result.included[i]) {
            const auto &label = rois.items()[i].label;
            out.crystals.insert(label, result.crystals[i]);
            const double dq = result.momentum.value(i).dMean;
            if (std::isfinite(dq))
                widths[label] = dq;
            out.geometry.insert(label, {result.momentum.value(i).mean, result.analyzerEnergyKev.value(i, NAN),
                                        result.scatteringAngleDeg.value(i, NAN)});
        }
    if (!widths.isEmpty())
        out.processing["crystal_dq_inv_angstrom"] = widths;
    return out;
}

QMap<QString, SpectrumGeometry> SpectrumProcessing::loadGeometry(const QString &path,
                                                                 const ProcessedSpectrum &spectrum) {
    QFile rois(path);
    if (!rois.open(QIODevice::ReadOnly))
        fail(rois.errorString());
    QTextStream rows(&rois);
    const auto names = rows.readLine().split('\t');
    const auto labelCol = names.indexOf("crystal"), angleCol = names.indexOf("two_theta_deg");
    auto qCol = names.indexOf("q_ave"), centerCol = names.indexOf("center");
    if (qCol < 0)
        qCol = names.indexOf("q_ave_A^-1");
    if (centerCol < 0)
        centerCol = names.indexOf("center_eV");
    if (labelCol < 0 || qCol < 0 || centerCol < 0)
        fail(QCoreApplication::translate("SpectrumProcessing", "晶体几何表须含 crystal、q_ave（Å⁻¹）和 center（eV）列。"));
    const auto enabledCol = names.indexOf("add");
    QSet<QString> seen;
    QMap<QString, SpectrumGeometry> geometry;
    while (!rows.atEnd()) {
        auto fields = rows.readLine().split('\t');
        const auto label = fields.value(labelCol).trimmed();
        if (!spectrum.crystals.contains(label))
            continue;
        if (seen.contains(label)) {
            geometry.remove(label);
            continue;
        }
        seen.insert(label);
        if (enabledCol >= 0 && fields.value(enabledCol).trimmed() == "0")
            continue;
        bool qOk, eOk, aOk;
        const double q = fields.value(qCol).toDouble(&qOk);
        const double e0 = fields.value(centerCol).toDouble(&eOk) / 1000.;
        const double angle = fields.value(angleCol).toDouble(&aOk);
        if (qOk && eOk && std::isfinite(q) && std::isfinite(e0))
            geometry[label] = {q, e0, aOk ? angle : inferAngle(spectrum.energyEv, e0, q)};
    }
    return geometry;
}

ProcessedSpectrum SpectrumProcessing::load(const QString &path, const SpectrumHdfLayout &layout) {
    if (path.endsWith(".txt", Qt::CaseInsensitive) || path.endsWith(".tsv", Qt::CaseInsensitive))
        return readReducedTable(path, layout);
    auto result = readSpectrum(path, layout);
    const auto companion = QFileInfo(path).dir().filePath("spectrum_rois.txt");
    if (layout.companionGeometry && QFileInfo(path).fileName() == "spectra.h5" && QFileInfo::exists(companion) &&
        std::none_of(result.geometry.cbegin(), result.geometry.cend(),
                     [](const SpectrumGeometry &g) { return std::isfinite(g.qMean); }))
        result.geometry = loadGeometry(companion, result);
    return result;
}

ProcessedSpectrum SpectrumProcessing::applyTransmission(const ProcessedSpectrum &source, const QString &path) {
    if (path.trimmed().isEmpty())
        return source;
    for (const auto &key : {"transmission", "wide_transmission"})
        if (source.processing.value(key).toObject().value("applied").toBool())
            fail(QCoreApplication::translate("SpectrumProcessing", "输入谱已做透过率校正，请清空透过率表或重新载入未校正的谱。"));

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        fail(file.errorString());
    // Hash the original bytes, including any BOM and CRLF, in the same pass as parsing.
    QCryptographicHash digest(QCryptographicHash::Sha256);
    qsizetype lineNumber = 0;
    auto readLine = [&]() {
        const auto bytes = file.readLine(1024 * 1024);
        ++lineNumber;
        if (file.error() != QFileDevice::NoError)
            fail(file.errorString());
        if (!bytes.isValidUtf8() || bytes.contains('\0') || (!bytes.endsWith('\n') && !file.atEnd()))
            fail(QCoreApplication::translate("SpectrumProcessing", "请使用 UTF-8 制表符分隔的透过率表。"));
        digest.addData(bytes);
        auto line = QString::fromUtf8(bytes);
        if (line.endsWith('\n'))
            line.chop(1);
        if (line.endsWith('\r'))
            line.chop(1);
        return line;
    };
    const auto header = readLine().split('\t');
    const auto count = header.size() - 1;
    if (count < 1 || count > maxCrystals || header.first().trimmed() != "loss_eV")
        fail(QCoreApplication::translate("SpectrumProcessing", "透过率表首列须为 loss_eV，后接 all 或逐晶体列。"));
    QMap<QString, qsizetype> columns;
    for (qsizetype i = 0; i < count; ++i) {
        const auto label = header.at(i + 1).trimmed();
        if (label.isEmpty() || label == "loss_eV" || columns.contains(label) || (label == "all" && count != 1))
            fail(QCoreApplication::translate("SpectrumProcessing", "透过率表列名须唯一且非空，all 不能与晶体列混用。"));
        columns.insert(label, i);
    }
    const bool common = columns.contains("all");
    QVector<double> axis;
    QVector<QVector<double>> factors(count);
    while (!file.atEnd()) {
        const auto line = readLine();
        if (line.trimmed().isEmpty())
            continue;
        const auto fields = line.split('\t');
        bool ok = false;
        const auto loss = fields.first().toDouble(&ok);
        if (!ok || !std::isfinite(loss) || (!axis.isEmpty() && loss <= axis.last()) ||
            fields.size() != header.size() || axis.size() >= maxPoints || (axis.size() + 1) * count > maxValues)
            fail(QCoreApplication::translate("SpectrumProcessing", "透过率表第 %1 行的列数、能损顺序或数据量无效。").arg(lineNumber));
        axis.append(loss);
        for (qsizetype i = 0; i < count; ++i) {
            const auto factor = fields.at(i + 1).toDouble(&ok);
            if (!ok || !std::isfinite(factor) || factor <= 0.)
                fail(QCoreApplication::translate("SpectrumProcessing", "透过率表第 %1 行的 %2 须为有限正数。")
                         .arg(lineNumber).arg(header.at(i + 1)));
            factors[i].append(factor);
        }
    }
    if (axis.size() < 2)
        fail(QCoreApplication::translate("SpectrumProcessing", "透过率表至少需要两个严格递增的能损点。"));

    auto out = source;
    auto correct = [&](QMap<QString, QVector<double>> &spectra) {
        for (auto it = spectra.begin(); it != spectra.end(); ++it) {
            const auto &label = it.key();
            const auto col = common ? 0 : columns.value(label, -1);
            if (col < 0)
                fail(QCoreApplication::translate("SpectrumProcessing", "透过率表缺少晶体 %1。").arg(label));
            const auto &response = factors.at(col);
            const auto &energy = source.energyForCrystal(label);
            auto &values = it.value();
            if (energy.size() != values.size())
                fail(QCoreApplication::translate("SpectrumProcessing", "晶体 %1 的强度长度与能量轴不一致。").arg(label));
            for (qsizetype i = 0; i < energy.size(); ++i) {
                const double x = energy[i];
                // A decimal endpoint can differ by a few ulps on a generated grid.
                const double tolerance = 8. * std::numeric_limits<double>::epsilon() * std::max(1., std::abs(x));
                if (!std::isfinite(x) || x < axis.first() - tolerance || x > axis.last() + tolerance)
                    fail(QCoreApplication::translate("SpectrumProcessing", "透过率表未覆盖晶体 %1 的能损 %2 eV，禁止外推。")
                             .arg(label).arg(x, 0, 'g', 12));
                if (std::isnan(values[i]))
                    continue;
                const double loss = std::clamp(x, axis.first(), axis.last());
                const auto j = std::lower_bound(axis.cbegin(), axis.cend(), loss) - axis.cbegin();
                double factor = response[j];
                if (loss != axis[j]) {
                    const double f = (loss - axis[j - 1]) / (axis[j] - axis[j - 1]);
                    factor = (1. - f) * response[j - 1] + f * response[j];
                }
                values[i] /= factor;
                if (!std::isfinite(values[i]) || !std::isfinite(factor) || factor <= 0.)
                    fail(QCoreApplication::translate("SpectrumProcessing", "晶体 %1 的透过率校正结果超出数值范围。").arg(label));
            }
        }
    };
    correct(out.crystals);
    correct(out.wideCrystals);
    out.processing["transmission"] = QJsonObject{
        {"applied", true}, {"operation", "divide"}, {"path", QFileInfo(file).absoluteFilePath()},
        {"sha256", QString::fromLatin1(digest.result().toHex())}, {"mode", common ? "all" : "per_crystal"},
        {"loss_min_eV", axis.first()}, {"loss_max_eV", axis.last()}};
    return out;
}

ProcessedSpectrum SpectrumProcessing::loadWideReference(const QString &path, const SpectrumHdfLayout &layout,
                                                        const WideScanCalibration *inputs,
                                                        const std::atomic_bool &stop) {
    const auto suffix = QFileInfo(path).suffix().toLower();
    if (suffix == "txt" || suffix == "tsv")
        return load(path, layout);
    bool raw;
    {
        const ImagingH5 file(path);
        const bool detectors = file.contains("/entry/data/D_LAMBDA") || file.contains("/entry/data/D_MINIPIX");
        raw = detectors &&
              !(file.contains(layout.energy) && file.contains(layout.labels) && file.contains(layout.intensity));
    }
    if (!raw)
        return load(path, layout);
    if (!inputs)
        fail(QCoreApplication::translate("SpectrumProcessing", "读取原始宽谱前，请先完成第 3 步弹性标定。"));

    const auto &settings = inputs->settings;
    const auto &calibration = inputs->calibration;
    const auto scans = Spectroscopy::extract(settings, calibration, {path}, stop);
    const auto &scan = scans.first();
    const auto &incident = scan.energyKev;
    const ScanEnergy::Grid fullGrid(incident);
    const auto afterFirst = settings.omitZeroFirstFrame ? ScanEnergy::Grid::afterFirst(incident) : std::nullopt;
    auto angles = inputs->angles;
    if (angles.isEmpty())
        angles = settings.angleSource == 2 ? settings.angles
            : Spectroscopy::readAngles(settings.angleSource == 0 ? settings.elasticFile : path);

    ProcessedSpectrum out;
    out.sources = {path};
    const auto warnings = Spectroscopy::scanWarnings({}, scans);
    if (!warnings.isEmpty())
        out.processing["scan_warnings"] = warnings;
    const auto firstFrame = Spectroscopy::firstFrameFilter(settings, calibration, scans);
    if (!firstFrame.isEmpty())
        out.processing["first_frame_filter"] = firstFrame;
    out.intensityUnit = settings.normalizeXrs ? "Intensity / |I0|" : "Counts";
    QJsonArray applied, skipped;
    for (qsizetype i = 0; i < calibration.fits.size(); ++i) {
        checkCancelled(stop);
        const auto &roi = calibration.adjusted.items()[i];
        const auto &fit = calibration.fits[i];
        const auto module = roi.label.section('-', 0, 0);
        if (!fit.accepted || settings.excludedCrystals.contains(int(i)) || !settings.modules.contains(module) ||
            (!inputs->labels.isEmpty() && !inputs->labels.contains(roi.label)))
            continue;
        const bool omit = settings.omitZeroFirstFrame && scan.startsWithZero(int(i), settings.useFilter);
        if (omit && !afterFirst)
            continue;
        const auto &grid = omit ? *afterFirst : fullGrid;
        auto values = grid.mean(scan.intensity(int(i), settings.useFilter));
        if (settings.air.enabled())
            (scan.air[i].applied() ? applied : skipped).append(roi.label);
        auto &energy = out.crystalEnergyEv[roi.label];
        energy.reserve(grid.energies().size());
        for (double sample : grid.energies())
            energy.append(1000. * (sample - fit.centerKev));
        out.crystals.insert(roi.label, std::move(values));
        const double angle = angles.value(module, NAN);
        double q = 0.;
        const int first = omit ? 1 : 0;
        for (qsizetype frame = first; frame < incident.size(); ++frame)
            q += Spectroscopy::momentum(roi.label, angle, incident.at(frame), fit.centerKev, settings).first;
        const double scattering = Spectroscopy::analyzerAngle(roi.label, angle, settings.modulePitchDegrees);
        constexpr double radToDeg = 180. / 3.14159265358979323846;
        out.geometry.insert(roi.label, {q / (incident.size() - first), fit.centerKev, scattering * radToDeg});
    }
    if (settings.air.enabled()) {
        if (applied.isEmpty())
            fail(QCoreApplication::translate("AirBackground",
                                             "所选晶体均无可用本底。请核对参照区或关闭空气扣除。"));
        auto metadata = settings.air.metadata();
        metadata["applied_crystals"] = applied;
        metadata["skipped_crystals"] = skipped;
        out.processing["air_background"] = metadata;
    }
    if (out.crystals.isEmpty())
        fail(QCoreApplication::translate("SpectrumProcessing", "原始宽谱没有通过当前 ROI 和弹性标定的晶体。"));
    return out;
}

SpectrumSamples SpectrumProcessing::selectSamples(const ProcessedSpectrum &spectrum, const QStringList &labels,
                                                  double lo, double hi) {
    if (labels.isEmpty() || lo >= hi)
        return {};
    const auto &grid = spectrum.energyForCrystal(labels.first());
    double start = lo, end = hi;
    for (const auto &label : labels) {
        const auto entry = spectrum.crystals.constFind(label);
        const auto &axis = spectrum.energyForCrystal(label);
        if (entry == spectrum.crystals.cend() || axis.isEmpty() || entry->size() != axis.size())
            return {};
        const auto first = std::lower_bound(axis.cbegin(), axis.cend(), lo);
        const auto last = std::upper_bound(first, axis.cend(), hi);
        if (first == last)
            return {};
        start = std::max(start, *first);
        end = std::min(end, *(last - 1));
    }
    if (start > end)
        return {};
    const auto first = std::lower_bound(grid.cbegin(), grid.cend(), start) - grid.cbegin();
    const auto last = std::upper_bound(grid.cbegin(), grid.cend(), end) - grid.cbegin();
    SpectrumSamples out{grid.mid(first, last - first), {}};
    if (labels.size() == 1) {
        out.intensity = spectrum.crystals.value(labels.first()).mid(first, last - first);
        return out;
    }

    out.intensity.fill(0., out.energyEv.size());
    for (const auto &label : labels) {
        const auto &axis = spectrum.energyForCrystal(label);
        const auto &values = spectrum.crystals.constFind(label).value();
        if (axis == grid) {
            for (qsizetype i = 0; i < out.energyEv.size(); ++i)
                out.intensity[i] += values[first + i];
            continue;
        }
        // For aggregates only, sample the first crystal's measured grid in the shared interval.
        // Both bracketing points belong to the selected energy window.
        const auto begin = std::lower_bound(axis.cbegin(), axis.cend(), lo);
        auto right = std::lower_bound(begin, axis.cend(), start);
        for (qsizetype i = 0; i < out.energyEv.size(); ++i) {
            const double e = out.energyEv[i];
            while (right != axis.cend() && *right < e)
                ++right;
            if (right == axis.cend())
                break; // The shared interval has already been intersected above.
            const auto index = right - axis.cbegin();
            if (*right == e) {
                out.intensity[i] += values[index];
            } else if (right != begin && *right <= hi) {
                const double fraction = (e - *(right - 1)) / (*right - *(right - 1));
                out.intensity[i] += (1. - fraction) * values[index - 1] + fraction * values[index];
            } else {
                out.intensity[i] = NAN;
            }
        }
    }
    return out;
}

ProcessedSpectrum SpectrumProcessing::spliceCompton(const ProcessedSpectrum &wide, const ProcessedSpectrum &near,
                                                    bool averageNear, const std::atomic_bool &stop) {
    if (wide.intensityUnit != near.intensityUnit)
        fail(QCoreApplication::translate("SpectrumProcessing", "宽谱与近边谱的强度单位不一致。"));
    struct Sample {
        double energy, intensity;
        int source;
    };
    QMap<QString, QVector<Sample>> samples;
    ProcessedSpectrum out;
    const auto divisor = averageNear ? std::max<qsizetype>(1, near.sources.size()) : 1;
    for (auto it = wide.crystals.cbegin(); it != wide.crystals.cend(); ++it) {
        checkCancelled(stop);
        const auto &label = it.key();
        const auto edge = near.crystals.constFind(label);
        if (edge == near.crystals.cend())
            continue;
        const auto &ew = wide.energyForCrystal(label), &en = near.energyForCrystal(label);
        if (ew.size() != it->size() || en.size() != edge->size())
            fail(QCoreApplication::translate("SpectrumProcessing", "晶体 %1 的强度长度与能量轴不一致。").arg(label));
        const auto first = std::find_if(edge->cbegin(), edge->cend(), [](double value) { return std::isfinite(value); });
        if (first == edge->cend() ||
            std::none_of(it->cbegin(), it->cend(), [](double value) { return std::isfinite(value); }))
            continue;
        const auto last = std::find_if(edge->crbegin(), edge->crend(), [](double value) { return std::isfinite(value); });
        const double lo = en[first - edge->cbegin()], hi = en[last.base() - edge->cbegin() - 1];
        auto &row = samples[label];
        auto addWide = [&](qsizetype i) {
            if (std::isfinite((*it)[i]))
                row.append({ew[i], (*it)[i], 0});
        };
        const auto lower = std::lower_bound(ew.cbegin(), ew.cend(), lo - energyTolerance) - ew.cbegin();
        const auto upper = std::upper_bound(ew.cbegin(), ew.cend(), hi + energyTolerance) - ew.cbegin();
        for (qsizetype i = 0; i < lower; ++i)
            addWide(i);
        for (qsizetype i = 0; i < en.size(); ++i)
            if (std::isfinite((*edge)[i]))
                row.append({en[i], (*edge)[i] / divisor, 1});
        for (qsizetype i = upper; i < ew.size(); ++i)
            addWide(i);
        if (out.energyEv.size() + row.size() > maxValues)
            fail(QCoreApplication::translate("SpectrumProcessing", "拼接后的能量点或晶体数超出支持范围。"));
        for (const auto &sample : row)
            out.energyEv.append(sample.energy);

        const auto fallback = near.geometry.value(label);
        auto geometry = wide.geometry.value(label);
        if (!(geometry.qMean > 0.))
            geometry.qMean = fallback.qMean;
        if (!(geometry.analyzerKev > 0.))
            geometry.analyzerKev = fallback.analyzerKev;
        if (!(geometry.angleDeg > 0. && geometry.angleDeg <= 180.))
            geometry.angleDeg = fallback.angleDeg;
        out.geometry.insert(label, geometry);
    }
    if (samples.isEmpty())
        fail(QCoreApplication::translate("SpectrumProcessing", "宽谱与近边谱没有同时含有效数据的同名晶体。"));
    std::sort(out.energyEv.begin(), out.energyEv.end());
    out.energyEv.erase(std::unique(out.energyEv.begin(), out.energyEv.end()), out.energyEv.end());
    const auto size = out.energyEv.size();
    if (size < 2 || size > maxPoints || samples.size() > maxCrystals || size * samples.size() > maxValues)
        fail(QCoreApplication::translate("SpectrumProcessing", "拼接后的能量点或晶体数超出支持范围。"));
    for (auto it = samples.cbegin(); it != samples.cend(); ++it) {
        checkCancelled(stop);
        QVector<double> row(size, NAN);
        QVector<int> origins(size, 0);
        auto target = out.energyEv.cbegin();
        for (const auto &sample : it.value()) {
            target = std::lower_bound(target, out.energyEv.cend(), sample.energy);
            const auto index = target - out.energyEv.cbegin();
            row[index] = sample.intensity;
            origins[index] = sample.source;
        }
        out.crystals.insert(it.key(), std::move(row));
        out.pointSources.insert(it.key(), std::move(origins));
    }
    out.intensityUnit = wide.intensityUnit;
    out.sources = {wide.sources.join(" | "), near.sources.join(" | ")};
    out.processing = {{"compton_splice", "near_edge_replaces_overlap_without_interpolation"},
                      {"near_edge_scan_divisor", double(divisor)}};
    if (near.processing.contains("air_background"))
        out.processing["air_background"] = near.processing["air_background"];
    if (wide.processing.contains("air_background"))
        out.processing["wide_air_background"] = wide.processing["air_background"];
    inheritTransmission(out.processing, near.processing);
    inheritScanMetadata(out.processing, near.processing);
    inheritScanMetadata(out.processing, wide.processing);
    inheritTransmission(out.processing, {{"wide_transmission", wide.processing.value("transmission")}});
    inheritTransmission(out.processing, {{"wide_transmission", wide.processing.value("wide_transmission")}});
    return out;
}

ProcessedSpectrum SpectrumProcessing::replaceEdges(const ProcessedSpectrum &wide,
                                                   const QVector<ProcessedSpectrum> &edges,
                                                   const std::atomic_bool &stop) {
    if (wide.crystals.isEmpty())
        fail(QCoreApplication::translate("SpectrumProcessing", "请先载入康普顿宽谱。"));
    auto result = wide;
    // Spliced regions can have different scan counts or prior normalization.
    if (!edges.isEmpty())
        result.processing.remove("summed_scan_count");
    result.pointSources.clear();
    result.wideCrystals = edges.isEmpty() ? QMap<QString, QVector<double>>{} : wide.crystals;
    result.sources = {wide.sources.isEmpty() ? QCoreApplication::translate("SpectrumProcessing", "当前原始谱") : wide.sources.join(" | ")};
    for (const auto &edge : edges) {
        checkCancelled(stop);
        if (edge.intensityUnit != wide.intensityUnit)
            fail(QCoreApplication::translate("SpectrumProcessing", "宽谱与近边谱的强度单位不一致。"));
        QVector<qsizetype> indices;
        for (double value : edge.energyEv) {
            auto it = std::lower_bound(wide.energyEv.cbegin(), wide.energyEv.cend(), value);
            if (it != wide.energyEv.cbegin() &&
                (it == wide.energyEv.cend() || std::abs(*(it - 1) - value) < std::abs(*it - value)))
                --it;
            if (it == wide.energyEv.cend() || std::abs(*it - value) > 1e-6)
                fail(QCoreApplication::translate("SpectrumProcessing", "近边能量 %1 eV 与宽谱网格不对齐。请按共同能量网格重新导出。")
                         .arg(value, 0, 'g', 12));
            auto index = it - wide.energyEv.cbegin();
            if (!indices.isEmpty() && index <= indices.last())
                fail(QCoreApplication::translate("SpectrumProcessing", "多个近边点对应同一宽谱点。"));
            indices.append(index);
        }
        qsizetype replaced = 0;
        const int source = int(result.sources.size());
        for (auto row = edge.crystals.cbegin(); row != edge.crystals.cend(); ++row) {
            auto target = result.crystals.find(row.key());
            if (target == result.crystals.end())
                continue;
            auto &origin = result.pointSources[row.key()];
            if (origin.isEmpty())
                origin.fill(0, result.energyEv.size());
            for (qsizetype i = 0; i < indices.size(); ++i) {
                if (!std::isfinite(row.value()[i]))
                    continue;
                const auto index = indices[i];
                if (origin[index] != 0)
                    fail(QCoreApplication::translate("SpectrumProcessing", "近边文件在晶体 %1 的能区重叠，请重新选择。").arg(row.key()));
                target.value()[index] = row.value()[i];
                origin[index] = source;
                ++replaced;
            }
        }
        if (!replaced)
            fail(QCoreApplication::translate("SpectrumProcessing", "近边文件没有可替换的同名晶体强度。"));
        inheritTransmission(result.processing, edge.processing);
        inheritScanMetadata(result.processing, edge.processing);
        result.sources.append(edge.sources.join(" | "));
    }
    return result;
}

ProcessedSpectrum SpectrumProcessing::stitch(const QStringList &files, const SpectrumHdfLayout &layout,
                                             const std::atomic_bool &stop) {
    if (files.isEmpty())
        fail(QCoreApplication::translate("SpectrumProcessing", "请选择谱学 HDF5 文件。"));
    QVector<ProcessedSpectrum> inputs;
    ProcessedSpectrum out;
    QSet<QString> seenFiles;
    QSet<QString> labels;
    qsizetype totalValues = 0;
    for (const auto &file : files) {
        checkCancelled(stop);
        const auto canonical = QFileInfo(file).canonicalFilePath();
        if (seenFiles.contains(canonical))
            continue;
        seenFiles.insert(canonical);
        ProcessedSpectrum input;
        try {
            input = readSpectrum(file, layout);
        } catch (const std::exception &e) {
            fail(QStringLiteral("%1\n%2").arg(QFileInfo(file).fileName(), QString::fromUtf8(e.what())));
        }
        if (!out.intensityUnit.isEmpty() && out.intensityUnit != input.intensityUnit)
            fail(QCoreApplication::translate("SpectrumProcessing", "所选文件的强度单位不一致，请先统一归一化方式。"));
        totalValues += input.crystals.size() * input.energyEv.size();
        if (totalValues > maxValues)
            fail(QCoreApplication::translate("SpectrumProcessing", "待拼接谱学数据超出内存限制，请分批处理。"));
        out.intensityUnit = input.intensityUnit;
        out.energyEv += input.energyEv;
        out.sources += input.sources;
        inheritTransmission(out.processing, input.processing);
        inheritScanMetadata(out.processing, input.processing);
        for (const auto &label : input.crystals.keys())
            labels.insert(label);
        inputs.append(std::move(input));
    }
    std::sort(out.energyEv.begin(), out.energyEv.end());
    qsizetype size = 0;
    for (double energy : std::as_const(out.energyEv))
        if (size == 0 || energy - out.energyEv[size - 1] > energyTolerance)
            out.energyEv[size++] = energy;
    out.energyEv.resize(size);
    if (size < 2 || size > maxPoints || labels.size() > maxCrystals || size * labels.size() > maxValues)
        fail(QCoreApplication::translate("SpectrumProcessing", "拼接后的能量点或晶体数超出支持范围。"));
    for (const auto &label : labels) {
        checkCancelled(stop);
        QVector<double> row(size, NAN);
        QVector<int> counts(size, 0);
        bool present = false;
        for (const auto &input : inputs) {
            auto it = input.crystals.constFind(label);
            if (it == input.crystals.cend())
                continue;
            qsizetype target = 0;
            for (qsizetype i = 0; i < input.energyEv.size(); ++i) {
                double energy = input.energyEv[i], value = it.value()[i];
                while (target + 1 < size && out.energyEv[target + 1] <= energy)
                    ++target;
                if (!std::isfinite(value))
                    continue;
                int count = ++counts[target];
                row[target] = count == 1 ? value : row[target] * (1. - 1. / count) + value / count;
                present = true;
            }
        }
        if (present)
            out.crystals.insert(label, std::move(row));
    }
    if (out.crystals.isEmpty())
        fail(QCoreApplication::translate("SpectrumProcessing", "所选数据集没有有效晶体强度。"));
    return out;
}

CrystalBackground SpectrumProcessing::fit(const QVector<double> &energy, const QVector<double> &intensity,
                                          const BackgroundSettings &settings, const std::atomic_bool &stop) {
    if (energy.size() != intensity.size() || energy.size() < 2 || settings.windows.isEmpty())
        fail(QCoreApplication::translate("SpectrumProcessing", "缺少可拟合的晶体谱或能量区间。"));
    for (auto window : settings.windows)
        if (!std::isfinite(window.first) || !std::isfinite(window.second) || window.first >= window.second)
            fail(QCoreApplication::translate("SpectrumProcessing", "拟合区间的结束值须大于起始值。"));
    const double span = energy.last() - energy.first(), origin = energy.first() + .5 * span;
    if (!(span > 0) || !std::isfinite(span))
        fail(QCoreApplication::translate("SpectrumProcessing", "能量范围无效。"));
    QVector<double> x, y;
    double scale = 0;
    for (qsizetype i = 0; i < energy.size(); ++i) {
        if (!std::isfinite(intensity[i]))
            continue;
        if (std::any_of(settings.windows.begin(), settings.windows.end(), [&](auto window) {
                return energy[i] >= window.first && energy[i] <= window.second;
            })) {
            x.append((energy[i] - origin) / span);
            y.append(intensity[i]);
            scale = std::max(scale, std::abs(intensity[i]));
        }
    }
    if (x.size() < (settings.pearson ? 8 : 2))
        fail(QCoreApplication::translate("SpectrumProcessing", "拟合区间内至少需要 %1 个有效点。").arg(settings.pearson ? 8 : 2));
    scale = scale > 0 ? scale : 1;
    for (double &value : y)
        value /= scale;
    const double meanX = std::accumulate(x.begin(), x.end(), 0.) / x.size();
    const double meanY = std::accumulate(y.begin(), y.end(), 0.) / y.size();
    double xx = 0, xy = 0, yy = 0;
    for (qsizetype i = 0; i < x.size(); ++i) {
        const double dx = x[i] - meanX, dy = y[i] - meanY;
        xx += dx * dx;
        xy += dx * dy;
        yy += dy * dy;
    }
    if (!(xx > 0))
        fail(QCoreApplication::translate("SpectrumProcessing", "拟合区间缺少不同的能量点。"));
    const double slope = xy / xx, intercept = meanY - slope * meanX;
    Parameters best;
    double bestError = INFINITY;
    auto squaredError = [&](const Parameters &p) {
        double error = 0;
        for (qsizetype i = 0; i < x.size(); ++i) {
            const double residual = y[i] - pearsonValue(x[i], p);
            error += residual * residual;
        }
        return error;
    };
    if (settings.pearson) {
        auto extrema = std::minmax_element(y.begin(), y.end());
        const double height = *extrema.second - *extrema.first;
        if (height < 1e-10)
            fail(QCoreApplication::translate("SpectrumProcessing", "所选区间没有可辨识的康普顿峰。"));
        const Parameters lower{settings.zeroBaseline ? 0. : -INFINITY, 0., -1.5, std::log(1e-5), std::log(.51)};
        const Parameters upper{settings.zeroBaseline ? 0. : INFINITY, 100., 1.5, std::log(5.), std::log(1000.)};
        for (double initialWidth : {.08, .25, .7}) {
            Parameters p;
            p << (settings.zeroBaseline ? 0. : *extrema.first), height, x[extrema.second - y.begin()],
                std::log(initialWidth), std::log(2.);
            double error = squaredError(p), damping = 1e-3;
            for (int iteration = 0; iteration < 400; ++iteration) {
                checkCancelled(stop);
                Eigen::Matrix<double, 5, 5> normal = Eigen::Matrix<double, 5, 5>::Zero();
                Parameters gradient = Parameters::Zero();
                for (qsizetype i = 0; i < x.size(); ++i) {
                    Parameters j;
                    const double residual = y[i] - pearsonValue(x[i], p, &j);
                    normal.noalias() += j * j.transpose();
                    gradient.noalias() += j * residual;
                }
                for (int k = settings.zeroBaseline ? 0 : 1; k < 5; ++k) {
                    if ((p[k] <= lower[k] && gradient[k] < 0) || (p[k] >= upper[k] && gradient[k] > 0)) {
                        normal.row(k).setZero();
                        normal.col(k).setZero();
                        normal(k, k) = 1.;
                        gradient[k] = 0.;
                    }
                }
                if (gradient.norm() < 1e-10 || error < 1e-16) {
                    if (error < bestError) {
                        best = p;
                        bestError = error;
                    }
                    break;
                }
                normal.diagonal().array() += damping * (normal.diagonal().array() + 1e-12);
                Parameters candidate = p + normal.ldlt().solve(gradient);
                if (!candidate.allFinite())
                    break;
                candidate = candidate.cwiseMax(lower).cwiseMin(upper);
                const double trial = squaredError(candidate);
                if (trial < error) {
                    const double improvement = error - trial;
                    p = candidate;
                    error = trial;
                    damping = std::max(1e-12, damping * .3);
                    if (improvement < 1e-12 * (1 + error)) {
                        if (error < bestError) {
                            best = p;
                            bestError = error;
                        }
                        break;
                    }
                } else {
                    damping *= 10;
                    if (damping > 1e14)
                        break;
                }
            }
        }
        if (!std::isfinite(bestError) || best[1] <= 1e-9)
            fail(QCoreApplication::translate("SpectrumProcessing", "Pearson VII 拟合未收敛或峰高无效。请调整康普顿拟合区间。"));
    } else {
        bestError = 0;
        for (qsizetype i = 0; i < x.size(); ++i) {
            double residual = y[i] - (intercept + slope * x[i]);
            bestError += residual * residual;
        }
    }
    CrystalBackground result;
    result.settings = settings;
    result.rSquared = yy > 0 ? 1 - bestError / yy : NAN;
    if (settings.pearson) {
        result.centerEv = origin + span * best[2];
        result.fwhmEv = span * std::exp(best[3]);
        result.exponent = std::exp(best[4]);
        result.peakHeight = scale * best[1];
    } else {
        result.parameters["slope_per_ev"] = scale * slope / span;
        result.parameters["intercept_at_zero"] = scale * (intercept - slope * origin / span);
    }
    for (qsizetype i = 0; i < energy.size(); ++i) {
        const double pos = (energy[i] - origin) / span;
        const double value = scale * (settings.pearson ? pearsonValue(pos, best) : intercept + slope * pos);
        result.background.append(std::isfinite(intensity[i]) ? value : NAN);
        result.corrected.append(intensity[i] - value);
    }
    return result;
}

CrystalBackground SpectrumProcessing::fitPolynomial(const QVector<double> &energy, const QVector<double> &intensity,
                                                    const BackgroundSettings &settings, int order,
                                                    const std::atomic_bool &stop) {
    if (order < 0 || order > maxBackgroundPolynomialOrder || energy.size() != intensity.size() ||
        settings.windows.isEmpty())
        fail(QCoreApplication::translate("SpectrumProcessing", "多项式背景的阶数、能量轴或拟合能区无效。"));

    QVector<double> x, y;
    double intensityScale = 0.;
    for (qsizetype i = 0; i < energy.size(); ++i) {
        if ((i & 255) == 0)
            checkCancelled(stop);
        if (std::isfinite(energy[i]) && std::isfinite(intensity[i]) &&
            std::any_of(settings.windows.cbegin(), settings.windows.cend(), [&](auto window) {
                return window.first <= energy[i] && energy[i] <= window.second;
            })) {
            x.append(energy[i]);
            y.append(intensity[i]);
            intensityScale = std::max(intensityScale, std::abs(intensity[i]));
        }
    }
    if (x.size() < order + 1)
        fail(QCoreApplication::translate("SpectrumProcessing", "拟合区间内至少需要 %1 个有效点。").arg(order + 1));

    const auto [lo, hi] = std::minmax_element(x.cbegin(), x.cend());
    const double span = *hi - *lo, center = *lo + .5 * span, scale = span > 0. ? .5 * span : 1.;
    if (!std::isfinite(span))
        fail(QCoreApplication::translate("SpectrumProcessing", "能量范围无效。"));
    const Eigen::MatrixXd basis = polynomialBasis(x.constData(), x.size(), order, center, scale);
    const Eigen::ColPivHouseholderQR<Eigen::MatrixXd> fit(basis);
    if (fit.rank() != order + 1)
        fail(QCoreApplication::translate("SpectrumProcessing", "拟合区间缺少不同的能量点。"));
    intensityScale = intensityScale > 0. ? intensityScale : 1.;
    const Eigen::VectorXd values = Eigen::Map<const Eigen::VectorXd>(y.constData(), y.size()) / intensityScale;
    const Eigen::VectorXd coefficients = fit.solve(values);
    const double variance = (values.array() - values.mean()).matrix().squaredNorm();

    CrystalBackground result;
    result.settings = settings;
    result.rSquared = variance > 0. ? 1. - (values - basis * coefficients).squaredNorm() / variance : NAN;
    QJsonArray savedCoefficients;
    for (int degree = 0; degree <= order; ++degree)
        savedCoefficients.append(coefficients[degree] * intensityScale);
    result.parameters = {{"order", order}, {"energy_center_ev", center}, {"energy_scale_ev", scale},
                         {"coefficients_ascending", savedCoefficients}};
    result.background.reserve(energy.size());
    result.corrected.reserve(energy.size());
    for (qsizetype i = 0; i < energy.size(); ++i) {
        if ((i & 255) == 0)
            checkCancelled(stop);
        double value = NAN;
        if (std::isfinite(intensity[i]) && std::isfinite(energy[i])) {
            value = intensityScale * polynomialValue(coefficients, (energy[i] - center) / scale);
            if (!std::isfinite(value))
                fail(QCoreApplication::translate("SpectrumProcessing", "多项式背景在实测能区内超出数值范围。"));
        }
        result.background.append(value);
        result.corrected.append(intensity[i] - value);
    }
    return result;
}

void SpectrumProcessing::save(const QString &path, const ProcessedSpectrum &data,
                              const QMap<QString, CrystalBackground> &backgrounds,
                              const QMap<QString, QMap<QString, QVector<double>>> &components,
                              const SpectrumAirExport &air, const ValenceReference *profile) {
    if (data.crystals.isEmpty() || data.energyEv.size() < 2)
        fail(QCoreApplication::translate("SpectrumProcessing", "没有可保存的谱学结果。"));
    FileCommit::commitFile(path, [&](const QString &staged) {
        ImagingH5 hdf(staged, true, ConfigDoc::Type::SpectrumHdf);
        const auto labels = data.crystals.keys();
        const auto n = data.energyEv.size();
        QVector<quint64> shape{quint64(labels.size()), quint64(n)};
        hdf.write(QString(group) + "energy_transfer_ev", {quint64(n)}, data.energyEv.constData());
        hdf.writeStrings(QString(group) + "crystal_labels", labels);
        hdf.writeText(QString(group) + "intensity_unit", data.intensityUnit);
        if (!data.sources.isEmpty())
            hdf.writeStrings(QString(group) + "source_files", data.sources);
        auto writeRows = [&](const QString &name, qsizetype columns,
                             const std::function<QVector<double>(const QString &)> &row) {
            QVector<double> values;
            values.reserve(labels.size() * columns);
            for (const auto &label : labels) {
                auto next = row(label);
                if (next.size() != columns)
                    fail(QCoreApplication::translate("SpectrumProcessing", "晶体 %1 的强度长度与能量轴不一致。").arg(label));
                values += next;
            }
            hdf.write(QString(group) + name, {quint64(labels.size()), quint64(columns)}, values.constData());
        };
        auto matrix = [&](const QString &name, const auto &row) { writeRows(name, n, row); };
        matrix("intensity", [&](const QString &label) { return data.crystals.value(label); });
        if (!air.rows.isEmpty()) {
            auto summed = [&](const QString &label) { return air.summed.value(air.rows.value(label, -1)); };
            matrix("air_background", summed);
            matrix("intensity_before_air", [&](const QString &label) {
                auto before = data.crystals.value(label);
                const auto background = summed(label);
                for (int i = 0; i < n; ++i)
                    before[i] += background[i];
                return before;
            });
            // Keep the actual incident axis for each repeat. Dark features common
            // to a detector can disappear when shifted by different elastic centers.
            for (int i = 0; i < air.scans.size(); ++i) {
                const auto &scan = air.scans.at(i);
                const auto prefix = QString("air_scans/%1/").arg(i + 1);
                const auto count = scan.energyKev.size();
                hdf.write(QString(group) + prefix + "incident_energy_kev", {quint64(count)},
                          scan.energyKev.constData());
                writeRows(prefix + "intensity_before_air", count, [&](const QString &label) {
                    return scan.uncorrected(air.rows.value(label), scan.airFiltered);
                });
                writeRows(prefix + "air_background", count, [&](const QString &label) {
                    const auto &estimate = scan.air.at(air.rows.value(label));
                    return estimate.applied() ? estimate.background : QVector<double>(count, 0.);
                });
            }
        }
        if (!data.wideCrystals.isEmpty())
            matrix("compton_wide_intensity",
                   [&](const QString &label) { return data.wideCrystals.value(label); });
        if (profile) {
            const QString prefix = QString(group) + "valence_reference/";
            const auto count = profile->pz.size();
            auto vector = [&](const QString &name, const QVector<double> &values) {
                if (count < 2 || values.size() != count)
                    fail(QCoreApplication::translate("SpectrumProcessing", "价电子参考轮廓长度与动量轴不一致。"));
                hdf.write(prefix + name, {quint64(count)}, values.constData());
            };
            vector("pz_au", profile->pz);
            vector("measured_j", profile->measured);
            vector("symmetric_j", profile->symmetric);
            vector("odd_j", profile->odd);
            vector("corrected_j", profile->corrected);
            hdf.writeStrings(prefix + "crystal_labels", profile->labels);
        }
        if (!data.processing.isEmpty())
            hdf.writeText(
                QString(group) + "processing_json",
                QString::fromUtf8(QJsonDocument(data.processing).toJson(QJsonDocument::Compact)));

        if (!data.geometry.isEmpty()) {
            QVector<double> q, e0, angles;
            for (const auto &label : labels) {
                const auto g = data.geometry.value(label);
                q.append(g.qMean);
                e0.append(g.analyzerKev);
                angles.append(g.angleDeg);
            }
            hdf.write(QString(group) + "q_mean_inv_angstrom", {quint64(labels.size())}, q.constData());
            hdf.write(QString(group) + "analyzer_energy_kev", {quint64(labels.size())}, e0.constData());
            hdf.write(QString(group) + "two_theta_deg", {quint64(labels.size())}, angles.constData());
        }
        if (!data.pointSources.isEmpty()) {
            QVector<quint64> sources;
            sources.reserve(labels.size() * n);
            for (const auto &label : labels) {
                auto it = data.pointSources.constFind(label);
                for (qsizetype i = 0; i < n; ++i)
                    sources.append(it == data.pointSources.cend() ? 0 : quint64(it.value().value(i)));
            }
            hdf.writeUInt(QString(group) + "source_index", shape, sources.constData());
        }

        if (!backgrounds.isEmpty()) {
            matrix("background", [&](const QString &label) {
                auto fit = backgrounds.constFind(label);
                return fit == backgrounds.cend() ? QVector<double>(n, NAN) : fit->background;
            });
            matrix("corrected", [&](const QString &label) {
                auto fit = backgrounds.constFind(label);
                return fit == backgrounds.cend() ? QVector<double>(n, NAN) : fit->corrected;
            });
            for (auto term = components.cbegin(); term != components.cend(); ++term)
                matrix("background_" + term.key(), [&](const QString &label) {
                    const auto row = term.value().constFind(label);
                    return row == term.value().cend() ? QVector<double>(n, NAN) : *row;
                });
            QJsonObject metadata;
            for (auto fit = backgrounds.cbegin(); fit != backgrounds.cend(); ++fit) {
                QJsonArray windows;
                for (auto range : fit->settings.windows)
                    windows.append(QJsonArray{range.first, range.second});
                metadata[fit.key()] = QJsonObject{
                    {"model", fit->method.isEmpty() ? (fit->settings.pearson ? "Pearson VII" : "linear")
                                                    : fit->method},
                    {"fit_windows_ev", windows},
                    {"r_squared", fit->rSquared},
                    {"center_ev", fit->centerEv},
                    {"fwhm_ev", fit->fwhmEv},
                    {"exponent", fit->exponent}};
            }
            hdf.writeText(QString(group) + "background_fit_json",
                          QString::fromUtf8(QJsonDocument(metadata).toJson(QJsonDocument::Compact)));
        }
        hdf.attributes(QString(group).chopped(1), {{"schema", ConfigDoc::schema(ConfigDoc::Type::SpectrumHdf)}});
    });
}

void SpectrumProcessing::saveText(const QString &path, const ProcessedSpectrum &data,
                                  const QMap<QString, CrystalBackground> &backgrounds,
                                  const QMap<QString, QMap<QString, QVector<double>>> &components) {
    const auto count = data.energyEv.size();
    if (data.crystals.isEmpty() || count < 2)
        fail(QCoreApplication::translate("SpectrumProcessing", "没有可保存的谱学结果。"));
    QVector<QPair<QString, const QVector<double> *>> columns{{"Energy Transfer (eV)", &data.energyEv}};
    for (auto input = data.crystals.cbegin(); input != data.crystals.cend(); ++input) {
        const auto &label = input.key();
        auto append = [&](const QString &field, const QVector<double> *samples) {
            if (samples && samples->size() != count)
                fail(QCoreApplication::translate("SpectrumProcessing", "晶体 %1 的强度长度与能量轴不一致。").arg(label));
            columns.append({label + "_" + field, samples});
        };
        append("input", &input.value());
        for (auto term = components.cbegin(); term != components.cend(); ++term) {
            const auto row = term->constFind(label);
            append("background_" + term.key(), row == term->cend() ? nullptr : &row.value());
        }
        const auto fit = backgrounds.constFind(label);
        append("background_total", fit == backgrounds.cend() ? nullptr : &fit->background);
        append("corrected", fit == backgrounds.cend() ? nullptr : &fit->corrected);
    }

    FileCommit::commitFile(path, [&](const QString &staged) {
        QFile output(staged);
        const auto writeError = [&] {
            fail(QCoreApplication::translate("SpectrumProcessing", "无法完成文本文件写入：%1").arg(path));
        };
        if (!output.open(QIODevice::WriteOnly))
            writeError();
        QTextStream stream(&output);
        stream.setEncoding(QStringConverter::Utf8);
        stream.setLocale(QLocale::c());
        stream.setRealNumberPrecision(std::numeric_limits<double>::max_digits10);
        for (qsizetype i = 0; i < columns.size(); ++i) {
            if (i)
                stream << '\t';
            stream << columns[i].first;
        }
        stream << '\n';
        for (qsizetype row = 0; row < count; ++row) {
            for (qsizetype column = 0; column < columns.size(); ++column) {
                if (column)
                    stream << '\t';
                const auto samples = columns[column].second;
                const double value = samples ? (*samples)[row] : NAN;
                if (std::isfinite(value))
                    stream << value;
                else
                    stream << "nan";
            }
            stream << '\n';
        }
        stream.flush();
        if (stream.status() != QTextStream::Ok || !output.flush())
            writeError();
    });
}
