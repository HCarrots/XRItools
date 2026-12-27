#include "BondDirect.h"
#include "AnalyzerGeometry.h"
#include "Bench.h"
#include "Compute.h"
#include "Spectroscopy.h"
#include "Absorption.h"
#include <QCoreApplication>
#include "ImagingIO.h"
#include "ImagingFit.h"
#include <QJsonDocument>
#include "PlotStyle.h"
#include <Eigen/Eigenvalues>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QLockFile>
#include <QPainter>
#include <QPainterPath>
#include "Save.h"
#include <QtEndian>
#include <algorithm>
#include <cstring>
#include <memory>
#include <utility>
#include <numeric>
using namespace ImageUtil;
namespace {
struct RoiData {
    ImagingRoi roi;
    ImageMatrix response, referenceVariance, measured, variance, background, backgroundVariance;
};

QJsonObject savedConfiguration(QJsonObject config) {
    const auto defaults = Imaging::defaults();
    for (const auto &key : {QStringLiteral("integration"), QStringLiteral("absorption"), QStringLiteral("concentration")})
        if (config.value(key) == defaults.value(key))
            config.remove(key);
    return config;
}

void writeVector(ImagingH5 &file, const QString &path, const QVector<double> &v) {
    file.write(path, {quint64(v.size())}, v.constData(), false);
}
void writeIndex(ImagingH5 &file, const QString &path, const QVector<int> &v,
                const QVector<quint64> &shape = {}) {
    QVector<quint64> data;
    for (int i : v)
        data.append(quint64(i));
    file.writeUInt(path, shape.isEmpty() ? QVector<quint64>{quint64(v.size())} : shape, data.constData(),
                   false);
}
void writeMatrix(ImagingH5 &f, const QString &path, const ImageMatrix &m) {
    f.write(path, {quint64(m.rows()), quint64(m.cols())}, m.data());
}
QJsonObject roiAttributes(const ImagingRoi &r) {
    return {{"label", r.label},
            {"source_id", r.id},
            {"source_label", r.sourceLabel},
            {"detector", r.detector},
            {"placeholder", r.excluded}};
}
void writeGeometry(ImagingH5 &f, const QString &base, const ImagingRoi &r) {
    QVector<quint64> pixels;
    for (auto p : r.pixels) {
        pixels.append(p.y());
        pixels.append(p.x());
    }
    quint64 bounds[] = {quint64(r.rect.y()), quint64(r.rect.y() + r.rect.height()), quint64(r.rect.x()),
                        quint64(r.rect.x() + r.rect.width())};
    f.writeUInt(base + "/bbox_rc", {4}, bounds, false);
    f.writeUInt(base + "/pixels_rc", {quint64(r.pixels.size()), 2}, pixels.constData());
    f.attributes(base, roiAttributes(r));
}
QVector<RoiData> calibration(const QJsonObject &c, const ImagingGrid &g, const QVector<ImagingRoi> &rois,
                             const QString &directory,
                             const std::atomic_bool &stop, Imaging::Progress progress,
                             const QVector<double> &weights) {
    auto acq = c["acquisition"].toObject();
    int nx = int(g.axes[0].size()), ne = int(g.axes[1].size()), width = g.imageSize.width(),
        height = g.imageSize.height(), countPixels = width * height;
    auto rawWeights = Imaging::energyWeights(g.axes[1]);
    quint64 count = 0;
    for (const auto &roi : rois)
        count += quint64(ne) * roi.pixels.size() * nx;
    const quint64 detectorValues = directory.isEmpty() ? 0 : (quint64(nx) + 1) * countPixels;
    // With diagnostics, the count and full-detector buffers share their former combined budget.
    const quint64 budgetGiB = directory.isEmpty() ? 1 : 2;
    constexpr quint64 valuesPerGiB = (quint64(1) << 30) / sizeof(quint64);
    if (count + detectorValues > budgetGiB * valuesPerGiB)
        fail(QString("Calibration pixel/grid buffers exceed %1 GiB; use smaller ROIs or grid").arg(budgetGiB));
    QVector<std::vector<quint64>> counts;
    for (const auto &roi : rois)
        counts.append(std::vector<quint64>(size_t(ne) * roi.pixels.size() * nx, 0));
    QVector<double> rawImage(directory.isEmpty() ? 0 : countPixels, 0),
        band(directory.isEmpty() ? 0 : qsizetype(nx) * countPixels, 0);
    double *rawSum = rawImage.data(), *bandSum = band.data();
    ImagingH5 source(g.file);
    source.frames("/entry/data/" + acq["detector"].toString(),
                  c["runtime"].toObject()["chunk_frames"].toInt(), stop,
                  [&](int f, const quint64 *pixels, int, int) {
                      int x = g.indices[0][f], e = g.indices[1][f];
                      if (!rawImage.isEmpty()) {
                          double factor = rawWeights[e] / g.dose[x * ne + e];
                          auto image = bandSum + qsizetype(x) * countPixels;
                          for (int p = 0; p < countPixels; ++p) {
                              rawSum[p] += double(pixels[p]);
                              image[p] += factor * double(pixels[p]);
                          }
                      }
                      for (int r = 0; r < rois.size(); ++r) {
                          const auto &roi = rois[r];
                          auto *buffer = counts[r].data();
                          qsizetype size = roi.pixels.size();
                          for (qsizetype p = 0; p < size; ++p) {
                              auto point = roi.pixels[p];
                              auto &target = buffer[(qsizetype(e) * size + p) * nx + x];
                              quint64 value = pixels[point.y() * width + point.x()];
                              if (target > std::numeric_limits<quint64>::max() - value)
                                  fail("Pooled photon count overflow");
                              target += value;
                          }
                      }
                      if (progress && f % 32 == 0)
                          progress(QCoreApplication::translate("Imaging", "薄膜像素提取 %1 / %2").arg(f + 1).arg(g.monitor.size()),
                                   5 + f * 20 / int(g.monitor.size()));
                  });
    std::unique_ptr<ImagingH5> out;
    if (!directory.isEmpty()) {
        out = std::make_unique<ImagingH5>(directory + "/calibration.h5", true, ConfigDoc::Type::ImagingCalibration);
        out->attributes("/", {{"source_file", g.file},
                              {"roi_file", c["input"].toObject()["roi_table"]},
                              {"monitor", acq["monitor"]},
                              {"exposure_s", acq["calibration_exposure_s"]},
                              {"foil_thickness_mm", acq["foil_thickness_mm"]},
                              {"response_units", "counts / (monitor_current * s) * keV"},
                              {"background_subtracted", false},
                              {"absolute_density_calibrated", false},
                              {"roi_stop_convention", "exclusive"},
                              {"calibration_status", "provisional: inspect ROI tails and background"}});
        writeVector(*out, "x_mm", g.axes[0]);
        writeVector(*out, "energy_kev", g.axes[1]);
        writeVector(*out, "energy_weights_kev", rawWeights);
        writeIndex(*out, "occupancy_xe", g.occupancy, {quint64(nx), quint64(ne)});
        ImageMatrix doses(ne, nx);
        for (int e = 0; e < ne; ++e)
            for (int x = 0; x < nx; ++x)
                doses(e, x) = g.dose[x * ne + e];
        writeMatrix(*out, "dose_ex", doses);
        writeIndex(*out, "frames/x_index", g.indices[0]);
        writeIndex(*out, "frames/energy_index", g.indices[1]);
        writeVector(*out, "frames/x_setpoint_mm", g.coordinates[0]);
        writeVector(*out, "frames/energy_setpoint_kev", g.coordinates[1]);
        writeVector(*out, "frames/i0", g.monitor);
        writeVector(*out, "frames/exposure_s",
                    QVector<double>(g.monitor.size(), acq["calibration_exposure_s"].toDouble()));
        writeVector(*out, "frames/x_readback_mm",
                    source.contains("/entry/instrument/M_Stage_X")
                        ? source.read("/entry/instrument/M_Stage_X")
                        : g.coordinates[0]);
        writeVector(*out, "frames/energy_readback_kev",
                    source.contains("/entry/instrument/M_DCM_B5Energy")
                        ? source.read("/entry/instrument/M_DCM_B5Energy")
                        : g.coordinates[1]);
        out->write("detectors/" + acq["detector"].toString() + "/raw_sum_rc",
                   {quint64(height), quint64(width)}, rawImage.constData());
        out->write("detectors/" + acq["detector"].toString() + "/band_response_xrc",
                   {quint64(nx), quint64(height), quint64(width)}, band.constData());
    }
    QVector<RoiData> selected;
    for (int r = 0; r < rois.size(); ++r) {
        cancel(stop);
        const auto &roi = rois[r];
        int np = int(roi.pixels.size());
        auto base = "rois/" + roi.key;
        if (out)
            out->writeUInt(base + "/counts_epx", {quint64(ne), quint64(np), quint64(nx)}, counts[r].data());
        if (out)
            writeGeometry(*out, base, roi);
        ImageMatrix raw = ImageMatrix::Zero(np, nx), rawVar = raw, matched = raw, matchedVar = raw;
        const auto *buffer = counts[r].data();
        for (int e = 0; e < ne; ++e)
            for (int p = 0; p < np; ++p)
                for (int x = 0; x < nx; ++x) {
                    double value = double(buffer[(qsizetype(e) * np + p) * nx + x]), d = g.dose[x * ne + e],
                           f = rawWeights[e] / d, m = weights[e] / d;
                    raw(p, x) += f * value;
                    rawVar(p, x) += f * f * value;
                    matched(p, x) += m * value;
                    matchedVar(p, x) += m * m * value;
                }
        if (out) {
            writeMatrix(*out, base + "/R_band_px", raw);
            writeMatrix(*out, base + "/R_band_variance_px", rawVar);
        }
        std::vector<quint64>().swap(counts[r]);
        if (!roi.excluded)
            selected.append({roi, std::move(matched), std::move(matchedVar), {}, {}});
    }
    return selected;
}

struct NormalizedSpot {
    Eigen::VectorXd profile;
    QPointF center;
    double radius = 0.;
};

NormalizedSpot normalizedSpot(const Eigen::VectorXd &response, const Eigen::VectorXd &variance,
                              const QVector<QPoint> &pixels) {
    const QVector<double> values(response.data(), response.data() + response.size());
    Eigen::VectorXd profile = (response.array() - percentile(values, 20)).max(0.);
    Eigen::Index peakIndex;
    const double peak = profile.maxCoeff(&peakIndex);
    if (!(peak > 0. && peak >= 5. * std::sqrt(variance[peakIndex])))
        return {};
    // Focus the spatial metrics on the spot rather than isolated fluctuations in its tails.
    profile = (profile.array() - .05 * peak).max(0.);
    profile /= profile.sum();
    QPointF center;
    for (qsizetype p = 0; p < pixels.size(); ++p)
        center += QPointF(pixels[p]) * profile[p];
    double radius2 = 0.;
    for (qsizetype p = 0; p < pixels.size(); ++p) {
        const auto offset = QPointF(pixels[p]) - center;
        radius2 += QPointF::dotProduct(offset, offset) * profile[p];
    }
    return {std::move(profile), center, std::sqrt(radius2)};
}

QJsonObject verifySpatialResponse(const QJsonObject &c, const ImagingValidation &v,
                                  const QVector<RoiData> &reference, const std::atomic_bool &stop) {
    const auto &band = v.energyBand;
    QJsonObject report{{"schema", ConfigDoc::schema(ConfigDoc::Type::SpatialVerification)},
                       {"calibration_file", v.calibration.file},
                       {"sample_energies_kev", json(band.energies)},
                       {"status", "independent_scan_required"}};
    if (v.verification.file.isEmpty())
        return report;
    report["verification_file"] = v.verification.file;
    report["checked_energies_kev"] = json(band.verificationEnergies);
    if (band.verificationEnergies.isEmpty()) {
        report["status"] = "no_target_energy_coverage";
        return report;
    }

    const auto measured = calibration(c, v.verification, v.rois, {}, stop, {}, band.verificationWeights);
    const auto &x = v.calibration.axes[0];
    const auto &targetX = v.verification.axes[0];
    const int minimumPositions = c["psf"].toObject()["min_observations"].toInt();
    QJsonObject crystals;
    int comparable = 0;
    for (qsizetype r = 0; r < measured.size(); ++r) {
        cancel(stop);
        const auto &foil = reference[r], &target = measured[r];
        QVector<double> shifts, radii, shapeDistances;
        for (qsizetype i = 0; i < targetX.size(); ++i) {
            const double position = targetX[i];
            if (position < x.first() || position > x.last())
                continue;
            const auto hi = std::clamp(std::upper_bound(x.cbegin(), x.cend(), position) - x.cbegin(),
                                       qsizetype(1), x.size() - 1);
            const double t = (position - x[hi - 1]) / (x[hi] - x[hi - 1]);
            const auto original = normalizedSpot((1. - t) * foil.response.col(hi - 1) + t * foil.response.col(hi),
                                                 (1. - t) * (1. - t) * foil.referenceVariance.col(hi - 1) +
                                                     t * t * foil.referenceVariance.col(hi), foil.roi.pixels);
            const auto observed = normalizedSpot(target.response.col(i), target.referenceVariance.col(i),
                                                 target.roi.pixels);
            if (!original.profile.size() || !observed.profile.size())
                continue;
            const auto offset = original.center - observed.center;
            shifts.append(std::hypot(offset.x(), offset.y()));
            radii.append(std::abs(original.radius - observed.radius));
            shapeDistances.append(.5 * (original.profile - observed.profile).lpNorm<1>());
        }
        QJsonObject metrics{{"compared_x_positions", shifts.size()}};
        if (shifts.size() >= minimumPositions) {
            metrics["centroid_shift_p90_pixels"] = percentile(shifts, 90);
            metrics["spot_radius_change_p90_pixels"] = percentile(radii, 90);
            metrics["normalized_pixel_distance_p90"] = percentile(shapeDistances, 90);
            ++comparable;
        }
        crystals[foil.roi.key] = metrics;
    }
    report["minimum_comparable_x_positions"] = minimumPositions;
    report["comparable_roi_count"] = comparable;
    report["crystals"] = crystals;
    report["status"] = !comparable ? "insufficient_comparable_spots"
                       : band.verificationEnergies.size() == band.energies.size() ? "full_target_band_compared"
                                                                                : "partial_target_band_compared";
    return report;
}

void estimateBackground(const QJsonObject &c, const ImagingValidation &validation, QVector<RoiData> &data,
                        const std::atomic_bool &stop) {
    const auto &g = validation.sample;
    const auto stats = c["statistics"].toObject(), acq = c["acquisition"].toObject();
    const auto region = stats["background_yz_mm"].toArray();
    if (!region.isEmpty()) {
        QVector<int> cells;
        for (int y = 0; y < g.axes[0].size(); ++y)
            for (int z = 0; z < g.axes[1].size(); ++z)
                if (g.axes[0][y] >= region[0].toDouble() && g.axes[0][y] <= region[1].toDouble() &&
                    g.axes[1][z] >= region[2].toDouble() && g.axes[1][z] <= region[3].toDouble())
                    cells.append(int(y * g.axes[1].size() + z));
        if (cells.size() < 2)
            fail("Background YZ rectangle must contain at least two independently measured positions");
        for (auto &r : data) {
            cancel(stop);
            Eigen::VectorXd sum = Eigen::VectorXd::Zero(r.measured.rows()), variance = sum;
            for (int col : cells) {
                sum += r.measured.col(col);
                variance += r.variance.col(col);
            }
            const double n = cells.size();
            r.background = (sum / n).replicate(1, r.measured.cols());
            r.backgroundVariance = (variance / (n * n)).replicate(1, r.measured.cols());
            for (int col : cells) {
                r.background.col(col) = (sum - r.measured.col(col)) / (n - 1.);
                r.backgroundVariance.col(col) =
                    (variance - r.variance.col(col)).cwiseMax(0.) / ((n - 1.) * (n - 1.));
            }
        }
        return;
    }
    const auto path = stats["blank_nxs"].toString();
    if (validation.energyBand.blankFrameWeights.isEmpty())
        return;
    ImagingH5 blank(path);
    const auto detector = "/entry/data/" + acq["detector"].toString();
    const auto &weights = validation.energyBand.blankFrameWeights;
    for (auto &r : data) {
        r.background = ImageMatrix::Zero(r.measured.rows(), 1);
        r.backgroundVariance = r.background;
    }
    blank.frames(detector, c["runtime"].toObject()["chunk_frames"].toInt(), stop,
                 [&](int f, const quint64 *counts, int width, int) {
                     if (f >= weights.size())
                         fail("Blank detector frame count changed after validation");
                     const double factor = weights[f];
                     if (factor == 0.)
                         return;
                     for (auto &r : data)
                         for (int p = 0; p < r.roi.pixels.size(); ++p) {
                             const auto pt = r.roi.pixels[p];
                             const double value = counts[pt.y() * width + pt.x()];
                             r.background(p, 0) += factor * value;
                             r.backgroundVariance(p, 0) += factor * factor * value;
                         }
                 });
}
void applyBackground(RoiData &r) {
    if (!r.background.size())
        return;
    if (r.background.cols() == 1) {
        r.measured.colwise() -= r.background.col(0);
        r.variance.colwise() += r.backgroundVariance.col(0);
    } else {
        r.measured -= r.background;
        r.variance += r.backgroundVariance;
    }
}
void sample(const QJsonObject &c, const ImagingValidation &v, QVector<RoiData> &selected,
            const QString &directory, const QString &destination, const std::atomic_bool &stop,
            Imaging::Progress progress) {
    const auto &g = v.sample;
    auto acq = c["acquisition"].toObject();
    int ny = int(g.axes[0].size()), nz = int(g.axes[1].size()), ne = int(g.axes[2].size()),
        width = g.imageSize.width();
    const auto weights = directory.isEmpty() ? Imaging::energyWeights(g.axes[2]) : v.energyBand.sampleWeights;
    quint64 size = 0;
    for (const auto &r : selected)
        size += r.roi.pixels.size() * quint64(ny) * nz;
    if (size > 134217728)
        fail("Sample ROI buffers exceed memory limit");
    for (auto &r : selected) {
        r.measured = ImageMatrix::Zero(r.roi.pixels.size(), ny * nz);
        r.variance = r.measured;
    }
    ImagingH5 source(g.file);
    source.frames("/entry/data/" + acq["detector"].toString(),
                  c["runtime"].toObject()["chunk_frames"].toInt(), stop,
                  [&](int frame, const quint64 *pixels, int, int) {
                      if (progress && frame % 64 == 0)
                          progress(QCoreApplication::translate("Imaging", "样品积分 %1 / %2").arg(frame + 1).arg(g.monitor.size()),
                                   25 + frame * 20 / int(g.monitor.size()));
                      const int e = g.indices[2][frame];
                      if (weights[e] == 0.)
                          return;
                      const int yz = g.indices[0][frame] * nz + g.indices[1][frame];
                      const double factor = weights[e] / g.dose[yz * ne + e];
                      for (auto &r : selected) {
                          for (int p = 0; p < r.roi.pixels.size(); ++p) {
                              auto point = r.roi.pixels[p];
                              double value = double(pixels[point.y() * width + point.x()]);
                              r.measured(p, yz) += factor * value;
                              r.variance(p, yz) += factor * factor * value;
                          }
                      }
                  });
    if (directory.isEmpty())
        return;
    estimateBackground(c, v, selected, stop);
    ImagingH5 out(directory + "/tomography_inputs.h5", true, ConfigDoc::Type::ImagingInputs);
    bool canonical = true;
    for (int f = 0; f < g.monitor.size(); ++f)
        if ((g.indices[0][f] * nz + g.indices[1][f]) * ne + g.indices[2][f] != f)
            canonical = false;
    out.attributes("/",
                   {{"source_file", g.file},
                    {"calibration_file", destination + "/calibration.h5"},
                    {"exposure_s", acq["sample_exposure_s"]},
                    {"monitor", acq["monitor"]},
                    {"expected_frames", ny * nz * ne},
                    {"actual_frames", g.monitor.size()},
                    {"canonical_order_verified", canonical},
                    {"background_subtracted", false},
                    {"calibration_energy_mode", v.report["energy_integration"].toObject()["calibration_mode"]},
                    {"integration", "trapezoidal integration on the recorded sample energy grid"}});
    writeVector(out, "x_mm", v.calibration.axes[0]);
    writeVector(out, "y_mm", g.axes[0]);
    writeVector(out, "z_mm", g.axes[1]);
    writeVector(out, "energy_kev", g.axes[2]);
    writeVector(out, "integration_energy_kev", v.energyBand.energies);
    writeVector(out, "energy_weights_kev", weights);
    writeVector(out, "reference_effective_energy_weights_kev", v.energyBand.calibrationWeights);
    writeIndex(out, "occupancy_yze", g.occupancy, {quint64(ny), quint64(nz), quint64(ne)});
    writeIndex(out, "complete_spectrum_yz", QVector<int>(ny * nz, 1), {quint64(ny), quint64(nz)});
    out.write("dose_yze", {quint64(ny), quint64(nz), quint64(ne)}, g.dose.constData(), false);
    writeIndex(out, "frame_y_index", g.indices[0]);
    writeIndex(out, "frame_z_index", g.indices[1]);
    writeIndex(out, "frame_energy_index", g.indices[2]);
    writeVector(out, "i0", g.monitor);
    QStringList keys;
    for (const auto &r : selected)
        keys.append(r.roi.key);
    out.writeStrings("roi_keys", keys);
    for (auto &r : selected) {
        auto base = "rois/" + r.roi.key;
        writeMatrix(out, base + "/R_matched_px", r.response);
        writeMatrix(out, base + "/R_matched_variance_px", r.referenceVariance);
        out.write(base + "/D_band_pyz", {quint64(r.measured.rows()), quint64(ny), quint64(nz)},
                  r.measured.data());
        out.write(base + "/D_variance_pyz", {quint64(r.variance.rows()), quint64(ny), quint64(nz)},
                  r.variance.data());
        writeGeometry(out, base, r.roi);
        if (r.background.size()) {
            writeMatrix(out, base + "/B_band", r.background);
            writeMatrix(out, base + "/B_variance", r.backgroundVariance);
            applyBackground(r);
        }
    }
}

struct FoilModels {
    QHash<QString, ImagingPsf> models;
    QJsonObject rejected;
};

FoilModels fitFoilModels(const QJsonObject &c, const QVector<RoiData> &rois, const QVector<double> &x,
                        const std::atomic_bool &stop, const Imaging::Progress &log,
                        QVector<QHash<double, ImagingSpotFit>> *spotCaches = nullptr) {
    FoilModels out;
    for (int i = 0; i < rois.size(); ++i) {
        cancel(stop);
        const auto &roi = rois[i];
        try {
            out.models.insert(roi.roi.key, Imaging::fitPsf(roi.response, roi.roi.pixels, x, c["psf"].toObject(),
                                                           stop, spotCaches ? &(*spotCaches)[i] : nullptr));
        } catch (const std::exception &e) {
            cancel(stop);
            out.rejected[roi.roi.key] = QString::fromUtf8(e.what());
            if (log)
                log("PSF rejected " + roi.roi.key + ": " + QString::fromUtf8(e.what()),
                    46 + i * 14 / int(rois.size()));
        }
        if (log)
            log(QStringLiteral("PSF %1 / %2").arg(i + 1).arg(rois.size()), 46 + (i + 1) * 14 / int(rois.size()));
    }
    return out;
}

// The reusable model is fitted in the foil's native band. A run can rescale it
// for its own integration width without changing the spatial response.
ImagingPsf scaledFoilModel(ImagingPsf model, double scale) {
    if (scale == 1.)
        return model;
    model.amplitude *= scale;
    model.calibrationOffset *= scale;
    for (auto it = model.observations.begin(); it != model.observations.end(); ++it) {
        auto observation = it->toObject();
        observation["calibration_offset"] = observation["calibration_offset"].toDouble() * scale;
        *it = observation;
    }
    if (model.kind == ImagingPsf::Varying) {
        auto &amplitude = model.trends[0];
        const double offset = std::log(scale);
        for (int i : {0, 2, 3})
            amplitude[i] += offset;
    }
    model.templateResiduals *= scale;
    return model;
}

struct PreparedFoil {
    QVector<RoiData> selected;
    FoilModels models;
    QJsonObject cache;
};

QString foilCacheKey(const QJsonObject &c, const ImagingGrid &grid, const QVector<ImagingRoi> &rois) {
    const QFileInfo file(grid.file);
    const auto acq = c["acquisition"].toObject();
    QJsonArray geometry;
    for (const auto &roi : rois) {
        QJsonArray pixels;
        for (const auto &p : roi.pixels)
            pixels.append(qint64(p.y()) * grid.imageSize.width() + p.x());
        geometry.append(QJsonArray{roi.key, roi.sourceLabel, roi.excluded, pixels});
    }
    const QJsonObject key{{"schema", ConfigDoc::schema(ConfigDoc::Type::FoilCache)},
                          {"file", QJsonArray{file.canonicalFilePath(), file.size(),
                                              file.lastModified().toMSecsSinceEpoch()}},
                          {"detector", acq["detector"]},
                          {"monitor", acq["monitor"]},
                          {"exposure_s", acq["calibration_exposure_s"]},
                          {"foil_thickness_mm", acq["foil_thickness_mm"]},
                          {"detector_pitch_mm", acq["detector_pixel_pitch_mm"]},
                          {"axes", QJsonArray{json(grid.axes[0]), json(grid.axes[1])}},
                          {"rois", geometry},
                          {"psf_settings", c["psf"]}};
    return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(key).toJson(QJsonDocument::Compact),
                                                       QCryptographicHash::Sha256).toHex());
}

