#include "Normalization.h"
#include "SpectrumFile.h"

#include <QCoreApplication>
#include <algorithm>
#include <cmath>

namespace compare {
bool Range::valid() const {
    return high > low && std::isfinite(high - low);
}

Range Normalization::preRange(Range window) const {
    if (mode == NormalizationMode::EdgeStep)
        return edge;
    return preEdge.value_or(Range{window.low, window.low + (window.high - window.low) / 6});
}

Range Normalization::postRange(Range window) const {
    return postEdge.value_or(Range{window.high - (window.high - window.low) / 6, window.high});
}

QString modeKey(NormalizationMode mode) {
    switch (mode) {
    case NormalizationMode::None: return QStringLiteral("none");
    case NormalizationMode::Area: return QStringLiteral("area");
    case NormalizationMode::Peak: return QStringLiteral("peak");
    case NormalizationMode::EdgeJump: return QStringLiteral("edge-fit");
    case NormalizationMode::MeanJump: return QStringLiteral("edge-jump");
    case NormalizationMode::EdgeStep: return QStringLiteral("edge-step");
    }
    return {};
}

namespace {
Range clipped(const QVector<double> &x, Range range) {
    return {std::max(range.low, x.first()), std::min(range.high, x.last())};
}

struct Samples {
    qsizetype first, end;
    qsizetype count() const { return end - first; }
};

Samples fitSamples(const QVector<double> &x, Range range) {
    // A decimal band limit and the same reconstructed sample may differ by a few ulps.
    const auto margin = [](double v) {
        return 16 * std::numeric_limits<double>::epsilon() * std::max(1., std::abs(v));
    };
    return {std::lower_bound(x.begin(), x.end(), range.low - margin(range.low)) - x.begin(),
            std::upper_bound(x.begin(), x.end(), range.high + margin(range.high)) - x.begin()};
}

Samples larchSamples(const QVector<double> &x, Range range) {
    // XrayLarch preedge uses index_of for the first index, and index_nearest
    // for the excluded stop index. A tie goes to the lower energy.
    const auto start = std::upper_bound(x.begin(), x.end(), range.low) - x.begin();
    auto stop = std::lower_bound(x.begin(), x.end(), range.high) - x.begin();
    if (stop == x.size() || (stop > 0 && range.high - x[stop - 1] <= x[stop] - range.high))
        --stop;
    return {std::max<qsizetype>(0, start - 1), stop};
}

std::optional<double> edgeEnergy(const QVector<double> &x, const QVector<double> &y,
                                 Samples pre, Samples post) {
    // Reject isolated one-sample glitches with a median of three, then smooth
    // the centered derivatives. Neither filter touches the data used by the fits.
    auto locator = y;
    for (qsizetype i = 1; i + 1 < y.size(); ++i)
        locator[i] = std::clamp(y[i], std::min(y[i - 1], y[i + 1]), std::max(y[i - 1], y[i + 1]));
    const auto derivative = [&](qsizetype i) {
        return (locator[i + 1] - locator[i - 1]) / (x[i + 1] - x[i - 1]);
    };
    double best = 0;
    std::optional<double> energy;
    for (auto i = std::max<qsizetype>(pre.end, 2); i < std::min(post.first, x.size() - 2); ++i) {
        if (locator[i + 2] <= locator[i - 2])
            continue;
        double d = (derivative(i - 1) + 2 * derivative(i) + derivative(i + 1)) / 4;
        if (i >= 3 && i + 3 < x.size())
            d = (derivative(i - 2) + 4 * derivative(i - 1) + 6 * derivative(i)
                 + 4 * derivative(i + 1) + derivative(i + 2)) / 16;
        if (std::isfinite(d) && d > best) {
            best = d;
            energy = x[i];
        }
    }
    return energy;
}

struct Polynomial {
    double value, slope, quadratic, drift;
};

std::optional<Polynomial> polynomial(const QVector<double> &x, const QVector<double> &y,
                                     Samples points, double e0, int order) {
    // Orthogonalise 1, t, t² on the actual (possibly irregular) grid. Centering
    // and scaling in the fit window avoids powers of absolute photon energies.
    const double origin = x[points.first];
    const double width = x[points.end - 1] - origin;
    double center = 0, mean = 0;
    for (auto i = points.first; i < points.end; ++i) {
        center += x[i] - origin;
        mean += y[i];
    }
    center /= double(points.count());
    mean /= double(points.count());
    const auto scaled = [&](double e) { return (e - origin - center) / width; };
    double second = 0, third = 0, cross = 0;
    for (auto i = points.first; i < points.end; ++i) {
        const double t = scaled(x[i]);
        second += t * t;
        third += t * t * t;
        cross += t * (y[i] - mean);
    }
    if (!(second > 0))
        return std::nullopt;
    const double drift = cross / second;
    double a = mean, b = order ? drift : 0, c = 0;
    if (order == 2) {
        const double alpha = second / double(points.count()), beta = third / second;
        double square = 0, product = 0;
        for (auto i = points.first; i < points.end; ++i) {
            const double t = scaled(x[i]);
            const double q = t * t - alpha - beta * t;
            square += q * q;
            product += q * (y[i] - mean);
        }
        if (!(square > std::numeric_limits<double>::epsilon() * second))
            return std::nullopt;
        c = product / square;
        a -= c * alpha;
        b -= c * beta;
    }
    const double t0 = scaled(e0);
    const Polynomial result{a + t0 * (b + t0 * c), (b + 2 * t0 * c) / width, c / width / width, drift};
    if (!std::isfinite(result.value) || !std::isfinite(result.slope) ||
        !std::isfinite(result.quadratic) || !std::isfinite(result.drift))
        return std::nullopt;
    return result;
}

QString fitEdge(const QVector<double> &x, QVector<double> &y, Range window,
                const Normalization &settings, NormalizedSpectrum &result) {
    const auto pre = settings.preRange(window);
    const auto post = settings.postRange(window);
    if (!pre.valid() || !post.valid() || pre.high >= post.low)
        return QCoreApplication::translate("CompareNormalization", "边前区必须位于边后区之前，两个区间不能重叠。");
    const auto sample = settings.larchSampling ? larchSamples : fitSamples;
    const auto before = sample(x, pre), after = sample(x, post);
    if (before.count() < 2 || after.count() < 2)
        return QCoreApplication::translate("CompareNormalization", "边前、边后拟合区各需要至少两个能量点。");
    // The sampling convention only affects regression. Changing it must not
    // silently move the derivative search into a fit window.
    const auto e0 = settings.e0 ? settings.e0 : edgeEnergy(x, y, fitSamples(x, pre), fitSamples(x, post));
    if (!e0)
        return QCoreApplication::translate("CompareNormalization", "两区之间未找到上升沿，请调整区间或手动输入 E₀。");
    if (!(*e0 > pre.high && *e0 < post.low))
        return QCoreApplication::translate("CompareNormalization", "E₀ 必须位于边前区和边后区之间。");
    if (!(x[before.end - 1] < *e0 && *e0 < x[after.first]))
        return QCoreApplication::translate("CompareNormalization", "实际拟合点须分别位于 E₀ 两侧，请调整区间或 E₀。");

    const auto available = clipped(x, post);
    const double width = available.high - available.low;
    // XrayLarch preedge (2026.3.1), nvict=0 and npre=1.
    const int order = settings.postOrder.value_or(width < 30 ? 0 : width < 300 ? 1 : 2);
    if (order < 0 || order > 2 || (order == 2 && after.count() < 5))
        return QCoreApplication::translate("CompareNormalization", "边后二次拟合至少需要五个能量点，请扩大区间或降低阶数。");
    const auto line = polynomial(x, y, before, *e0, 1);
    if (line) {
        // Include the observation scale when both extrapolations cross zero
        // at E0. Round-off from subtracting a straight line is not an edge.
        double scale = std::abs(line->value);
        for (const auto points : {before, after})
            for (auto i = points.first; i < points.end; ++i)
                scale = std::max(scale, std::abs(y[i]));
        for (qsizetype i = 0; i < x.size(); ++i)
            y[i] -= line->value + line->slope * (x[i] - *e0);
        if (const auto fit = polynomial(x, y, after, *e0, order)) {
            result.fit = EdgeFit{*e0, line->value, line->slope, fit->value, fit->slope, fit->quadratic,
                                 fit->drift, order, before.count(), after.count(),
                                 {x[before.first], x[before.end - 1]}, {x[after.first], x[after.end - 1]}};
            result.divisor = fit->value;
            scale = std::max(scale, std::abs(line->value + fit->value));
            if (fit->value <= 16 * std::numeric_limits<double>::epsilon() * scale)
                return QCoreApplication::translate("CompareNormalization", "E₀ 处的拟合跳高过小或为负，请检查拟合区间和阶数。");
            return {};
        }
    }
    return QCoreApplication::translate("CompareNormalization", "拟合不稳定，请检查数据或扩大拟合区间。");
}

std::optional<double> sampleMean(const QVector<double> &x, const QVector<double> &y, Range range) {
    if (!range.valid())
        return std::nullopt;
    const auto first = std::lower_bound(x.begin(), x.end(), range.low) - x.begin();
    const auto last = std::upper_bound(x.begin(), x.end(), range.high) - x.begin();
    if (first >= last)
        return std::nullopt;
    double sum = 0;
    for (auto i = first; i < last; ++i)
        sum += y[i];
    return sum / double(last - first);
}

double integrate(const QVector<double> &x, const QVector<double> &y, Range range) {
    double sum = 0;
    double left = range.low;
    double previous = interpolate(x, y, left);
    auto next = std::upper_bound(x.begin(), x.end(), left);
    while (left < range.high) {
        const double right = next == x.end() ? range.high : std::min(range.high, *next);
        const double value = next != x.end() && right == *next ? y[next - x.begin()] : interpolate(x, y, right);
        sum += 0.5 * (previous + value) * (right - left);
        left = right;
        previous = value;
        if (next != x.end())
            ++next;
    }
    return sum;
}

bool subtractBaseline(const QVector<double> &x, QVector<double> &y, Range range) {
    if (!range.valid())
        return false;
    const auto first = std::lower_bound(x.begin(), x.end(), range.low) - x.begin();
    const auto last = std::upper_bound(x.begin(), x.end(), range.high) - x.begin();
    if (last - first < 2)
        return false;
    const double origin = x[first];
    double meanX = 0;
    double meanY = 0;
    for (auto i = first; i < last; ++i) {
        meanX += x[i] - origin;
        meanY += y[i];
    }
    meanX /= double(last - first);
    meanY /= double(last - first);
    double variance = 0;
    double covariance = 0;
    for (auto i = first; i < last; ++i) {
        const double d = x[i] - origin - meanX;
        variance += d * d;
        covariance += d * (y[i] - meanY);
    }
    if (!(variance > 0))
        return false;
    const double slope = covariance / variance;
    if (!std::isfinite(slope) || !std::isfinite(meanY))
        return false;
    for (qsizetype i = 0; i < y.size(); ++i)
        y[i] -= meanY + slope * (x[i] - origin - meanX);
    return true;
}
} // namespace

NormalizedSpectrum normalize(const QVector<double> &x, const QVector<double> &y,
                             Range window, const Normalization &settings) {
    NormalizedSpectrum result;
    if (!window.valid() || x.size() < 2 || x.size() != y.size()) {
        result.error = QCoreApplication::translate("CompareNormalization", "归一化窗口或数据无效。");
        return result;
    }
    if (settings.mode == NormalizationMode::EdgeJump) {
        for (qsizetype i = 0; i < x.size(); ++i)
            if (!std::isfinite(x[i]) || !std::isfinite(y[i]) || (i && x[i] <= x[i - 1])) {
                result.error = QCoreApplication::translate("CompareNormalization", "拟合需要有限的强度和严格递增的能量。");
                return result;
            }
    }
    const auto overlap = clipped(x, window);
    if (!overlap.valid()) {
        result.error = QCoreApplication::translate("CompareNormalization", "谱线与能区窗口无重叠（覆盖率 0%）。");
        return result;
    }
    result.coverage = (overlap.high - overlap.low) / (window.high - window.low);
    auto corrected = y;
    if (settings.mode == NormalizationMode::EdgeJump) {
        result.error = fitEdge(x, corrected, window, settings, result);
        if (!result.error.isEmpty())
            return result;
    } else if (settings.useBaseline() && !subtractBaseline(x, corrected, settings.baseline)) {
        result.error = QCoreApplication::translate("CompareNormalization", "基线区间至少需要两个可拟合的能量点。");
        return result;
    }
    result.area = integrate(x, corrected, overlap);
    double offset = 0;
    switch (settings.mode) {
    case NormalizationMode::None:
    case NormalizationMode::EdgeJump:
        break;
    case NormalizationMode::Area:
        result.divisor = result.area;
        break;
    case NormalizationMode::Peak: {
        double maximum = std::max(interpolate(x, corrected, overlap.low), interpolate(x, corrected, overlap.high));
        for (auto it = std::upper_bound(x.begin(), x.end(), overlap.low); it != x.end() && *it < overlap.high; ++it)
            maximum = std::max(maximum, corrected[it - x.begin()]);
        result.divisor = maximum;
        break;
    }
    case NormalizationMode::EdgeStep:
    case NormalizationMode::MeanJump: {
        const auto pre = settings.preRange(window);
        const auto mean = sampleMean(x, corrected, pre);
        if (!mean) {
            result.error = QCoreApplication::translate("CompareNormalization", "边前区内没有可用能量点。");
            return result;
        }
        result.preMean = *mean;
        result.divisor = result.preMean;
        if (settings.mode == NormalizationMode::MeanJump) {
            const auto post = settings.postRange(window);
            if (pre.high >= post.low) {
                result.error = QCoreApplication::translate("CompareNormalization", "边前区必须位于边后区之前，两个区间不能重叠。");
                return result;
            }
            const auto after = sampleMean(x, corrected, post);
            if (!after) {
                result.error = QCoreApplication::translate("CompareNormalization", "边后区内没有可用能量点。");
                return result;
            }
            result.postMean = *after;
            offset = result.preMean;
            result.divisor = result.postMean - result.preMean;
            const double scale = std::max(std::abs(result.preMean), std::abs(result.postMean));
            if (!std::isfinite(result.divisor) || result.divisor <= 16 * std::numeric_limits<double>::epsilon() * scale) {
                result.error = QCoreApplication::translate("CompareNormalization", "跳高必须为正，请检查边前、边后区间和基线。");
                return result;
            }
        }
        break;
    }
    }
    if (!std::isfinite(result.divisor) || result.divisor == 0) {
        result.error = QCoreApplication::translate("CompareNormalization", "归一化除数为零或非有限值。");
        return result;
    }
    const double multiplier = settings.mode == NormalizationMode::Area && settings.percent ? 100.0 : 1.0;
    for (double &value : corrected) {
        value = ((value - offset) / result.divisor) * multiplier;
        if (!std::isfinite(value)) {
            result.error = QCoreApplication::translate("CompareNormalization", "归一化产生非有限值。");
            return result;
        }
    }
    result.values = std::move(corrected);
    return result;
}
} // namespace compare
