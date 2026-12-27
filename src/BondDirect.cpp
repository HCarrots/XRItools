#include "BondDirect.h"
#include "Bench.h"
#include "Compute.h"
#include "AnalyzerGeometry.h"
#include "ImagingIO.h"
#include "Save.h"
#include <QCache>
#include <QCoreApplication>
#include <QDateTime>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QtMath>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMutex>
#include <algorithm>
#include <cmath>

using namespace ImageUtil;
namespace {
QString message(const char *s) { return QCoreApplication::translate("BondVolume", s); }

constexpr quint64 memoryWarningBytes = 1ULL << 30;
constexpr quint64 maxArrayBytes = std::numeric_limits<qsizetype>::max();

quint64 product(quint64 a, quint64 b) {
    if (b && a > maxArrayBytes / b)
        fail(message("分箱数组尺寸超出系统可表示的范围。"));
    return a * b;
}

double project(const CrystalGeometry &crystal, const QPoint &p, double speedSquared) {
    return ((p.y() - crystal.rowIntercept) * crystal.rowSlope +
            (p.x() - crystal.columnIntercept) * crystal.columnSlope) / speedSquared;
}

struct PixelBin {
    qsizetype detector;
    int lower;
    double upperWeight;
};
}

QJsonObject BondDirect::configuration(QJsonObject config, const QString &directory) {
    for (const auto &key : {"reconstruction", "statistics", "absorption", "integration", "tv"})
        config.remove(key);
    auto spatial = config["spatial_calibration"].toObject();
    spatial.remove("match_sample_band");
    spatial.remove("verification_nxs");
    config["spatial_calibration"] = spatial;
    if (!config.contains("direct"))
        config["direct"] = QJsonObject{};
    auto resolved = Imaging::config(config, directory);
    for (const auto &key : {"reconstruction", "statistics", "absorption", "integration", "tv"})
        resolved.remove(key);
    const auto cache = resolved["spatial_calibration"].toObject().value("cache_directory");
    resolved["spatial_calibration"] = QJsonObject{{"cache_directory", cache}};
    return resolved;
}

QJsonObject BondDirect::sourceRevision(const QJsonObject &config) {
    auto sources = config["input"].toObject();
    const auto direct = config["direct"].toObject();
    const auto geometry = direct["geometry_table"].toString();
    if (!geometry.isEmpty())
        sources["geometry_table"] = geometry;
    const auto elastic = direct["elastic_scan_nxs"].toString();
    if (!elastic.isEmpty())
        sources["elastic_scan_nxs"] = elastic;
    const bool reference = direct["geometry_source"] == "reference";
    const bool fitMagnification = direct["analytic"].toObject()["fit_magnification"].toBool();
    QJsonObject result;
    for (auto i = sources.constBegin(); i != sources.constEnd(); ++i) {
        const QFileInfo file(i.value().toString());
        const bool optional = i.key() == "calibration_nxs" && !reference;
        if (optional && (i.value().toString().isEmpty() ||
                         (!fitMagnification && !direct["validate_against_reference"].toBool())))
            continue;
        if (!file.isFile()) {
            if (optional) {
                result[i.key()] = QJsonArray{i.value(), "unavailable"};
                continue;
            }
            fail(message("找不到输入文件：%1。").arg(file.filePath()));
        }
        QJsonArray revision{file.absoluteFilePath(), file.size(), file.lastModified().toMSecsSinceEpoch()};
        if (i.key() == "geometry_table" || i.key() == "roi_table") {
            QFile source(file.absoluteFilePath());
            QCryptographicHash hash(QCryptographicHash::Sha256);
            if (!source.open(QIODevice::ReadOnly) || !hash.addData(&source))
                fail(message("无法读取输入文件：%1。").arg(file.absoluteFilePath()));
            revision.append(QString::fromLatin1(hash.result().toHex()));
        }
        result[i.key()] = revision;
    }
    return result;
}

void BondDirect::checkSources(const DirectSpatial &spatial) {
    if (sourceRevision(spatial.config) != spatial.inputs.sourceRevision)
        fail(message("输入文件已变化，请重新校验数据和晶体标定。"));
}

QString BondDirect::units(bool normalized, double reference) {
    return normalized ? message("Hz/analyser/voxel (I0 归一, I0_ref=%1)").arg(reference, 0, 'g', 12)
                      : QStringLiteral("Hz/analyser/voxel");
}

