#include "DabaxPrediction.h"

#include <QCoreApplication>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace prediction {
namespace {
constexpr double radians = 3.14159265358979323846 / 180.;
constexpr double thomsonBarn = .0794078769; // classical electron radius squared in barn

QString message(const char *text) {
    return QCoreApplication::translate("DabaxPrediction", text);
}
}

DabaxPrediction predictDabax(const DabaxInput &input) {
    const auto finite = [](double x) { return std::isfinite(x); };
    if (!finite(input.analyzerKev) || !(input.analyzerKev > 0.) ||
        !(input.angleDeg > 0. && input.angleDeg <= 180.) ||
        !finite(input.firstEv) || !finite(input.lastEv) || !finite(input.stepEv) ||
        input.firstEv < 0. || input.lastEv <= input.firstEv || input.stepEv <= 0. ||
        !finite(input.valenceCutoffEv) || input.valenceCutoffEv < 0. ||
        !(input.perpendicularFraction >= 0. && input.perpendicularFraction <= 1.))
        throw message("请检查分析器能量、散射角、能损范围、价电子截止能量和偏振分量。");
    const double bins = (input.lastEv - input.firstEv) / input.stepEv;
    if (!(bins >= 1. && bins < 100001.) || !(input.firstEv + input.stepEv > input.firstEv))
        throw message("DABAX 能损网格需要 2 至 100001 个点。");
    DabaxPrediction result;
    auto &energy = result.total.energyEv;
    const auto points = qsizetype(std::floor(bins + 8 * std::numeric_limits<double>::epsilon() * bins)) + 1;
    energy.reserve(points);
    for (qsizetype i = 0; i < points; ++i)
        energy.append(std::min(input.firstEv + double(i) * input.stepEv, input.lastEv));

    DabaxResponse response;
    try {
        SpectrumGeometry geometry;
        geometry.analyzerKev = input.analyzerKev;
        geometry.angleDeg = input.angleDeg;
        response = dabaxResponse(input.composition, geometry, energy);
    } catch (const std::runtime_error &error) {
        throw QString::fromUtf8(error.what());
    }
    result.momentumAu = std::move(response.momentumAu);
    result.shells = std::move(response.shells);
    result.total.values.fill(0., points);
    result.valence.fill(0., points);
    result.core.fill(0., points);
    const double cosAngle = std::cos(input.angleDeg * radians);
    const double polarization = input.perpendicularFraction + (1. - input.perpendicularFraction) * cosAngle * cosAngle;
    for (qsizetype i = 0; i < points; ++i) {
        const double scale = thomsonBarn * polarization * input.analyzerKev / (input.analyzerKev + energy[i] / 1000.);
        for (const auto &shell : result.shells) {
            const double value = scale * shell.structureFactor[i];
            if (!std::isfinite(value) || value < 0.)
                throw message("DABAX 截面超出数值范围。");
            auto &component = shell.info.bindingEv < input.valenceCutoffEv ? result.valence : result.core;
            component[i] += value;
        }
        result.total.values[i] = result.core[i] + result.valence[i];
    }
    return result;
}

} // namespace prediction
