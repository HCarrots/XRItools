#pragma once
#include "SpectrumPlot.h"
#include <QPen>
#include <algorithm>
#include <cmath>

// Shared appearance for plotted traces and their legend keys. No inference from
// localized names: processing pages supply roles and paired series IDs explicitly.
namespace SpectrumStyle {
enum class Symbol { Circle, Square, Diamond, Triangle, Cross };
struct Trace {
    QColor color;
    qreal width;
    Qt::PenStyle line;
    Symbol symbol;
};
inline QColor palette(int index) {
    static const QColor colors[]{"#1168ae", "#c35016", "#007e73", "#7852ab",
                                 "#b53970", "#a1610a", "#297997", "#536784"};
    return colors[index % 8];
}
inline Trace trace(const SpectrumCurve &curve, int index) {
    using Role = SpectrumCurve::Role;
    const int id = curve.series >= 0 ? curve.series : index;
    const auto line = curve.dashed ? Qt::DashLine : Qt::SolidLine;
    switch (curve.role) {
    case Role::Original:
        return {QColor("#697b90"), 1.45, Qt::SolidLine, Symbol::Square};
    case Role::Input:
        return {palette(0), 1.8, line, Symbol::Circle};
    case Role::Fit:
        return {palette(1), 2.05, Qt::DashLine, Symbol::Diamond};
    case Role::Component: {
        static const int map[]{5, 4, 1, 6};
        static const Qt::PenStyle lines[]{Qt::DashDotLine, Qt::DotLine, Qt::DashLine, Qt::DashDotDotLine};
        static const Symbol symbols[]{Symbol::Square, Symbol::Diamond, Symbol::Triangle, Symbol::Cross};
        return {palette(map[id % 4]), 1.8, lines[id % 4], symbols[id % 4]};
    }
    case Role::Background:
        return {QColor("#3b485f"), 1.85, Qt::DashLine, Symbol::Cross};
    case Role::Corrected:
        return {palette(2), 1.9, line, Symbol::Circle};
    case Role::Smoothed:
        return {palette(3), 2.05, Qt::DashLine, Symbol::Diamond};
    case Role::Total:
        return {QColor("#192f50"), 2.45, line, Symbol::Diamond};
    case Role::Flag:
        return {QColor("#ba3e24"), 1.9, Qt::SolidLine, Symbol::Diamond};
    case Role::Series:
        break;
    }
    const auto color = curve.color.isValid() ? curve.color : palette(id);
    static const Qt::PenStyle cycle[]{Qt::SolidLine, Qt::DashDotLine, Qt::DotLine, Qt::DashDotDotLine};
    const auto pattern = !curve.color.isValid() && !curve.dashed ? cycle[(id / 8) % 4] : line;
    return {color, curve.dashed ? 1.45 : 1.7, pattern, Symbol(id % 5)};
}
inline QString superscript(int power) {
    const QString digits = QStringLiteral("⁰¹²³⁴⁵⁶⁷⁸⁹");
    QString result;
    for (const auto c : QString::number(power))
        result += c == '-' ? QChar(0x207b) : digits[c.digitValue()];
    return result;
}

// Use one multiplier per axis. A step of 0.025 needs three decimals, even
// though its order of magnitude alone would suggest only two.
struct Scale {
    int power = 0;
    int decimals = 0;
    double factor = 1;
    Scale(double lo, double hi, double step) {
        const double largest = std::max(std::abs(lo), std::abs(hi));
        if (!(largest > 0) || !std::isfinite(largest) || !(step > 0))
            return;
        if (largest >= 1e5 || largest < .01)
            power = std::clamp(int(std::floor(std::log10(largest))), -307, 307);
        factor = std::pow(10., power);
        const double exponent = std::floor(std::log10(step));
        const bool half = std::abs(step / std::pow(10., exponent) - 2.5) < .001;
        decimals = std::clamp(power - int(exponent) + int(half), 0, 15);
    }
    QString multiplier() const {
        return power ? QStringLiteral("×10") + superscript(power) : QString();
    }
    QString label(double value) const {
        return value == 0 ? QStringLiteral("0") : QString::number(value / factor, 'f', decimals);
    }
};
} // namespace SpectrumStyle