QJsonObject BondDirect::crystalJson(const CrystalGeometry &crystal, const std::atomic_bool &stop) {
    QJsonObject out{{"key", crystal.key}, {"label", crystal.label},
                    {"q_inv_angstrom", crystal.qInvAngstrom}, {"analyzer_kev", crystal.analyzerKev},
                    {"angle_deg", crystal.angleDeg}, {"row_line", QJsonArray{crystal.rowSlope, crystal.rowIntercept}},
                    {"column_line", QJsonArray{crystal.columnSlope, crystal.columnIntercept}},
                    {"mm_per_pixel", crystal.mmPerPixel}, {"fwhm_mm", crystal.fwhmMm},
                    {"trajectory_rms", crystal.trajectoryRms}};
    QJsonArray pixels;
    for (qsizetype i = 0; i < crystal.pixels.size(); ++i) {
        if (i % 128 == 0)
            cancel(stop);
        const auto pixel = crystal.pixels[i];
        pixels.append(QJsonArray{pixel.x(), pixel.y()});
    }
    out["pixels_xy"] = pixels;
    return out;
}

QMap<QString, BondDirect::Optics> BondDirect::opticsTable(const QString &path, const std::atomic_bool &stop) {
    QMap<QString, Optics> table;
    if (path.isEmpty())
        return table;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        fail(message("无法打开晶体几何 TSV：%1。").arg(path));
    QTextStream stream(&file);
    const QStringList names{"key", "analyzer_kev", "fwhm_px", "row_slope", "col_slope",
                            "q_inv_angstrom", "two_theta_deg", "angle_deg"};
    QStringList columns;
    qsizetype lineNumber = 0;
    while (!stream.atEnd()) {
        cancel(stop);
        ++lineNumber;
        const auto line = stream.readLine();
        if (line.trimmed().isEmpty() || line.trimmed().startsWith('#'))
            continue;
        auto fields = line.split('\t');
        for (auto &field : fields)
            field = field.trimmed();
        const auto invalid = [&] {
            fail(message("晶体几何 TSV 第 %1 行无效：%2。").arg(lineNumber).arg(fields.value(0)));
        };
        if (columns.isEmpty() && fields.first() == "key") {
            for (const auto &field : fields) {
                if (!names.contains(field) || columns.contains(field))
                    invalid();
                columns.append(field);
            }
            continue;
        }
        if (columns.isEmpty())
            columns = {"key", "q_inv_angstrom", "analyzer_kev", "angle_deg"};
        const auto key = fields.first();
        if (key.isEmpty() || table.contains(key) || fields.size() > columns.size())
            invalid();
        const auto number = [&](const QString &column) {
            const auto value = fields.value(columns.indexOf(column));
            if (value.isEmpty())
                return double(NAN);
            bool ok = false;
            const auto n = value.toDouble(&ok);
            if (!ok || !std::isfinite(n))
                invalid();
            return n;
        };
        // Legacy angle and q columns remain readable for their other calibration fields.
        Optics optics;
        optics.energy = number("analyzer_kev");
        optics.fwhm = number("fwhm_px");
        optics.row = number("row_slope");
        optics.column = number("col_slope");
        if (optics.energy <= 0. || optics.fwhm <= 0.)
            invalid();
        table.insert(key, optics);
    }
    return table;
}

BondDirect::Optics BondDirect::crystalOptics(const QMap<QString, Optics> &table, const QJsonObject &direct,
                                           const ImagingRoi &roi, const QMap<QString, double> &moduleAngles,
                                           const QVector<double> &incidentWaveNumbers, const std::atomic_bool &stop) {
    auto optics = table.value(roi.key);
    if (std::isnan(optics.energy))
        optics.energy = direct["analyzer_kev"].toDouble(NAN);
    if (std::isnan(optics.fwhm))
        optics.fwhm = direct["analytic"].toObject()["fwhm_px"].toDouble(NAN);
    auto label = roi.label;
    auto module = AnalyzerGeometry::moduleForCrystal(label);
    if (module.isEmpty()) {
        label = roi.sourceLabel;
        module = AnalyzerGeometry::moduleForCrystal(label);
    }
    if (direct["geometry_source"] == "analytic") {
        if (module.isEmpty())
            fail(message("晶体 %1 缺少标准模组编号，例如 VU-C1。请检查 ROI 标签。").arg(roi.key));
        if (!moduleAngles.contains(module))
            fail(message("样品扫描缺少模组 %1 的角度。请在散射几何中补填该模组角度。").arg(module));
    }
    if (!moduleAngles.contains(module))
        return optics;

    const double radians = AnalyzerGeometry::scatteringRadians(label, moduleAngles.value(module),
                                                               direct["module_pitch_degrees"].toDouble());
    optics.angle = qRadiansToDegrees(radians);
    optics.cosTwoTheta = std::cos(radians);
    if (!std::isfinite(optics.energy))
        return optics;
    const double kf = AnalyzerGeometry::waveNumber(optics.energy);
    long double total = 0.;
    for (qsizetype i = 0; i < incidentWaveNumbers.size(); ++i) {
        if (i % 128 == 0)
            cancel(stop);
        total += AnalyzerGeometry::momentumTransfer(radians, incidentWaveNumbers[i], kf);
    }
    if (!incidentWaveNumbers.isEmpty())
        optics.q = double(total / incidentWaveNumbers.size());
    return optics;
}