ImageMatrix readFoilMatrix(const ImagingH5 &file, const QString &path, qsizetype rows, qsizetype cols) {
    QVector<quint64> shape;
    const auto values = file.read(path, &shape);
    if (shape != QVector<quint64>{quint64(rows), quint64(cols)})
        fail("Invalid cached foil matrix dimensions");
    const ImageMatrix matrix = Eigen::Map<const ImageMatrix>(values.constData(), rows, cols);
    if (!matrix.allFinite())
        fail("Invalid cached foil matrix values");
    return matrix;
}

ImagingPsf loadFoilPsf(const ImagingH5 &file, const ImagingRoi &roi, const QJsonObject &record) {
    ImagingPsf model;
    model.selection = record["model_selection"].toObject();
    const auto row = record["row_line"].toArray(), column = record["column_line"].toArray();
    if (row.size() != 2 || column.size() != 2)
        fail("Invalid cached PSF trajectory");
    model.rowSlope = row.at(0).toDouble(); model.rowIntercept = row.at(1).toDouble();
    model.columnSlope = column.at(0).toDouble(); model.columnIntercept = column.at(1).toDouble();
    model.sigmaRow = record["sigma_row"].toDouble(); model.sigmaColumn = record["sigma_col"].toDouble();
    model.correlation = record["correlation"].toDouble();
    model.amplitude = record["amplitude"].toDouble();
    model.calibrationOffset = model.selection["calibration_offset"].toDouble();
    model.xMin = record["fitted_x_min"].toDouble(); model.xMax = record["fitted_x_max"].toDouble();
    model.sampleMmPerPixel = record["sample_mm_per_detector_pixel"].toDouble();
    model.trajectoryRms = record["centroid_fit_rms_detector_pixels"].toDouble();
    model.fwhmMm = record["projected_psf_fwhm_sample_mm"].toDouble();
    model.minR2 = record["fit_r2_min"].toDouble();
    model.observations = record["observations"].toArray();
    if (model.sigmaRow <= 0. || model.sigmaColumn <= 0. ||
        std::abs(model.correlation) >= 1. || model.amplitude <= 0. || model.xMin >= model.xMax ||
        model.sampleMmPerPixel <= 0. || model.observations.isEmpty())
        fail("Invalid cached PSF parameters");
    const auto kind = model.selection["selected_model"].toString();
    if (kind == "varying_gaussian") {
        model.kind = ImagingPsf::Varying;
        model.trendCenter = model.selection["trend_center_x_mm"].toDouble();
        const auto trends = model.selection["log_shape_trends"].toArray();
        if (trends.size() != qsizetype(model.trends.size()))
            fail("Invalid cached PSF trends");
        for (int i = 0; i < trends.size(); ++i) {
            const auto values = trends[i].toArray();
            if (values.size() != qsizetype(model.trends[i].size()))
                fail("Invalid cached PSF trends");
            for (int j = 0; j < values.size(); ++j)
                model.trends[i][j] = values[j].toDouble();
        }
    } else if (kind == "measured_template") {
        model.kind = ImagingPsf::Empirical;
        for (const auto &value : model.selection["template_x_mm"].toArray())
            model.knots.append(value.toDouble());
        if (model.knots.size() < 2 || std::adjacent_find(model.knots.cbegin(), model.knots.cend(),
                                                         std::greater_equal<double>()) != model.knots.cend())
            fail("Invalid cached PSF template coordinates");
        model.templateResiduals = readFoilMatrix(file, "templates/" + roi.key, roi.pixels.size(), model.knots.size());
        for (int i = 0; i < roi.pixels.size(); ++i)
            model.pixelIndex.insert(roi.pixels[i], i);
    } else if (kind != "constant_gaussian")
        fail("Unrecognized cached PSF model");
    return model;
}

