#include "Spectroscopy.h"
#include "AnalyzerGeometry.h"
#include "ScanEnergy.h"
#include <QCoreApplication>
#include "SpectrumProcessing.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "Save.h"
#include <QTextStream>
#include <QUuid>
#include <algorithm>
#include <array>
#include <numeric>
#include <utility>

namespace {
constexpr qsizetype maxPixelSpectraValues = 8'000'000;
[[noreturn]] void fail(const QString &message) {
    throw std::runtime_error(message.toUtf8().constData());
}
void checkCancel(const std::atomic_bool &cancel) {
    if (cancel.load())
        fail(QCoreApplication::translate("Spectroscopy", "已取消谱学计算。"));
}
QString detectorPath(int d) {
    return d == 0 ? "/entry/data/D_LAMBDA" : "/entry/data/D_MINIPIX";
}
QVector<double> vectorData(const QString &file, const QString &path, int size = -1) {
    auto data = HdfFile::read({file, path, {}, 0, -1});
    if (!data.error.isEmpty() || data.sampled || data.dims.size() != 1 ||
        (size >= 0 && data.values.size() != size))
        fail(QCoreApplication::translate("Spectroscopy", "向量读取失败或长度不匹配：%1\n%2").arg(path, data.error));
    return data.values;
}
QString energyPath(const QString &file, const QString &requested) {
    if (requested != "auto")
        return requested;
    for (const auto &path : {"/entry/instrument/M_DCM_B5Energy", "/entry/instrument/M_DCM_B5Energy_readback"})
        try {
            if (HdfFile::inspect(file, path).dims.size() == 1)
                return path;
        } catch (const std::exception &) {
        }
    fail(QCoreApplication::translate("Spectroscopy", "找不到实测能量轴，请指定能量数据集。"));
}
DataSlice imageData(const QString &name, const QSize &size) {
    DataSlice image;
    image.path = name;
    image.width = size.width();
    image.height = size.height();
    image.xAxis = 1;
    image.yAxis = 0;
    image.dims = {quint64(size.height()), quint64(size.width())};
    image.starts = {0, 0};
    image.strides = {1, 1};
    image.values.fill(0, size.width() * size.height());
    return image;
}
void imageStats(DataSlice &image) {
    image.minimum = INFINITY;
    image.maximum = -INFINITY;
    long double sum = 0;
    image.finiteCount = 0;
    for (double v : image.values)
        if (std::isfinite(v)) {
            image.minimum = std::min(image.minimum, v);
            image.maximum = std::max(image.maximum, v);
            sum += v;
            ++image.finiteCount;
        }
    image.sum = double(sum);
    image.mean = image.finiteCount ? double(sum / image.finiteCount) : NAN;
    if (!image.finiteCount)
        image.minimum = image.maximum = NAN;
}
SpectrumScan scanAxes(const QString &file, const QString &requestedEnergy, const QString &monitorPath, bool normalize) {
    if (HdfFile::formatFromFileName(file) == ScanFormat::GridScan)
        fail(QCoreApplication::translate("Spectroscopy", "grid_scan 属于成像数据，不能作为一维谱学扫描：%1").arg(file));
    SpectrumScan scan;
    scan.file = QFileInfo(file).absoluteFilePath();
    scan.energyPath = energyPath(file, requestedEnergy);
    scan.energyKev = vectorData(file, scan.energyPath);
    int count = int(scan.energyKev.size());
    if (count < 2)
        fail(QCoreApplication::translate("Spectroscopy", "能量扫描至少需要两个点。"));
    // Frame indices, including repeats, must stay aligned with both detectors.
    // Build a separate ordered grid only where interpolation requires one.
    ScanEnergy::validate(scan.energyKev);
    scan.warnings = ScanEnergy::inspect(scan.energyKev).metadata();
    scan.i0Path = normalize ? monitorPath : QString();
    scan.i0Before = normalize ? vectorData(file, scan.i0Path, count) : QVector<double>(count, 1);
    for (double &v : scan.i0Before)
        v = std::abs(v);
    scan.i0After = scan.i0Before;
    return scan;
}

enum class ScanRole { Elastic, MaskReference, Sample, Blank };

SpectrumScan loadScan(const QString &file, const SpectrumSettings &settings, ScanRole role,
                      const ElasticCalibration *calibration, bool projection, const std::atomic_bool &cancel,
                      Spectroscopy::Progress progress, QVector<PixelSpectra> *spectra = nullptr, int detector = -1) {
    checkCancel(cancel);
    const bool elastic = role == ScanRole::Elastic;
    const bool normalize = elastic ? settings.normalizeElastic : settings.normalizeXrs;
    auto scan = scanAxes(file, elastic ? settings.elasticEnergy : settings.xrsEnergy,
                         elastic ? settings.elasticI0 : settings.xrsI0, normalize);
    const int count = int(scan.energyKev.size());
    QVector<double> repairWeight(count, -1.);
    QJsonArray midpointRepairs;
    if (normalize && !elastic && settings.repairGlitches) {
        if (!(settings.glitchDropFraction > 0 && settings.glitchDropFraction < 1))
            fail(QCoreApplication::translate("Spectroscopy", "I0 跌幅阈值须介于 0% 与 100% 之间。"));
        const double ratio = 1 - settings.glitchDropFraction;
        for (int i = 1; i < count - 1; ++i) {
            const double a = scan.i0Before[i - 1], b = scan.i0Before[i], c = scan.i0Before[i + 1];
            if (std::isfinite(a) && a > 0 && std::isfinite(c) && c > 0 &&
                (!std::isfinite(b) || b < ratio * std::min(a, c))) {
                const double left = scan.energyKev[i - 1], right = scan.energyKev[i + 1], e = scan.energyKev[i];
                // A plateau or a reversal may put both neighbours at the same
                // energy or outside a bracket. Never divide by zero or extrapolate.
                const bool bracketed = left != right && e >= std::min(left, right) && e <= std::max(left, right);
                const double w = bracketed ? (e - left) / (right - left) : .5;
                if (!bracketed)
                    midpointRepairs.append(i);
                scan.i0After[i] = a + w * (c - a);
                repairWeight[i] = w;
                scan.glitches.append(i);
            }
        }
    }
    if (!midpointRepairs.isEmpty())
        scan.warnings["i0_midpoint_indices"] = midpointRepairs;
    for (double v : scan.i0After)
        if (!std::isfinite(v) || v <= 0)
            fail(QCoreApplication::translate("Spectroscopy", "I0 存在零值或非有限值且无法修复，请检查扫描或关闭归一化。"));
    if (calibration) {
        scan.raw.resize(75);
        scan.filtered.resize(75);
        for (int i = 0; i < 75; ++i)
            if (calibration->adjusted.items()[i].state == RoiState::Valid) {
                scan.raw[i].fill(0, count);
                scan.filtered[i].fill(0, count);
            }
    }
    if (role == ScanRole::Sample && settings.air.enabled()) {
        scan.airSettings = settings.air;
        scan.airFiltered = settings.useFilter;
        scan.airNormalized = settings.normalizeXrs;
        scan.air.resize(75);
    }
    QVector<bool> empty(count, detector < 0);
    for (int d = 0; d < 2; ++d) {
        if (detector >= 0 && detector != d)
            continue;
        checkCancel(cancel);
        const auto node = HdfFile::inspect(file, detectorPath(d));
        if (node.dims.size() != 3 || node.dims[0] != quint64(count))
            fail(QCoreApplication::translate("Spectroscopy", "探测器帧数与能量轴不一致：%1").arg(detectorPath(d)));
        QSize size(int(node.dims[2]), int(node.dims[1]));
        if (calibration && calibration->sizes[d] != size)
            fail(QCoreApplication::translate("Spectroscopy", "扫描的探测器尺寸与弹性标定不一致。"));
        QVector<QVector<int>> offsets;
        if (spectra) {
            offsets.reserve(spectra->size());
            for (auto &crystal : *spectra) {
                if (size != crystal.detectorSize)
                    fail(QCoreApplication::translate("Spectroscopy", "参考扫描与 ROI 探测器尺寸不一致。"));
                if (crystal.pixels.size() > maxPixelSpectraValues / count)
                    fail(QCoreApplication::translate("Spectroscopy", "像素谱矩阵过大，请缩小初始 ROI。"));
                crystal.energyKev = scan.energyKev;
                QVector<int> indices;
                indices.reserve(crystal.pixels.size());
                crystal.intensity.reserve(crystal.pixels.size());
                for (const auto &point : crystal.pixels) {
                    if (!QRect(QPoint(), size).contains(point))
                        fail(QCoreApplication::translate("Spectroscopy", "ROI 超出参考扫描范围。"));
                    indices.append(point.y() * size.width() + point.x());
                    crystal.intensity.append(QVector<double>(count));
                }
                offsets.append(std::move(indices));
            }
        }
        DataSlice image = projection ? imageData(detectorPath(d), size) : DataSlice{};
        AirSampler sampler;
        const bool localAir = scan.airSettings.mode == AirMode::DarkNmf;
        if (localAir)
            sampler.prepare(*calibration, settings.useFilter, d, settings.air, count, cancel);
        QVector<double> pending, previous;
        auto process = [&](int index, QVector<double> &raw) {
            const double divisor = normalize ? scan.i0After[index] : 1;
            const double *pixels = raw.constData();
            if (localAir)
                sampler.collect(index, pixels, divisor);
            if (spectra) {
                for (qsizetype r = 0; r < offsets.size(); ++r) {
                    const auto &indices = offsets.at(r);
                    auto &intensity = (*spectra)[r].intensity;
                    for (qsizetype p = 0; p < indices.size(); ++p)
                        intensity[p][index] = pixels[indices[p]] / divisor;
                }
            }
            if (projection) {
                double *sum = image.values.data();
                for (qsizetype k = 0; k < raw.size(); ++k) {
                    if (!std::isfinite(pixels[k]))
                        fail(QCoreApplication::translate("Spectroscopy", "探测器包含非有限计数。"));
                    sum[k] += pixels[k] / divisor;
                }
            }
            if (calibration) {
                int start = d == 0 ? 0 : 60, end = d == 0 ? 60 : 75;
                for (int r = start; r < end; ++r) {
                    if (calibration->adjusted.items()[r].state != RoiState::Valid)
                        continue;
                    long double whole = 0, filtered = 0;
                    for (int pixel : calibration->pixels[r]) {
                        double v = pixels[pixel];
                        if (!std::isfinite(v))
                            fail(QCoreApplication::translate("Spectroscopy", "ROI 内出现非有限计数。"));
                        whole += v;
                    }
                    for (int pixel : calibration->filteredPixels[r])
                        filtered += pixels[pixel];
                    scan.raw[r][index] = double(whole / divisor);
                    scan.filtered[r][index] = double(filtered / divisor);
                }
            }
        };
        HdfFile::visitFrames(file, detectorPath(d), cancel,
                             [&](int i, const double *raw, int width, int height) {
                                 // Check the original frames before any requested I0 repair.
                                 if (empty[i])
                                     empty[i] = std::all_of(raw, raw + width * height, [](double v) { return v == 0.; });
                                 if (i == 0)
                                     pending = QVector<double>(raw, raw + width * height);
                                 else {
                                     const double w = repairWeight[i - 1];
                                     if (w >= 0) {
                                         double *values = pending.data();
                                         const double *prev = previous.constData();
                                         for (int k = 0; k < width * height; ++k)
                                             values[k] = prev[k] + w * (raw[k] - prev[k]);
                                     }
                                     process(i - 1, pending);
                                     previous = std::move(pending);
                                     pending = QVector<double>(raw, raw + width * height);
                                 }
                                 if (progress && (i % 16 == 0 || i == count - 1))
                                     progress(QStringLiteral("%1 · %2").arg(QFileInfo(file).fileName(),
                                                                            d == 0 ? "LAMBDA" : "MINIPIX"),
                                              (d * 100 + i * 100 / count) / 2);
                             });
        process(count - 1, pending);
        if (localAir) {
            if (progress)
                progress(QCoreApplication::translate("AirBackground", "正在拟合暗区本底 · %1")
                             .arg(d == 0 ? "LAMBDA" : "MINIPIX"),
                         d == 0 ? 49 : 99);
            sampler.finish(scan, cancel);
        }
        if (projection) {
            imageStats(image);
            scan.images.append(image);
        }
    }
    QJsonArray emptyIndices;
    for (int i = 0; i < count; ++i)
        if (empty[i])
            emptyIndices.append(i);
    if (!emptyIndices.isEmpty())
        scan.warnings["empty_detector_indices"] = emptyIndices;
    return scan;
}
bool solve4(double matrix[4][4], double rhs[4], double solution[4]) {
    for (int i = 0; i < 4; ++i) {
        int best = i;
        for (int j = i + 1; j < 4; ++j)
            if (std::abs(matrix[j][i]) > std::abs(matrix[best][i]))
                best = j;
        if (std::abs(matrix[best][i]) < 1e-18)
            return false;
        for (int k = 0; k < 4; ++k)
            std::swap(matrix[i][k], matrix[best][k]);
        std::swap(rhs[i], rhs[best]);
        double scale = matrix[i][i];
        for (int k = i; k < 4; ++k)
            matrix[i][k] /= scale;
        rhs[i] /= scale;
        for (int j = 0; j < 4; ++j)
            if (j != i) {
                double factor = matrix[j][i];
                for (int k = i; k < 4; ++k)
                    matrix[j][k] -= factor * matrix[i][k];
                rhs[j] -= factor * rhs[i];
            }
    }
    for (int i = 0; i < 4; ++i)
        solution[i] = rhs[i];
    return true;
}
double peak(double x, const std::array<double, 4> &p, int model, double *derivative = nullptr) {
    const double width = std::exp(p[2]), z = (x - p[1]) / width;
    const double g = model == 0 ? 1 / (1 + z * z) : std::exp(-0.5 * z * z);
    if (derivative) {
        derivative[0] = g;
        derivative[1] = model == 0 ? p[0] * 2 * z / width * g * g : p[0] * g * z / width;
        derivative[2] = model == 0 ? p[0] * 2 * z * z * g * g : p[0] * g * z * z;
        derivative[3] = 1;
    }
    return p[0] * g + p[3];
}
double interpolate(const QVector<double> &x, const QVector<double> &y, double target) {
    auto it = std::lower_bound(x.begin(), x.end(), target);
    if (it == x.begin())
        return y.first();
    if (it == x.end())
        return y.last();
    int i = int(it - x.begin());
    double t = (target - x[i - 1]) / (x[i] - x[i - 1]);
    return y[i - 1] * (1 - t) + y[i] * t;
}

void checkAirScans(const SpectrumSettings &s, const QVector<SpectrumScan> &scans) {
    const auto air = s.air.metadata();
    for (const auto &scan : scans)
        if (scan.airSettings.metadata() != air ||
            (s.air.enabled() && (scan.air.size() != 75 || scan.airFiltered != s.useFilter ||
                                 scan.airNormalized != s.normalizeXrs)))
            fail(
                QCoreApplication::translate("AirBackground", "空气本底或积分参数已改变，请重新提取扫描谱。"));
}

void subtractBlank(SpectrumScan &sample, const SpectrumScan &blank, const SpectrumSettings &s,
                   const ElasticCalibration &calibration, const std::atomic_bool &cancel) {
    const auto sampleAngles = AnalyzerGeometry::readAngles(sample.file);
    const auto blankAngles = AnalyzerGeometry::readAngles(blank.file);
    const ScanEnergy::Grid blankGrid(blank.energyKev);
    const auto &x = blankGrid.energies();
    // Allow only motor readback jitter near identical end setpoints, not extrapolation.
    const double loTolerance = std::min(2.5e-5, .25 * (x[1] - x[0]));
    const double hiTolerance = std::min(2.5e-5, .25 * (x.last() - x[x.size() - 2]));
    QJsonObject angles;
    QJsonArray glitches;
    for (int point : blank.glitches)
        glitches.append(point);
    for (double energy : sample.energyKev)
        if (energy < x.first() - loTolerance || energy > x.last() + hiTolerance)
            fail(QCoreApplication::translate("AirBackground", "空气空白未覆盖扫描的入射能量范围：%1")
                     .arg(sample.file));
    for (int r = 0; r < 75; ++r) {
        checkCancel(cancel);
        const auto &roi = calibration.adjusted.items()[r];
        if (roi.state != RoiState::Valid)
            continue;
        const auto module = AnalyzerGeometry::moduleForCrystal(roi.label);
        if (sampleAngles.contains(module) && blankAngles.contains(module)) {
            const double difference = std::abs(sampleAngles[module] - blankAngles[module]);
            if (difference > .1)
                fail(QCoreApplication::translate("AirBackground",
                                                 "空气空白与扫描的 %1 模组角度相差超过 0.1°。")
                         .arg(module));
            angles[module] = difference;
        } else {
            angles[module] = QJsonValue::Null;
        }
        const auto y = blankGrid.mean(blank.uncorrected(r, s.useFilter));
        auto &background = sample.air[r].background;
        background.reserve(sample.energyKev.size());
        for (double energy : sample.energyKev) {
            const double value = interpolate(x, y, energy) * s.air.scale;
            if (!std::isfinite(value) || value < 0.)
                fail(QCoreApplication::translate("AirBackground", "空气空白中有无效的本底计数。"));
            background.append(value);
        }
    }
    sample.blankChecks = {
        {"energy_path", blank.energyPath}, {"i0_path", blank.i0Path}, {"energy_min_keV", x.first()},
        {"energy_max_keV", x.last()},      {"points", blank.energyKev.size()}, {"glitches", glitches},
        {"angle_difference_deg", angles}};
    if (!blank.warnings.isEmpty())
        sample.blankChecks["scan_warnings"] = blank.warnings;
}
QJsonArray numbers(const QVector<double> &values) {
    QJsonArray out;
    for (auto v : values)
        out.append(std::isfinite(v) ? QJsonValue(v) : QJsonValue());
    return out;
}
} // namespace

