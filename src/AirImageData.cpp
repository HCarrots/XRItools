#include "AirImageData.h"
#include "AirFrame.h"
#include "ImagingIO.h"
#include "Save.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace {
std::vector<double> motor(const QString &file, const QString &key, double scale,
                          const std::atomic_bool &cancel, bool required = true) {
    const auto data = HdfFile::read({file, "/entry/instrument/" + key, {}, 0, -1}, &cancel);
    if (cancel.load())
        throw std::runtime_error("Cancelled");
    if (!data.error.isEmpty() || data.sampled || data.dims.size() > 1 || data.values.isEmpty() ||
        data.finiteCount != quint64(data.values.size())) {
        if (!required)
            return {};
        throw std::runtime_error(("Missing or invalid motion-scan channel: " + key).toStdString());
    }
    std::vector<double> values(data.values.cbegin(), data.values.cend());
    for (auto &v : values)
        v *= scale;
    return values;
}

void loadMotionLibrary(AirImageData &result, const std::atomic_bool &cancel, std::atomic<int> *progress) {
    const auto &path = result.trainingPath;
    if (!QFileInfo::exists(path) || QFileInfo(path) == QFileInfo(result.file))
        throw std::invalid_argument("Select a separate, readable moving-sample scan for training");
    const auto modules =
        result.detector() == "MINIPIX" ? QStringList{"VD"} : QStringList{"HB", "HL", "VB", "VU"};
    for (const auto &module : modules) {
        const QString key = "BL_ID33_XRS_m_" + module + "_RBV";
        const auto a = motor(result.file, key, 1., cancel, false);
        const auto b = motor(path, key, 1., cancel, false);
        if (!a.empty() && !b.empty() && std::abs(a.front() - b.front()) > .05)
            throw std::invalid_argument(("Incompatible detector geometry: " + module).toStdString());
    }
    const auto e = motor(path, "M_DCM_B5Energy_setpoint", 1000., cancel);
    AirImage::MotionTraining trainer(result.raw.width, result.raw.height, e,
                                     motor(path, "M_Stage_X_setpoint", 1., cancel));
    HdfFile::visitFrames(path, result.raw.path, cancel, [&](int i, const double *data, int w, int h) {
        trainer.add(i, data, w, h);
        if (progress)
            progress->store(int(35 * (i + 1) / e.size()), std::memory_order_relaxed);
    });
    result.library = std::move(trainer).finish(&cancel);
}

struct UpperTail {
    std::uint64_t at = 0, below = 0;
    double peak = 0.;
    void observe(const double *counts, int n) {
        for (int i = 0; i < n; ++i) {
            const auto value = counts[i];
            peak = std::max(peak, value);
            at += value == 1022.;
            below += value == 1021.;
        }
    }
    // A pile-up is an empirical flag, not a detector calibration.
    double ceiling() const {
        return peak == 1022. && at >= 16 && at > 5 * below ? peak : 0.;
    }
};

void learn(AirImageData &result, double ceiling, const std::atomic_bool &cancel, std::atomic<int> *progress) {
    const auto &raw = result.raw;
    const bool useGrid = !result.trainingPath.isEmpty();
    auto energy = motor(result.file, "M_DCM_B5Energy", 1000., cancel, false);
    if (energy.empty())
        energy = motor(result.file, "M_DCM_B5Energy_setpoint", 1000., cancel, useGrid);
    if (energy.size() != raw.dims.first()) {
        if (useGrid)
            throw std::invalid_argument("Incident energy must be available for every target frame");
        energy.clear();
    }
    AirImage::LearnedReducer reducer(raw.values.constData(), raw.width, raw.height, raw.summedFrames,
                                     result.parameters, ceiling, &cancel);
    if (useGrid)
        loadMotionLibrary(result, cancel, progress);
    const int start = useGrid ? 40 : 5;
    const auto pass = HdfFile::sumFrames(
        result.file, raw.path, cancel, nullptr, result.range, false,
        [&](quint64 i, const double *data, int w, int h) {
            reducer.add(i, data, w, h, energy.empty() ? 0. : energy.at(i),
                        useGrid ? &*result.library : nullptr, &cancel);
            if (progress)
                progress->store(start + int((i + 1 - raw.starts[0]) * (99 - start) / raw.summedFrames),
                                std::memory_order_relaxed);
        });
    if (!pass.error.isEmpty())
        throw std::runtime_error(pass.error.toStdString());
    if (pass.values != raw.values || pass.summedFrames != raw.summedFrames)
        throw std::runtime_error("Detector data changed during learning. Reopen the completed scan.");
    auto learned = std::move(reducer).finish(raw.values.constData(), &cancel);
    result.field = std::move(learned.field);
    result.learning = std::move(learned.info);
    if (progress)
        progress->store(100, std::memory_order_relaxed);
}
} // namespace