PreparedFoil loadFoilRecords(const ImagingH5 &raw, const ImagingH5 &fitted, const QJsonObject &manifest,
                            const ImagingValidation &v, const std::atomic_bool &stop, double scale) {
    PreparedFoil prepared;
    const auto models = manifest["models"].toObject(), rejected = manifest["rejected"].toObject();
    for (const auto &roi : v.rois) {
        cancel(stop);
        if (roi.excluded)
            continue;
        const auto base = "rois/" + roi.key;
        const auto nx = v.calibration.axes[0].size(), np = roi.pixels.size();
        auto response = readFoilMatrix(raw, base + "/R_band_px", np, nx);
        auto variance = readFoilMatrix(raw, base + "/R_band_variance_px", np, nx);
        response *= scale;
        variance *= scale * scale;
        prepared.selected.append({roi, std::move(response), std::move(variance), {}, {}});
        if (models.contains(roi.key))
            prepared.models.models.insert(
                roi.key, scaledFoilModel(loadFoilPsf(fitted, roi, models[roi.key].toObject()), scale));
        else if (rejected.contains(roi.key))
            prepared.models.rejected[roi.key] = rejected[roi.key];
        else
            fail("Missing cached PSF for " + roi.key);
    }
    return prepared;
}

PreparedFoil prepareFoil(const QJsonObject &c, const ImagingValidation &v, const QString &directory,
                         const std::atomic_bool &stop, const Imaging::Progress &log,
                         const QVector<double> &weights, bool useNativeBand, double scale = 1.) {
    if (!v.calibration.preparedFoil.isEmpty()) {
        const ImagingH5 stored(v.calibration.file);
        const auto manifest = QJsonDocument::fromJson(stored.text("manifest").toUtf8()).object();
        auto prepared = loadFoilRecords(stored, stored, manifest, v, stop, scale);
        if (!directory.isEmpty() && !QFile::copy(v.calibration.file, directory + "/calibration.h5"))
            fail("Cannot save the precomputed foil calibration with the reconstruction");
        if (log)
            log(QCoreApplication::translate("Imaging", "已载入预计算薄膜标定。"), 24);
        prepared.cache = {{"status", "packaged"}, {"source", v.calibration.file},
                          {"source_scan", v.calibration.preparedFoil["source_scan"]}};
        return prepared;
    }
    const auto root = c["spatial_calibration"].toObject()["cache_directory"].toString();
    if (root.isEmpty() || !useNativeBand)
        return {calibration(c, v.calibration, v.rois, directory, stop, log, weights), {},
                {{"status", "uncached"}}};

    auto cacheRois = v.rois;
    for (auto &roi : cacheRois)
        roi.excluded = roi.sourceInvalid || roi.pixels.isEmpty();
    if (!QDir().mkpath(root))
        fail("Cannot create foil calibration cache: " + root);
    QDir cacheRoot(root);
    const auto key = foilCacheKey(c, v.calibration, cacheRois);
    const auto cache = cacheRoot.filePath(key);
    QLockFile lock(cache + ".lock");
    lock.setStaleLockTime(0);
    while (!lock.tryLock(100)) {
        cancel(stop);
        if (lock.error() != QLockFile::LockFailedError)
            fail("Cannot lock foil calibration cache: " + cache);
    }

    const auto load = [&]() {
        const ImagingH5 raw(cache + "/calibration.h5"), fitted(cache + "/psf.h5");
        const auto manifest = QJsonDocument::fromJson(fitted.text("manifest").toUtf8()).object();
        if (manifest["key"] != key || raw.read("x_mm") != v.calibration.axes[0] ||
            raw.read("energy_kev") != v.calibration.axes[1])
            fail("Foil calibration cache does not match the scan");
        return loadFoilRecords(raw, fitted, manifest, v, stop, scale);
    };
    PreparedFoil prepared;
    bool reused = QFileInfo(cache).isDir();
    if (reused) {
        try {
            prepared = load();
        } catch (const std::exception &) {
            cancel(stop);
            FileCommit::removeInvalidDirectory(cache);
            reused = false;
        }
    }
    if (!reused) {
        FileCommit::commitDirectory(cache, [&](const QString &stage) {
            const auto cacheProgress = [&](const QString &text, int percent) {
                if (log)
                    log(text, std::min(percent, 24));
            };
            auto selected = calibration(c, v.calibration, cacheRois, stage, stop, cacheProgress,
                                        Imaging::energyWeights(v.calibration.axes[1]));
            const auto fitted = fitFoilModels(c, selected, v.calibration.axes[0], stop, cacheProgress);
            cancel(stop);
            {
                ImagingH5 output(QDir(stage).filePath("psf.h5"), true, ConfigDoc::Type::FoilPsf);
                QJsonObject models;
                const double pitch = c["acquisition"].toObject()["detector_pixel_pitch_mm"].toDouble();
                for (auto it = fitted.models.cbegin(); it != fitted.models.cend(); ++it) {
                    models[it.key()] = it->json(pitch);
                    if (it->kind == ImagingPsf::Empirical)
                        writeMatrix(output, "templates/" + it.key(), it->templateResiduals);
                }
                output.writeText("manifest", QString::fromUtf8(QJsonDocument(
                    QJsonObject{{"key", key}, {"models", models}, {"rejected", fitted.rejected}})
                                                                   .toJson(QJsonDocument::Compact)));
            }
            cancel(stop);
            if (key != foilCacheKey(c, v.calibration, cacheRois))
                fail("Foil scan changed during calibration");
        });
        prepared = load();
    } else if (log) {
        log(QCoreApplication::translate("Imaging", "已载入薄膜标定缓存，复用光斑响应和空间模型。"), 24);
    }
    if (!directory.isEmpty() && !QFile::copy(cache + "/calibration.h5", directory + "/calibration.h5"))
        fail("Cannot copy cached foil diagnostics into the reconstruction result");
    prepared.cache = {{"status", reused ? "reused" : "created"}, {"directory", cache}};
    return prepared;
}

struct SpatialSolution {
    QVector<RoiData> accepted;
    QStringList keys;
    QVector<ImageMatrix> response, operators;
    QVector<double> gains, history;
    ImageMatrix h, b, rho;
    ImagingSolverInfo nnlsInfo;
    bool gainConverged;
    int gainIteration;
    double dx;
    ImageMatrix weightedH;
    QVector<double> varianceFloors;
    AbsorptionModel absorption;
    const ImageMatrix &normal() const { return weightedH.size() ? weightedH : h; }
};

AbsorptionModel absorptionModel(const QJsonObject &config, const ImagingValidation &validation,
                                const QVector<double> &x, const QVector<RoiData> &accepted,
                                const std::atomic_bool &stop) {
    const auto settings = config["absorption"].toObject();
    if (!settings["enabled"].toBool())
        return {};
    QVector<ImagingRoi> rois;
    QMap<QString, double> angles;
    const auto configured = settings["crystal_angles_deg"].toObject();
    for (const auto &item : accepted) {
        cancel(stop);
        rois.append(item.roi);
        angles[item.roi.key] = configured[item.roi.key].toDouble(NAN);
    }
    const auto &sampleEnergy = validation.sample.axes[2];
    QVector<double> energy, weights;
    for (qsizetype j = 0; j < sampleEnergy.size(); ++j) {
        if (j % 128 == 0)
            cancel(stop);
        const double weight = validation.energyBand.sampleWeights[j];
        if (weight > 0.) {
            energy.append(sampleEnergy[j]);
            weights.append(weight);
        }
    }
    return Absorption::build(settings, x, rois, angles, Absorption::analyzerEnergy(config),
                             config["acquisition"].toObject()["foil_thickness_mm"].toDouble(),
                             energy, weights, stop);
}