ElasticFit Spectroscopy::fitPeak(const QVector<double> &energy, const QVector<double> &intensity,
                                 const SpectrumSettings &s) {
    ElasticFit result;
    if (energy.size() != intensity.size() || energy.size() < 8) {
        result.reason = QCoreApplication::translate("Spectroscopy", "拟合至少需要 8 个有效能量点。");
        return result;
    }
    for (int i = 0; i < energy.size(); ++i)
        if (!std::isfinite(energy[i]) || !std::isfinite(intensity[i])) {
            result.reason = QCoreApplication::translate("Spectroscopy", "拟合数据含非有限值。");
            return result;
        }
    auto minmax = std::minmax_element(intensity.begin(), intensity.end());
    double scale = *minmax.second;
    if (!(scale > 0) || *minmax.second - *minmax.first <= std::max(1e-12, std::abs(scale) * 1e-10)) {
        result.reason = QCoreApplication::translate("Spectroscopy", "谱线为空、全零或无峰形变化。");
        return result;
    }
    const auto limits = std::minmax_element(energy.cbegin(), energy.cend());
    double origin = (*limits.first + *limits.second) * 500,
           span = (*limits.second - *limits.first) * 1000;
    if (!(span > 0)) {
        result.reason = QCoreApplication::translate("Spectroscopy", "能量范围为零。");
        return result;
    }
    QVector<double> x, y;
    for (int i = 0; i < energy.size(); ++i) {
        x.append(energy[i] * 1000 - origin);
        y.append(intensity[i] / scale);
    }
    int maximum = int(std::max_element(y.begin(), y.end()) - y.begin());
    double baseline = (y.first() + y.last()) / 2;
    std::array<double, 4> p{std::max(0.01, y[maximum] - baseline), x[maximum],
                            std::log(std::min(1.0, span / 5)), baseline};
    auto error = [&](const auto &parameters) {
        double sum = 0;
        for (int i = 0; i < x.size(); ++i) {
            double delta = y[i] - peak(x[i], parameters, s.fitModel);
            sum += delta * delta;
        }
        return sum;
    };
    double current = error(p), lambda = 1e-3;
    bool converged = false;
    for (int iteration = 0; iteration < 300; ++iteration) {
        double normal[4][4]{}, rhs[4]{};
        for (int i = 0; i < x.size(); ++i) {
            double jac[4], residual = y[i] - peak(x[i], p, s.fitModel, jac);
            for (int a = 0; a < 4; ++a) {
                rhs[a] += jac[a] * residual;
                for (int b = 0; b < 4; ++b)
                    normal[a][b] += jac[a] * jac[b];
            }
        }
        double gradient = 0;
        for (double v : rhs)
            gradient += v * v;
        if (gradient < 1e-20) {
            converged = true;
            break;
        }
        for (int a = 0; a < 4; ++a)
            normal[a][a] += lambda * (normal[a][a] + 1e-12);
        double delta[4];
        if (!solve4(normal, rhs, delta)) {
            lambda *= 10;
            continue;
        }
        auto candidate = p;
        for (int a = 0; a < 4; ++a)
            candidate[a] += delta[a];
        candidate[1] = std::clamp(candidate[1], -span, span);
        candidate[2] = std::clamp(candidate[2], std::log(span / 100000), std::log(span * 5));
        double trial = error(candidate);
        if (std::isfinite(trial) && trial < current) {
            double improvement = current - trial;
            p = candidate;
            current = trial;
            lambda = std::max(1e-12, lambda * 0.3);
            if (improvement < 1e-12 * (1 + current)) {
                converged = true;
                break;
            }
        } else {
            lambda *= 10;
            if (lambda > 1e18)
                break;
        }
    }
    result.converged = converged;
    result.centerKev = (origin + p[1]) / 1000;
    result.fwhmEv = std::exp(p[2]) * (s.fitModel == 0 ? 2 : 2.3548200450309493);
    result.amplitude = p[0] * scale;
    result.background = p[3] * scale;
    double mean = std::accumulate(y.begin(), y.end(), 0.0) / y.size(), variance = 0;
    for (double v : y)
        variance += (v - mean) * (v - mean);
    result.rSquared = variance > 0 ? 1 - current / variance : NAN;
    for (double v : x)
        result.fitted.append(peak(v, p, s.fitModel) * scale);
    if (!converged)
        result.reason = QCoreApplication::translate("Spectroscopy", "拟合未收敛。");
    else if (result.amplitude <= 0)
        result.reason = QCoreApplication::translate("Spectroscopy", "拟合峰高非正。");
    else if (result.centerKev < s.centerMin || result.centerKev > s.centerMax)
        result.reason = QCoreApplication::translate("Spectroscopy", "弹性峰中心超出允许范围。");
    else if (result.fwhmEv > s.maxFwhmEv)
        result.reason = QCoreApplication::translate("Spectroscopy", "FWHM 超过阈值。");
    else if (!std::isfinite(result.rSquared) || result.rSquared < s.minRSquared)
        result.reason = QCoreApplication::translate("Spectroscopy", "R² 低于阈值。");
    else
        result.accepted = true;
    return result;
}