QString AirImageData::detector() const {
    return raw.path.section('/', -1).mid(2);
}

QString AirImageData::methodId(AirImage::Method method) {
    switch (method) {
    case AirImage::Method::FrameDark:
        return "frame_dcp_guided_v1";
    case AirImage::Method::FrameRateDark:
        return "frame_dcp_rate_v1";
    case AirImage::Method::FrameLearned:
        return "frame_masked_ridge_v1";
    default:
        return "masked_local_plane_v1";
    }
}

int AirImageData::flatFrames() const {
    return int(std::count_if(field.frames.begin(), field.frames.end(), [&](const AirImage::FrameInfo &info) {
        return info.darkZeros == field.width * field.height;
    }));
}

std::shared_ptr<AirImageData> AirImageData::read(const QString &path, const QString &detector,
                                                 FrameRange range, AirImage::Parameters parameters,
                                                 const std::atomic_bool &cancel, std::atomic<int> *progress,
                                                 const QString &trainingPath) {
    auto result = std::make_shared<AirImageData>();
    result->file = path;
    result->range = range;
    result->parameters = parameters;
    std::optional<AirImage::FrameReducer> reducer;
    HdfFile::FrameVisitor visit;
    UpperTail tail;
    const bool ml = parameters.method == AirImage::Method::FrameLearned;
    if (ml) {
        result->trainingPath = trainingPath;
        if (detector == "MINIPIX")
            visit = [&](quint64, const double *data, int w, int h) { tail.observe(data, w * h); };
    } else if (parameters.method != AirImage::Method::SumPlane) {
        reducer.emplace(parameters.method);
        visit = [&](quint64 index, const double *data, int w, int h) {
            reducer->add(index, data, w, h, &cancel);
        };
    }
    result->raw = HdfFile::sumFrames(path, "/entry/data/D_" + detector, cancel, ml ? nullptr : progress,
                                     range, false, visit);
    const auto &raw = result->raw;
    if (!raw.error.isEmpty())
        throw std::runtime_error(raw.error.toStdString());
    if (ml)
        learn(*result, tail.ceiling(), cancel, progress);
    else if (reducer)
        result->field = std::move(*reducer).finish(raw.values.constData(), parameters.threshold, &cancel);
    else
        result->field =
            AirImage::estimate(raw.values.constData(), raw.width, raw.height, parameters, &cancel);
    return result;
}