double BondDirect::analyticSpeed(double cosTwoTheta, double magnification, double pitch) {
    if (!std::isfinite(cosTwoTheta))
        return NAN;
    const double sinTwoTheta = std::sqrt(std::max(0., 1. - cosTwoTheta * cosTwoTheta));
    return magnification * sinTwoTheta / pitch;
}

QByteArray BondDirect::analyticGeometryKey(const DirectSpatial &spatial, double magnification,
                                           const QJsonObject &moduleAngles) {
    const auto &config = spatial.config;
    const auto direct = config["direct"].toObject();
    const auto analytic = direct["analytic"].toObject();
    const auto size = spatial.inputs.validation.sample.imageSize;
    const auto &revisions = spatial.inputs.sourceRevision;
    const auto digest = [&](const char *file) -> QJsonValue {
        const auto record = revisions[file].toArray();
        return record.isEmpty() ? QJsonValue{} : record.last();
    };
    // Only slopes are cached. Count-weighted anchors depend on the current sample.
    const QJsonObject key{{"geometry_source", direct["geometry_source"]}, {"geometry_table", digest("geometry_table")},
                          {"roi_table", digest("roi_table")}, {"roi", config["roi"]},
                          {"detector_shape", QJsonArray{size.height(), size.width()}}, {"magnification", magnification},
                          {"trajectory_angle_deg", analytic["trajectory_angle_deg"]},
                          {"pitch", config["acquisition"].toObject()["detector_pixel_pitch_mm"]},
                          {"module_angles_deg", moduleAngles},
                          {"module_pitch_degrees", direct["module_pitch_degrees"]}};
    return QCryptographicHash::hash(QJsonDocument(key).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256);
}

void BondDirect::resolveAnalyticSlopes(CrystalGeometry &crystal, double speed, double direction,
                                      const QByteArray &cacheKey) {
    static QMutex mutex;
    static QCache<QByteArray, QPointF> slopes(512);
    const auto key = cacheKey.isEmpty() ? QByteArray{} : cacheKey + crystal.key.toUtf8();
    if (!key.isEmpty()) {
        const QMutexLocker lock(&mutex);
        if (const auto *cached = slopes.object(key)) {
            crystal.rowSlope = cached->y();
            crystal.columnSlope = cached->x();
            return;
        }
    }
    // Positive depth goes down the detector at 0°, right at 90°, and up at 180°.
    direction = std::remainder(direction, 360.);
    const double radians = qDegreesToRadians(direction);
    crystal.rowSlope = std::abs(direction) == 90. ? 0. : speed * std::cos(radians);
    crystal.columnSlope = (direction == 0. || std::abs(direction) == 180.) ? 0. : speed * std::sin(radians);
    if (!key.isEmpty()) {
        const QMutexLocker lock(&mutex);
        slopes.insert(key, new QPointF(crystal.columnSlope, crystal.rowSlope));
    }
}