SpatialSolution solveSpatial(const QJsonObject &c, const ImagingValidation &validation,
                             QVector<RoiData> &selected, ImagingResult &result, const std::atomic_bool &stop,
                             const Imaging::Progress &log,
                             const QVector<double> &trainingX = {},
                             QVector<QHash<double, ImagingSpotFit>> *spotCaches = nullptr,
                             const FoilModels *prepared = nullptr, QJsonObject *timings = nullptr) {
    QVector<RoiData> accepted;
    QVector<ImagingPsf> models;
    auto acq = c["acquisition"].toObject(), rec = c["reconstruction"].toObject();
    double pitch = acq["detector_pixel_pitch_mm"].toDouble();
    auto fitted = prepared ? FoilModels{} : fitFoilModels(
        c, selected, trainingX.isEmpty() ? validation.calibration.axes[0] : trainingX, stop, log, spotCaches);
    const auto &psfs = prepared ? *prepared : fitted;
    for (int i = 0; i < selected.size(); ++i) {
        cancel(stop);
        const auto key = selected[i].roi.key;
        const auto model = psfs.models.constFind(key);
        if (model != psfs.models.cend()) {
            result.models[key] = model->json(pitch);
            models.append(*model);
            accepted.append(std::move(selected[i]));
        } else
            result.rejected[key] = psfs.rejected[key];
    }
    if (!result.directory.isEmpty())
        saveJson(result.directory + "/psf_models.json",
                 {{"models", result.models}, {"rejected", result.rejected}});
    if (accepted.isEmpty())
        fail("All PSF models failed quality checks");
    QStringList keys;
    for (const auto &r : accepted)
        keys.append(r.roi.key);
    int anchor = keys.indexOf(rec["anchor_roi"].toString());
    if (rec["fit_gains"].toBool() && anchor < 0)
        fail("Gain anchor failed PSF quality checks; choose a verified anchor explicitly: " +
             rec["anchor_roi"].toString());
    QVector<double> lengths;
    for (const auto &m : models)
        lengths.append(m.sampleMmPerPixel);
    auto originalX = validation.calibration.axes[0];
    double dx = c["grid"].toObject()["x_step_mm"].isNull() ? percentile(lengths, 50)
                                                           : c["grid"].toObject()["x_step_mm"].toDouble();
    double cells = std::floor((originalX.last() - originalX.first()) / dx + 1e-9) + 1;
    if (cells < 2 || cells > 4096)
        fail("Sample-space X grid requires 2..4096 cells; adjust x_step_mm");
    int nx = int(cells), ny = int(validation.sample.axes[0].size()),
        nz = int(validation.sample.axes[1].size());
    if (qsizetype(nx) * ny * nz > 16000000)
        fail(QStringLiteral("Reconstructed volume exceeds memory limit"));
    QVector<double> x;
    for (int i = 0; i < nx; ++i)
        x.append((originalX.first() + originalX.last()) / 2 + dx * (i - (nx - 1) / 2.));
    result.axes = {x, validation.sample.axes[0], validation.sample.axes[1]};
    log(QString("Full grid: %1 X x %2 Y x %3 Z; dx=%4 mm; %5 accepted ROIs")
            .arg(nx)
            .arg(ny)
            .arg(nz)
            .arg(dx, 0, 'g', 12)
            .arg(accepted.size()),
        60);
    double scale = dx / acq["foil_thickness_mm"].toDouble();
    QVector<ImageMatrix> response, operators;
    auto absorption = absorptionModel(c, validation, x, accepted, stop);
    for (int i = 0; i < accepted.size(); ++i) {
        response.append(Imaging::evaluatePsf(models[i], accepted[i].roi.pixels, x));
        operators.append(response.last() * scale);
        if (!absorption.tRel.isEmpty())
            for (qsizetype j = 0; j < x.size(); ++j) {
                if (j % 128 == 0)
                    cancel(stop);
                operators.last().col(j) *= absorption.tRel[i][j];
            }
    }
    QVector<FitObservation> observations;
    for (int i=0; i<accepted.size(); ++i)
        observations.append({keys[i], &operators[i], &accepted[i].measured, &accepted[i].variance});
    // Energy-resolved bond reconstruction has separate, per-energy statistics.
    const auto stats =
        (!result.directory.isEmpty() || !trainingX.isEmpty()) ? c["statistics"].toObject() : QJsonObject{};
    const Bench::Phase fitPhase(timings, "fit_operators");
    auto fit = fitOperators(observations, rec, stats, stop, log, timings);
    const int iterations = int(fit.history.size());
    return {std::move(accepted),
            std::move(keys),
            std::move(response),
            std::move(operators),
            std::move(fit.gains),
            std::move(fit.history),
            std::move(fit.h),
            std::move(fit.b),
            std::move(fit.rho),
            fit.nnls,
            fit.gainConverged,
            iterations,
            dx,
            std::move(fit.weightedH),
            std::move(fit.varianceFloors),
            std::move(absorption)};
}
void exportVolume(const QString &path, const ImageMatrix &rho, const QVector<QVector<double>> &axes,
                  const QString &directory, const QString &method, const QJsonObject &metadata,
                  const QVector<double> &sensitivity, const QVector<double> &eigenvalues) {
    ImagingH5 out(path, true, ConfigDoc::Type::ImagingResult);
    out.write("reinterp_insect_ck",
              {quint64(axes[0].size()), quint64(axes[1].size()), quint64(axes[2].size())}, rho.data(), true,
              true);
    out.attributes("reinterp_insect_ck",
                   {{"axes", "X,Y,Z"},
                    {"quantity", metadata["calibration_energy_mode"].toString() == "foil-native-spatial"
                                     ? "relative scattering contrast referenced to Kapton spatial response"
                                     : "relative Kapton-equivalent elastic scattering density"},
                    {"units", "relative"},
                    {"background_subtracted", metadata["sample_background_subtracted"].toBool()},
                    {"energy_integrated", true},
                    {"absolute_density_calibrated", false}});
    const QStringList names{"x_mm", "y_mm", "z_mm"};
    for (int d = 0; d < 3; ++d)
        writeVector(out, names[d], axes[d]);
    out.scales("reinterp_insect_ck", names);
    QJsonObject attributes = metadata;
    attributes["source_inputs"] = directory + "/tomography_inputs.h5";
    attributes["solver"] = method;
    out.attributes("/", attributes);
    writeVector(out, "sensitivity_x", sensitivity);
    out.attributes("sensitivity_x",
                   {{"definition", "sqrt(sum_a,p A_a[p,x]^2); includes fitted gains and dx/foil thickness"}});
    writeVector(out, "gram_eigenvalues", eigenvalues);
}

void exportAvizo(const QString &path, const ImagingResult &result, const std::atomic_bool &stop) {
    const auto &axes = result.axes;
    const qsizetype nx = axes[0].size(), ny = axes[1].size(), nz = axes[2].size();
    QStringList bounds;
    for (const auto &axis : axes) {
        bounds.append(QString::number(axis.first(), 'g', 17));
        bounds.append(QString::number(axis.last(), 'g', 17));
    }
    const auto header = QStringLiteral("# AmiraMesh BINARY-LITTLE-ENDIAN 2.1\n\n"
                                       "define Lattice %1 %2 %3\n\n"
                                       "Parameters {\n"
                                       "    Units { Coordinates \"mm\" },\n"
                                       "    BoundingBox %4,\n"
                                       "    CoordType \"uniform\"\n"
                                       "}\n\n"
                                       "Lattice { float Data } @1\n\n"
                                       "# Data section follows\n"
                                       "@1\n")
                            .arg(nx).arg(ny).arg(nz).arg(bounds.join(' ')).toLatin1();
    cancel(stop);
    FileCommit::replaceFile(path, [&](QIODevice &file) {
        if (file.write(header) != header.size())
            fail(QCoreApplication::translate("Imaging", "无法写入 Avizo 文件 %1。%2").arg(path, file.errorString()));

        // AmiraMesh stores X contiguously. XRI stores Z contiguously within each X plane.
        const qsizetype rowsPerBlock = 16384 / nx;
        QVector<quint32> block(nx * rowsPerBlock);
        for (qsizetype z = 0; z < nz; ++z) {
            for (qsizetype firstY = 0; firstY < ny; firstY += rowsPerBlock) {
                cancel(stop);
                const qsizetype endY = std::min(ny, firstY + rowsPerBlock);
                qsizetype index = 0;
                for (qsizetype y = firstY; y < endY; ++y) {
                    for (qsizetype x = 0; x < nx; ++x) {
                        const float value = float(result.primary(x, y * nz + z));
                        quint32 bits;
                        std::memcpy(&bits, &value, sizeof(bits));
                        block[index++] = qToLittleEndian(bits);
                    }
                }
                const qint64 bytes = index * qint64(sizeof(quint32));
                if (file.write(reinterpret_cast<const char *>(block.constData()), bytes) != bytes)
                    fail(QCoreApplication::translate("Imaging", "无法写入 Avizo 文件 %1。%2").arg(path, file.errorString()));
            }
        }
        cancel(stop);
    });
}

QImage diagnosticImage(const ImagingResult &result) {
    auto color = [](double t) {
        const std::array<QColor, 5> stops{QColor("#440154"), QColor("#3b528b"), QColor("#21918c"),
                                          QColor("#5ec962"), QColor("#fde725")};
        double u = std::clamp(t, 0., 1.) * 4;
        int i = std::min(3, int(u));
        double a = u - i;
        return QColor::fromRgbF(float(stops[i].redF() * (1 - a) + stops[i + 1].redF() * a),
                                float(stops[i].greenF() * (1 - a) + stops[i + 1].greenF() * a),
                                float(stops[i].blueF() * (1 - a) + stops[i + 1].blueF() * a));
    };
    QImage canvas(3000, 1960, QImage::Format_RGB32);
    canvas.fill(Qt::white);
    QPainter p(&canvas);
    p.scale(2, 2);
    p.setRenderHint(QPainter::Antialiasing);
    p.setFont(UiTheme::font(14));
    int nx = int(result.axes[0].size()), ny = int(result.axes[1].size()), nz = int(result.axes[2].size());
    std::array<ImageMatrix, 3> projections{ImageMatrix::Zero(ny, nz), ImageMatrix::Zero(nx, nz),
                                           ImageMatrix::Zero(nx, ny)};
    for (int x = 0; x < nx; ++x)
        for (int y = 0; y < ny; ++y)
            for (int z = 0; z < nz; ++z) {
                double v = result.primary(x, y * nz + z);
                projections[0](y, z) += v;
                projections[1](x, z) += v;
                projections[2](x, y) += v;
            }
    QStringList titles{"YZ projection (sum X)", "XZ projection (sum Y)", "XY projection (sum Z)"};
    for (int k = 0; k < 3; ++k) {
        auto &m = projections[k];
        QImage image(int(m.cols()), int(m.rows()), QImage::Format_RGB32);
        double maximum = m.maxCoeff();
        for (int row = 0; row < m.rows(); ++row)
            for (int col = 0; col < m.cols(); ++col) {
                double v = maximum > 0 ? m(row, col) / maximum : 0;
                QColor c = color(v);
                image.setPixelColor(col, row, c);
            }
        int rowAxis = k == 0 ? 1 : 0, colAxis = k == 2 ? 1 : 2;
        const auto &xs = result.axes[colAxis], &ys = result.axes[rowAxis];
        double dx = xs.size() > 1 ? xs[1] - xs[0] : 1, dy = ys.size() > 1 ? ys[1] - ys[0] : 1;
        double x0 = xs.first() - .5 * dx, x1 = xs.last() + .5 * dx, y0 = ys.first() - .5 * dy,
               y1 = ys.last() + .5 * dy;
        QRect slot(65 + k * 475, 80, 320, 340);
        double scale = std::min(slot.width() / (x1 - x0), slot.height() / (y1 - y0));
        QSize size(std::max(1, int((x1 - x0) * scale)), std::max(1, int((y1 - y0) * scale)));
        QRect area(QPoint(), size);
        area.moveCenter(slot.center());
        p.drawImage(area, image);
        p.setPen(Qt::black);
        p.drawRect(area);
        for (int y = 0; y < area.height(); ++y) {
            double fraction = 1 - double(y) / std::max(1, area.height() - 1);
            p.setPen(color(fraction));
            p.drawLine(area.right() + 12, area.top() + y, area.right() + 25, area.top() + y);
        }
        p.setPen(Qt::black);
        auto colorTicks = PlotStyle::ticks(0, maximum, 4);
        for (double v : colorTicks.major) {
            double y = area.bottom() - v / maximum * area.height();
            p.drawText(QRectF(area.right() + 30, y - 10, 90, 20), Qt::AlignVCenter,
                       PlotStyle::label(v, colorTicks));
        }
        p.drawText(QRect(area.x() - 20, 35, 420, 30), Qt::AlignCenter, titles[k]);
        PlotStyle::axis(p, area, PlotStyle::ticks(x0, x1, 4), x0, x1, true, false, false, true, 12);
        PlotStyle::axis(p, area, PlotStyle::ticks(y0, y1, 4), y0, y1, false, true, false, true, 12);
        p.drawText(QRect(area.x(), area.bottom() + 33, area.width(), 28), Qt::AlignCenter,
                   QString("%1 (mm)").arg(colAxis == 1 ? "Y" : "Z"));
        p.save();
        p.translate(area.x() - 57, area.center().y());
        p.rotate(-90);
        p.drawText(QRect(-160, -15, 320, 30), Qt::AlignCenter,
                   QString("%1 (mm)").arg(rowAxis == 0 ? "X" : "Y"));
        p.restore();
    }
    auto curve = [&](const QVector<double> &y, const QRectF &area, const QString &title) {
        double max = *std::max_element(y.begin(), y.end());
        p.setPen(Qt::black);
        p.drawRect(area);
        const double ymax = max > 0 ? max * 1.05 : 1;
        const double xlo = result.axes[0].first(), xhi = result.axes[0].last();
        PlotStyle::axis(p, area, PlotStyle::ticks(xlo, xhi, 4), xlo, xhi, true, false, true, true, 12);
        PlotStyle::axis(p, area, PlotStyle::ticks(0, ymax, 4), 0, ymax, false, false, true, true, 12);
        p.setPen(Qt::black);
        p.drawText(QRectF(area.x(), area.y() - 36, area.width(), 28), Qt::AlignCenter, title);
        QPainterPath line;
        for (int i = 0; i < y.size(); ++i) {
            QPointF point(area.left() + double(i) / std::max(1, int(y.size() - 1)) * area.width(),
                          area.bottom() - y[i] / ymax * area.height());
            if (i)
                line.lineTo(point);
            else
                line.moveTo(point);
        }
        p.setPen(QPen(QColor(0, 80, 170), 1.5));
        p.drawPath(line);
        p.setPen(Qt::black);
        p.drawText(QRectF(area.left(), area.bottom() + 33, area.width(), 28), Qt::AlignCenter,
                   QStringLiteral("X (mm)"));
    };
    curve(result.sensitivity, {70, 560, 350, 250}, "Full-X sensitivity (no cropping)");
    QVector<double> integrated;
    for (int x = 0; x < nx; ++x)
        integrated.append(result.primary.row(x).sum());
    curve(integrated, {1020, 560, 350, 250}, "X-integrated density");
    QRectF trajectory(545, 560, 350, 250);
    p.setPen(Qt::black);
    p.drawRect(trajectory);
    p.drawText(QRectF(510, 524, 420, 28), Qt::AlignCenter, "Selected centroid trajectories");
    double lo = INFINITY, hi = -INFINITY, xlo = INFINITY, xhi = -INFINITY;
    int shown = 0;
    for (auto it = result.models.begin(); it != result.models.end() && shown < 4; ++it, ++shown)
        for (auto value : it->toObject()["observations"].toArray()) {
            auto obs = value.toObject();
            lo = std::min(lo, obs["row"].toDouble());
            hi = std::max(hi, obs["row"].toDouble());
            xlo = std::min(xlo, obs["x"].toDouble());
            xhi = std::max(xhi, obs["x"].toDouble());
        }
    if (hi <= lo)
        hi = lo + 1;
    if (xhi <= xlo)
        xhi = xlo + 1;
    PlotStyle::axis(p, trajectory, PlotStyle::ticks(xlo, xhi, 4), xlo, xhi, true, false, true, true, 12);
    PlotStyle::axis(p, trajectory, PlotStyle::ticks(lo, hi, 4), lo, hi, false, false, true, true, 12);
    shown = 0;
    for (auto it = result.models.begin(); it != result.models.end() && shown < 4; ++it, ++shown) {
        auto model = it->toObject();
        auto coefficients = model["row_line"].toArray();
        QColor ink = PlotStyle::curveColor(shown);
        p.setPen(QPen(ink, 1.5));
        QPainterPath line;
        bool first = true;
        for (auto value : model["observations"].toArray()) {
            auto obs = value.toObject();
            double pos = obs["x"].toDouble(), row = obs["row"].toDouble(),
                   prediction = coefficients[0].toDouble() * pos + coefficients[1].toDouble();
            auto point = [&](double r) {
                return QPointF(
                    trajectory.left() + (pos - xlo) / std::max(xhi - xlo, 1e-15) * trajectory.width(),
                    trajectory.bottom() - (r - lo) / std::max(hi - lo, 1e-15) * trajectory.height());
            };
            p.drawEllipse(point(row), 2, 2);
            if (first) {
                line.moveTo(point(prediction));
                first = false;
            } else
                line.lineTo(point(prediction));
        }
        p.drawPath(line);
        p.drawText(QRectF(trajectory.left() + (shown % 2) * 175, trajectory.bottom() + 64 + (shown / 2) * 20,
                          170, 20),
                   it.key());
    }
    p.setPen(Qt::black);
    p.drawText(QRectF(trajectory.left(), trajectory.bottom() + 33, trajectory.width(), 28), Qt::AlignCenter,
               QStringLiteral("Foil X (mm)"));
    p.save();
    p.translate(trajectory.left() - 57, trajectory.center().y());
    p.rotate(-90);
    p.drawText(QRectF(-125, -12, 250, 24), Qt::AlignCenter, "Detector row (pixel)");
    p.restore();
    p.drawText(QRect(40, 925, 1420, 45), Qt::AlignCenter | Qt::TextWordWrap,
               "Provisional relative Kapton-equivalent density. Inspect background settings, PSF, "
               "sensitivity, rank and residuals together.");
    p.end();
    canvas.setDotsPerMeterX(11811);
    canvas.setDotsPerMeterY(11811);
    return canvas;
}
double tvLambda(const QJsonObject &settings, const ImageMatrix &b, const std::array<double, 3> &spacing) {
    if (!settings["lambda"].isNull())
        return settings["lambda"].toDouble();
    return settings["relative_fraction"].toDouble() * percentile(vector(b.cwiseAbs()), 95) *
           *std::min_element(spacing.begin(), spacing.end());
}

