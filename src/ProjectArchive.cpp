#include "ProjectArchive.h"
#include "ImagingIO.h"
#include "Save.h"
#include "SpectroscopySession.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtEndian>
#include <algorithm>
#include <cmath>

namespace {
QString tr(const char *text) {
    return QCoreApplication::translate("SpectroscopySession", text);
}

// The project manifest holds the normal, editable JSON settings. Numerical
// results use one versioned, lossless, compressed block per measurement.
// Bound all lengths before allocating and keep a digest over the stored block.
constexpr int archiveVersion = 2;
constexpr qsizetype maxBytes = 768 * 1024 * 1024;
void require(bool valid) {
    if (!valid)
        ImageUtil::fail(tr("分析结果快照不完整、已损坏或版本不受支持。"));
}

class Archive {
    QDataStream stream;
    const bool reading;
    QJsonArray *files;
    QHash<QString, int> fileIds;

    // Keep disk references outside the numerical block. The normal project
    // path mapper can then move a scan without inflating and recompressing
    // every measurement. Version 1 stored the original strings verbatim.
    QString mapFile(const QString &value) {
        static const auto prefix = QStringLiteral("xri-file:");
        if (!files || value.isEmpty())
            return value;
        if (reading) {
            if (!value.startsWith(prefix))
                return value;
            const auto token = value.mid(prefix.size());
            if (token.startsWith(prefix))
                return token;
            bool valid = false;
            const int index = token.toInt(&valid);
            require(valid && index >= 0 && index < files->size() && files->at(index).isString());
            const auto path = files->at(index).toString();
            require(!path.isEmpty());
            return path;
        }
        if (value.startsWith(prefix))
            return prefix + value;
        // On Windows QDir also accepts drive-relative strings like "C:K".
        // Such strings are shell names in the spectroscopy settings.
        const auto path = QDir::fromNativeSeparators(value);
        const bool rooted = path.startsWith('/') ||
                            (path.size() >= 3 && path[0].isLetter() && path[1] == ':' && path[2] == '/');
        if (!rooted || path.startsWith("/entry/") || !QDir::isAbsolutePath(path))
            return value;
        if (!fileIds.contains(value)) {
            require(files->size() < 1000000);
            fileIds.insert(value, int(files->size()));
            files->append(value);
        }
        return prefix + QString::number(fileIds.value(value));
    }
    QString mapSources(const QString &text) {
        if (!text.contains(" | "))
            return mapFile(text);
        auto parts = text.split(" | ");
        for (auto &part : parts)
            part = mapFile(part);
        return parts.join(" | ");
    }
    QJsonValue metadata(const QJsonValue &item) {
        if (!files)
            return item;
        if (item.isArray()) {
            auto array = item.toArray();
            for (qsizetype i = 0; i < array.size(); ++i)
                array[i] = metadata(array.at(i));
            return array;
        }
        if (item.isObject()) {
            auto object = item.toObject();
            for (auto it = object.begin(); it != object.end(); ++it)
                it.value() = metadata(it.value());
            return object;
        }
        return item.isString() ? QJsonValue(mapSources(item.toString())) : item;
    }

    int size(qsizetype n, int limit = 1000000) {
        require(n <= limit);
        int count = int(n);
        io(count);
        require(count >= 0 && count <= limit && (!reading || count <= stream.device()->bytesAvailable()));
        return count;
    }

    template <class T> void io(T &value) {
        if (reading)
            stream >> value;
        else
            stream << value;
        require(stream.status() == QDataStream::Ok);
    }

