#pragma once

#include <QString>
#include <QVector>
#include <array>

namespace prediction {
enum class CrossSectionUnit { Cm2, Barn };
enum Factor { Flux, SolidAngle, Bandwidth, NumberDensity, Thickness, SampleFactor, Reflectivity, Efficiency, FactorCount };
using Factors = std::array<double, FactorCount>;

struct CrossSection {
    QVector<double> energyEv;
    QVector<double> values;
};

CrossSection readCrossSection(const QString &path);
QVector<double> predict(const CrossSection &, const Factors &, CrossSectionUnit);
void writeSpectrum(const QString &path, const QVector<double> &energyEv, const QVector<double> &intensity);
} // namespace prediction