QJsonObject depthPeak(const QVector<double> &x, const ImageMatrix &profile, double truth) {
    QJsonObject out;
    Eigen::Index peak;
    const double top = profile.col(0).maxCoeff(&peak);
    if (!(top > 0.) || !profile.allFinite() || profile.minCoeff() >= top * (1. - 1e-12)) {
        out["no_peak"] = true;
        return out;
    }
    const double half = .5 * top;
    int left = int(peak), right = int(peak);
    while (left > 0 && profile(left - 1, 0) >= half)
        --left;
    while (right + 1 < x.size() && profile(right + 1, 0) >= half)
        ++right;
    // Report the midpoint of a flat maximum (TV can generate plateaus).
    int last = int(peak);
    while (last < right && profile(last + 1, 0) == top)
        ++last;
    const double recovered = .5 * (x[peak] + x[last]);
    out["peak_x_mm"] = recovered;
    out["bias_mm"] = recovered - truth;
    out["multiple_lobes"] =
        (left > 0 && profile.topRows(left).maxCoeff() >= half) ||
        (right + 1 < x.size() && profile.bottomRows(x.size() - right - 1).maxCoeff() >= half);
    if (left > 0 && right + 1 < x.size()) {
        auto crossing = [&](int a, int b) {
            return x[a] + (half - profile(a, 0)) * (x[b] - x[a]) / (profile(b, 0) - profile(a, 0));
        };
        out["fwhm_mm"] = crossing(right, right + 1) - crossing(left, left - 1);
    }
    return out;
}
QVector<RoiData> readFoilResponses(const ImagingH5 &inputs, const QVector<double> &foil,
                                   const std::atomic_bool &stop) {
    const auto keys = inputs.strings("roi_keys", 10000);
    QVector<RoiData> originals;
    for (const auto &key : keys) {
        cancel(stop);
        const QString base = "rois/" + key;
        QVector<quint64> shape;
        const auto rc = inputs.read(base + "/pixels_rc", &shape);
        if (shape.size() != 2 || shape[1] != 2)
            fail("Invalid ROI pixel coordinates");
        RoiData r;
        r.roi.key = key;
        for (qsizetype p = 0; p < rc.size(); p += 2)
            r.roi.pixels.append(QPoint(int(rc[p + 1]), int(rc[p])));
        const auto values = inputs.read(base + "/R_matched_px", &shape);
        if (shape != QVector<quint64>{quint64(r.roi.pixels.size()), quint64(foil.size())} || values.isEmpty())
            fail("Invalid matched foil response");
        r.response = Eigen::Map<const ImageMatrix>(values.data(), r.roi.pixels.size(), foil.size());
        originals.append(std::move(r));
    }
    return originals;
}
} // namespace

QJsonObject Imaging::comparePsfModels(const QString &dir, const std::atomic_bool &stop, Progress progress) {
    cancel(stop);
    const auto c = loadConfig(dir + "/config.resolved.json", nullptr, true);
    auto settings = c["psf"].toObject();
    settings["auto_select_model"] = true;
    const double pitch = c["acquisition"].toObject()["detector_pixel_pitch_mm"].toDouble();
    ImagingH5 inputs(dir + "/tomography_inputs.h5");
    const auto foil = inputs.read("x_mm");
    const auto data = readFoilResponses(inputs, foil, stop);
    QJsonObject models, rejected;
    for (int i = 0; i < data.size(); ++i) {
        cancel(stop);
        const auto &r = data[i];
        if (progress)
            progress(QCoreApplication::translate("Imaging", "比较光斑模型 %1/%2 · %3")
                         .arg(i + 1)
                         .arg(data.size())
                         .arg(r.roi.key),
                     int(100 * i / data.size()));
        try {
            models[r.roi.key] = fitPsf(r.response, r.roi.pixels, foil, settings, stop).json(pitch);
        } catch (const std::exception &e) {
            cancel(stop);
            rejected[r.roi.key] = QString::fromUtf8(e.what());
        }
    }
    cancel(stop);
    return {{"schema", ConfigDoc::schema(ConfigDoc::Type::PsfComparison)}, {"models", models}, {"rejected", rejected}};
}

QJsonObject Imaging::validateBoundaries(const QString &dir, const std::atomic_bool &stop, Progress progress) {
    const auto c = loadConfig(dir + "/config.resolved.json", nullptr, true);
    ImagingH5 input(dir + "/tomography_inputs.h5"), volume(dir + "/reconstruction.h5");
    QVector<QVector<double>> axes{volume.read("x_mm"), volume.read("y_mm"), volume.read("z_mm")};
    for (const auto &axis : axes)
        if (axis.size() < 2)
            fail("Invalid boundary-validation axes");
    const auto foil = input.read("x_mm");
    auto data = readFoilResponses(input, foil, stop);
    QFile summaryFile(dir + "/summary.json");
    if (!summaryFile.open(QIODevice::ReadOnly))
        fail("Cannot read reconstruction summary");
    const auto summary = QJsonDocument::fromJson(summaryFile.readAll()).object();
    const auto used = summary["roi_keys"].toArray();
    if (used.size() < 2)
        fail("Boundary validation requires at least two accepted crystals");
    std::unique_ptr<ImagingH5> diagnostics;
    if (QFileInfo::exists(dir + "/solver_diagnostics.h5"))
        diagnostics = std::make_unique<ImagingH5>(dir + "/solver_diagnostics.h5");
    const double scale =
        (axes[0][1] - axes[0][0]) / c["acquisition"].toObject()["foil_thickness_mm"].toDouble();
    QVector<ImageMatrix> ops;
    ops.reserve(data.size());
    QVector<FitObservation> obs;
    for (auto &r : data) {
        cancel(stop);
        if (!used.contains(r.roi.key))
            continue;
        const auto base = "rois/" + r.roi.key + "/";
        const auto pixels = r.roi.pixels.size(), sites = axes[1].size() * axes[2].size();
        auto read = [&](const ImagingH5 &f, const QString &name, QVector<quint64> shape) {
            QVector<quint64> dims;
            const auto v = f.read(base + name, &dims);
            if (dims != shape || v.isEmpty())
                fail("Invalid cached dimensions: " + base + name);
            ImageMatrix result = Eigen::Map<const ImageMatrix>(v.data(), dims[0], v.size() / dims[0]);
            if (!result.allFinite())
                fail("Nonfinite cached imaging measurements");
            return result;
        };
        const QVector<quint64> shape{quint64(pixels), quint64(axes[1].size()), quint64(axes[2].size())};
        r.measured = read(input, "D_band_pyz", shape);
        r.variance = read(input, "D_variance_pyz", shape);
        if (summary["sample_background_subtracted"].toBool()) {
            const bool region = !c["statistics"].toObject()["background_yz_mm"].toArray().isEmpty();
            const QVector<quint64> bs{quint64(pixels), quint64(region ? sites : 1)};
            r.background = read(input, "B_band", bs);
            r.backgroundVariance = read(input, "B_variance", bs);
            applyBackground(r);
            r.background.resize(0, 0);
            r.backgroundVariance.resize(0, 0);
        }
        if (diagnostics && diagnostics->contains(base + "response_px"))
            ops.append(scale * read(*diagnostics, "response_px", {quint64(pixels), quint64(axes[0].size())}));
        else {
            auto model = fitPsf(r.response, r.roi.pixels, foil, c["psf"].toObject(), stop);
            ops.append(scale * evaluatePsf(model, r.roi.pixels, axes[0]));
        }
        obs.append({r.roi.key, &ops.last(), &r.measured, &r.variance,
                    summary["variance_floors_by_roi"].toObject()[r.roi.key].toDouble()});
    }
    if (obs.size() != used.size())
        fail("Missing accepted crystal inputs for boundary validation");
    return compareCrystalGroups(obs, axes, c, summary["tv_lambda"].toDouble(), stop, progress);
}