void BondDirect::setAnchors(QVector<CrystalGeometry> &crystals, const DirectSpatial &spatial,
                            const std::atomic_bool &stop, const Imaging::Progress &progress, QJsonObject &timings) {
    const auto analytic = spatial.config["direct"].toObject()["analytic"].toObject();
    const auto anchor = analytic["anchor"].toString();
    const auto &sample = spatial.inputs.validation.sample;
    const auto cols = sample.imageSize.width(), rows = sample.imageSize.height();
    if (anchor != "roi_centroid") {
        for (auto &crystal : crystals) {
            crystal.rowIntercept = anchor == "explicit" ? analytic["row_at_x0"].toDouble() : rows / 2.;
            crystal.columnIntercept = anchor == "explicit" ? analytic["col_at_x0"].toDouble() : cols / 2.;
        }
        return;
    }
    // Accumulate each raw ROI image's moments across all frames, including repeated exposures.
    struct Moments {
        double weight = 0., row = 0., col = 0.;
    };
    const auto detector = spatial.config["acquisition"].toObject()["detector"].toString();
    const auto cacheRoot = SavePaths::derivedRoot(SavePaths::Derived::GeometryCache);
    const auto cacheDir = cacheRoot.isEmpty() ? QString{} : QDir(cacheRoot).filePath("roi-centroids-v1");
    const bool cache = !cacheDir.isEmpty() && QDir().mkpath(cacheDir);
    QVector<qsizetype> missing;
    QVector<QString> paths(crystals.size());
    for (qsizetype i = 0; i < crystals.size(); ++i) {
        cancel(stop);
        auto &crystal = crystals[i];
        if (cache) {
            QJsonArray identity{spatial.inputs.sourceRevision["sample_nxs"], spatial.inputs.sourceRevision["roi_table"],
                                detector, rows, cols, crystal.key};
            for (const auto point : crystal.pixels) {
                identity.append(point.y());
                identity.append(point.x());
            }
            const auto hash = QCryptographicHash::hash(QJsonDocument(identity).toJson(QJsonDocument::Compact),
                                                      QCryptographicHash::Sha256).toHex();
            paths[i] = QDir(cacheDir).filePath(QString::fromLatin1(hash) + ".json");
            QFile saved(paths[i]);
            if (saved.open(QIODevice::ReadOnly)) {
                const auto value = QJsonDocument::fromJson(saved.readAll()).array();
                const double row = value.at(0).toDouble(NAN), col = value.at(1).toDouble(NAN);
                if (row >= 0. && row < rows && col >= 0. && col < cols) {
                    crystal.rowIntercept = row;
                    crystal.columnIntercept = col;
                    continue;
                }
            }
        }
        missing.append(i);
    }
    timings["centroid_scan"] = QJsonObject{{"opens", missing.isEmpty() ? 0 : 1}};
    if (missing.isEmpty())
        return;
    Bench::Phase scanPhase(&timings, "centroid_scan",
                          qint64(rows) * cols * sample.monitor.size() * sizeof(quint64));
    QVector<Moments> moments(crystals.size());
    auto *totals = moments.data();
    const auto *crystalData = crystals.constData();
    const ImagingH5 source(sample.file);
    source.frames("/entry/data/" + detector,
                  spatial.config["runtime"].toObject()["chunk_frames"].toInt(), stop,
                  [&](int frame, const quint64 *image, int, int) {
        Compute::forBlocks(missing.size(), [&](qsizetype block) {
            const auto i = missing.at(block);
            const auto &pixels = crystalData[i].pixels;
            auto &sum = totals[i];
            for (qsizetype j = 0; j < pixels.size(); ++j) {
                if (j % 128 == 0)
                    cancel(stop);
                const auto pixel = pixels[j];
                const double count = double(image[qsizetype(pixel.y()) * cols + pixel.x()]);
                sum.weight += count;
                sum.row += count * pixel.y();
                sum.col += count * pixel.x();
            }
        });
        if (progress && frame % 128 == 0)
            progress(message("计算 ROI 质心"), 95 * frame / int(sample.monitor.size()));
    });
    for (const auto i : std::as_const(missing)) {
        const auto &sum = moments[i];
        if (!(sum.weight > 0. && std::isfinite(sum.weight)))
            fail(message("晶体 %1 的 ROI 质心无法计算。请检查 ROI 计数，或选择其他锚点。").arg(crystals[i].key));
        crystals[i].rowIntercept = sum.row / sum.weight;
        crystals[i].columnIntercept = sum.col / sum.weight;
        if (cache) {
            const auto bytes = QJsonDocument(QJsonArray{crystals[i].rowIntercept, crystals[i].columnIntercept})
                                   .toJson(QJsonDocument::Compact);
            try {
                FileCommit::writeBytes(paths[i], bytes);
            } catch (const std::exception &error) {
                qWarning("Could not write ROI geometry cache: %s", error.what());
            }
        }
    }
}