    void io(QByteArray &bytes) {
        const int length = size(bytes.size(), int(maxBytes));
        if (reading) {
            bytes.resize(length);
            require(stream.readRawData(bytes.data(), length) == length);
        } else {
            require(stream.writeRawData(bytes.constData(), length) == length);
        }
    }
    void io(QString &value) {
        QByteArray bytes = reading ? QByteArray{} : value.toUtf8();
        io(bytes);
        if (reading)
            value = QString::fromUtf8(bytes);
    }
    void file(QString &value) {
        if (reading) {
            io(value);
            value = mapFile(value);
        } else {
            auto ref = mapFile(value);
            io(ref);
        }
    }
    void io(QJsonObject &value) {
        QByteArray bytes =
            reading ? QByteArray{} : QJsonDocument(metadata(value).toObject()).toJson(QJsonDocument::Compact);
        io(bytes);
        if (reading) {
            auto doc = QJsonDocument::fromJson(bytes);
            require(doc.isObject());
            value = metadata(doc.object()).toObject();
        }
    }
    void io(QVector<double> &values) {
        const auto count = size(values.size(), int(maxBytes / sizeof(double)));
        const auto bytes = int(count * sizeof(double));
        if (reading) {
            require(bytes <= stream.device()->bytesAvailable());
            values.resize(count);
        }
#if Q_BYTE_ORDER == Q_LITTLE_ENDIAN
        if (reading)
            require(stream.readRawData(reinterpret_cast<char *>(values.data()), bytes) == bytes);
        else
            require(stream.writeRawData(reinterpret_cast<const char *>(values.constData()), bytes) == bytes);
#else
        for (auto &number : values)
            io(number);
#endif
    }
    template <class T> void io(QList<T> &items) {
        const int count = size(items.size(), 16000000);
        if (reading) {
            items.clear();
            for (int i = 0; i < count; ++i) {
                T item{};
                io(item);
                items.append(std::move(item));
            }
        } else {
            for (const auto &item : std::as_const(items)) {
                // Copies are implicitly shared. Do not detach image buffers during saving.
                auto copy = item;
                io(copy);
            }
        }
    }
    template <class K, class V> void io(QMap<K, V> &items) {
        const int count = size(items.size(), 50000);
        if (reading) {
            items.clear();
            for (int i = 0; i < count; ++i) {
                K key{};
                V value{};
                fields(key, value);
                require(!items.contains(key));
                items.insert(key, std::move(value));
            }
        } else {
            for (auto it = items.cbegin(); it != items.cend(); ++it) {
                auto key = it.key();
                auto value = it.value();
                fields(key, value);
            }
        }
    }
    template <class... Ts> void fields(Ts &...values) {
        (io(values), ...);
    }

    void io(SurfaceTriangle &triangle) {
        for (auto &point : triangle) {
            io(point);
            require(std::isfinite(point.x()) && std::isfinite(point.y()) && std::isfinite(point.z()));
        }
    }
    void io(DataSlice &v) {
        fields(v.path, v.text, v.error, v.values, v.dims, v.starts, v.strides, v.width, v.height, v.xAxis,
               v.yAxis, v.finiteCount, v.minimum, v.maximum, v.mean, v.sum, v.sampled);
        require(v.width > 0 && v.height > 0 && qint64(v.width) * v.height == v.values.size());
    }
    void io(AirPatch &v) {
        fields(v.pixels, v.weight);
    }
    void io(AirEstimate &v) {
        fields(v.background, v.patches, v.components, v.residual, v.skipped);
    }
    void io(SpectrumScan &v) {
        auto &a = v.airSettings;
        file(v.file);
        fields(v.energyPath, v.i0Path, v.energyKev, v.i0Before, v.i0After, v.glitches, v.raw, v.filtered,
               v.images, a.mode, a.gap, a.width, a.rank, a.scale);
        file(a.blankFile);
        // Extend the existing optional JSON, keeping the v1/v2 binary layout intact.
        auto checks = v.blankChecks;
        if (!reading && !v.warnings.isEmpty())
            checks["acquisition_warnings"] = v.warnings;
        fields(checks, v.airFiltered, v.airNormalized, v.air);
        if (reading) {
            v.warnings = checks.take("acquisition_warnings").toObject();
            v.blankChecks = std::move(checks);
        }
    }
    void io(ElasticFit &v) {
        fields(v.converged, v.accepted, v.centerKev, v.fwhmEv, v.amplitude, v.background, v.rSquared,
               v.reason, v.fitted);
    }
    void io(ElasticCalibration &v) {
        fields(v.sizes, v.pixels, v.filteredPixels, v.images, v.maskImages, v.scan, v.fits, v.overlapPixels);
        if (v.sizes.isEmpty())
            return;
        require(v.sizes.size() == 2);
        for (auto *rois : {&v.original, &v.adjusted}) {
            auto plan = reading ? QByteArray{} : rois->serialize({}, v.sizes);
            io(plan);
            QString error;
            if (reading && !rois->restore(plan, v.sizes, &error))
                ImageUtil::fail(error);
        }
    }
    void io(MomentumStats &v) {
        fields(v.mean, v.dMean, v.range, v.dRange);
    }
    void io(SpectrumResult &v) {
        fields(v.energyTransferEv, v.total, v.crystals, v.modules, v.momentum, v.analyzerEnergyKev,
               v.scatteringAngleDeg, v.included, v.angles, v.reasons, v.airBackground, v.airTotal,
               v.airProcessing);
    }
    void io(SpectrumGeometry &v) {
        fields(v.qMean, v.analyzerKev, v.angleDeg);
    }
    void io(ProcessedSpectrum &v) {
        fields(v.energyEv, v.crystals, v.intensityUnit);
        if (reading) {
            io(v.sources);
            for (auto &source : v.sources)
                source = mapSources(source);
        } else {
            auto sources = v.sources;
            for (auto &source : sources)
                source = mapSources(source);
            io(sources);
        }
        fields(v.geometry, v.pointSources, v.wideCrystals, v.processing, v.crystalEnergyEv);
    }
    void io(CrystalBackground &v) {
        fields(v.background, v.corrected, v.settings.pearson, v.settings.windows, v.settings.zeroBaseline,
               v.rSquared, v.centerEv, v.fwhmEv, v.exponent, v.peakHeight, v.method, v.parameters);
    }
    void io(StagedSpectrumFit &v) {
        fields(v.terms, v.total);
    }
    void io(ValenceSettings &v) {
        auto &hf = v.hf;
        fields(hf.highQMin, hf.coreScale, hf.valenceCutoffEv);
        file(hf.hfTable);
        fields(hf.composition, hf.normalization, hf.coreTail, hf.cleanReference, hf.highResidual,
               hf.lowLinear, v.references, v.protectedWindows, v.sigmaAu, v.riseAu, v.decayAu);
    }