QJsonObject Imaging::validateDepth(const QString &dir, const std::atomic_bool &stop, Progress progress) {
    cancel(stop);
    const auto c = loadConfig(dir + "/config.resolved.json", nullptr, true);
    ImagingH5 inputs(dir + "/tomography_inputs.h5");
    ImagingValidation grid;
    const auto foil = inputs.read("x_mm");
    if (foil.size() < 3)
        fail("Depth validation requires at least three foil positions");
    grid.calibration.axes = {foil};
    // Each held measurement is a single Y,Z scan position, with no transverse neighbours.
    grid.sample.axes = {{0.}, {0.}};
    const auto y = inputs.read("y_mm"), z = inputs.read("z_mm");
    if (y.size() < 2 || z.size() < 2)
        fail("Invalid sample spacing");
    auto originals = readFoilResponses(inputs, foil, stop);
    if (c["statistics"].toObject()["variance_weighted"].toBool())
        for (auto &r : originals) {
            QVector<quint64> shape;
            const auto v=inputs.read("rois/"+r.roi.key+"/R_matched_variance_px",&shape);
            if (shape != QVector<quint64>{quint64(r.response.rows()),quint64(foil.size())})
                fail("Invalid foil variance dimensions");
            r.referenceVariance=Eigen::Map<const ImageMatrix>(v.data(),r.response.rows(),foil.size());
        }
    const auto tvSettings = c["tv"].toObject();
    QVector<QHash<double, ImagingSpotFit>> spotCaches(originals.size());
    QJsonArray folds;
    for (int held = 0; held < foil.size(); ++held) {
        cancel(stop);
        if (progress)
            progress(QCoreApplication::translate("Imaging", "薄箔留出验证 %1/%2 · X = %3 mm")
                         .arg(held + 1)
                         .arg(foil.size())
                         .arg(foil[held]),
                     int(100 * held / foil.size()));
        QJsonObject row{{"foil_x_mm", foil[held]}};
        try {
            QVector<double> training = foil;
            training.removeAt(held);
            QVector<RoiData> selected;
            for (const auto &r : originals) {
                RoiData fold;
                fold.roi = r.roi;
                fold.measured = r.response.col(held);
                if(r.referenceVariance.size()) fold.variance = r.referenceVariance.col(held);
                fold.response.resize(r.response.rows(), training.size());
                fold.response.leftCols(held) = r.response.leftCols(held);
                const auto tail = training.size() - held;
                fold.response.rightCols(tail) = r.response.rightCols(tail);
                selected.append(std::move(fold));
            }
            ImagingResult model;
            auto fit = solveSpatial(
                c, grid, selected, model, stop, [](const QString &, int) {}, training, &spotCaches);
            const auto &x = model.axes[0];
            row["dx_mm"] = fit.dx;
            const auto nearest = std::clamp(qRound((foil[held] - x.first()) / fit.dx), 0, int(x.size() - 1));
            const auto energy = fit.h.diagonal();
            if (energy.maxCoeff() > 0)
                row["relative_sensitivity"] = std::sqrt(std::max(0., energy[nearest]) / energy.maxCoeff());
            row["roi_count"] = fit.accepted.size();
            row["gain_converged"] = fit.gainConverged;
            row["nnls_converged"] = fit.nnlsInfo.converged;
            row["nnls"] = depthPeak(x, fit.rho, foil[held]);
            if (tvSettings["enabled"].toBool()) {
                const std::array<double, 3> spacing{fit.dx, y[1] - y[0], z[1] - z[0]};
                ImagingSolverInfo info;
                auto profile = tv(fit.normal(), fit.b, 1, 1, spacing, tvLambda(tvSettings, fit.b, spacing),
                                  tvSettings["max_iterations"].toInt(), tvSettings["tolerance"].toDouble(),
                                  fit.rho, stop, &info);
                row["tv"] = depthPeak(x, profile, foil[held]);
                row["tv_converged"] = info.converged;
            }
        } catch (const std::exception &e) {
            cancel(stop);
            row["error"] = QString::fromUtf8(e.what());
        }
        folds.append(row);
    }
    cancel(stop);
    return {{"schema", ConfigDoc::schema(ConfigDoc::Type::FoilLoo)},
            {"foil_thickness_mm", c["acquisition"].toObject()["foil_thickness_mm"]},
            {"folds", folds}};
}

ImagingValidation BondImaging::validate(const QJsonObject &config, const std::atomic_bool &stop) {
    auto result = Imaging::validate(BondDirect::configuration(config, QDir::currentPath()), stop, false);
    if (!result.calibration.preparedFoil.isEmpty()) {
        const ImagingH5 preset(result.calibration.file);
        const auto exposure = config.value("acquisition").toObject().value("calibration_exposure_s").toDouble(.5);
        const auto cells = result.calibration.axes[0].size() * result.calibration.axes[1].size();
        // A complete preset with exactly one frame per cell has known dwell even
        // when the compact file discarded its original occupancy dataset.
        const auto repeat = preset.contains("occupancy_xe") ? preset.read("occupancy_xe")
                          : result.calibration.preparedFoil["actual_frames"].toInteger() == cells
                                ? QVector<double>(cells, 1.) : QVector<double>{};
        if (repeat.size() != cells)
            fail(QCoreApplication::translate("BondVolume", "薄膜预设缺少有效采集时间，请导入原始薄膜扫描。"));
        result.calibration.dwell.resize(cells);
        for (qsizetype i = 0; i < cells; ++i) {
            if (i % 128 == 0)
                cancel(stop);
            if (!(repeat[i] >= 1. && std::isfinite(repeat[i]) && std::floor(repeat[i]) == repeat[i]))
                fail(QCoreApplication::translate("BondVolume", "薄膜预设缺少有效采集时间，请导入原始薄膜扫描。"));
            result.calibration.dwell[i] = repeat[i] * exposure;
        }
    }
    return result;
}

std::shared_ptr<const BondInputs> BondImaging::prepareInputs(const QJsonObject &supplied,
                                                            const std::atomic_bool &stop) {
    auto out = std::make_shared<BondInputs>();
    out->config = BondDirect::configuration(supplied, QDir::currentPath());
    out->sourceRevision = BondDirect::sourceRevision(out->config);
    out->validation = validate(out->config, stop);
    if (BondDirect::sourceRevision(out->config) != out->sourceRevision)
        fail(QCoreApplication::translate("BondVolume", "输入文件已变化，请重新校验数据和晶体标定。"));
    return out;
}

namespace {
FoilModels referenceGeometry(const QJsonObject &config, const ImagingValidation &validation,
                             const std::atomic_bool &stop, const Imaging::Progress &progress, QJsonObject &cache) {
    auto foil = prepareFoil(config, validation, {}, stop, progress,
                            Imaging::energyWeights(validation.calibration.axes[1]), true);
    cache = foil.cache;
    return cache["status"] == "uncached"
               ? fitFoilModels(config, foil.selected, validation.calibration.axes[0], stop, progress)
               : std::move(foil.models);
}

QJsonObject compareGeometry(const QVector<CrystalGeometry> &crystals, const FoilModels &fits,
                            const QMap<QString, double> &referenceCosines, const QString &source,
                            const QString &path, double magnification, double direction,
                            double pitch, const std::atomic_bool &stop) {
    QJsonObject rows;
    qsizetype compared = 0;
    bool mismatch = false;
    for (const auto &crystal : crystals) {
        cancel(stop);
        QJsonObject row{{"key", crystal.key}, {"status", "unavailable"}};
        const auto fit = fits.models.constFind(crystal.key);
        if (fit != fits.models.cend()) {
            // In reference mode, independently resolve the analytic form for comparison.
            CrystalGeometry probe;
            probe.rowSlope = crystal.rowSlope;
            probe.columnSlope = crystal.columnSlope;
            if (source == "reference") {
                const double cosine = referenceCosines.value(crystal.key, NAN);
                BondDirect::resolveAnalyticSlopes(probe, BondDirect::analyticSpeed(cosine, magnification, pitch),
                                                 direction);
            }
            const double speed = std::hypot(probe.rowSlope, probe.columnSlope);
            const double referenceSpeed = std::hypot(fit->rowSlope, fit->columnSlope);
            if (speed > 0. && std::isfinite(speed) && referenceSpeed > 0. && std::isfinite(referenceSpeed)) {
                const double ratio = speed / referenceSpeed;
                const auto sign = [](double slope, double norm) {
                    return std::abs(slope) <= 1e-12 * norm ? 0 : (slope > 0. ? 1 : -1);
                };
                const bool agrees = sign(probe.rowSlope, speed) == sign(fit->rowSlope, referenceSpeed) &&
                                    sign(probe.columnSlope, speed) == sign(fit->columnSlope, referenceSpeed);
                const bool ok = ratio >= .8 && ratio <= 1.2 && agrees;
                mismatch |= !ok;
                ++compared;
                row[source == "table" ? "speed_table_px_per_mm" : "speed_analytic_px_per_mm"] = speed;
                row["speed_reference_px_per_mm"] = referenceSpeed;
                row["ratio"] = ratio;
                row["sign_consistent"] = agrees;
                row["status"] = ok ? "ok" : "mismatch";
            }
        }
        rows[crystal.key] = row;
    }
    return {{"reference_file", path}, {"status", mismatch ? "mismatch" : compared ? "ok" : "unavailable"},
            {"compared_crystals", qint64(compared)}, {"crystals", rows}};
}
}

