#pragma once
#include "BondVolume.h"
#include <QMap>
#include <cmath>

struct DirectSpatial {
    BondInputs inputs;
    QJsonObject config, diagnostics;
    QVector<CrystalGeometry> crystals;
    QVector<double> x;
    quint64 rateBytes = 0;
    double firstXBin = 0.;
};

struct DirectProjections {
    std::shared_ptr<const DirectSpatial> spatial;
    QVector<QVector<double>> counts;
    QVector<double> dwell, dose;
    QVector<bool> covered;
    QJsonObject diagnostics;
};

namespace BondDirect {
QJsonObject configuration(QJsonObject, const QString &directory);
QJsonObject sourceRevision(const QJsonObject &);
void checkSources(const DirectSpatial &);
struct Optics {
    double q = NAN, energy = NAN, angle = NAN, fwhm = NAN, row = NAN, column = NAN;
    double cosTwoTheta = NAN;
};
QMap<QString, Optics> opticsTable(const QString &path, const std::atomic_bool &);
Optics crystalOptics(const QMap<QString, Optics> &, const QJsonObject &direct, const ImagingRoi &,
                    const QMap<QString, double> &moduleAngles, const QVector<double> &incidentWaveNumbers,
                    const std::atomic_bool &);
double analyticSpeed(double cosTwoTheta, double magnification, double pitch);
void resolveAnalyticSlopes(CrystalGeometry &, double speed, double angleDeg, const QByteArray &cacheKey = {});
QByteArray analyticGeometryKey(const DirectSpatial &, double magnification, const QJsonObject &moduleAngles);
void setAnchors(QVector<CrystalGeometry> &, const DirectSpatial &, const std::atomic_bool &,
                const Imaging::Progress &, QJsonObject &timings);
void setGrid(DirectSpatial &, const QVector<CrystalGeometry> &, const std::atomic_bool & = std::atomic_bool{false});
QString units(bool monitorNormalized, double reference);
QJsonObject crystalJson(const CrystalGeometry &, const std::atomic_bool &);
}