    void io(ImagingRoi &v) {
        fields(v.id, v.label, v.sourceLabel, v.key, v.detector, v.rect, v.excluded, v.pixels,
               v.sourceInvalid);
    }
    void io(ImagingGrid &v) {
        file(v.file);
        fields(v.loopOrder, v.axes, v.coordinates, v.indices, v.occupancy, v.monitor, v.dose, v.dwell,
               v.imageSize, v.plan, v.preparedFoil);
    }
    void io(ImagingValidation &v) {
        auto &band = v.energyBand;
        fields(v.calibration, v.sample, v.verification, band.energies, band.sampleWeights,
               band.calibrationWeights, band.blankFrameWeights, band.verificationEnergies,
               band.verificationWeights, band.notice, band.mode, v.rois, v.report);
    }
    void io(CrystalGeometry &v) {
        fields(v.key, v.label, v.qInvAngstrom, v.analyzerKev, v.angleDeg, v.rowSlope, v.rowIntercept,
               v.columnSlope, v.columnIntercept, v.mmPerPixel, v.fwhmMm, v.trajectoryRms, v.pixels);
    }
    void io(BondInputs &v) {
        fields(v.config, v.validation, v.sourceRevision);
    }
    void io(DirectSpatial &v) {
        fields(v.inputs, v.config, v.diagnostics, v.crystals, v.elasticScan, v.elasticFits, v.x, v.rateBytes,
               v.firstXBin);
    }
    void io(BondSpectralReference &v) {
        fields(v.correction, v.reference, v.valence, v.matchWindow);
    }
    void io(BondSpectralSettings &v) {
        fields(v.background, v.normalization, v.compton);
    }
    void io(BondReferenceSlice &v) {
        fields(v.total, v.residual, v.coefficient, v.energyEv, v.matrixReference, v.targetReference,
               v.positiveMean, v.negativeMean, v.positiveCount, v.negativeCount, v.z, v.threshold);
    }
    template <class T> void io(std::optional<T> &value) {
        bool present = value.has_value();
        io(present);
        if (!present) {
            value.reset();
            return;
        }
        if (reading)
            value.emplace();
        io(*value);
    }

  public:
    Archive(QByteArray &bytes, bool read, QJsonArray *paths)
        : stream(&bytes, read ? QIODevice::ReadOnly : QIODevice::WriteOnly), reading(read), files(paths) {
        stream.setVersion(QDataStream::Qt_6_0);
        stream.setByteOrder(QDataStream::LittleEndian);
        stream.setFloatingPointPrecision(QDataStream::DoublePrecision);
    }

    void transfer(ProjectArchive &s) {
        fields(s.imaging, s.inputs, s.spatial, s.processed, s.crystals, s.mean, s.reference);
        stream.setFloatingPointPrecision(QDataStream::SinglePrecision);
        fields(s.surfaces[0], s.surfaces[1]);
        require(stream.status() == QDataStream::Ok && (!reading || stream.atEnd()));
    }

