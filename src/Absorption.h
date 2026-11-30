#pragma once
#include "Imaging.h"
#include <QMap>

struct AbsorptionModel {
    QJsonObject settings;
    QVector<double> x;
    QVector<QVector<double>> tRel;       // Accepted crystal, X
    QVector<QVector<double>> channels;   // Common correction for each 4D energy, X
    double minimum = 1., maximum = 1.;
    QJsonObject json() const;
};

namespace Absorption {
QJsonObject configure(QJsonObject settings, const QString &directory);
double analyzerEnergy(const QJsonObject &config);
void validateEnergies(const QJsonObject &, const QVector<double> &incidentKev, double analyzerKev,
                      const std::atomic_bool &stop);
AbsorptionModel build(const QJsonObject &settings, const QVector<double> &x,
                      const QVector<ImagingRoi> &accepted, const QMap<QString, double> &crystalAngleDeg,
                      double analyzerKev, double foilThicknessMm, const QVector<double> &incidentKev,
                      const QVector<double> &weights, const std::atomic_bool &stop, bool channelwise = false);
}