void BondDirect::setGrid(DirectSpatial &spatial, const QVector<CrystalGeometry> &crystals,
                         const std::atomic_bool &stop) {
    if (crystals.isEmpty())
        fail(message("请至少采用一个通过标定的晶体。"));
    QVector<double> pitch, fwhm;
    quint64 roiPixels = 0;
    double minX = std::numeric_limits<double>::infinity(), maxX = -minX;
    for (const auto &crystal : crystals) {
        cancel(stop);
        pitch.append(crystal.mmPerPixel);
        if (std::isfinite(crystal.fwhmMm))
            fwhm.append(crystal.fwhmMm);
        roiPixels += crystal.pixels.size();
        const double speedSquared = crystal.rowSlope * crystal.rowSlope + crystal.columnSlope * crystal.columnSlope;
        for (qsizetype i = 0; i < crystal.pixels.size(); ++i) {
            if (i % 128 == 0)
                cancel(stop);
            const double x = project(crystal, crystal.pixels[i], speedSquared);
            if (!std::isfinite(x))
                fail(message("晶体 %1 的几何轨迹无效。").arg(crystal.key));
            minX = std::min(minX, x);
            maxX = std::max(maxX, x);
        }
    }
    const auto &sample = spatial.inputs.validation.sample;
    const auto &calibrationAxes = spatial.inputs.validation.calibration.axes;
    const bool absolute = spatial.config["direct"].toObject()["geometry_source"] == "reference";
    const double offset = absolute ? 0. : spatial.config["direct"].toObject()["analytic"].toObject()["x_origin_mm"].toDouble();
    const double step = spatial.config["grid"].toObject()["x_step_mm"].toDouble(percentile(pitch, 50.));
    const double low = std::floor(minX / step), high = std::ceil(maxX / step);
    const double first = low == high ? low - 1. : low;
    const double last = low == high ? high + 1. : high;
    const double bins = last - first + 1.;
    if (!(step > 0. && std::isfinite(step) && bins >= 2. && bins <= 4096.))
        fail(message("X 分箱需有 2 至 4096 箱。请调整 X 分箱间距或 ROI 范围。"));
    const int nx = int(bins);
    const quint64 cells = product(product(sample.axes[0].size(), sample.axes[1].size()), sample.axes[2].size());
    const quint64 volume = product(cells, nx);
    const quint64 samples = product(volume, crystals.size());
    const auto framePixels = quint64(sample.imageSize.width()) * sample.imageSize.height();
    const quint64 chunk = std::min<quint64>(spatial.config["runtime"].toObject()["chunk_frames"].toInt(),
                                          std::max<quint64>(1, 16777216 / framePixels));
    quint64 peak = 0;
    for (const auto bytes : {product(samples, sizeof(double) + sizeof(float)), product(volume, 2 * sizeof(double)),
                             product(cells, 3 * sizeof(double)), product(roiPixels, sizeof(PixelBin)),
                             product(product(framePixels, chunk), sizeof(quint64))}) {
        if (peak > maxArrayBytes - bytes)
            fail(message("分箱数组尺寸超出系统可表示的范围。"));
        peak += bytes;
    }
    spatial.crystals = crystals;
    spatial.firstXBin = first;
    // Analytic and table depth is relative to the selected anchor (u = 0).
    // x_origin_mm shifts the displayed axis without shifting its bins.
    spatial.x.resize(nx);
    for (int k = 0; k < nx; ++k) {
        spatial.x[k] = offset + (first + k) * step;
        if (!std::isfinite(spatial.x[k]) || (k && spatial.x[k] <= spatial.x[k - 1]))
            fail(message("相对深度原点与分箱步长的数量级差异过大。"));
    }
    spatial.rateBytes = samples * sizeof(float);
    spatial.diagnostics["x_bin_mm"] = step;
    spatial.diagnostics["resolution_fwhm_mm_median"] = fwhm.isEmpty() ? QJsonValue{} : QJsonValue(percentile(fwhm, 50.));
    spatial.diagnostics["resolution_fwhm_mm_max"] = fwhm.isEmpty() ? QJsonValue{} :
                                                   QJsonValue(*std::max_element(fwhm.cbegin(), fwhm.cend()));
    const bool outside = absolute && !calibrationAxes.isEmpty() &&
                         (minX < calibrationAxes[0].first() || maxX > calibrationAxes[0].last());
    spatial.diagnostics["x_outside_reference"] = outside;
    spatial.diagnostics["estimated_peak_bytes"] = qint64(peak);
    spatial.diagnostics["memory_warning"] = peak > memoryWarningBytes;
}

double BondDirect::monitorReference(QVector<double> monitor, const std::atomic_bool &stop) {
    cancel(stop);
    if (monitor.isEmpty() || std::any_of(monitor.cbegin(), monitor.cend(), [](double value) {
            return !std::isfinite(value) || value <= 0.;
        }))
        fail(message("该能量点缺少有效采集时间。"));
    qsizetype comparisons = 0;
    std::sort(monitor.begin(), monitor.end(), [&](double a, double b) {
        if (comparisons++ % 128 == 0)
            cancel(stop);
        return a < b;
    });
    const auto midpoint = (monitor.size() - 1) / 2;
    return monitor[midpoint] + .5 * (monitor[monitor.size() / 2] - monitor[midpoint]);
}

