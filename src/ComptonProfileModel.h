#pragma once

#include "SpectrumProcessing.h"

QString effectiveHfTable(const QString &path);
struct HfShellInfo {
    double bindingEv;
    QString edge;
};
struct DabaxShellSpectrum {
    QString id;
    HfShellInfo info;
    QVector<double> structureFactor;
};
struct DabaxResponse {
    QVector<double> momentumAu;
    QVector<DabaxShellSpectrum> shells;
};
DabaxResponse dabaxResponse(const QString &composition, SpectrumGeometry, const QVector<double> &lossEv);

namespace ComptonProfile {
inline constexpr double electronKev = 510.99895069, alpha = 0.0072973525643, hartreeEv = 27.211386245988;
inline constexpr double electronRadius = 2.8179403205e-15;

struct Scattering {
    double e0, halfAngleFactor;
    explicit Scattering(SpectrumGeometry);
    double qKev(double) const;
    double pz(double) const;
    double correction(double) const;
    double energyAt(double momentum, double lo, double hi) const;
};

struct Shell {
    double binding = 0, electrons = 0;
    QString name, edge;
    QVector<double> momentum, profile, derivative;

    void prepare();
    double value(double pz) const;
};

struct HfProfiles {
    QVector<double> energy, total, core;
};
QVector<Shell> readShells(const QString &table, const QString &composition);
HfProfiles hfProfiles(const Scattering &, const QVector<Shell> &, double cutoff, const std::atomic_bool &,
                     QVector<double> *shellScales = nullptr);
} // namespace ComptonProfile