QVector<ElasticFit> Spectroscopy::fitElasticRois(const SpectrumSettings &settings, const QString &detector,
                                                const QSize &size, const QVector<QVector<QPoint>> &rois,
                                                const std::atomic_bool &cancel, Progress progress, SpectrumScan *preview) {
    checkCancel(cancel);
    const auto &file = settings.elasticFile;
    auto scan = scanAxes(file, settings.elasticEnergy, settings.elasticI0, settings.normalizeElastic);
    const auto count = scan.energyKev.size();
    const auto dims = HdfFile::inspect(file, detector).dims;
    if (dims != QVector<quint64>{quint64(count), quint64(size.height()), quint64(size.width())})
        fail(QCoreApplication::translate("Spectroscopy", "扫描的探测器尺寸与弹性标定不一致。"));
    for (const double flux : scan.i0After)
        if (!std::isfinite(flux) || flux <= 0.)
            fail(QCoreApplication::translate("Spectroscopy", "I0 存在零值或非有限值且无法修复，请检查扫描或关闭归一化。"));

    QVector<QVector<qsizetype>> offsets;
    offsets.reserve(rois.size());
    for (const auto &roi : rois) {
        QVector<qsizetype> indices;
        indices.reserve(roi.size());
        for (const auto &point : roi) {
            if (!QRect(QPoint(), size).contains(point))
                fail(QCoreApplication::translate("Spectroscopy", "ROI 超出参考扫描范围。"));
            indices.append(qsizetype(point.y()) * size.width() + point.x());
        }
        offsets.append(std::move(indices));
    }
    QVector<QVector<double>> intensity(rois.size(), QVector<double>(count));
    HdfFile::visitFrames(file, detector, cancel, [&](int frame, const double *pixels, int, int) {
        for (qsizetype r = 0; r < offsets.size(); ++r) {
            long double sum = 0.;
            for (const auto pixel : offsets[r])
                sum += pixels[pixel];
            intensity[r][frame] = double(sum / scan.i0After[frame]);
        }
        if (progress && (frame % 16 == 0 || frame == count - 1))
            progress(QFileInfo(file).fileName(), int((qint64(frame) + 1) * 100 / count));
    });

    auto fitSettings = settings;
    // Keep the peak inside the measured interval, independently of the nominal analyzer energy.
    const auto limits = std::minmax_element(scan.energyKev.cbegin(), scan.energyKev.cend());
    fitSettings.centerMin = *limits.first;
    fitSettings.centerMax = *limits.second;
    QVector<ElasticFit> fits;
    fits.reserve(rois.size());
    for (const auto &spectrum : intensity) {
        checkCancel(cancel);
        auto fit = fitPeak(scan.energyKev, spectrum, fitSettings);
        if (fit.accepted && (fit.centerKev <= fitSettings.centerMin || fit.centerKev >= fitSettings.centerMax)) {
            fit.accepted = false;
            fit.reason = QCoreApplication::translate("Spectroscopy", "弹性峰中心超出允许范围。");
        }
        fits.append(std::move(fit));
    }
    if (preview) {
        scan.raw = std::move(intensity);
        *preview = std::move(scan);
    }
    return fits;
}

