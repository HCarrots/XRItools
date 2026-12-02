#include "AnalyzerGeometry.h"
#include "HdfFile.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double pi = 3.14159265358979323846;

QString crystalPosition(const QString &label) {
    const auto crystal = label.section('-', 1, 1);
    if (crystal.size() == 2 && crystal[0] >= 'A' && crystal[0] <= 'E' && crystal[1] >= '1' && crystal[1] <= '3')
        return crystal;
    return {};
}
}

const QStringList &AnalyzerGeometry::modules() {
    static const QStringList names{"VB", "HL", "VU", "HB", "VD"};
    return names;
}

QString AnalyzerGeometry::moduleForCrystal(const QString &label) {
    const auto module = label.section('-', 0, 0);
    return modules().contains(module) && !crystalPosition(label).isEmpty() ? module : QString{};
}

QMap<QString, double> AnalyzerGeometry::readAngles(const QString &file) {
    QMap<QString, double> result;
    for (const auto &module : modules()) {
        const auto key = QString("BL_ID33_XRS_m_%1").arg(module);
        for (const auto &path : {"/entry/instrument/" + key + "_RBV", "/entry/gui/md/" + key + ".RBV"}) {
            const auto value = HdfFile::read({file, path, {}, -1, -1});
            if (value.error.isEmpty() && value.values.size() == 1 && std::isfinite(value.values[0])) {
                result[module] = value.values[0];
                break;
            }
        }
    }
    return result;
}

double AnalyzerGeometry::scatteringRadians(const QString &label, double angle, double pitch) {
    const auto module = label.section('-', 0, 0);
    const auto crystal = crystalPosition(label);
    if (crystal.isEmpty())
        return NAN;
    const double reverse = (module == "HB" || module == "HL") ? 1 : -1;
    const double theta = (angle + pitch * (crystal[0].unicode() - 'C') * reverse) * pi / 180;
    const double delta = pitch * (crystal[1].unicode() - '2') * pi / 180;
    return std::acos(std::clamp(std::cos(theta) * std::cos(delta), -1.0, 1.0));
}

double AnalyzerGeometry::waveNumber(double energyKev) {
    constexpr double hc = 12.398419297617678;
    return 2 * pi * energyKev / hc;
}

double AnalyzerGeometry::momentumTransfer(double scattering, double ki, double kf) {
    return std::sqrt(std::max(0.0, ki * ki + kf * kf - 2 * ki * kf * std::cos(scattering)));
}
