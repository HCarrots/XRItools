#pragma once
#include "AirBackground.h"
#include "AnalyzerGeometry.h"
#include "CrystalRoi.h"
#include "HdfFile.h"
#include "SpectralMask.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <cmath>
#include <functional>
#include <limits>

struct SpectralSelection {
    QVector<QPoint> pixels;
    QJsonObject provenance;
};

struct SpectrumSettings {
    QString elasticFile, elasticEnergy = "auto", xrsEnergy = "auto";
    QString elasticI0 = "/entry/data/D_SiC_Current1", xrsI0 = "/entry/data/D_SiC_Current1";
    bool normalizeElastic = true, normalizeXrs = true, repairGlitches = true;
    bool omitZeroElasticFirstFrame = true, omitZeroFirstFrame = true;
    double glitchDropFraction = 0.05;
    bool useFilter = true, autoRoi = false, removeOverlap = true;
    double filterFraction = 0.15;
    int roiSize = 20;
    QMap<int, SpectralSelection> spectralMasks;
    QVector<QPoint> shifts = QVector<QPoint>(75), expansions = QVector<QPoint>(75);
    int fitModel = 0; // 0: Lorentzian (HWHM), 1: Gaussian (sigma)
    double centerMin = 9.67, centerMax = 9.69, maxFwhmEv = 2, minRSquared = 0.8;
    int angleSource = 0; // elastic file, first XRS file, manual
    QMap<QString, double> angles;
    double crystalDiameter = 100, crystalDistance = 1070, modulePitchDegrees = AnalyzerGeometry::defaultPitchDegrees;
    QStringList modules{"VB", "HL", "VU", "HB", "VD"};
    double qMin = 0, qMax = 10, energyStepEv = 0.2;
    QSet<int> excludedCrystals;
    bool saveIndividualCrystals = false;
    AirSettings air;
};
struct ElasticFit {
    bool converged = false, accepted = false;
    double centerKev = NAN, fwhmEv = NAN, amplitude = NAN, background = NAN, rSquared = NAN;
    QString reason;
    QVector<double> fitted;
};
struct SpectrumScan {
    QString file, energyPath, i0Path;
    QVector<double> energyKev, i0Before, i0After;
    QVector<int> glitches;
    QVector<QVector<double>> raw, filtered;
    QVector<DataSlice> images;
    AirSettings airSettings;
    QJsonObject blankChecks, warnings;
    bool airFiltered = false, airNormalized = false;
    QVector<AirEstimate> air;
    const QVector<double> &uncorrected(int row, bool useFilter) const {
        return useFilter ? filtered.at(row) : raw.at(row);
    }
    // Test the measured integration, never the air-subtracted signal or the first sorted energy.
    bool startsWithZero(int row, bool useFilter) const {
        const auto &signalsByRow = useFilter ? filtered : raw;
        return row >= 0 && row < signalsByRow.size() && !signalsByRow.at(row).isEmpty() &&
               signalsByRow.at(row).first() == 0.;
    }
    QVector<double> intensity(int row, bool useFilter) const;
};
struct ElasticCalibration {
    CrystalRois original, adjusted;
    QVector<QSize> sizes;
    QVector<QVector<int>> pixels, filteredPixels;
    QVector<DataSlice> images, maskImages;
    SpectrumScan scan;
    QVector<ElasticFit> fits;
    int overlapPixels = 0;
};
struct MomentumStats {
    double mean = NAN, dMean = NAN, range = NAN, dRange = NAN;
};
struct SpectrumResult {
    QVector<double> energyTransferEv, total;
    QVector<QVector<double>> crystals;
    QMap<QString, QVector<double>> modules;
    QVector<MomentumStats> momentum;
    QVector<double> analyzerEnergyKev, scatteringAngleDeg;
    QVector<bool> included;
    QMap<QString, double> angles;
    QStringList reasons;
    QVector<QVector<double>> airBackground;
    QVector<double> airTotal;
    QJsonObject airProcessing;
};
class Spectroscopy {
  public:
    using Progress = std::function<void(const QString &, int)>;
    using PixelSpectraVisitor = std::function<void(qsizetype, PixelSpectra, const QString &)>;
    static PixelSpectra pixelSpectra(const QString &reference, const SpectrumSettings &, const CrystalRoi &,
                                     const QSize &detectorSize, const std::atomic_bool &);
    static void visitPixelSpectra(const QString &reference, const SpectrumSettings &, const QVector<CrystalRoi> &,
                                  const QSize &detectorSize, const std::atomic_bool &, const PixelSpectraVisitor &);
    static ElasticCalibration calibrate(const SpectrumSettings &, const CrystalRois &,
                                        const std::atomic_bool &, Progress = {});
    static ElasticCalibration prepareMasks(const SpectrumSettings &, const CrystalRois &,
                                          const std::atomic_bool &, Progress = {},
                                          const QVector<DataSlice> &projection = {});
    static ElasticCalibration fitElastic(const SpectrumSettings &, ElasticCalibration masks,
                                         const std::atomic_bool &, Progress = {});
    static QVector<SpectrumScan> extract(const SpectrumSettings &, const ElasticCalibration &,
                                         const QStringList &, const std::atomic_bool &, Progress = {});
    static SpectrumResult combine(const SpectrumSettings &, const ElasticCalibration &,
                                  const QVector<SpectrumScan> &, const std::atomic_bool &);
    static QJsonArray scanWarnings(const SpectrumScan &elastic, const QVector<SpectrumScan> &scans);
    static QJsonObject firstFrameFilter(const SpectrumSettings &, const ElasticCalibration &,
                                         const QVector<SpectrumScan> &);
    static ElasticFit fitPeak(const QVector<double> &energyKev, const QVector<double> &intensity,
                              const SpectrumSettings &);
    static QVector<ElasticFit> fitElasticRois(const SpectrumSettings &, const QString &detectorPath,
                                              const QSize &detectorSize, const QVector<QVector<QPoint>> &,
                                              const std::atomic_bool &, Progress = {}, SpectrumScan *preview = nullptr);
    static QPair<double, double> momentum(const QString &label, double angleDeg, double incidentKev,
                                          double finalKev, const SpectrumSettings &);
    static QMap<QString, double> readAngles(const QString &file);
    static double analyzerAngle(const QString &label, double moduleAngleDeg, double pitchDeg);
    static bool saveResult(const QString &directory, const SpectrumSettings &, const ElasticCalibration &,
                           const QVector<SpectrumScan> &, const SpectrumResult &, QString *error,
                           const QJsonObject &identity = {});
};