QJsonObject AirImageData::metadata() const {
    QJsonObject info{
        {"method", methodId(parameters.method)},
        {"source", QFileInfo(file).fileName()},
        {"dataset", raw.path},
        {"first_frame", first()},
        {"last_frame", last()},
        {"frame_count", qint64(raw.summedFrames)},
        {"width", raw.width},
        {"height", raw.height},
        {"pixel_origin", "top left, zero-based x,y"},
        {"units", "summed detector counts"},
        {"threshold", parameters.threshold},
        {"preview_sigma_px", 1.6},
        {"invalid_pixels", field.invalidCount},
        {"candidate_count", int(field.spots.size())},
        {"noise_estimate", field.noise},
        {"interpretation", "Estimated smooth diffuse component. Not specific to air. No I0 normalization."}};
    if (parameters.method == AirImage::Method::SumPlane) {
        info["radius_px"] = parameters.radius;
        info["guard_px"] = parameters.guard;
        info["fit_excluded_pixels"] = field.excludedCount;
        info["expanded_windows"] = field.fallbackCount;
    } else if (learning) {
        info["order"] =
            "locate compact peaks on sum, learn masked regressions per frame, subtract, sum signed residuals";
        info["interpretation"] = "Estimated structured background, not air-specific. No blank or I0 "
                                 "correction. Censored counts are not recovered.";
        info["guard_px"] = parameters.guard;
        info["protected_radius_px"] = learning->radius;
        info["protected_peaks"] = learning->protectedPeaks;
        info["fit_excluded_pixels"] = field.excludedCount;
        info["suspected_ceiling_counts"] = learning->ceiling;
        info["suspected_clipped_readings"] = qint64(learning->clippedReadings);
        info["frame_stacks"] = !learning->netFrames.empty();
        info["frame_stack_budget_mib"] = 128;
        info["candidate_baseline"] = "10-15 px ring, markers only";
        info["diagnostics"] = "frames.csv";
        info["regression_features"] =
            "mean,best_min,max,min,most_symmetric,mean_min,horizontal,vertical,grid,strip_excess,positive_"
            "strip_excess,shared_strip_excess. Features 2-9 relative to mean";
        info["regression_order"] = "exterior,protected,localization";
        info["blind_radius_px"] = std::min(6, learning->radius);
        info["preview_input"] = "localization_input. Short-range contrast for detection only. Integrate "
                                "net_counts, never this image.";
        info["grid_matched_frames"] = learning->matchedFrames;
        info["interpolation_frames"] = learning->interpolationFrames;
        info["min_training_samples"] = AirImage::LearnedFrame::minSamples;
        if (library) {
            info["training_source"] = QFileInfo(trainingPath).fileName();
            info["training_positions"] = library->positions;
            info["training_blocks"] = library->blocks;
            info["training_energies"] = int(library->energyEv.size());
            info["grid_min_correlation"] = .65;
        }
    } else {
        using Dcp = AirImage::FrameReducer;
        info["order"] = "independent frame estimation, signed subtraction, then sum";
        info["dark_patch_px"] = 2 * Dcp::patchRadius + 1;
        info["airlight_top_fraction"] = .001;
        info["omega"] = Dcp::omega;
        info["guided_radius_px"] = Dcp::guideRadius;
        info["guided_epsilon"] = Dcp::epsilon;
        info["guidance"] = "raw counts divided by frame maximum";
        info["zero_dark_frames"] = flatFrames();
        info["candidate_baseline"] = "10-15 px ring, markers only";
        info["diagnostics"] = "frames.csv";
        if (parameters.method == AirImage::Method::FrameRateDark) {
            info["rate_window_px"] = 2 * Dcp::rateRadius + 1;
            info["bias_tile_px"] = Dcp::tileSide;
            info["bias_correction"] = "per-frame median of root-mean differences, XRI adaptation";
        } else {
            info["radiance_floor"] = Dcp::tFloor;
            info["radiance_sum"] = "He radiance reconstruction, not a photon count image";
        }
    }
    return info;
}