std::shared_ptr<const DirectProjections> BondImaging::prepareCounts(std::shared_ptr<const DirectSpatial> spatial,
                                                                   const std::atomic_bool &stop,
                                                                   Imaging::Progress progress) {
    cancel(stop);
    BondDirect::checkSources(*spatial);
    const auto &sample = spatial->inputs.validation.sample;
    const int ny = int(sample.axes[0].size()), nz = int(sample.axes[1].size()), ne = int(sample.axes[2].size());
    const int nx = int(spatial->x.size());
    const qsizetype sites = qsizetype(ny) * nz, cells = ne * sites;
    const auto direct = spatial->config["direct"].toObject();
    const bool normalized = direct["monitor_normalized"].toBool();
    const double reference = BondDirect::monitorReference(sample.monitor, stop);
    if (sample.dwell.size() != cells || sample.dose.size() != cells)
        fail(message("该能量点缺少有效采集时间。"));
    auto out = std::make_shared<DirectProjections>();
    out->spatial = spatial;
    out->counts.resize(spatial->crystals.size());
    out->dwell.resize(cells);
    out->dose.resize(cells);
    out->covered.fill(true, ne);
    for (qsizetype index = 0; index < cells; ++index) {
        if (index % 128 == 0)
            cancel(stop);
        const qsizetype target = (index % ne) * sites + index / ne;
        out->dwell[target] = sample.dwell[index];
        out->dose[target] = sample.dose[index];
        const auto denominator = normalized ? out->dose[target] / reference : out->dwell[target];
        if (!(denominator > 0 && std::isfinite(denominator)))
            fail(message("该能量点缺少有效采集时间。"));
    }
    const double step = spatial->diagnostics["x_bin_mm"].toDouble();
    QVector<QVector<PixelBin>> pixelBins;
    QVector<qsizetype> outOfRange(spatial->crystals.size(), 0);
    for (const auto &crystal : spatial->crystals) {
        cancel(stop);
        auto &bins = pixelBins.emplaceBack();
        bins.reserve(crystal.pixels.size());
        const double speedSquared = crystal.rowSlope * crystal.rowSlope + crystal.columnSlope * crystal.columnSlope;
        if (!(speedSquared > 0. && std::isfinite(speedSquared)))
            fail(message("晶体 %1 的几何轨迹无效。").arg(crystal.key));
        for (qsizetype p = 0; p < crystal.pixels.size(); ++p) {
            if (p % 128 == 0)
                cancel(stop);
            const auto pixel = crystal.pixels[p];
            const double u = project(crystal, pixel, speedSquared);
            const double t = u / step - spatial->firstXBin;
            if (!std::isfinite(t))
                fail(message("晶体 %1 的几何轨迹无效。").arg(crystal.key));
            const double lower = std::floor(t);
            const int k = int(std::clamp(lower, -2., double(nx)));
            const double w = t - lower;
            if (k < 0 || k >= nx || (k == nx - 1 && w > 0))
                ++outOfRange[pixelBins.size() - 1];
            bins.append({qsizetype(pixel.y()) * sample.imageSize.width() + pixel.x(), k, w});
        }
    }
    for (auto &counts : out->counts) {
        cancel(stop);
        counts.fill(0., cells * nx);
    }
    QVector<double> frameCounts(ne, 0.), lost(spatial->crystals.size(), 0.), raw(lost.size(), 0.);
    QElapsedTimer clock;
    clock.start();
    qint64 readNs = 0;
    const auto runtime = spatial->config["runtime"].toObject();
    Compute::Run run(runtime, stop);
    const auto detector = "/entry/data/" + spatial->config["acquisition"].toObject()["detector"].toString();
    struct Contribution { double count, left, right; };
    struct Frame {
        int index = 0;
        std::shared_ptr<const quint64> pixels;
        std::vector<Contribution> increments;
    };
    using Token = std::shared_ptr<Frame>;
    qsizetype pixelsPerToken = 0;
    for (const auto &bins : std::as_const(pixelBins))
        pixelsPerToken += bins.size();
    const auto tokenBytes = qint64(pixelsPerToken) * sizeof(Contribution) +
                            qint64(sample.imageSize.width()) * sample.imageSize.height() * sizeof(quint64);
    const auto tokens = size_t(std::clamp<qint64>((32LL << 20) / std::max<qint64>(1, tokenBytes), 1, 10));
    std::unique_ptr<ImagingH5> source;
    std::unique_ptr<ImagingH5::FrameReader> reader;
    const auto &binsByCrystal = std::as_const(pixelBins);
    auto read = tbb::make_filter<void, Token>(tbb::filter_mode::serial_in_order, [&](tbb::flow_control &flow) -> Token {
        if (run.canceled()) {
            flow.stop();
            return {};
        }
        if (!reader) {
            source = std::make_unique<ImagingH5>(sample.file);
            reader = std::make_unique<ImagingH5::FrameReader>(*source, detector, runtime["chunk_frames"].toInt());
        }
        int frame = 0;
        auto pixels = reader->next(stop, frame, &readNs);
        if (!pixels) {
            flow.stop();
            return {};
        }
        auto token = std::make_shared<Frame>();
        token->index = frame;
        token->pixels = std::move(pixels);
        return token;
    });
    auto compute = tbb::make_filter<Token, Token>(tbb::filter_mode::parallel, [&](Token token) -> Token {
        if (run.canceled())
            return {};
        token->increments.reserve(size_t(pixelsPerToken));
        const auto *pixels = token->pixels.get();
        for (const auto &bins : binsByCrystal) {
            if (run.canceled())
                return {};
            for (const auto &bin : bins) {
                const double count = double(pixels[bin.detector]);
                token->increments.push_back({count, count * (1. - bin.upperWeight), count * bin.upperWeight});
            }
        }
        token->pixels.reset();
        return token;
    });
    // All additions keep the original frame, crystal, pixel, left/right order, including repeated exposures.
    auto replay = tbb::make_filter<Token, void>(tbb::filter_mode::serial_in_order, [&](const Token &token) {
        if (!token || run.canceled())
            return;
        const int frame = token->index, e = sample.indices[2][frame];
        const qsizetype yz = qsizetype(sample.indices[0][frame]) * nz + sample.indices[1][frame];
        auto contribution = token->increments.cbegin();
        for (qsizetype a = 0; a < binsByCrystal.size(); ++a) {
            if (run.canceled())
                return;
            auto *values = out->counts[a].data() + qsizetype(e) * nx * sites;
            for (const auto &bin : binsByCrystal[a]) {
                const auto [count, left, right] = *contribution++;
                raw[a] += count;
                frameCounts[e] += count;
                if (bin.lower >= 0 && bin.lower < nx)
                    values[bin.lower * sites + yz] += left;
                else
                    lost[a] += left;
                if (bin.lower + 1 >= 0 && bin.lower + 1 < nx)
                    values[(bin.lower + 1) * sites + yz] += right;
                else
                    lost[a] += right;
            }
        }
        if (progress && frame % 128 == 0)
            progress(message("逐晶体分箱 %1 / %2").arg(frame + 1).arg(sample.monitor.size()),
                     95 * frame / int(sample.monitor.size()));
    });
    run.execute([&](tbb::task_group_context &context) {
        tbb::parallel_pipeline(tokens, read & compute & replay, context);
    });
    const auto pipelineNs = clock.nsecsElapsed();
    QJsonArray counts, dropped, rawCounts, outside;
    for (auto value : frameCounts)
        counts.append(value);
    for (qsizetype i = 0; i < lost.size(); ++i) {
        dropped.append(lost[i]);
        rawCounts.append(raw[i]);
        outside.append(outOfRange[i]);
    }
    out->diagnostics = spatial->diagnostics;
    auto timings = out->diagnostics["timings"].toObject();
    Bench::record(timings, "counts_read", readNs, qint64(sample.imageSize.width()) * sample.imageSize.height() *
                  sample.monitor.size() * sizeof(quint64));
    Bench::record(timings, "counts_compute", pipelineNs - readNs);
    Bench::record(timings, "counts_pipeline", pipelineNs);
    out->diagnostics["timings"] = timings;
    out->diagnostics["channel_counts"] = counts;
    out->diagnostics["raw_counts_by_crystal"] = rawCounts;
    out->diagnostics["out_of_range_counts_by_crystal"] = dropped;
    out->diagnostics["out_of_range_pixels_by_crystal"] = outside;
    out->diagnostics["monitor_normalized"] = normalized;
    out->diagnostics["I0_ref"] = reference;
    out->diagnostics["units"] = BondDirect::units(normalized, reference);
    BondDirect::checkSources(*spatial);
    return out;
}

