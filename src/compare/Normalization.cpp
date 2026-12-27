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
    case NormalizationMode::EdgeJump: return QStringLiteral("edge-jump");
    case NormalizationMode::EdgeStep: return QStringLiteral("edge-step");
    }
    return {};
}

namespace {
Range clipped(const QVector<double> &x, Range range) {
    return {std::max(range.low, x.first()), std::min(range.high, x.last())};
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
    const auto overlap = clipped(x, window);
    if (!overlap.valid()) {
        result.error = QCoreApplication::translate("CompareNormalization", "谱线与能区窗口无重叠（覆盖率 0%）。");
        return result;
    }
    result.coverage = (overlap.high - overlap.low) / (window.high - window.low);
    auto corrected = y;
    if (settings.baselineEnabled && !subtractBaseline(x, corrected, settings.baseline)) {
        result.error = QCoreApplication::translate("CompareNormalization", "基线区间至少需要两个可拟合的能量点。");
        return result;
    }
    result.area = integrate(x, corrected, overlap);
    double offset = 0;
    switch (settings.mode) {
    case NormalizationMode::None:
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
    case NormalizationMode::EdgeJump: {
        const auto pre = settings.preRange(window);
        const auto mean = sampleMean(x, corrected, pre);
        if (!mean) {
            result.error = QCoreApplication::translate("CompareNormalization", "边前区内没有可用能量点。");
            return result;
        }
        result.preMean = *mean;
        result.divisor = result.preMean;
        if (settings.mode == NormalizationMode::EdgeJump) {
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