void AirImageData::save(const QString &directory, const QImage &figure) const {
    RunDirectory::commit(directory, "air_image", [&](const QString &stage) {
        const QDir out(stage);
        const auto info = metadata();
        {
            ImagingH5 h5(out.filePath("air_image.h5"), true);
            const QVector<quint64> dims{quint64(raw.height), quint64(raw.width)};
            h5.attributes("/", info);
            h5.write("/raw_sum", dims, raw.values.constData());
            h5.write("/estimated_background", dims, field.background.data());
            h5.write("/net_counts", dims, field.net.data());
            if (!field.radiance.empty())
                h5.write("/radiance_sum", dims, field.radiance.data());
            h5.write("/smoothed_preview", dims, field.preview.data());
            const auto writeMask = [&](const QString &path, const std::vector<unsigned char> &mask) {
                const QVector<quint64> values(mask.begin(), mask.end());
                h5.writeUInt(path, dims, values.constData());
            };
            writeMask("/invalid_pixels", field.invalid);
            if (field.frames.empty() || learning)
                writeMask("/excluded_from_fit", field.excluded);
            if (learning) {
                const QVector<quint64> hits(learning->clippedHits.begin(), learning->clippedHits.end());
                h5.writeUInt("/suspected_clipped_hits", dims, hits.constData());
                if (!learning->netFrames.empty()) {
                    const QVector<quint64> shape{raw.summedFrames, dims[0], dims[1]};
                    h5.write("/background_frames", shape, learning->backgroundFrames.data());
                    h5.write("/net_frames", shape, learning->netFrames.data());
                }
                std::vector<double> weights;
                h5.write("/localization_input", dims, learning->localization.data());
                for (const auto &fit : learning->fits) {
                    weights.insert(weights.end(), fit.nearWeights.begin(), fit.nearWeights.end());
                    weights.insert(weights.end(), fit.holeWeights.begin(), fit.holeWeights.end());
                    weights.insert(weights.end(), fit.locatorWeights.begin(), fit.locatorWeights.end());
                }
                h5.write("/regression_weights", {raw.summedFrames, 3, AirImage::AirWeights{}.size()},
                         weights.data());
            }
            if (library) {
                const auto groups = quint64(library->energyEv.size());
                h5.write("/training_energy_ev", {groups}, library->energyEv.data());
                const std::vector<double> data(library->templates.begin(), library->templates.end());
                h5.write("/stationary_templates", {groups, dims[0], dims[1]}, data.data(), true, true);
            }
        }
        if (learning) {
            QByteArray log(
                "frame,energy_eV,mode,input_counts,zero_pixels,suspected_clipped_pixels,training_pixels,"
                "grid_correlation,grid_gain,background_counts,net_counts\n");
            const auto number = [](double v) { return QByteArray::number(v, 'g', 17); };
            for (std::size_t k = 0; k < field.frames.size(); ++k) {
                const auto &f = field.frames[k];
                const auto &fit = learning->fits[k];
                const auto mode = f.input == 0.                                      ? "empty"
                                  : fit.samples < AirImage::LearnedFrame::minSamples ? "interpolation"
                                  : fit.gridGain > 0.                                ? "grid+spatial"
                                  : fit.inRange                                      ? "spatial_grid_rejected"
                                                                                     : "spatial";
                log += QByteArray::number(qulonglong(f.index)) + ',' +
                       (fit.energyEv > 0. ? number(fit.energyEv) : QByteArray{}) + ',' + mode + ',' +
                       number(f.input) + ',' + QByteArray::number(f.zeros) + ',' +
                       QByteArray::number(fit.clipped) + ',' + QByteArray::number(fit.samples) + ',' +
                       number(fit.gridCorrelation) + ',' + number(fit.gridGain) + ',' + number(f.estimated) +
                       ',' + number(f.residual) + '\n';
            }
            FileCommit::writeBytes(out.filePath("frames.csv"), log);
        } else if (!field.frames.empty()) {
            QByteArray log("frame,input_counts,zero_pixels,zero_dark_pixels,airlight,mean_transmission,"
                           "root_offset,background_counts,net_counts\n");
            const auto number = [](double v) { return QByteArray::number(v, 'g', 17); };
            for (const auto &f : field.frames) {
                log += QByteArray::number(qulonglong(f.index)) + ',' + number(f.input) + ',' +
                       QByteArray::number(f.zeros) + ',' + QByteArray::number(f.darkZeros) + ',' +
                       number(f.airlight) + ',' + number(f.meanTransmission) + ',' + number(f.rootOffset) +
                       ',' + number(f.estimated) + ',' + number(f.residual) + '\n';
            }
            FileCommit::writeBytes(out.filePath("frames.csv"), log);
        }
        QByteArray table("rank,x_px,y_px,smoothed_excess_counts,contrast_score\n");
        int i = 0;
        for (const auto &spot : field.spots)
            table += QByteArray::number(++i) + ',' + QByteArray::number(spot.x, 'g', 15) + ',' +
                     QByteArray::number(spot.y, 'g', 15) + ',' + QByteArray::number(spot.excess, 'g', 15) +
                     ',' + QByteArray::number(spot.score, 'g', 15) + '\n';
        FileCommit::writeBytes(out.filePath("candidates.csv"), table);
        FileCommit::writeBytes(out.filePath("parameters.json"), QJsonDocument(info).toJson());
        FileCommit::commitFile(out.filePath("comparison.png"), [&](const QString &tmp) {
            if (!figure.save(tmp, "PNG"))
                throw std::runtime_error("PNG export failed");
        });
    });
}