PixelSpectra Spectroscopy::pixelSpectra(const QString &reference, const SpectrumSettings &settings,
                                        const CrystalRoi &roi, const QSize &size,
                                        const std::atomic_bool &cancel) {
    PixelSpectra spectra;
    visitPixelSpectra(reference, settings, {roi}, size, cancel,
        [&](qsizetype, PixelSpectra data, const QString &error) {
            if (!error.isEmpty())
                fail(error);
            spectra = std::move(data);
        });
    return spectra;
}

void Spectroscopy::visitPixelSpectra(const QString &reference, const SpectrumSettings &settings,
                                     const QVector<CrystalRoi> &rois, const QSize &size,
                                     const std::atomic_bool &cancel, const PixelSpectraVisitor &visit) {
    if (rois.isEmpty())
        return;
    checkCancel(cancel);
    const int detector = rois.first().detector == "D_LAMBDA" ? 0 : 1;
    const auto dims = HdfFile::inspect(reference, detectorPath(detector)).dims;
    // Bound the pixel matrices when several ROIs share a pass through the detector frames.
    const auto frames = std::max<quint64>(1, dims.value(0));
    const auto pixelBudget = qsizetype(maxPixelSpectraValues / frames);
    QVector<qsizetype> rows;
    QVector<PixelSpectra> batch;
    qsizetype pixelsInBatch = 0;
    const auto flush = [&] {
        if (batch.isEmpty())
            return;
        loadScan(reference, settings, ScanRole::MaskReference, nullptr, false, cancel, {}, &batch, detector);
        for (qsizetype i = 0; i < batch.size(); ++i) {
            checkCancel(cancel);
            visit(rows[i], std::move(batch[i]), {});
        }
        rows.clear();
        batch.clear();
        pixelsInBatch = 0;
    };
    for (qsizetype i = 0; i < rois.size(); ++i) {
        checkCancel(cancel);
        const auto &roi = rois[i];
        if (roi.detector != rois.first().detector || roi.state != RoiState::Valid ||
            !QRect(QPoint(), size).contains(roi.rect)) {
            visit(i, {}, QCoreApplication::translate("Spectroscopy", "请选择有效的晶体 ROI。"));
            continue;
        }
        auto pixels = roi.pixels();
        if (pixels.size() > pixelBudget) {
            visit(i, {}, QCoreApplication::translate("Spectroscopy", "像素谱矩阵过大，请缩小初始 ROI。"));
            continue;
        }
        if (pixelsInBatch + pixels.size() > pixelBudget)
            flush();
        pixelsInBatch += pixels.size();
        rows.append(i);
        batch.append(PixelSpectra{size, std::move(pixels), {}, {}});
    }
    flush();
}

ElasticCalibration Spectroscopy::calibrate(const SpectrumSettings &s, const CrystalRois &rois,
                                           const std::atomic_bool &cancel, Progress progress) {
    return fitElastic(s, prepareMasks(s, rois, cancel, progress), cancel, progress);
}