std::shared_ptr<const DirectSpatial> BondImaging::prepareGeometry(
    const BondInputs &inputs, const QJsonObject &settings, const std::atomic_bool &stop, Imaging::Progress progress) {
    QJsonObject timings;
    Bench::Phase geometryPhase(&timings, "prepare_geometry");
    auto model = std::make_shared<DirectSpatial>();
    model->inputs = inputs;
    model->config = BondDirect::configuration(settings, QDir::currentPath());
    Compute::Run run(model->config["runtime"].toObject(), stop);
    const auto current = BondDirect::sourceRevision(model->config);
    auto scan = current, previous = inputs.sourceRevision;
    scan.remove("geometry_table");
    previous.remove("geometry_table");
    scan.remove("elastic_scan_nxs");
    previous.remove("elastic_scan_nxs");
    const auto direct = model->config["direct"].toObject();
    const auto source = direct["geometry_source"].toString();
    const bool reference = source == "reference";
    if (!reference) {
        scan.remove("calibration_nxs");
        previous.remove("calibration_nxs");
    }
    if (reference != (inputs.config["direct"].toObject()["geometry_source"] == "reference") ||
        scan != previous || model->config["acquisition"] != inputs.config["acquisition"] ||
        model->config["scan_loops"] != inputs.config["scan_loops"] || model->config["roi"] != inputs.config["roi"])
        fail(QCoreApplication::translate("BondVolume", "扫描或 ROI 已变化，请先重新校验数据。"));
    model->inputs.sourceRevision = current;

    auto optics = BondDirect::opticsTable(direct["geometry_table"].toString(), stop);
    const auto analytic = direct["analytic"].toObject();
    const auto pitch = model->config["acquisition"].toObject()["detector_pixel_pitch_mm"].toDouble();
    const auto &validation = model->inputs.validation;
    auto moduleAngles = AnalyzerGeometry::readAngles(validation.sample.file);
    const auto overrides = direct["module_angles_deg"].toObject();
    for (auto it = overrides.constBegin(); it != overrides.constEnd(); ++it)
        moduleAngles[it.key()] = it.value().toDouble();
    QJsonObject usedAngles;
    for (auto it = moduleAngles.constBegin(); it != moduleAngles.constEnd(); ++it)
        usedAngles[it.key()] = it.value();
    QVector<double> incidentWaveNumbers;
    for (const double energy : validation.sample.axes[2]) {
        if (incidentWaveNumbers.size() % 128 == 0)
            cancel(stop);
        incidentWaveNumbers.append(AnalyzerGeometry::waveNumber(energy));
    }
    model->diagnostics = {{"input_validation", validation.report}, {"geometry_source", source},
                          {"I0_ref", BondDirect::monitorReference(validation.sample.monitor, stop)},
                          {"x_coordinate", reference ? "absolute" : "relative"},
                          {"anchor", reference ? QJsonValue("reference_intercept") : analytic["anchor"]},
                          {"module_angles_degrees", usedAngles},
                          {"module_pitch_degrees", direct["module_pitch_degrees"]},
                          {"q_definition", "mean momentum transfer over the sample incident energy axis"}};
    if (!reference)
        model->diagnostics["x_origin_mm"] = analytic["x_origin_mm"];
    const auto referenceFile = model->config["input"].toObject()["calibration_nxs"].toString();
    const bool fitMagnification = analytic["fit_magnification"].toBool();
    const bool compareReference = direct["validate_against_reference"].toBool() && !referenceFile.isEmpty();
    double magnification = analytic["magnification"].toDouble();
    const double direction = analytic["trajectory_angle_deg"].toDouble();
    FoilModels fits;
    QString referenceError;
    if (reference) {
        QJsonObject cache;
        fits = referenceGeometry(model->config, validation, stop, progress, cache);
        model->diagnostics["geometry_rejected"] = fits.rejected;
        model->diagnostics["foil_calibration_cache"] = cache;
    } else if (fitMagnification || compareReference) {
        try {
            auto referenceConfig = model->config;
            auto refDirect = direct;
            auto refAnalytic = analytic;
            refAnalytic["fit_magnification"] = false;
            refDirect["analytic"] = refAnalytic;
            refDirect["geometry_source"] = "reference";
            referenceConfig["direct"] = refDirect;
            const auto checkedReference = validate(referenceConfig, stop);
            QJsonObject cache;
            fits = referenceGeometry(referenceConfig, checkedReference, stop, progress, cache);
            model->diagnostics["comparison_foil_cache"] = cache;
        } catch (const std::exception &error) {
            cancel(stop);
            if (fitMagnification)
                throw;
            referenceError = QString::fromUtf8(error.what());
        }
    }
    const auto elasticFile = direct["elastic_scan_nxs"].toString();
    if (!elasticFile.isEmpty()) {
        const auto acquisition = model->config["acquisition"].toObject();
        QVector<QVector<QPoint>> masks;
        QStringList keys;
        for (const auto &roi : validation.rois)
            if (!roi.excluded && (!reference || fits.models.contains(roi.key))) {
                keys.append(roi.key);
                masks.append(roi.pixels);
            }
        if (!masks.isEmpty()) {
            SpectrumSettings elasticSettings;
            elasticSettings.elasticFile = elasticFile;
            elasticSettings.elasticI0 = "/entry/data/" + acquisition["monitor"].toString();
            elasticSettings.normalizeElastic = ImagingH5(elasticFile).contains(elasticSettings.elasticI0);
            const auto elasticFits = Spectroscopy::fitElasticRois(elasticSettings,
                "/entry/data/" + acquisition["detector"].toString(), validation.sample.imageSize, masks, stop, progress,
                &model->elasticScan);
            QJsonObject peaks;
            for (qsizetype i = 0; i < keys.size(); ++i) {
                const auto &fit = elasticFits[i];
                model->elasticFits.insert(keys[i], fit);
                if (fit.accepted)
                    optics[keys[i]].energy = fit.centerKev;
                peaks[keys[i]] = QJsonObject{{"accepted", fit.accepted}, {"center_kev", fit.centerKev},
                    {"fwhm_ev", fit.fwhmEv}, {"r_squared", fit.rSquared}, {"reason", fit.reason}};
            }
            model->diagnostics["elastic_calibration"] = QJsonObject{{"file", elasticFile},
                {"monitor_normalized", elasticSettings.normalizeElastic}, {"crystals", peaks}};
        }
    }
    QMap<QString, BondDirect::Optics> resolvedOptics;
    QJsonObject energyZeroSource;
    for (const auto &roi : validation.rois) {
        cancel(stop);
        if (roi.excluded || (reference && !fits.models.contains(roi.key)))
            continue;
        const auto resolved = BondDirect::crystalOptics(optics, direct, roi, moduleAngles, incidentWaveNumbers, stop);
        resolvedOptics.insert(roi.key, resolved);
        energyZeroSource[roi.key] = model->elasticFits.value(roi.key).accepted ? "elastic"
                                   : std::isfinite(optics.value(roi.key).energy) ? "table"
                                   : std::isfinite(resolved.energy) ? "fallback" : "missing";
    }
    model->diagnostics["energy_zero_source"] = energyZeroSource;
    if (fitMagnification) {
        QVector<double> estimates;
        QJsonObject perCrystal;
        for (const auto &roi : validation.rois) {
            cancel(stop);
            const auto fit = fits.models.constFind(roi.key);
            if (roi.excluded || fit == fits.models.cend())
                continue;
            const auto values = resolvedOptics.value(roi.key);
            const double sine = BondDirect::analyticSpeed(values.cosTwoTheta, 1., 1.);
            if (!(sine > 0. && std::isfinite(sine)))
                continue;
            const double estimate = std::hypot(fit->rowSlope, fit->columnSlope) * pitch / sine;
            if (estimate > 0. && std::isfinite(estimate)) {
                estimates.append(estimate);
                perCrystal[roi.key] = estimate;
            }
        }
        if (estimates.isEmpty())
            fail(QCoreApplication::translate("BondVolume", "参考扫描与解析参数没有可用于标定 M 的共同晶体。"));
        magnification = percentile(estimates, 50.);
        for (auto &estimate : estimates)
            estimate = std::abs(estimate - magnification);
        model->diagnostics["magnification_fit"] = QJsonObject{{"reference_file", referenceFile},
            {"median", magnification}, {"mad", percentile(estimates, 50.)}, {"by_crystal", perCrystal}};
    }
    QByteArray cacheKey;
    if (source == "analytic") {
        model->diagnostics["magnification"] = magnification;
        model->diagnostics["trajectory_angle_deg"] = direction;
        cacheKey = BondDirect::analyticGeometryKey(*model, magnification, usedAngles);
        model->diagnostics["analytic_geometry_key"] = QString::fromLatin1(cacheKey.toHex());
    }
    QMap<QString, double> referenceCosines;
    QVector<CrystalGeometry> crystals;
    for (const auto &roi : validation.rois) {
        cancel(stop);
        if (roi.excluded || (reference && !fits.models.contains(roi.key)))
            continue;
        const auto values = resolvedOptics.value(roi.key);
        CrystalGeometry crystal;
        crystal.key = roi.key;
        crystal.label = roi.label;
        crystal.qInvAngstrom = values.q;
        crystal.analyzerKev = values.energy;
        crystal.angleDeg = values.angle;
        crystal.pixels = roi.pixels;
        if (source != "table" && (std::isfinite(values.row) || std::isfinite(values.column)))
            fail(QCoreApplication::translate("BondVolume", "晶体 %1 的显式斜率只能用于参数表模式。").arg(roi.key));
        if (reference) {
            if (compareReference && std::abs(values.cosTwoTheta) < 1.)
                referenceCosines.insert(roi.key, values.cosTwoTheta);
            const auto &fit = fits.models[roi.key];
            crystal.rowSlope = fit.rowSlope;
            crystal.columnSlope = fit.columnSlope;
            crystal.rowIntercept = fit.rowIntercept;
            crystal.columnIntercept = fit.columnIntercept;
            crystal.mmPerPixel = fit.sampleMmPerPixel;
            crystal.fwhmMm = fit.fwhmMm;
            crystal.trajectoryRms = fit.trajectoryRms;
            if (!(crystal.mmPerPixel > 0. && std::isfinite(crystal.mmPerPixel) &&
                  crystal.fwhmMm > 0. && std::isfinite(crystal.fwhmMm) &&
                  crystal.trajectoryRms >= 0. && std::isfinite(crystal.trajectoryRms)))
                fail(QCoreApplication::translate("BondVolume", "晶体 %1 的薄膜轨迹无效。").arg(roi.key));
        } else {
            if (source == "analytic") {
                const double speed = BondDirect::analyticSpeed(values.cosTwoTheta, magnification, pitch);
                BondDirect::resolveAnalyticSlopes(crystal, speed, direction, cacheKey);
            } else {
                crystal.rowSlope = values.row;
                crystal.columnSlope = values.column;
            }
            // Use the same signed-slope norm as table mode so an exported slope pair preserves automatic bin spacing.
            const double speed = std::hypot(crystal.rowSlope, crystal.columnSlope);
            if (!(speed > 0. && std::isfinite(speed) && std::isfinite(1. / speed)))
                fail(QCoreApplication::translate("BondVolume", "晶体 %1 的位移斜率无效。请检查散射角或参数表斜率。").arg(roi.key));
            crystal.mmPerPixel = 1. / speed;
            crystal.fwhmMm = values.fwhm / speed;
            if (std::isfinite(values.fwhm) && !(crystal.fwhmMm > 0. && std::isfinite(crystal.fwhmMm)))
                fail(QCoreApplication::translate("BondVolume", "晶体 %1 的空间 FWHM 超出有效范围。").arg(roi.key));
            crystal.trajectoryRms = NAN;
        }
        crystals.append(std::move(crystal));
    }
    if (!reference)
        BondDirect::setAnchors(crystals, *model, stop, progress, timings);
    BondDirect::setGrid(*model, crystals, stop);
    if (compareReference && (!reference || !referenceCosines.isEmpty())) {
        auto comparison = compareGeometry(crystals, fits, referenceCosines, source, referenceFile,
                                          magnification, direction, pitch, stop);
        if (!referenceError.isEmpty())
            comparison["message"] = referenceError;
        model->diagnostics["geometry_reference_comparison"] = comparison;
    }
    geometryPhase.finish();
    model->diagnostics["timings"] = timings;
    BondDirect::checkSources(*model);
    if (progress)
        progress(QCoreApplication::translate("BondVolume", "晶体几何标定完成"), 100);
    return model;
}