DirectVolume BondImaging::build(const DirectProjections &prepared, const QJsonObject &,
                                const std::atomic_bool &stop, Imaging::Progress progress) {
    cancel(stop);
    const auto &spatial = *prepared.spatial;
    Compute::Run run(spatial.config["runtime"].toObject(), stop);
    BondDirect::checkSources(spatial);
    const auto &sample = spatial.inputs.validation.sample;
    DirectVolume volume;
    volume.axes = {sample.axes[2], spatial.x, sample.axes[0], sample.axes[1]};
    volume.crystals = spatial.crystals;
    volume.dwell = prepared.dwell;
    volume.dose = prepared.dose;
    volume.channelCovered = prepared.covered;
    volume.diagnostics = prepared.diagnostics;
    auto timings = volume.diagnostics["timings"].toObject();
    Bench::Phase phase(&timings, "build", spatial.rateBytes);
    const auto nx = volume.axes[1].size(), sites = volume.axes[2].size() * volume.axes[3].size();
    const bool normalized = volume.diagnostics["monitor_normalized"].toBool();
    const double reference = volume.diagnostics["I0_ref"].toDouble();
    volume.rate.resize(prepared.counts.size());
    auto *rates = volume.rate.data();
    QVector<double> totals(prepared.counts.size());
    auto *totalByCrystal = totals.data();
    const auto *dose = volume.dose.constData(), *dwell = volume.dwell.constData();
    Compute::forBlocks(prepared.counts.size(), [&](qsizetype a) {
        const auto &counts = prepared.counts[a];
        auto &rate = rates[a];
        rate.resize(counts.size());
        double total = 0.;
        for (qsizetype i = 0; i < counts.size(); ++i) {
            if (i % 128 == 0)
                cancel(stop);
            const auto cell = (i / (nx * sites)) * sites + i % sites;
            const auto denominator = normalized ? dose[cell] / reference : dwell[cell];
            const double value = counts[i] / denominator;
            if (!(value >= 0 && value <= std::numeric_limits<float>::max()))
                fail(message("计数率超出 float32 范围，请核对采集时间。"));
            total += value * denominator;
            rate[i] = float(value);
        }
        totalByCrystal[a] = total;
    });
    volume.diagnostics["retained_counts_before_float32"] = json(totals);
    phase.finish();
    volume.diagnostics["timings"] = timings;
    volume.diagnostics["threads"] = run.threads();
    const auto warning = run.warning();
    if (!warning.isEmpty()) {
        timings["thread_limit"] = QJsonObject{{"warning", warning}};
        volume.diagnostics["timings"] = timings;
    }
    volume.diagnostics["schema"] = ConfigDoc::schema(ConfigDoc::Type::BondV2);
    volume.diagnostics["mode"] = "direct";
    volume.diagnostics["background_processing"] = "voxel spectroscopy only";
    volume.diagnostics["config"] = spatial.config;
    volume.diagnostics["source_revision"] = spatial.inputs.sourceRevision;
    const auto &foil = spatial.inputs.validation.calibration;
    if (!foil.axes.isEmpty())
        volume.diagnostics["foil_input"] = QJsonObject{{"x_mm", json(foil.axes[0])},
                                                       {"incident_energy_kev", json(foil.axes[1])},
                                                       {"dwell_s", json(foil.dwell)}};
    if (progress)
        progress(message("逐晶体分箱完成"), 100);
    return volume;
}