ElasticCalibration Spectroscopy::prepareMasks(const SpectrumSettings &s, const CrystalRois &rois,
                                              const std::atomic_bool &cancel, Progress progress,
                                              const QVector<DataSlice> &projection) {
    const bool useSpectralMasks = s.useFilter && !s.spectralMasks.isEmpty();
    if (!useSpectralMasks && (!std::isfinite(s.filterFraction) || s.filterFraction < 0 || s.filterFraction > 1 ||
                              s.roiSize < 1 || s.roiSize > 2048))
        fail(QCoreApplication::translate("Spectroscopy", "掩膜或拟合参数无效。"));
    if (rois.count(RoiState::Pending))
        fail(QCoreApplication::translate("Spectroscopy", "请先完成 ROI：未设置的晶体应框选或标记失效。"));
    if (!rois.count(RoiState::Valid))
        fail(QCoreApplication::translate("Spectroscopy", "没有有效晶体 ROI。"));
    ElasticCalibration out;
    out.original = rois;
    out.adjusted = rois;
    if (projection.isEmpty()) {
        out.scan = loadScan(s.elasticFile, s, ScanRole::Elastic, nullptr, true, cancel, progress);
        out.images = std::move(out.scan.images);
    } else {
        out.images = projection;
    }
    for (const auto &image : out.images)
        out.sizes.append(QSize(image.width, image.height));
    out.pixels.resize(75);
    out.filteredPixels.resize(75);
    out.fits.resize(75);
    QVector<QVector<int>> rawUse(2), filteredUse(2);
    for (int d = 0; d < 2; ++d) {
        rawUse[d].fill(0, out.images[d].values.size());
        filteredUse[d].fill(0, out.images[d].values.size());
    }
    for (int i = 0; i < 75; ++i) {
        checkCancel(cancel);
        const auto &roi = rois.items()[i];
        if (roi.state != RoiState::Valid) {
            out.fits[i].reason = QCoreApplication::translate("Spectroscopy", "人工标记失效。");
            continue;
        }
        int d = i < 60 ? 0 : 1;
        const auto &image = out.images[d];
        QRect bounds(0, 0, image.width, image.height), rect = roi.rect;
        if (rect.isEmpty() || !bounds.contains(rect))
            fail(QCoreApplication::translate("Spectroscopy", "ROI 超出当前探测器：%1").arg(roi.label));
        const bool spectral = useSpectralMasks && s.spectralMasks.contains(i);
        QSet<QPoint> selected;
        if (spectral) {
            const auto &points = s.spectralMasks.constFind(i).value().pixels;
            selected = QSet<QPoint>(points.cbegin(), points.cend());
        }
        if (!useSpectralMasks && s.autoRoi && roi.mask.isEmpty()) {
            double maximum = -INFINITY;
            QPoint location;
            for (int y = rect.top(); y <= rect.bottom(); ++y)
                for (int x = rect.left(); x <= rect.right(); ++x) {
                    double value = image.values[y * image.width + x];
                    if (value > maximum) {
                        maximum = value;
                        location = {x, y};
                    }
                }
            auto shift = s.shifts.value(i), expand = s.expansions.value(i);
            int x1 = int(std::nearbyint(location.x() - s.roiSize / 2.0)) + shift.x() - expand.x(),
                x2 = int(std::nearbyint(location.x() + s.roiSize / 2.0)) + shift.x() + expand.x();
            int y1 = int(std::nearbyint(location.y() - s.roiSize / 2.0)) + shift.y() - expand.y(),
                y2 = int(std::nearbyint(location.y() + s.roiSize / 2.0)) + shift.y() + expand.y();
            rect = QRect(x1, y1, x2 - x1, y2 - y1).intersected(bounds);
            if (!out.adjusted.assign(i, rect, out.sizes[d]))
                fail(QCoreApplication::translate("Spectroscopy", "自动调整后 ROI 为空：%1").arg(roi.label));
        }
        const auto points = out.adjusted.items()[i].pixels();
        double maximum = -INFINITY;
        if (s.useFilter && !useSpectralMasks && roi.mask.isEmpty())
            for (const auto &p : points)
                maximum = std::max(maximum, image.values[p.y() * image.width + p.x()]);
        for (const auto &p : points) {
            int pixel = p.y() * image.width + p.x();
            out.pixels[i].append(pixel);
            ++rawUse[d][pixel];
            if (spectral ? selected.contains(p)
                         : (!s.useFilter || useSpectralMasks || !roi.mask.isEmpty() ||
                            image.values[pixel] > maximum * s.filterFraction)) {
                out.filteredPixels[i].append(pixel);
                ++filteredUse[d][pixel];
            }
        }
        if (spectral && (out.filteredPixels[i].size() != selected.size() ||
                         !out.adjusted.assignMask(i, s.spectralMasks.value(i).pixels, out.sizes[d])))
            fail(QCoreApplication::translate("Spectroscopy", "谱分辨掩膜与初始 ROI 不匹配。"));
    }
    for (int d = 0; d < 2; ++d) {
        auto mask = imageData(detectorPath(d) + " mask", out.sizes[d]);
        for (int pixel = 0; pixel < mask.values.size(); ++pixel)
            if ((s.useFilter ? filteredUse[d][pixel] : rawUse[d][pixel]) > 1)
                ++out.overlapPixels;
        out.maskImages.append(mask);
    }
    for (int i = 0; i < 75; ++i) {
        int d = i < 60 ? 0 : 1;
        if (!useSpectralMasks && s.removeOverlap) {
            auto remove = [&](QVector<int> &pixels, const QVector<int> &use) {
                pixels.erase(
                    std::remove_if(pixels.begin(), pixels.end(), [&](int pixel) { return use[pixel] > 1; }),
                    pixels.end());
            };
            remove(out.pixels[i], rawUse[d]);
            remove(out.filteredPixels[i], filteredUse[d]);
        }
        for (int pixel : s.useFilter ? out.filteredPixels[i] : out.pixels[i])
            out.maskImages[d].values[pixel] += 1;
    }
    for (auto &image : out.maskImages)
        imageStats(image);
    return out;
}

ElasticCalibration Spectroscopy::fitElastic(const SpectrumSettings &s, ElasticCalibration out,
                                           const std::atomic_bool &cancel, Progress progress) {
    if (s.fitModel < 0 || s.fitModel > 1 || !(s.centerMax > s.centerMin) ||
        !(s.maxFwhmEv > 0) || s.minRSquared < 0 || s.minRSquared > 1)
        fail(QCoreApplication::translate("Spectroscopy", "掩膜或拟合参数无效。"));
    out.scan = loadScan(s.elasticFile, s, ScanRole::Elastic, &out, false, cancel, progress);
    for (int i = 0; i < 75; ++i) {
        checkCancel(cancel);
        if (out.adjusted.items()[i].state != RoiState::Valid)
            continue;
        if ((s.useFilter ? out.filteredPixels[i] : out.pixels[i]).isEmpty()) {
            out.fits[i].reason = QCoreApplication::translate("Spectroscopy", "筛选或剔除重叠后无有效像素。");
            continue;
        }
        const auto &values = out.scan.uncorrected(i, s.useFilter);
        if (s.omitZeroElasticFirstFrame && out.scan.startsWithZero(i, s.useFilter)) {
            auto &fit = out.fits[i];
            fit = fitPeak(out.scan.energyKev.sliced(1), values.sliced(1), s);
            // Project snapshots keep all scan arrays indexed by acquisition frame.
            if (!fit.fitted.isEmpty())
                fit.fitted.prepend(NAN);
        } else {
            out.fits[i] = fitPeak(out.scan.energyKev, values, s);
        }
    }
    return out;
}
QVector<SpectrumScan> Spectroscopy::extract(const SpectrumSettings &s, const ElasticCalibration &calibration,
                                            const QStringList &files, const std::atomic_bool &cancel,
                                            Progress progress) {
    if (files.isEmpty())
        fail(QCoreApplication::translate("Spectroscopy", "请至少勾选一个扫描。"));
    QVector<SpectrumScan> out;
    s.air.validate();
    SpectrumScan blank;
    if (s.air.mode == AirMode::Blank) {
        const QFileInfo reference(s.air.blankFile);
        if (reference == QFileInfo(s.elasticFile) ||
            std::any_of(files.cbegin(), files.cend(),
                        [&](const QString &file) { return reference == QFileInfo(file); }))
            fail(QCoreApplication::translate("AirBackground", "空气空白须独立于弹性参考和样品扫描。"));
        blank = loadScan(s.air.blankFile, s, ScanRole::Blank, &calibration, false, cancel, progress);
    }
    QSet<QString> seen;
    for (const auto &file : files) {
        auto path = QFileInfo(file).canonicalFilePath();
        if (seen.contains(path))
            fail(QCoreApplication::translate("Spectroscopy", "不能重复叠加同一扫描文件。"));
        seen.insert(path);
        out.append(loadScan(file, s, ScanRole::Sample, &calibration, true, cancel, progress));
        if (s.air.mode == AirMode::Blank)
            subtractBlank(out.last(), blank, s, calibration, cancel);
    }
    if (s.air.mode == AirMode::DarkNmf && out.size() > 1) {
        // Avoid mixing corrected and uncorrected repeats of a single crystal.
        for (int r = 0; r < 75; ++r) {
            if (std::all_of(out.cbegin(), out.cend(),
                            [r](const SpectrumScan &scan) { return scan.air[r].applied(); }))
                continue;
            for (auto &scan : out)
                if (scan.air[r].applied()) {
                    scan.air[r] = {};
                    scan.air[r].skipped =
                        QCoreApplication::translate("AirBackground", "其他扫描缺少有效暗区");
                }
        }
    }
    return out;
}
QJsonArray Spectroscopy::scanWarnings(const SpectrumScan &elastic, const QVector<SpectrumScan> &scans) {
    QJsonArray results;
    auto add = [&](QJsonObject warnings, const QString &role, const QString &file, const QString &path, int count) {
        if (warnings.isEmpty())
            return;
        warnings["file"] = QFileInfo(file).fileName();
        warnings["role"] = role;
        warnings["energy_path"] = path;
        warnings["index_base"] = 0;
        warnings["frames"] = count;
        if (role != "elastic" && (!warnings.value("repeat_indices").toArray().isEmpty() ||
                                  !warnings.value("reverse_indices").toArray().isEmpty()))
            warnings["interpolation_grid"] = "sort_keV_mean_identical_within_scan";
        results.append(warnings);
    };
    add(elastic.warnings, "elastic", elastic.file, elastic.energyPath, int(elastic.energyKev.size()));
    for (const auto &scan : scans)
        add(scan.warnings, "sample", scan.file, scan.energyPath, int(scan.energyKev.size()));
    if (!scans.isEmpty()) {
        const auto &blank = scans.first().blankChecks;
        add(blank["scan_warnings"].toObject(), "blank", scans.first().airSettings.blankFile,
            blank["energy_path"].toString(), blank["points"].toInt());
    }
    return results;
}