ImagingResult Imaging::run(const QJsonObject &supplied, const std::atomic_bool &stop, Progress progress) {
    if (supplied["input"].toObject()["calibration_nxs"].toString().trimmed().isEmpty())
        fail(QCoreApplication::translate("ImagingConfig", "三维成像需要薄膜标定扫描。请选择薄膜 NeXus 文件。"));
    auto c = config(supplied, QDir::currentPath());
    Compute::Run run(c["runtime"].toObject(), stop);
    if (progress)
        progress(QCoreApplication::translate("Imaging", "校验扫描计划、坐标、I0 与 ROI"), 0);
    auto validation = validate(c, stop);
    auto destination = c["runtime"].toObject()["output_dir"].toString();
    if (destination.isEmpty()) {
        const QFileInfo sample(c["input"].toObject()["sample_nxs"].toString());
        const auto allocated = SavePaths::uniqueDirectory(SavePaths::Workflow::Imaging, SavePaths::Kind::Result,
                                                          sample.completeBaseName(), "imaging");
        destination = allocated.isEmpty() ? SavePaths::newResultDirectory(sample.absolutePath(), "imaging")
                                          : QDir(SavePaths::outputRoot()).filePath(allocated);
    }
    ImagingResult result;
    RunDirectory::commit(destination, "imaging", [&](const QString &directory) {
        const auto log = [&](const QString &message, int percent) {
            cancel(stop);
            QFile file(directory + "/run.log");
            if (!file.open(QIODevice::WriteOnly | QIODevice::Append))
                fail("Cannot append imaging run log");
            const auto line = QDateTime::currentDateTime().toString("HH:mm:ss ") + message + "\n";
            if (file.write(line.toUtf8()) != line.toUtf8().size())
                fail("Cannot write imaging run log");
            if (progress)
                progress(message, percent);
        };
        QJsonObject timings;
        const auto threadWarning = run.warning();
        if (!threadWarning.isEmpty()) {
            timings["thread_limit"] = QJsonObject{{"warning", threadWarning}};
            log(threadWarning, 0);
        }
        ConfigDoc::save(directory + "/config.resolved.json", ConfigDoc::Type::ImagingResolved, savedConfiguration(c));
        saveJson(directory + "/input_validation.json", validation.report);
        const auto &band = validation.energyBand;
        if (!band.notice.isEmpty())
            log(band.notice, 1);
        QJsonObject sources;
        auto input = c["input"].toObject();
        const auto blankPath=c["statistics"].toObject()["blank_nxs"].toString();
        if(!blankPath.isEmpty()) input["blank_nxs"]=blankPath;
        const auto absorptionSettings = c["absorption"].toObject();
        if (absorptionSettings["enabled"].toBool() && absorptionSettings["model"] == "table")
            input["mu_table"] = absorptionSettings["mu_table"];
        if (!validation.verification.file.isEmpty())
            input["spatial_verification_nxs"] = validation.verification.file;
        for (auto it = input.begin(); it != input.end(); ++it) {
            QFileInfo f(it->toString());
            sources[it.key()] = QJsonObject{{"path", f.absoluteFilePath()},
                                            {"size_bytes", double(f.size())},
                                            {"mtime_ms", double(f.lastModified().toMSecsSinceEpoch())}};
        }
        QFile roi(input["roi_table"].toString());
        if (!roi.open(QIODevice::ReadOnly))
            fail("Cannot hash ROI source");
        auto roiSource = sources["roi_table"].toObject();
        roiSource["sha256"] =
            QString(QCryptographicHash::hash(roi.readAll(), QCryptographicHash::Sha256).toHex());
        sources["roi_table"] = roiSource;
        saveJson(
            directory + "/provenance.json",
            {{"versions",
              QJsonObject{
                  {"xri", "0.2.2-native"}, {"qt", qVersion()}, {"eigen", "3.4.0"}, {"hdf5", H5_VERSION}}},
             {"inputs", sources},
             {"started_utc", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}});
        log(QCoreApplication::translate("Imaging", "1/6 准备薄膜空间标定"), 3);
        const bool native = band.mode == "full" && !c["spatial_calibration"].toObject()["match_sample_band"].toBool();
        const auto &foilEnergy = validation.calibration.axes[1];
        const double span = band.energies.last() - band.energies.first();
        const double scale = band.mode == "full" || span > 0. ? span / (foilEnergy.last() - foilEnergy.first()) : 1.;
        Bench::Phase calibrationPhase(&timings, "calibration");
        auto prepared = prepareFoil(c, validation, directory, stop, log, band.calibrationWeights, native, scale);
        calibrationPhase.finish();
        auto &selected = prepared.selected;
        if (!validation.verification.file.isEmpty())
            log(QCoreApplication::translate("Imaging", "正在用独立薄膜比较目标能区的空间响应…"), 24);
        auto verification = verifySpatialResponse(c, validation, selected, stop);
        saveJson(directory + "/spatial_response_verification.json", verification);
        if (verification["status"] == "independent_scan_required")
            log(QCoreApplication::translate("Imaging", "目标能区的空间响应待独立薄膜验证。"), 24);
        else
            log(QCoreApplication::translate("Imaging", "空间响应对照已保存。可比较的 ROI 数为 %1。")
                    .arg(verification["comparable_roi_count"].toInt()), 24);
        log("2/6 Integrating sample images on the sample energy grid", 25);
        Bench::Phase samplePhase(&timings, "sample");
        sample(c, validation, selected, directory, destination, stop, progress);
        samplePhase.finish();
        log(QCoreApplication::translate("Imaging", "3/6 准备晶体光斑模型和质心轨迹"), 46);
        result.directory = directory;
        const auto *preparedModels = prepared.cache["status"] == "uncached" ? nullptr : &prepared.models;
        auto solution = solveSpatial(c, validation, selected, result, stop, log, {}, nullptr, preparedModels, &timings);
        const auto &[accepted, keys, response, operators, gains, history, h, b, rho, nnlsInfo, gainConverged,
                     gainIteration, dx, weightedH, varianceFloors, absorption] = solution;
        if (!absorption.tRel.isEmpty() && absorption.json()["warning"].toBool())
            log(QCoreApplication::translate("Imaging", "吸收修正：相对吸收因子超过告警阈值。"), 73);
        verification["reconstruction_roi_keys"] = json(keys);
        saveJson(directory + "/spatial_response_verification.json", verification);
        int nx = int(result.axes[0].size()), ny = int(result.axes[1].size()), nz = int(result.axes[2].size());
        const auto &x = result.axes[0];
        const auto &originalX = validation.calibration.axes[0];
        const auto acq = c["acquisition"].toObject(), rec = c["reconstruction"].toObject();
        const double pitch = acq["detector_pixel_pitch_mm"].toDouble();
        result.nnls = rho;
        result.primary = rho;
        QString method = "joint NNLS";
        std::array<double, 3> spacing{dx, (result.axes[1].last() - result.axes[1].first()) / (ny - 1),
                                      (result.axes[2].last() - result.axes[2].first()) / (nz - 1)};
        auto tvSettings = c["tv"].toObject();
        ImagingSolverInfo tvInfo;
        double beta = 0;
        if (tvSettings["enabled"].toBool()) {
            const Bench::Phase phase(&timings, "tv", qint64(b.size()) * sizeof(double));
            log("5/6 Fixed-gain nonnegative TV", 75);
            beta = tvLambda(tvSettings, b, spacing);
            log(QString("TV lambda = %1").arg(beta, 0, 'g', 12), 75);
            result.tv = tv(solution.normal(), b, ny, nz, spacing, beta, tvSettings["max_iterations"].toInt(),
                           tvSettings["tolerance"].toDouble(), rho, stop, &tvInfo, log);
            if (tvInfo.converged) {
                result.primary = result.tv;
                method = "joint NNLS gains + fixed-gain TV";
            } else
                log("TV did not converge: primary output uses NNLS; TV iterate saved separately", 95);
        } else
            log("5/6 TV disabled", 95);
        Eigen::SelfAdjointEigenSolver<ImageMatrix> eigen(h);
        if (eigen.info() != Eigen::Success)
            fail("Gram eigensolver failed");
        for (int i = 0; i < nx; ++i) {
            result.sensitivity.append(std::sqrt(std::max(0., h(i, i))));
            result.eigenvalues.append(eigen.eigenvalues()[i]);
        }
        int rank = 0;
        for (double e : result.eigenvalues)
            if (e > std::max(0., result.eigenvalues.last()) * 1e-14)
                ++rank;
        double normData = 0, nnlsError = 0, tvError = 0, weightedSse = 0.;
        const bool hasBackground = accepted.first().background.size() != 0;
        if (!varianceFloors.isEmpty())
            method.prepend("variance-weighted ");
        QJsonObject floors;
        QJsonObject residuals, gainMap;
        QStringList atBounds;
        auto bounds = rec["gain_bounds"].toArray();
        for (int i = 0; i < accepted.size(); ++i) {
            const auto &data = accepted[i].measured;
            double norm = data.squaredNorm();
            normData += norm;
            ImageMatrix prediction = gains[i] * operators[i] * rho;
            nnlsError += (prediction - data).squaredNorm();
            if (result.tv.size()) {
                ImageMatrix pred = gains[i] * operators[i] * result.tv;
                tvError += (pred - data).squaredNorm();
            }
            ImageMatrix pred = gains[i] * operators[i] * result.primary;
            if (!varianceFloors.isEmpty()) {
                floors[keys[i]]=varianceFloors[i];
                weightedSse+=((pred-data).array().square()/(accepted[i].variance.array()+varianceFloors[i])).sum();
            }
            residuals[keys[i]] = norm > 0 ? QJsonValue((pred - data).norm() / std::sqrt(norm)) : QJsonValue();
            gainMap[keys[i]] = gains[i];
            for (auto limit : bounds)
                if (std::abs(gains[i] - limit.toDouble()) <= 1e-8 + 1e-5 * std::abs(limit.toDouble())) {
                    atBounds.append(keys[i]);
                    break;
                }
        }
        QJsonArray shape{nx, ny, nz}, ranges;
        for (const auto &axis : result.axes)
            ranges.append(QJsonArray{axis.first(), axis.last()});
        result.summary = {
            {"status", "provisional"},
            {"solver", method},
            {"shape_xyz", shape},
            {"spacing_xyz_mm", QJsonArray{spacing[0], spacing[1], spacing[2]}},
            {"ranges_xyz_mm", ranges},
            {"x_grid_policy", "full calibrated span; centered uniform centers; no sensitivity cropping"},
            {"x_step_source", c["grid"].toObject()["x_step_mm"].isNull()
                                  ? "median calibrated sample mm per detector pixel"
                                  : "explicit sample-space step"},
            {"detector_pixel_pitch_mm", pitch},
            {"foil_thickness_mm", acq["foil_thickness_mm"]},
            {"calibration_x_positions", originalX.size()},
            {"energy_range_kev", QJsonArray{band.energies.first(), band.energies.last()}},
            {"energy_points", band.energies.size()},
            {"energy_integration", validation.report["energy_integration"]},
            {"spatial_response_verification_status", verification["status"]},
            {"foil_calibration_cache", prepared.cache},
            {"input_roi_count", selected.size()},
            {"accepted_roi_count", accepted.size()},
            {"roi_keys", json(keys)},
            {"rejected_psf_models", result.rejected},
            {"gains_by_roi", gainMap},
            {"gain_anchor", rec["fit_gains"].toBool() ? rec["anchor_roi"] : QJsonValue()},
            {"gain_fit_enabled", rec["fit_gains"]},
            {"gain_fit_converged", gainConverged},
            {"gain_fit_iterations", gainIteration},
            {"gain_relative_change", history.isEmpty() ? 0 : history.last()},
            {"nnls_converged", nnlsInfo.converged},
            {"nnls_final_iterations", nnlsInfo.iterations},
            {"nnls_projected_kkt_relative", nnlsInfo.kkt},
            {"gains_at_bounds", json(atBounds)},
            {"tv_enabled", tvSettings["enabled"]},
            {"tv_lambda", result.tv.size() ? QJsonValue(beta) : QJsonValue()},
            {"tv_converged", result.tv.size() ? QJsonValue(tvInfo.converged) : QJsonValue()},
            {"tv_iterations", tvInfo.iterations},
            {"tv_primal_relative_change", result.tv.size() ? QJsonValue(tvInfo.primal) : QJsonValue()},
            {"tv_dual_relative_change", result.tv.size() ? QJsonValue(tvInfo.dual) : QJsonValue()},
            {"nnls_relative_l2_residual",
             normData > 0 ? QJsonValue(std::sqrt(nnlsError / normData)) : QJsonValue()},
            {"tv_relative_l2_residual",
             result.tv.size() && normData > 0 ? QJsonValue(std::sqrt(tvError / normData)) : QJsonValue()},
            {"numerical_response_rank", rank},
            {"x_cells", nx},
            {"gram_eigenvalue_relative_cutoff", 1e-14},
            {"roi_relative_l2_residual", residuals},
            {"sample_background_subtracted", hasBackground},
            {"statistics", c["statistics"]},
            {"variance_floors_by_roi", floors},
            {"relative_residual_reference", "background-corrected integrated sample signal"},
            {"weighted_residual_sum_squares",
             varianceFloors.isEmpty() ? QJsonValue() : QJsonValue(weightedSse)},
            {"fitted_reference_offset_in_forward_model", false},
            {"postprocessing_crop", false},
            {"postprocessing_smooth", false},
            {"symmetry_constraint", false},
            {"limitations",
             QJsonArray{
                 "Grid spacing is not measured spatial resolution; foil positions are "
                 "observations, not X cell count.",
                 "Affine centroid trajectory; see per-crystal PSF selection. "
                 "Finite foil thickness is not deconvolved.",
                 "Full X includes weak or unobservable depths; inspect sensitivity and "
                 "Gram eigenvalues; zeros do not prove empty material.",
                 "TV does not add measurements or improve measured resolution.",
                 "Relative scattering contrast on the Kapton spatial response scale; no absorption or composition correction.",
                 "Marginal counting variances include independent background counting variance when used. "
                 "Shared-background covariance and monitor, gain and model uncertainty are excluded."}}};
        if (!absorption.tRel.isEmpty()) {
            result.summary["absorption"] = absorption.json();
            auto limitations = result.summary["limitations"].toArray();
            limitations[limitations.size() - 2] =
                "Relative scattering contrast with a fixed slab transmission prior on the Kapton response scale.";
            result.summary["limitations"] = limitations;
        }
        if (!gainConverged)
            log("Gain/NNLS fit not converged: outputs remain provisional", 96);
        log("6/6 Saving volumes, XYZ axes, sensitivity, responses and residuals", 96);
        QJsonObject metadata{{"detector_pixel_pitch_mm", pitch},
                             {"calibration_energy_mode", validation.report["energy_integration"].toObject()["calibration_mode"]},
                             {"spatial_response_verification_status", verification["status"]},
                             {"sample_background_subtracted",hasBackground},
                             {"variance_weighted",!varianceFloors.isEmpty()},
                             {"sample_x_spacing_mm", dx},
                             {"foil_thickness_mm", acq["foil_thickness_mm"]},
                             {"crystal_gains", json(gains)},
                             {"crystal_keys", keys.join(',')},
                             {"provisional", true},
                             {"gain_fit_converged", gainConverged},
                             {"nnls_converged", nnlsInfo.converged},
                             {"tv_requested", tvSettings["enabled"]},
                             {"no_geometric_postprocessing", true}};
        if (result.tv.size()) {
            metadata["tv_converged"] = tvInfo.converged;
            metadata["tv_lambda"] = beta;
        }
        Bench::Phase exportPhase(&timings, "export_volume", qint64(result.primary.size()) * sizeof(double));
        exportVolume(directory + "/reconstruction.h5", result.primary, result.axes, destination, method,
                     metadata, result.sensitivity, result.eigenvalues);
        exportVolume(directory + "/reconstruction_nnls.h5", rho, result.axes, destination,
                     varianceFloors.isEmpty() ? "joint NNLS" : "variance-weighted joint NNLS",
                     metadata, result.sensitivity, result.eigenvalues);
        if (result.tv.size())
            exportVolume(directory + "/reconstruction_tv.h5", result.tv, result.axes, destination,
                         varianceFloors.isEmpty() ? "fixed-gain TV" : "variance-weighted fixed-gain TV",
                         metadata, result.sensitivity, result.eigenvalues);
        {
            ImagingH5 diagnosticsFile(directory + "/solver_diagnostics.h5", true, ConfigDoc::Type::ImagingDiagnostics);
            writeVector(diagnosticsFile, "gain_relative_change_history", history);
            writeVector(diagnosticsFile, "x_mm", x);
            writeVector(diagnosticsFile, "sensitivity_x", result.sensitivity);
            writeVector(diagnosticsFile, "gram_eigenvalues", result.eigenvalues);
            diagnosticsFile.writeStrings("roi_keys", keys);
            writeVector(diagnosticsFile, "gains", gains);
            if (!absorption.tRel.isEmpty()) {
                writeVector(diagnosticsFile, "absorption/x_mm", absorption.x);
                for (qsizetype i = 0; i < keys.size(); ++i) {
                    cancel(stop);
                    writeVector(diagnosticsFile, "absorption/t_rel/" + keys[i], absorption.tRel[i]);
                }
            }
            if (c["output"].toObject()["save_diagnostics"].toBool())
                for (int i = 0; i < accepted.size(); ++i) {
                    cancel(stop);
                    auto base = "rois/" + keys[i];
                    ImageMatrix op = gains[i] * operators[i];
                    writeMatrix(diagnosticsFile, base + "/response_px", response[i]);
                    writeMatrix(diagnosticsFile, base + "/operator_px", op);
                    auto volume = [&](const QString &name, const ImageMatrix &m) {
                        diagnosticsFile.write(base + "/" + name,
                                              {quint64(m.rows()), quint64(ny), quint64(nz)}, m.data());
                    };
                    auto observed=[&](ImageMatrix value) {
                        if(hasBackground) {
                            const auto &bg=accepted[i].background;
                            if(bg.cols()==1) value.colwise()+=bg.col(0); else value+=bg;
                        }
                        return value;
                    };
                    volume("measured_pyz", observed(accepted[i].measured));
                    ImageMatrix pred = op * rho;
                    volume("predicted_nnls_pyz", observed(pred));
                    volume("residual_nnls_pyz", pred - accepted[i].measured);
                    if (result.tv.size()) {
                        pred.noalias() = op * result.tv;
                        volume("predicted_tv_pyz", observed(pred));
                        volume("residual_tv_pyz", pred - accepted[i].measured);
                    }
                    QVector<quint64> pixels;
                    for (auto point : accepted[i].roi.pixels) {
                        pixels.append(point.y());
                        pixels.append(point.x());
                    }
                    diagnosticsFile.writeUInt(
                        base + "/pixels_rc", {quint64(accepted[i].roi.pixels.size()), 2}, pixels.constData());
                }
        }
        if (c["output"].toObject()["plots"].toBool() &&
            !diagnosticImage(result).save(directory + "/diagnostics.png"))
            fail("Cannot save imaging diagnostics PNG");
        if (c["output"].toObject()["save_avizo"].toBool()) {
            log(QCoreApplication::translate("Imaging", "正在保存 Avizo 体数据 reconstruction.am"), 99);
            exportAvizo(directory + "/reconstruction.am", result, stop);
        }
        exportPhase.finish();
        result.summary["timings"] = timings;
        result.summary["threads"] = run.threads();
        saveJson(directory + "/summary.json", result.summary);
        log("Completed: " + destination + "/reconstruction.h5", 100);
    }, &stop);
    result.directory = destination;
    return result;
}