DirectVolume BondImaging::run(const QJsonObject &config, const std::atomic_bool &stop, Imaging::Progress progress) {
    auto inputs = prepareInputs(config, stop);
    auto geometry = prepareGeometry(*inputs, inputs->config, stop, [&](const QString &text, int percent) {
        if (progress)
            progress(text, percent / 2);
    });
    auto counts = prepareCounts(std::move(geometry), stop, [&](const QString &text, int percent) {
        if (progress)
            progress(text, 50 + percent / 2);
    });
    return build(*counts, {}, stop, progress);
}

qsizetype DirectVolume::voxelCount() const {
    return axes.size() == 4 ? axes[1].size() * axes[2].size() * axes[3].size() : 0;
}

qsizetype DirectVolume::voxel(int x, int y, int z) const {
    return (qsizetype(x) * axes[2].size() + y) * axes[3].size() + z;
}

BondVolume DirectVolume::select(int index) const {
    if (index < 0 || index >= crystals.size() || index >= rate.size() || !voxelCount() ||
        rate[index].size() != voxelCount() * axes[0].size())
        fail(message("所选晶体的四维体数据无效。"));
    const auto &crystal = crystals[index];
    BondVolume out;
    out.axes = axes;
    out.intensity.resize(rate[index].size());
    std::copy(rate[index].cbegin(), rate[index].cend(), out.intensity.begin());
    out.sensitivity.fill(1., axes[1].size());
    out.converged = channelCovered;
    out.diagnostics = diagnostics;
    out.diagnostics["x_sensitivity_floor"] = 0.;
    out.diagnostics["crystal_key"] = crystal.key;
    out.diagnostics["crystal_label"] = crystal.label;
    out.diagnostics["crystal_keys"] = QJsonArray{crystal.key};
    out.diagnostics["crystal_labels"] = QJsonArray{crystal.label};
    out.diagnostics["analyzer_kev"] = crystal.analyzerKev;
    out.diagnostics["q_inv_angstrom"] = crystal.qInvAngstrom;
    out.diagnostics["angle_deg"] = crystal.angleDeg;
    const auto concentration = diagnostics["concentration_by_crystal"].toObject().value(crystal.key);
    if (concentration.isObject())
        out.diagnostics["concentration"] = concentration;
    return out;
}
