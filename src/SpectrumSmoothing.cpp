#include "SpectrumSmoothing.h"
#include "PolynomialBasis.h"
#include <Eigen/QR>
#include <algorithm>
#include <cmath>

using SpectrumFit::polynomialBasis;
using SpectrumFit::polynomialValue;

QVector<double> SpectrumProcessing::savitzkyGolay(const QVector<double> &energy, const QVector<double> &intensity,
                                                 int windowPoints, int order,
                                                 const QVector<qsizetype> &segmentStarts) {
    if (energy.size() != intensity.size() || windowPoints < 3 || windowPoints % 2 == 0 ||
        order < 0 || order >= windowPoints - 1)
        return intensity;

    auto smoothed = intensity;
    qsizetype first = 0;
    while (first < energy.size()) {
        if (!std::isfinite(intensity[first]) || !std::isfinite(energy[first])) {
            ++first;
            continue;
        }
        const auto split = std::upper_bound(segmentStarts.cbegin(), segmentStarts.cend(), first);
        const auto limit = split == segmentStarts.cend() ? energy.size() : std::min(*split, energy.size());
        auto end = first + 1;
        while (end < limit && std::isfinite(intensity[end]) && std::isfinite(energy[end]) &&
               energy[end] > energy[end - 1])
            ++end;
        auto window = std::min<qsizetype>(windowPoints, end - first);
        window -= (window + 1) % 2;
        if (window > order + 1) {
            const auto half = window / 2;
            const double spacing = (energy[end - 1] - energy[first]) / (end - first - 1);
            bool uniform = true;
            for (auto i = first + 1; i < end && uniform; ++i)
                uniform = std::abs((energy[i] - energy[first]) - spacing * (i - first)) <= spacing * 1e-7;

            Eigen::MatrixXd weights;
            if (uniform) {
                // The same Savitzky–Golay weights apply to every uniform window.
                const Eigen::MatrixXd basis = polynomialBasis(energy.constData() + first, window, order,
                                                               energy[first] + spacing * half, spacing * half);
                weights = basis * basis.colPivHouseholderQr().solve(Eigen::MatrixXd::Identity(window, window));
            }
            auto previousStart = first - 1;
            Eigen::VectorXd coefficients;
            double center = 0., scale = 1.;
            for (auto i = first; i < end; ++i) {
                const auto start = std::clamp(i - half, first, end - window);
                const Eigen::Map<const Eigen::VectorXd> samples(intensity.constData() + start, window);
                if (uniform) {
                    smoothed[i] = weights.row(i - start).dot(samples);
                    continue;
                }
                if (start != previousStart) {
                    scale = .5 * (energy[start + window - 1] - energy[start]);
                    center = energy[start] + scale;
                    const Eigen::MatrixXd basis = polynomialBasis(energy.constData() + start, window, order,
                                                                   center, scale);
                    const auto fit = basis.colPivHouseholderQr();
                    coefficients.resize(0);
                    if (fit.rank() == order + 1)
                        coefficients = fit.solve(samples);
                    previousStart = start;
                }
                if (coefficients.size())
                    smoothed[i] = polynomialValue(coefficients, (energy[i] - center) / scale);
            }
        }
        first = end;
    }
    return smoothed;
}
