#include "AirImageData.h"
#include "AirFrame.h"
#include "ImagingIO.h"
#include "Save.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <algorithm>
#include <optional>
#include <stdexcept>

QString AirImageData::detector() const {
    return raw.path.section('/', -1).mid(2);
}

QString AirImageData::methodId(AirImage::Method method) {
    switch (method) {
    case AirImage::Method::FrameDark:
        return "frame_dcp_guided_v1";
    case AirImage::Method::FrameRateDark:
        return "frame_dcp_rate_v1";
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
                                                 const std::atomic_bool &cancel, std::atomic<int> *progress) {
    auto result = std::make_shared<AirImageData>();
    result->file = path;
    result->range = range;
    result->parameters = parameters;
    std::optional<AirImage::FrameReducer> reducer;
    HdfFile::FrameVisitor visit;
    if (parameters.method != AirImage::Method::SumPlane) {
        reducer.emplace(parameters.method);
        visit = [&](quint64 index, const double *data, int w, int h) {
            reducer->add(index, data, w, h, &cancel);
        };
    }
    result->raw =
        HdfFile::sumFrames(path, "/entry/data/D_" + detector, cancel, progress, range, false, visit);
    const auto &raw = result->raw;
    if (!raw.error.isEmpty())
        throw std::runtime_error(raw.error.toStdString());
    if (reducer)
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
            if (field.frames.empty())
                writeMask("/excluded_from_fit", field.excluded);
        }
        if (!field.frames.empty()) {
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
