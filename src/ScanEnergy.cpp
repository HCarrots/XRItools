#include "ScanEnergy.h"
#include <QCoreApplication>
#include <QJsonArray>
#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>
#include <stdexcept>

namespace ScanEnergy {
namespace {
bool usable(double value) {
    return std::isfinite(value) && value > 0.;
}
} // namespace

Report inspect(const QVector<double> &kev) {
    Report report;
    QVector<double> steps;
    steps.reserve(kev.size());
    int direction = 0;
    for (int i = 1; i < kev.size(); ++i) {
        if (!usable(kev[i]) || !usable(kev[i - 1]) || kev[i] == kev[i - 1])
            continue;
        direction += kev[i] > kev[i - 1] ? 1 : -1;
        steps.append(std::abs(kev[i] - kev[i - 1]));
    }
    double step = 0.;
    if (!steps.isEmpty()) {
        // A double step is only a possible gap. Deliberately non-uniform
        // scans are valid too. This estimate is never used to assign energy.
        auto middle = steps.begin() + (steps.size() - 1) / 2;
        std::nth_element(steps.begin(), middle, steps.end());
        step = *middle;
        report.typicalStepEv = 1000. * step;
    }
    report.marks.fill(Mark::Normal, kev.size());
    for (int i = 0; i < kev.size(); ++i) {
        if (!usable(kev[i])) {
            report.marks[i] = Mark::Invalid;
            ++report.invalid;
            continue;
        }
        if (!i || !usable(kev[i - 1]))
            continue;
        const double d = kev[i] - kev[i - 1];
        if (d == 0.) {
            report.marks[i] = Mark::Repeat;
            ++report.repeats;
        } else if ((d < 0.) != (direction < 0)) {
            report.marks[i] = Mark::Reversal;
            ++report.reversals;
        } else if (step > 0. && std::abs(d) > 1.5 * step) {
            report.marks[i] = Mark::Jump;
            ++report.jumps;
        }
    }
    if (report.empty())
        report.marks.clear();
    return report;
}

QString label(Mark mark) {
    switch (mark) {
    case Mark::Repeat: return QCoreApplication::translate("ScanEnergy", "重复");
    case Mark::Jump: return QCoreApplication::translate("ScanEnergy", "疑似跳步");
    case Mark::Reversal: return QCoreApplication::translate("ScanEnergy", "反向");
    case Mark::Invalid: return QCoreApplication::translate("ScanEnergy", "无效");
    default: return {};
    }
}

QString Report::summary(bool symbols) const {
    QStringList parts;
    const auto add = [&](Mark mark, int count) {
        if (!count)
            return;
        const auto symbol = mark == Mark::Repeat ? QStringLiteral("▼ ")
                          : mark == Mark::Jump ? QStringLiteral("▲ ") : QStringLiteral("■ ");
        parts.append((symbols ? symbol : QString{}) + label(mark) + " " + QString::number(count));
    };
    add(Mark::Repeat, repeats);
    add(Mark::Jump, jumps);
    add(Mark::Reversal, reversals);
    add(Mark::Invalid, invalid);
    return parts.join(QStringLiteral(" · "));
}

QString warningText(const QJsonArray &records, bool details) {
    if (records.isEmpty())
        return {};
    Report total;
    int blanks = 0, midpoints = 0;
    QStringList lines;
    for (const auto &record : records) {
        const auto r = record.toObject();
        const auto role = r["role"].toString();
        const auto source = role == "elastic" ? QCoreApplication::translate("ScanEnergy", "弹性")
                          : role == "blank" ? QCoreApplication::translate("ScanEnergy", "空气空白")
                                            : QCoreApplication::translate("ScanEnergy", "扫描");
        const auto add = [&](const QString &key, const QString &title, int &count) {
            const auto indices = r[key].toArray();
            count += int(indices.size());
            if (!details || indices.isEmpty())
                return;
            QStringList examples;
            for (int i = 0; i < 8 && i < indices.size(); ++i)
                examples.append(QString::number(indices.at(i).toInt()));
            if (indices.size() > examples.size())
                examples.append(QStringLiteral("…"));
            lines.append(source + " " + r["file"].toString() + " · " + title + " " + QString::number(indices.size())
                         + "  [" + examples.join(", ") + "]");
        };
        add("repeat_indices", label(Mark::Repeat), total.repeats);
        add("possible_gap_indices", label(Mark::Jump), total.jumps);
        add("reverse_indices", label(Mark::Reversal), total.reversals);
        add("invalid_indices", label(Mark::Invalid), total.invalid);
        add("empty_detector_indices", QCoreApplication::translate("ScanEnergy", "双探测器空帧"), blanks);
        add("i0_midpoint_indices", QCoreApplication::translate("ScanEnergy", "I₀ 用邻帧均值修复"), midpoints);
    }
    if (details) {
        lines.prepend(QCoreApplication::translate("ScanEnergy", "以下为原始帧索引，从 0 开始。重复或跳步标在后一帧。"));
        lines.append(QCoreApplication::translate("ScanEnergy", "原始帧顺序和能量不变。插值前按能量排序，同一扫描内相同能量的强度取均值。"
                                                               "超过非零步长中位数 1.5 倍的间隔仅标记为疑似跳步。"));
        return lines.join('\n');
    }
    if (!total.empty())
        lines.append(QCoreApplication::translate("ScanEnergy", "能量 · %1").arg(total.summary()));
    if (blanks)
        lines.append(QCoreApplication::translate("ScanEnergy", "双探测器空帧 %1").arg(blanks));
    if (midpoints)
        lines.append(QCoreApplication::translate("ScanEnergy", "I₀ 邻帧均值修复 %1").arg(midpoints));
    return lines.join(QStringLiteral(" · "));
}

QJsonObject Report::metadata() const {
    if (empty())
        return {};
    QJsonArray repeated, gaps, reversed, bad;
    for (int i = 0; i < marks.size(); ++i) {
        switch (marks[i]) {
        case Mark::Repeat: repeated.append(i); break;
        case Mark::Jump: gaps.append(i); break;
        case Mark::Reversal: reversed.append(i); break;
        case Mark::Invalid: bad.append(i); break;
        default: break;
        }
    }
    return {{"frames", marks.size()}, {"index_base", 0}, {"median_nonzero_step_eV", typicalStepEv},
            {"repeat_indices", repeated}, {"possible_gap_indices", gaps}, {"reverse_indices", reversed},
            {"invalid_indices", bad}};
}

void validate(const QVector<double> &kev) {
    if (!std::all_of(kev.cbegin(), kev.cend(), usable))
        throw std::runtime_error(QCoreApplication::translate("ScanEnergy", "能量轴包含非有限值或非正能量。").toStdString());
    if (kev.size() < 2 || std::all_of(kev.cbegin(), kev.cend(), [&](double e) { return e == kev.first(); }))
        throw std::runtime_error(QCoreApplication::translate("ScanEnergy", "一维谱至少需要两个不同的能量值。").toStdString());
}

Grid::Grid(const QVector<double> &kev) {
    validate(kev);
    if (kev.size() >= 2 && std::adjacent_find(kev.cbegin(), kev.cend(), std::greater_equal<double>()) == kev.cend()) {
        m_kev = kev;
        return;
    }
    m_order.resize(kev.size());
    std::iota(m_order.begin(), m_order.end(), 0);
    if (std::is_sorted(kev.crbegin(), kev.crend()))
        std::reverse(m_order.begin(), m_order.end());
    else if (!std::is_sorted(kev.cbegin(), kev.cend()))
        std::stable_sort(m_order.begin(), m_order.end(), [&](int a, int b) { return kev[a] < kev[b]; });
    for (int start = 0; start < m_order.size();) {
        const auto e = kev[m_order[start]];
        m_kev.append(e);
        do {
            ++start;
        } while (start < m_order.size() && kev[m_order[start]] == e);
        m_ends.append(start);
    }
}

std::optional<Grid> Grid::afterFirst(const QVector<double> &kev) {
    if (kev.size() < 3 || std::all_of(kev.cbegin() + 2, kev.cend(), [&](double e) { return e == kev[1]; }))
        return std::nullopt;
    Grid grid(kev.sliced(1));
    grid.m_offset = 1;
    return grid;
}

QVector<double> Grid::mean(const QVector<double> &intensity) const {
    if (intensity.size() != m_offset + (m_order.isEmpty() ? m_kev.size() : m_order.size()))
        throw std::runtime_error(QCoreApplication::translate("ScanEnergy", "强度与能量的帧数不一致。").toStdString());
    if (m_order.isEmpty())
        return m_offset ? intensity.sliced(m_offset) : intensity;
    QVector<double> result;
    result.reserve(m_kev.size());
    int first = 0;
    for (const int end : m_ends) {
        long double sum = 0.;
        for (int i = first; i < end; ++i)
            sum += intensity[m_order[i] + m_offset];
        result.append(double(sum / (end - first)));
        first = end;
    }
    return result;
}
} // namespace ScanEnergy