    void transfer(SpectroscopySession &s) {
        bool reference = s.reference.has_value();
        fields(s.calibrated, s.subtracted, s.calibration, s.scans, s.result, s.wide, s.stitched,
               s.analysisInput, s.referenceWide, reference);
        if (reference) {
            if (reading)
                s.reference.emplace();
            auto &r = *s.reference;
            fields(r.pz, r.measured, r.symmetric, r.odd, r.corrected, r.labels, r.parameters,
                   s.referenceSettings);
        }
        fields(s.previews, s.analysis.spectra, s.analysis.failures, s.analysis.parameters);
        require(stream.status() == QDataStream::Ok && (!reading || stream.atEnd()));
    }
};

QByteArray fingerprint(const QByteArray &data) {
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}

template <class T> QJsonObject pack(T &state) {
    QByteArray bytes;
    QJsonArray files;
    Archive(bytes, false, &files).transfer(state);
    require(bytes.size() <= maxBytes);
    const auto packed = qCompress(bytes, 1);
    require(packed.size() > 4);
    return {{"version", archiveVersion},
            {"archive_files", files},
            {"kind", std::is_same_v<T, SpectroscopySession> ? "spectrum" : "analysis"},
            {"sha256", QString::fromLatin1(fingerprint(packed))},
            {"data", QString::fromLatin1(packed.toBase64())}};
}

template <class T> T unpack(const QJsonObject &snapshot) {
    T result;
    if (!snapshot.contains("data")) {
        require(!snapshot.contains("sha256") && !snapshot.contains("version"));
        return result;
    }
    const auto version = snapshot["version"].toInt();
    require((version == 1 || version == archiveVersion) &&
            snapshot["kind"].toString() ==
                (std::is_same_v<T, SpectroscopySession> ? "spectrum" : "analysis"));
    const auto packed = QByteArray::fromBase64(snapshot["data"].toString().toLatin1(),
                                               QByteArray::AbortOnBase64DecodingErrors);
    require(packed.size() > 4 && packed.size() <= maxBytes &&
            fingerprint(packed) == snapshot["sha256"].toString().toLatin1());
    const auto length = qFromBigEndian<quint32>(packed.constData());
    require(length > 0 && length <= maxBytes);
    auto bytes = qUncompress(packed);
    require(bytes.size() == length);
    auto files = snapshot["archive_files"].toArray();
    require(version == 1 || (snapshot["archive_files"].isArray() && files.size() <= 1000000));
    Archive(bytes, true, version == 1 ? nullptr : &files).transfer(result);
    result.validate();
    return result;
}

} // namespace

QJsonObject SpectroscopySession::encode() {
    validate();
    return pack(*this);
}

SpectroscopySession SpectroscopySession::decode(const QJsonObject &snapshot) {
    return unpack<SpectroscopySession>(snapshot);
}

void ProjectArchive::validate() const {
    require(!imaging || (!spatial && !inputs && processed.isEmpty() && !mean));
    if (inputs || spatial) {
        const auto &grid = spatial ? spatial->inputs.validation.sample : inputs->validation.sample;
        require(grid.axes.size() >= 3 && !grid.axes.at(2).isEmpty() && !grid.monitor.isEmpty());
        for (const auto &axis : grid.axes)
            require(!axis.isEmpty());
        if (spatial) {
            require(!spatial->crystals.isEmpty() && !spatial->x.isEmpty());
            const auto &scan = spatial->elasticScan;
            if (!scan.energyKev.isEmpty()) {
                require(scan.energyKev.size() == scan.i0After.size());
                for (const auto &row : scan.raw)
                    require(row.isEmpty() || row.size() == scan.energyKev.size());
            }
        }
    }
    if (reference) {
        const auto count = reference->total.size();
        require(count > 0 && count == reference->coefficient.size() && count == reference->residual.size());
        const auto n = reference->energyEv.size();
        require(n > 0 && n == reference->matrixReference.size() && n == reference->targetReference.size());
        require(reference->positiveMean.isEmpty() || n == reference->positiveMean.size());
        require(reference->negativeMean.isEmpty() || n == reference->negativeMean.size());
    }
}

QJsonObject ProjectArchive::encode() {
    if (!imaging && !inputs && !spatial && processed.isEmpty() && !mean && !reference &&
        surfaces[0].isEmpty() && surfaces[1].isEmpty())
        return {};
    validate();
    return pack(*this);
}

ProjectArchive ProjectArchive::decode(const QJsonObject &record) {
    return unpack<ProjectArchive>(record);
}