QJsonObject Spectroscopy::firstFrameFilter(const SpectrumSettings &s, const ElasticCalibration &calibration,
                                          const QVector<SpectrumScan> &scans) {
    if (!s.omitZeroFirstFrame && !s.omitZeroElasticFirstFrame)
        return {};
    QJsonArray records;
    const auto record = [&](const SpectrumScan &scan, const QString &role) {
        if (scan.energyKev.isEmpty())
            return;
        QJsonArray labels;
        for (int r = 0; r < calibration.adjusted.items().size(); ++r) {
            const auto &roi = calibration.adjusted.items().at(r);
            if (roi.state == RoiState::Valid && scan.startsWithZero(r, s.useFilter))
                labels.append(roi.label);
        }
        records.append(QJsonObject{{"role", role}, {"file", QFileInfo(scan.file).fileName()},
                                   {"energy_keV", scan.energyKev.first()}, {"omitted_crystals", labels}});
    };
    if (s.omitZeroElasticFirstFrame)
        record(calibration.scan, "elastic");
    if (s.omitZeroFirstFrame)
        for (const auto &scan : scans)
            record(scan, "sample");
    return {{"sample", s.omitZeroFirstFrame}, {"elastic", s.omitZeroElasticFirstFrame}, {"frame_index", 0},
            {"criterion", "integrated_counts_equal_zero_before_air_subtraction"},
            {"integration", s.useFilter ? "filtered" : "roi"}, {"scans", records}};
}

QMap<QString, double> Spectroscopy::readAngles(const QString &file) {
    return AnalyzerGeometry::readAngles(file);
}

double Spectroscopy::analyzerAngle(const QString &label, double angle, double pitch) {
    return AnalyzerGeometry::scatteringRadians(label, angle, pitch);
}

QPair<double, double> Spectroscopy::momentum(const QString &label, double angle, double incident,
                                             double final, const SpectrumSettings &s) {
    const double scattering = analyzerAngle(label, angle, s.modulePitchDegrees);
    if (!std::isfinite(scattering) || incident <= 0 || final <= 0 || s.crystalDistance <= 0 ||
        s.crystalDiameter <= 0)
        return {NAN, NAN};
    const double ki = AnalyzerGeometry::waveNumber(incident), kf = AnalyzerGeometry::waveNumber(final);
    const double q = AnalyzerGeometry::momentumTransfer(scattering, ki, kf);
    return {q,
            q > 1e-12 ? ki * kf * s.crystalDiameter * std::sin(scattering) / (q * s.crystalDistance) : NAN};
}
SpectrumResult Spectroscopy::combine(const SpectrumSettings &s, const ElasticCalibration &calibration,
                                     const QVector<SpectrumScan> &scans, const std::atomic_bool &cancel) {
    if (scans.isEmpty())
        fail(QCoreApplication::translate("Spectroscopy", "请先提取扫描谱。"));
    if (!(s.energyStepEv > 0) || !std::isfinite(s.energyStepEv) || s.qMax < s.qMin)
        fail(QCoreApplication::translate("Spectroscopy", "能量步长或 Q 范围无效。"));
    SpectrumResult out;
    checkAirScans(s, scans);
    // All crystals in one scan share at most two interpolation grids. Exclude
    // frame zero before averaging repeated energies, separately for each row.
    struct Grids {
        ScanEnergy::Grid all;
        std::optional<ScanEnergy::Grid> afterFirst;
    };
    QVector<Grids> grids;
    grids.reserve(scans.size());
    for (const auto &scan : scans)
        grids.append(Grids{ScanEnergy::Grid(scan.energyKev),
                           s.omitZeroFirstFrame ? ScanEnergy::Grid::afterFirst(scan.energyKev) : std::nullopt});
    const auto omitFirst = [&](int j, int r) {
        return s.omitZeroFirstFrame && scans.at(j).startsWithZero(r, s.useFilter);
    };
    const auto gridFor = [&](int j, int r) -> const ScanEnergy::Grid & {
        const auto &pair = grids.at(j);
        return omitFirst(j, r) ? pair.afterFirst.value() : pair.all;
    };
    out.angles =
        s.angleSource == 2 ? s.angles : readAngles(s.angleSource == 0 ? s.elasticFile : scans.first().file);
    out.momentum.resize(75);
    out.analyzerEnergyKev.fill(NAN, 75);
    out.scatteringAngleDeg.fill(NAN, 75);
    out.included.fill(false, 75);
    out.reasons.resize(75);
    out.crystals.resize(75);
    double lower = -INFINITY, upper = INFINITY;
    int selected = 0;
    const auto tooShort = QCoreApplication::translate("Spectroscopy", "剔除首帧后不足两个不同能量点");
    bool shortScan = false;
    for (int r = 0; r < 75; ++r) {
        checkCancel(cancel);
        const auto &roi = calibration.adjusted.items()[r];
        const auto &fit = calibration.fits[r];
        auto &reason = out.reasons[r];
        if (roi.state != RoiState::Valid) {
            reason = QCoreApplication::translate("Spectroscopy", "人工失效");
            continue;
        }
        if (!fit.accepted) {
            reason = fit.reason;
            continue;
        }
        QString module = roi.label.section('-', 0, 0);
        if (!out.angles.contains(module))
            fail(QCoreApplication::translate("Spectroscopy", "缺少模组角度 %1，请指定角度来源或手动填写。").arg(module));
        long double sum = 0, dsum = 0;
        int count = 0;
        double min = INFINITY, max = -INFINITY, dmin = INFINITY, dmax = -INFINITY;
        for (int j = 0; j < scans.size(); ++j) {
            const bool omit = omitFirst(j, r);
            if (omit && !grids.at(j).afterFirst) {
                shortScan = true;
                reason = tooShort;
                break;
            }
            const auto &axis = scans.at(j).energyKev;
            for (int i = omit ? 1 : 0; i < axis.size(); ++i) {
                const double energy = axis.at(i);
                auto q = momentum(roi.label, out.angles[module], energy, fit.centerKev, s);
                if (!std::isfinite(q.first) || !std::isfinite(q.second))
                    fail(QCoreApplication::translate("Spectroscopy", "Q/dQ 计算失败：%1，检查角度和几何参数。").arg(roi.label));
                sum += q.first;
                dsum += q.second;
                min = std::min(min, q.first);
                max = std::max(max, q.first);
                dmin = std::min(dmin, q.second);
                dmax = std::max(dmax, q.second);
                ++count;
            }
        }
        if (!reason.isEmpty())
            continue;
        auto &q = out.momentum[r];
        q = {double(sum / count), double(dsum / count), max - min, dmax - dmin};
        out.analyzerEnergyKev[r] = fit.centerKev;
        out.scatteringAngleDeg[r] = analyzerAngle(roi.label, out.angles[module], s.modulePitchDegrees) *
                                    (180. / 3.14159265358979323846);
        if (s.excludedCrystals.contains(r)) {
            reason = QCoreApplication::translate("Spectroscopy", "手动排除");
            continue;
        }
        if (!s.modules.contains(module)) {
            reason = QCoreApplication::translate("Spectroscopy", "未选模组");
            continue;
        }
        if (q.mean < s.qMin || q.mean > s.qMax) {
            reason = QCoreApplication::translate("Spectroscopy", "Q 超出范围");
            continue;
        }
        out.included[r] = true;
        ++selected;
        for (int j = 0; j < scans.size(); ++j) {
            const auto &grid = gridFor(j, r);
            lower = std::max(lower, (grid.energies().first() - fit.centerKev) * 1000);
            upper = std::min(upper, (grid.energies().last() - fit.centerKev) * 1000);
        }
    }
    if (!selected && shortScan)
        fail(tooShort);
    if (!selected)
        fail(QCoreApplication::translate("Spectroscopy", "没有通过 ROI、拟合质量、模组和 Q 筛选的晶体。"));
    double first = std::ceil(lower / s.energyStepEv - 1e-10) * s.energyStepEv,
           last = std::floor(upper / s.energyStepEv + 1e-10) * s.energyStepEv;
    if (!(last >= first))
        fail(QCoreApplication::translate("Spectroscopy", "所选谱没有共同能量转移范围。"));
    double gridSize = std::floor((last - first) / s.energyStepEv + 1e-8) + 1;
    if (!std::isfinite(gridSize) || gridSize > 200000)
        fail(QCoreApplication::translate("Spectroscopy", "插值点超过 200000，请增大步长。"));
    int n = int(gridSize);
    if (n < 2)
        fail(QCoreApplication::translate("Spectroscopy", "共同范围内不足两个插值点。"));
    for (int i = 0; i < n; ++i)
        out.energyTransferEv.append(first + i * s.energyStepEv);
    out.total.fill(0, n);
    QJsonArray applied, skipped, negative;
    if (s.air.enabled()) {
        out.airBackground.resize(75);
        out.airTotal.fill(0., n);
    }
    for (const auto &m : s.modules)
        out.modules[m].fill(0, n);
    for (int r = 0; r < 75; ++r)
        if (out.included[r]) {
            checkCancel(cancel);
            auto &curve = out.crystals[r];
            curve.fill(0, n);
            const bool corrected = s.air.enabled() && scans.first().air[r].applied();
            if (s.air.enabled()) {
                out.airBackground[r].fill(0., n);
                const auto &label = calibration.adjusted.items()[r].label;
                if (corrected)
                    applied.append(label);
                else {
                    skipped.append(label);
                    out.reasons[r] = QCoreApplication::translate("AirBackground", "保留原谱：%1")
                                         .arg(scans.first().air[r].skipped);
                }
            }
            for (int j = 0; j < scans.size(); ++j) {
                const auto &scan = scans[j];
                const auto &grid = gridFor(j, r);
                if (s.air.enabled() && scan.air[r].applied() != corrected)
                    fail(QCoreApplication::translate("AirBackground",
                                                     "同一晶体的扣除状态不一致，请一并提取所有扫描。"));
                QVector<double> x, y = grid.mean(scan.intensity(r, s.useFilter)), background;
                if (corrected)
                    background = grid.mean(scan.air[r].background);
                x.reserve(grid.energies().size());
                for (double energy : grid.energies())
                    x.append((energy - calibration.fits[r].centerKev) * 1000);
                for (int i = 0; i < n; ++i) {
                    curve[i] += interpolate(x, y, out.energyTransferEv[i]);
                    if (corrected)
                        out.airBackground[r][i] += interpolate(x, background, out.energyTransferEv[i]);
                }
            }
            QString module = calibration.adjusted.items()[r].label.section('-', 0, 0);
            if (corrected && std::accumulate(curve.cbegin(), curve.cend(), 0.) < 0.) {
                negative.append(calibration.adjusted.items()[r].label);
                out.reasons[r] = QCoreApplication::translate("AirBackground", "扣后均值为负，请核对本底");
            }
            for (int i = 0; i < n; ++i) {
                out.total[i] += curve[i];
                out.modules[module][i] += curve[i];
                if (corrected)
                    out.airTotal[i] += out.airBackground[r][i];
            }
        }
    if (s.air.enabled()) {
        if (applied.isEmpty())
            fail(QCoreApplication::translate("AirBackground",
                                             "所选晶体均无可用本底。请核对参照区或关闭空气扣除。"));
        out.airProcessing = s.air.metadata();
        out.airProcessing["applied_crystals"] = applied;
        out.airProcessing["skipped_crystals"] = skipped;
        out.airProcessing["negative_mean_crystals"] = negative;
    }
    return out;
}

