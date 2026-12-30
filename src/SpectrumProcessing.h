#pragma once
#include "Spectroscopy.h"
#include "SpectrumSmoothing.h"
#include <QJsonObject>

struct SpectrumGeometry {
    double qMean = NAN, analyzerKev = NAN, angleDeg = NAN;
};
struct ProcessedSpectrum {
    QVector<double> energyEv;
    QMap<QString, QVector<double>> crystals;
    QString intensityUnit;
    QStringList sources;
    QMap<QString, SpectrumGeometry> geometry;
    QMap<QString, QVector<int>> pointSources;
    QMap<QString, QVector<double>> wideCrystals;
    QJsonObject processing;
    // Raw wide scans retain the actual incident samples shifted by each crystal's elastic center.
    QMap<QString, QVector<double>> crystalEnergyEv;
    const QVector<double> &energyForCrystal(const QString &label) const {
        const auto axis = crystalEnergyEv.constFind(label);
        return axis == crystalEnergyEv.cend() ? energyEv : axis.value();
    }
};
// Independent of the crop and sampling of the exported near-edge spectrum.
struct ValenceReference {
    QVector<double> pz, measured, symmetric, odd, corrected;
    QStringList labels;
    QJsonObject parameters;
};
struct SpectrumHdfLayout {
    QString energy = "/entry/spectrum/energy_transfer_ev";
    QString labels = "/entry/spectrum/crystal_labels";
    QString intensity = "/entry/spectrum/intensity";
    QString externalIntensityUnit = "a.u.";
    bool energyInKev = false, energyFirst = false;
    // For near-edge text, select a family before applying the crystal limit.
    QString textSuffix;
    bool companionGeometry = true;
};
struct WideScanCalibration {
    SpectrumSettings settings;
    ElasticCalibration calibration;
    QStringList labels;
    QMap<QString, double> angles;
};
struct SpectrumSamples {
    QVector<double> energyEv, intensity;
};
struct BackgroundSettings {
    bool pearson = false;
    QVector<QPair<double, double>> windows;
    bool zeroBaseline = false;
};
inline constexpr int maxBackgroundPolynomialOrder = 6;
struct CrystalBackground {
    QVector<double> background, corrected;
    BackgroundSettings settings;
    double rSquared = NAN, centerEv = NAN, fwhmEv = NAN, exponent = NAN;
    double peakHeight = NAN;
    QString method;
    QJsonObject parameters;
};

// Optional acquisition-level data for a step-5 export. These implicitly shared
// arrays stay separate from later background fits and processed grid changes.
struct SpectrumAirExport {
    QMap<QString, int> rows;
    QVector<QVector<double>> summed;
    QVector<SpectrumScan> scans;
};

namespace SpectrumProcessing {
ProcessedSpectrum fromResult(const SpectrumResult &, const CrystalRois &, bool normalized, qsizetype summedScans = 0);
ProcessedSpectrum load(const QString &, const SpectrumHdfLayout &);
ProcessedSpectrum loadWideReference(const QString &, const SpectrumHdfLayout &, const WideScanCalibration *,
                                    const std::atomic_bool &);
// Divide by the measured dimensionless response on each crystal's own energy-loss axis.
ProcessedSpectrum applyTransmission(const ProcessedSpectrum &source, const QString &path);
SpectrumSamples selectSamples(const ProcessedSpectrum &, const QStringList &crystals, double lo, double hi);
ProcessedSpectrum spliceCompton(const ProcessedSpectrum &wide, const ProcessedSpectrum &near,
                                bool averageNear, const std::atomic_bool &);
QMap<QString, SpectrumGeometry> loadGeometry(const QString &, const ProcessedSpectrum &);
ProcessedSpectrum replaceEdges(const ProcessedSpectrum &, const QVector<ProcessedSpectrum> &,
                               const std::atomic_bool &);
ProcessedSpectrum stitch(const QStringList &, const SpectrumHdfLayout &, const std::atomic_bool &);
CrystalBackground fit(const QVector<double> &energy, const QVector<double> &intensity,
                      const BackgroundSettings &, const std::atomic_bool &);
CrystalBackground fitPolynomial(const QVector<double> &energy, const QVector<double> &intensity,
                                const BackgroundSettings &, int order, const std::atomic_bool &);
void save(const QString &path, const ProcessedSpectrum &,
          const QMap<QString, CrystalBackground> &backgrounds = {},
          const QMap<QString, QMap<QString, QVector<double>>> &components = {},
          const SpectrumAirExport &air = {}, const ValenceReference *profile = nullptr);
void saveText(const QString &path, const ProcessedSpectrum &, const QMap<QString, CrystalBackground> &backgrounds,
              const QMap<QString, QMap<QString, QVector<double>>> &components);
} // namespace SpectrumProcessing
