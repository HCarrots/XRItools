#pragma once

#include "ComptonProfileModel.h"
#include "SpectrumPrediction.h"

namespace prediction {
struct DabaxInput {
    QString composition = QStringLiteral("C:1");
    double analyzerKev = 9.68;
    double angleDeg = 35.;
    double firstEv = 0.;
    double lastEv = 700.;
    double stepEv = .5;
    double valenceCutoffEv = 20.;
    double perpendicularFraction = 1.;
};
struct DabaxPrediction {
    CrossSection total;
    QVector<double> core, valence, momentumAu;
    QVector<DabaxShellSpectrum> shells;
};

DabaxPrediction predictDabax(const DabaxInput &);
} // namespace prediction
