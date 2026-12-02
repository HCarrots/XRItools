#pragma once
#include <QMap>
#include <QStringList>

namespace AnalyzerGeometry {
inline constexpr double defaultPitchDegrees = 7.;
const QStringList &modules();
QString moduleForCrystal(const QString &label);
QMap<QString, double> readAngles(const QString &file);
double scatteringRadians(const QString &label, double moduleDegrees, double pitchDegrees);
double waveNumber(double energyKev);
double momentumTransfer(double scatteringRadians, double incidentWaveNumber, double finalWaveNumber);
}