bool Spectroscopy::saveResult(const QString &directory, const SpectrumSettings &s,
                              const ElasticCalibration &c, const QVector<SpectrumScan> &scans,
                              const SpectrumResult &result, QString *error, const QJsonObject &identity) {
    try {
        if (result.total.isEmpty())
            fail(QCoreApplication::translate("Spectroscopy", "没有可保存的叠加结果。"));
        checkAirScans(s, scans);
        const bool hasAir = !result.airProcessing.isEmpty();
        if (s.air.enabled() != hasAir ||
            (hasAir && (scans.isEmpty() || result.airTotal.size() != result.total.size() ||
                        result.airBackground.size() != 75)))
            fail(
                QCoreApplication::translate("AirBackground", "空气本底或积分参数已改变，请重新提取扫描谱。"));
        RunDirectory::commit(directory, "spectroscopy", [&](const QString &staging) {
            const auto write = [&](const QString &name, const QByteArray &data) {
                FileCommit::writeBytes(QDir(staging).filePath(name), data);
            };
            auto table = [&](const QStringList &headers, const QVector<QVector<double>> &columns) {
                QString text;
                QTextStream stream(&text);
                stream.setRealNumberPrecision(17);
                stream << headers.join('\t') << '\n';
                for (int row = 0; row < result.energyTransferEv.size(); ++row) {
                    for (int col = 0; col < columns.size(); ++col) {
                        if (col)
                            stream << '\t';
                        stream << columns[col].value(row, NAN);
                    }
                    stream << '\n';
                }
                return text.toUtf8();
            };
            QStringList summaryHeaders{"Energy Transfer (eV)", "Intensity"};
            QVector<QVector<double>> summary{result.energyTransferEv, result.total};
            for (auto it = result.modules.begin(); it != result.modules.end(); ++it) {
                summaryHeaders << it.key();
                summary << it.value();
            }
            write("spectrum_data.txt", table(summaryHeaders, summary));
            QStringList allHeaders{"Energy Transfer (eV)"};
            QVector<QVector<double>> all{result.energyTransferEv};
            QString roiText;
            QTextStream rois(&roiText);
            rois.setRealNumberPrecision(17);
            rois << "crystal\tdetector\tx1\tx2\ty1\ty2\tstate\tpixels\tfiltered_pixels\tcenter_eV\tfwhm_"
                    "eV\theight\tbackground\tr_squared\tfit_ok\tq_ave_A^-1\tdq_ave_A^-1\tq_range_A^-1\tdq_range_"
                    "A^-1\tadd\treason\n";
            for (int r = 0; r < 75; ++r) {
                const auto &roi = c.adjusted.items()[r];
                const auto &fit = c.fits[r];
                const auto &q = result.momentum[r];
                rois << roi.label << '\t' << roi.detector << '\t' << roi.rect.x() << '\t'
                     << roi.rect.x() + roi.rect.width() << '\t' << roi.rect.y() << '\t'
                     << roi.rect.y() + roi.rect.height() << '\t' << int(roi.state) << '\t' << c.pixels[r].size()
                     << '\t' << c.filteredPixels[r].size() << '\t' << fit.centerKev * 1000 << '\t' << fit.fwhmEv
                     << '\t' << fit.amplitude << '\t' << fit.background << '\t' << fit.rSquared << '\t'
                     << fit.accepted << '\t' << q.mean << '\t' << q.dMean << '\t' << q.range << '\t' << q.dRange
                     << '\t' << result.included[r] << '\t' << result.reasons[r] << '\n';
                if (result.included[r]) {
                    allHeaders << roi.label;
                    all << result.crystals[r];
                    if (s.saveIndividualCrystals)
                        write(roi.label + "_data.txt", table({"Energy Transfer (eV)", "Intensity"},
                                                             {result.energyTransferEv, result.crystals[r]}));
                }
            }
            write("spectrum_all_data.txt", table(allHeaders, all));
            auto hdfSpectrum = SpectrumProcessing::fromResult(result, c.adjusted, s.normalizeXrs, scans.size());
            const auto firstFrame = firstFrameFilter(s, c, scans);
            if (!firstFrame.isEmpty())
                hdfSpectrum.processing["first_frame_filter"] = firstFrame;
            const auto warnings = scanWarnings(c.scan, scans);
            if (!warnings.isEmpty())
                hdfSpectrum.processing["scan_warnings"] = warnings;
            for (auto it = identity.constBegin(); it != identity.constEnd(); ++it)
                hdfSpectrum.processing.insert(it.key(), it.value());
            SpectrumAirExport air;
            if (!result.airProcessing.isEmpty()) {
                auto original = result.total;
                for (int i = 0; i < original.size(); ++i)
                    original[i] += result.airTotal[i];
                write("spectrum_air.txt",
                      table({"Energy Transfer (eV)", "Before air", "Air background", "After air"},
                            {result.energyTransferEv, original, result.airTotal, result.total}));
                QJsonArray diagnostics;
                for (const auto &scan : scans) {
                    QJsonObject crystals;
                    for (int r = 0; r < 75; ++r) {
                        if (!result.included[r])
                            continue;
                        const auto &label = c.adjusted.items()[r].label;
                        const auto &estimate = scan.air.at(r);
                        auto record = estimate.diagnostics();
                        QJsonArray patches;
                        for (const auto &patch : estimate.patches) {
                            QJsonArray pixels;
                            for (int p : patch.pixels)
                                pixels.append(p);
                            patches.append(QJsonObject{{"weight", patch.weight}, {"pixels", pixels}});
                        }
                        if (!patches.isEmpty())
                            record["reference_patches"] = patches;
                        crystals[label] = record;
                    }
                    diagnostics.append(QJsonObject{{"file", scan.file}, {"crystals", crystals}});
                }
                for (int r = 0; r < 75; ++r)
                    if (result.included[r])
                        air.rows.insert(c.adjusted.items()[r].label, r);
                air.summed = result.airBackground;
                air.scans = scans;
                write("spectrum_air_diagnostics.json",
                      QJsonDocument(diagnostics).toJson(QJsonDocument::Compact));
            }
            for (const auto &scan : scans)
                hdfSpectrum.sources.append(scan.file);
            SpectrumProcessing::save(staging + "/spectra.h5", hdfSpectrum, {}, {}, air);
            write("spectrum_rois.txt", roiText.toUtf8());
            write("original_roi.roi.json", c.original.serialize(s.elasticFile, c.sizes));
            write("adjusted_roi.roi.json", c.adjusted.serialize(s.elasticFile, c.sizes));
            QJsonArray records;
            for (const auto &scan : scans) {
                QJsonArray glitches;
                for (int i : scan.glitches)
                    glitches.append(i);
                QJsonObject record{{"file", scan.file},
                                   {"energy_path", scan.energyPath},
                                   {"i0_path", scan.i0Path},
                                   {"glitches", glitches},
                                   {"energy_keV", numbers(scan.energyKev)},
                                   {"i0_before", numbers(scan.i0Before)},
                                   {"i0_after", numbers(scan.i0After)}};
                if (!scan.blankChecks.isEmpty())
                    record["air_blank_checks"] = scan.blankChecks;
                records.append(record);
            }
            QJsonArray maskRecords;
            for (int r = 0; r < 75; ++r) {
                QJsonArray raw, filtered;
                for (int p : c.pixels[r])
                    raw.append(p);
                for (int p : c.filteredPixels[r])
                    filtered.append(p);
                QJsonObject record{
                    {"crystal", c.adjusted.items()[r].label}, {"pixels", raw}, {"filtered_pixels", filtered}};
                if (s.useFilter && s.spectralMasks.contains(r))
                    record.insert("spectral_selection", s.spectralMasks.value(r).provenance);
                maskRecords.append(record);
            }
            write("spectrum_masks.json", QJsonDocument(maskRecords).toJson());
            QJsonObject angles;
            for (auto it = result.angles.begin(); it != result.angles.end(); ++it)
                angles[it.key()] = it.value();
            QJsonArray modules;
            for (const auto &module : s.modules)
                modules.append(module);
            QJsonArray exclusions, corrections;
            for (int r = 0; r < 75; ++r) {
                if (s.excludedCrystals.contains(r))
                    exclusions.append(c.adjusted.items()[r].label);
                corrections.append(QJsonObject{{"crystal", c.adjusted.items()[r].label},
                                               {"x_shift", s.shifts.value(r).x()},
                                               {"y_shift", s.shifts.value(r).y()},
                                               {"x_expand", s.expansions.value(r).x()},
                                               {"y_expand", s.expansions.value(r).y()}});
            }
            QJsonObject info{{"version", 1},
                             {"created", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
                             {"elastic_file", s.elasticFile},
                             {"elastic_energy_path", c.scan.energyPath},
                             {"elastic_i0_path", c.scan.i0Path},
                             {"normalize_elastic", s.normalizeElastic},
                             {"normalize_xrs", s.normalizeXrs},
                             {"repair_i0_glitches", s.repairGlitches},
                             {"glitch_ratio", 1 - s.glitchDropFraction},
                             {"glitch_interpolation", "linear_in_incident_energy"},
                             {"use_filter", s.useFilter},
                             {"filter_fraction", s.filterFraction},
                             {"auto_roi", s.autoRoi},
                             {"roi_size", s.roiSize},
                             {"corrections", corrections},
                             {"remove_overlap", s.removeOverlap},
                             {"overlap_pixels", c.overlapPixels},
                             {"fit_model", s.fitModel == 0 ? "Lorentzian" : "Gaussian"},
                             {"center_min_keV", s.centerMin},
                             {"center_max_keV", s.centerMax},
                             {"max_fwhm_eV", s.maxFwhmEv},
                             {"min_r_squared", s.minRSquared},
                             {"module_angles_degrees", angles},
                             {"angle_source", s.angleSource},
                             {"crystal_diameter_mm", s.crystalDiameter},
                             {"crystal_distance_mm", s.crystalDistance},
                             {"module_pitch_degrees", s.modulePitchDegrees},
                             {"modules", modules},
                             {"excluded_crystals", exclusions},
                             {"q_min_A^-1", s.qMin},
                             {"q_max_A^-1", s.qMax},
                             {"energy_step_eV", s.energyStepEv},
                             {"combination", "linear interpolation on common range; sum over scans and crystals, "
                                             "no averaging or extrapolation"},
                             {"scans", records}};
            if (!firstFrame.isEmpty())
                info["first_frame_filter"] = firstFrame;
            if (!warnings.isEmpty()) {
                info["scan_warnings"] = warnings;
                info["combination"] = "use recorded energies, mean at identical energies within each scan for "
                                      "interpolation, linear interpolation on common range, sum scans and crystals";
                info["glitch_interpolation"] = "linear_in_incident_energy_or_midpoint_if_not_bracketed";
            }
            if (!result.airProcessing.isEmpty())
                info["air_background"] = result.airProcessing;
            for (auto it = identity.constBegin(); it != identity.constEnd(); ++it)
                info.insert(it.key(), it.value());
            write("spectrum_info.json", QJsonDocument(info).toJson());
        });
        return true;
    } catch (const std::exception &e) {
        if (error)
            *error = QString::fromUtf8(e.what());
        return false;
    }
}
