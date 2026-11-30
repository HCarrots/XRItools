#include "BondDirect.h"
#include "ImagingIO.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <algorithm>
#include <cmath>

using namespace ImageUtil;
namespace {
QString message(const char *s) { return QCoreApplication::translate("BondVolume", s); }

constexpr quint64 memoryLimit = 1024ULL * 1024 * 1024;

quint64 product(quint64 a, quint64 b) {
    if (b && a > memoryLimit / b)
        fail(message("直接分箱所需内存超过 1 GiB。请减少晶体或扫描范围，或增大 X 分箱间距。"));
    return a * b;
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
    const auto geometry = config["direct"].toObject()["q_geometry"].toString();
    if (!geometry.isEmpty())
        sources["q_geometry"] = geometry;
    QJsonObject result;
    for (auto i = sources.constBegin(); i != sources.constEnd(); ++i) {
        const QFileInfo file(i.value().toString());
        if (!file.isFile())
            fail(message("找不到输入文件：%1。").arg(file.filePath()));
        result[i.key()] = QJsonArray{file.absoluteFilePath(), file.size(), file.lastModified().toMSecsSinceEpoch()};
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

void BondDirect::setGrid(DirectSpatial &spatial, const QVector<CrystalGeometry> &crystals) {
    if (crystals.isEmpty())
        fail(message("请至少采用一个通过标定的晶体。"));
    QVector<double> pitch, fwhm;
    quint64 roiPixels = 0;
    for (const auto &crystal : crystals) {
        pitch.append(crystal.mmPerPixel);
        fwhm.append(crystal.fwhmMm);
        roiPixels += crystal.pixels.size();
    }
    const auto &foil = spatial.inputs.validation.calibration.axes[0];
    const auto &sample = spatial.inputs.validation.sample;
    const double origin = foil.first();
    const double step = spatial.config["grid"].toObject()["x_step_mm"].toDouble(percentile(pitch, 50.));
    const double bins = std::floor((foil.last() - origin) / step + 1e-9) + 1.;
    if (!(step > 0. && std::isfinite(step) && bins >= 2. && bins <= 4096.))
        fail(message("X 分箱需有 2 至 4096 箱。请调整 X 分箱间距或薄膜扫描范围。"));
    const int nx = int(bins);
    const quint64 cells = product(product(sample.axes[0].size(), sample.axes[1].size()), sample.axes[2].size());
    const quint64 volume = product(cells, nx);
    const quint64 samples = product(volume, crystals.size());
    const auto framePixels = quint64(sample.imageSize.width()) * sample.imageSize.height();
    const quint64 chunk = std::min<quint64>(spatial.config["runtime"].toObject()["chunk_frames"].toInt(),
                                          std::max<quint64>(1, 16777216 / framePixels));
    const auto peak = product(samples, sizeof(double) + sizeof(float)) + product(volume, 2 * sizeof(double)) +
                      product(cells, 3 * sizeof(double)) + product(roiPixels, sizeof(PixelBin)) +
                      8 * framePixels * chunk;
    if (peak > memoryLimit)
        fail(message("直接分箱所需内存超过 1 GiB。请减少晶体或扫描范围，或增大 X 分箱间距。"));
    spatial.crystals = crystals;
    spatial.x.resize(nx);
    for (int k = 0; k < nx; ++k)
        spatial.x[k] = origin + k * step;
    spatial.rateBytes = samples * sizeof(float);
    spatial.diagnostics["x_bin_mm"] = step;
    spatial.diagnostics["resolution_fwhm_mm_median"] = percentile(fwhm, 50.);
    spatial.diagnostics["resolution_fwhm_mm_max"] = *std::max_element(fwhm.cbegin(), fwhm.cend());
    spatial.diagnostics["estimated_peak_bytes"] = qint64(peak);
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
    auto monitor = sample.monitor;
    if (monitor.isEmpty())
        fail(message("该能量点缺少有效采集时间。"));
    qsizetype comparisons = 0;
    std::sort(monitor.begin(), monitor.end(), [&](double a, double b) {
        if (comparisons++ % 128 == 0)
            cancel(stop);
        return a < b;
    });
    const auto midpoint = (monitor.size() - 1) / 2;
    const double reference = monitor[midpoint] +
                             .5 * (monitor[monitor.size() / 2] - monitor[midpoint]);
    if (!(reference > 0 && std::isfinite(reference)) || sample.dwell.size() != cells || sample.dose.size() != cells)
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
    const double x0 = spatial->x.first(), step = spatial->diagnostics["x_bin_mm"].toDouble();
    QVector<QVector<PixelBin>> pixelBins;
    QVector<qsizetype> outOfRange(spatial->crystals.size(), 0);
    for (const auto &crystal : spatial->crystals) {
        cancel(stop);
        auto &bins = pixelBins.emplaceBack();
        bins.reserve(crystal.pixels.size());
        const double speedSquared = crystal.rowSlope * crystal.rowSlope + crystal.columnSlope * crystal.columnSlope;
        if (!(speedSquared > 0. && std::isfinite(speedSquared)))
            fail(message("晶体 %1 的薄膜轨迹无效。").arg(crystal.key));
        for (qsizetype p = 0; p < crystal.pixels.size(); ++p) {
            if (p % 128 == 0)
                cancel(stop);
            const auto pixel = crystal.pixels[p];
            // Project the pixel center onto the foil track in millimeters, then split its counts.
            const auto u = ((pixel.y() - crystal.rowIntercept) * crystal.rowSlope +
                            (pixel.x() - crystal.columnIntercept) * crystal.columnSlope) / speedSquared;
            const double t = (u - x0) / step;
            if (!std::isfinite(t))
                fail(message("晶体 %1 的薄膜轨迹无效。").arg(crystal.key));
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
    const ImagingH5 source(sample.file);
    source.frames("/entry/data/" + spatial->config["acquisition"].toObject()["detector"].toString(),
                  spatial->config["runtime"].toObject()["chunk_frames"].toInt(), stop,
                  [&](int frame, const quint64 *pixels, int, int) {
        const int e = sample.indices[2][frame];
        const qsizetype yz = qsizetype(sample.indices[0][frame]) * nz + sample.indices[1][frame];
        for (qsizetype a = 0; a < pixelBins.size(); ++a) {
            auto *values = out->counts[a].data() + qsizetype(e) * nx * sites;
            const auto &bins = pixelBins[a];
            for (qsizetype p = 0; p < bins.size(); ++p) {
                if (p % 128 == 0)
                    cancel(stop);
                const auto &bin = bins[p];
                const double count = double(pixels[bin.detector]);
                raw[a] += count;
                frameCounts[e] += count;
                const double left = count * (1. - bin.upperWeight), right = count * bin.upperWeight;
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
    QJsonArray counts, dropped, rawCounts, outside;
    for (auto value : frameCounts)
        counts.append(value);
    for (qsizetype i = 0; i < lost.size(); ++i) {
        dropped.append(lost[i]);
        rawCounts.append(raw[i]);
        outside.append(outOfRange[i]);
    }
    out->diagnostics = spatial->diagnostics;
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
    BondDirect::checkSources(spatial);
    const auto &sample = spatial.inputs.validation.sample;
    DirectVolume volume;
    volume.axes = {sample.axes[2], spatial.x, sample.axes[0], sample.axes[1]};
    volume.crystals = spatial.crystals;
    volume.dwell = prepared.dwell;
    volume.dose = prepared.dose;
    volume.channelCovered = prepared.covered;
    volume.diagnostics = prepared.diagnostics;
    const auto nx = volume.axes[1].size(), sites = volume.axes[2].size() * volume.axes[3].size();
    const bool normalized = volume.diagnostics["monitor_normalized"].toBool();
    const double reference = volume.diagnostics["I0_ref"].toDouble();
    QJsonArray retained;
    for (const auto &counts : prepared.counts) {
        auto &rate = volume.rate.emplaceBack(counts.size());
        double total = 0.;
        for (qsizetype i = 0; i < counts.size(); ++i) {
            if (i % 128 == 0)
                cancel(stop);
            const auto cell = (i / (nx * sites)) * sites + i % sites;
            const auto denominator = normalized ? volume.dose[cell] / reference : volume.dwell[cell];
            const double value = counts[i] / denominator;
            if (!(value >= 0 && value <= std::numeric_limits<float>::max()))
                fail(message("计数率超出 float32 范围，请核对采集时间。"));
            total += value * denominator;
            rate[i] = float(value);
        }
        retained.append(total);
    }
    volume.diagnostics["retained_counts_before_float32"] = retained;
    volume.diagnostics["schema"] = "XRI.bond.v2";
    volume.diagnostics["mode"] = "direct";
    volume.diagnostics["background_processing"] = "voxel spectroscopy only";
    volume.diagnostics["config"] = spatial.config;
    volume.diagnostics["source_revision"] = spatial.inputs.sourceRevision;
    const auto &foil = spatial.inputs.validation.calibration;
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
