#pragma once
#include "Imaging.h"
#include "Isosurface.h"
#include <QImage>
#include <QStringList>
#include <limits>
#include <memory>
#include <optional>

struct BondVolume {
    QVector<QVector<double>> axes; // incident keV, X/Y/Z mm
    QVector<double> intensity;     // E, X, Y, Z
    QVector<double> sensitivity;
    QVector<bool> converged;
    QJsonObject diagnostics;
    QImage diagnosticImage;
    qsizetype voxelCount() const;
    qsizetype voxel(int x, int y, int z) const;
};

struct CrystalGeometry {
    QString key, label;
    double qInvAngstrom = std::numeric_limits<double>::quiet_NaN();
    double analyzerKev = std::numeric_limits<double>::quiet_NaN();
    double angleDeg = std::numeric_limits<double>::quiet_NaN();
    double rowSlope = 0., rowIntercept = 0., columnSlope = 0., columnIntercept = 0.;
    double mmPerPixel = 0., fwhmMm = 0., trajectoryRms = 0.;
    QVector<QPoint> pixels;
};

struct DirectVolume {
    QVector<QVector<double>> axes;      // E, X, Y, Z
    QVector<CrystalGeometry> crystals;
    QVector<QVector<float>> rate;       // Crystal, E, X, Y, Z
    QVector<double> dwell, dose;        // E, Y, Z
    QVector<bool> channelCovered;
    QJsonObject diagnostics;
    qsizetype voxelCount() const;
    qsizetype voxel(int x, int y, int z) const;
    BondVolume select(int crystal) const;
};

struct BondSpectralReference {
    QVector<double> correction, reference, valence;
    QPair<double, double> matchWindow;
};

struct BondSpectralSettings {
    QVector<QPair<double, double>> background;
    std::optional<QPair<double, double>> normalization;
    std::optional<BondSpectralReference> compton;
};

class BondSpectralProcessor {
  public:
    BondSpectralProcessor(const QVector<double> &energy, const QVector<bool> &covered, BondSpectralSettings);
    const QVector<bool> &coverage() const;
    const BondSpectralSettings &settings() const;
    bool apply(QVector<double> &spectrum) const;

  private:
    struct Prepared;
    std::shared_ptr<const Prepared> m_prepared;
};

class BondSpectralMean {
  public:
    BondSpectralMean(const DirectVolume &, const QString &module);
    const QVector<double> &energyEv() const { return m_energy; }
    const QVector<qsizetype> &crystals() const { return m_crystals; }
    qsizetype includedCrystals() const { return m_crystals.size(); }
    qsizetype totalCrystals() const { return m_total; }
    QVector<bool> coverage(const QVector<BondSpectralProcessor> &processors = {}) const;
    QVector<double> spectrum(const DirectVolume &, qsizetype voxel, const QVector<qsizetype> &indices = {},
                             const QVector<BondSpectralProcessor> &processors = {}) const;
    // Sample, subtract (second - first), or integrate the same energy-loss spectrum as the voxel view.
    QVector<double> field(const DirectVolume &, double firstEv, std::optional<double> secondEv, bool integrate,
                          const QVector<BondSpectralProcessor> &processors = {},
                          const std::optional<BondSpectralProcessor> &postprocess = {}) const;

  private:
    struct Sample {
        int first, last;
        double fraction;
    };
    qsizetype m_total = 0;
    QVector<double> m_energy;
    QVector<qsizetype> m_crystals;
    QVector<QVector<Sample>> m_samples;
};

struct BondInputs {
    QJsonObject config;
    ImagingValidation validation;
    QJsonObject sourceRevision;
};

struct DirectSpatial;
struct DirectProjections;

struct BondReferenceSpectrum {
    QVector<double> energyEv, intensity;
};

struct BondReferenceSlice {
    QVector<double> total, residual, coefficient; // Y rows, X columns
    QVector<double> energyEv, matrixReference, targetReference, positiveMean, negativeMean;
    qsizetype positiveCount = 0, negativeCount = 0;
    int z = 0;
    double threshold = 0.;
};

struct BondConcentration {
    QVector<double> fraction;
    qsizetype valid = 0;
    int offChannel = 0, onChannel = 0;
    double floor = 0., maxAbsolute = 0.;
};

struct BondCarbonContrast {
    QVector<double> dipPercent, piPercent;
    QStringList labels;
};

using BondTriangle = SurfaceTriangle;

namespace BondImaging {
ImagingValidation validate(const QJsonObject &, const std::atomic_bool &);
std::shared_ptr<const BondInputs> prepareInputs(const QJsonObject &, const std::atomic_bool &);
std::shared_ptr<const DirectSpatial> prepareGeometry(const BondInputs &, const QJsonObject &,
                                                    const std::atomic_bool &, Imaging::Progress = {});
std::shared_ptr<const DirectProjections> prepareCounts(std::shared_ptr<const DirectSpatial>,
                                                       const std::atomic_bool &, Imaging::Progress = {});
DirectVolume build(const DirectProjections &, const QJsonObject &, const std::atomic_bool &, Imaging::Progress = {});
DirectVolume run(const QJsonObject &, const std::atomic_bool &, Imaging::Progress = {});
void saveV2(const QString &, const DirectVolume &, const std::atomic_bool &);
DirectVolume loadV2(const QString &);
DirectVolume loadV2(const QString &, const std::atomic_bool &);
std::optional<DirectVolume> tryLoadV2(const QString &, const std::atomic_bool &);
BondVolume loadLegacyV1(const QString &);
BondReferenceSlice fitReferenceSlice(const BondVolume &, int z, double analyzerKev,
                                     const BondReferenceSpectrum &matrix, const BondReferenceSpectrum &target,
                                     std::optional<QPair<double, double>> window, double threshold,
                                     const std::atomic_bool &);
BondConcentration concentration(const BondVolume &, int offChannel, int onChannel, double floor,
                                 const std::atomic_bool &);
BondCarbonContrast carbonContrast(const DirectVolume &volume, const QVector<qsizetype> &candidates,
                                  double maxFwhmMm, double minRateHz, double sigmaMm, double supportPercent);
QVector<double> process(const BondVolume &, const QVector<double> &energy, const BondSpectralSettings &,
                        const std::atomic_bool &);
QVector<double> energySlice(const BondVolume &, const QVector<double> &values, const QVector<double> &energy,
                            double at, bool requireConvergence);
QVector<double> energyIntegral(const BondVolume &, const QVector<double> &values, QPair<double, double> boundsKev);
QVector<BondTriangle> surface(const BondVolume &, const QVector<double> &field, double level,
                              const std::atomic_bool &);
} // namespace BondImaging
