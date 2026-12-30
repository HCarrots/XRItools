#include "QMerge.h"
#include "AnalyzerGeometry.h"
#include "ImagingIO.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <algorithm>
#include <limits>

namespace QMerge {
namespace {
using ImageUtil::fail;
constexpr int maxBins = 4096;
constexpr qsizetype maxEnergy = 200000;
constexpr double pi = 3.14159265358979323846;

QString tr(const char *s) {
    return QCoreApplication::translate("QMerge", s);
}
// Stabilise decimal boundaries, e.g. (0.3 - 0.1) / 0.1. Do not round
// physical q values to the display precision.
double snap(double x) {
    const double nearest = std::round(x);
    return std::abs(x - nearest) <= 1.e-10 ? nearest : x;
}
double medianStep(const QVector<double> &x) {
    QVector<double> dx;
    dx.reserve(x.size() - 1);
    for (qsizetype i = 1; i < x.size(); ++i)
        dx.append(x[i] - x[i - 1]);
    auto mid = dx.begin() + (dx.size() - 1) / 2;
    std::nth_element(dx.begin(), mid, dx.end());
    return *mid;
}

struct Bracket {
    qsizetype right;
    double fraction;
    double sample(const QVector<double> &y) const {
        if (fraction == 1.)
            return y[right];
        if (!std::isfinite(fraction) || !std::isfinite(y[right - 1]) || !std::isfinite(y[right]))
            return NAN;
        return (1. - fraction) * y[right - 1] + fraction * y[right];
    }
};
Bracket bracket(const QVector<double> &x, double e, double step) {
    const auto i = std::lower_bound(x.cbegin(), x.cend(), e) - x.cbegin();
    const double eps = std::min(1.e-7, 1.e-6 * step);
    if (i < x.size() && std::abs(x[i] - e) <= eps)
        return {i, 1.};
    if (i && std::abs(x[i - 1] - e) <= eps)
        return {i - 1, 1.};
    if (!i || i == x.size() || x[i] - x[i - 1] > 3. * step)
        return {i, NAN};
    return {i, (e - x[i - 1]) / (x[i] - x[i - 1])};
}

struct Range {
    double low = INFINITY, high = -INFINITY;
    void add(double q) {
        if (std::isfinite(q)) {
            low = std::min(low, q);
            high = std::max(high, q);
        }
    }
};
Range coverage(const Source &source, const Crystal &c, bool pointwise, const QVector<double> &energy) {
    if (!pointwise)
        return {c.q, c.q};
    if (!c.hasGeometry() || c.analyzerKev + energy.first() / 1000. <= 0.)
        fail(tr("%1 · %2 缺少有效的分析器能量或散射角，请改用平均 q 或载入带几何的谱。")
                 .arg(source.name, c.label));
    // q² is quadratic in incident energy. Include the minimum if it falls
    // inside a scan crossing the elastic line.
    const double lo = energy.first(), hi = energy.last();
    const double turning = 1000. * c.analyzerKev * (std::cos(c.angleDeg * pi / 180.) - 1.);
    return {c.qAt(std::clamp(turning, lo, hi)), std::max(c.qAt(lo), c.qAt(hi))};
}

// For a fixed width, all the edges have the same phase modulo that width.
// The middle of the widest empty arc maximizes clearance from the nearest
// observed q. Keep a nonnegative first edge and break ties deterministically.
double edgeOrigin(QVector<double> phases, double minimum, double width) {
    if (phases.isEmpty())
        return 0.;
    std::sort(phases.begin(), phases.end());
    double origin = 0., best = std::min(phases.first(), width - phases.last());
    for (qsizetype i = 0; i < phases.size(); ++i) {
        const double next = i + 1 < phases.size() ? phases[i + 1] : width + phases.first();
        const double distance = (next - phases[i]) / 2.;
        const double phase = std::fmod(phases[i] + distance, width);
        if (phase <= minimum && distance > best + width * 1.e-12) {
            best = distance;
            origin = phase;
        }
    }
    return origin;
}

void initialise(Result &out, const QVector<Source> &sources, QVector<int> &active, QVector<double> &steps) {
    auto &s = out.options;
    if (!(std::isfinite(s.width) && s.width > 0. && std::isfinite(s.energyStep) && s.energyStep >= 0.) ||
        (!s.autoRange && !(s.lower >= 0. && s.upper > s.lower && std::isfinite(s.upper))) || s.maxGap < 0 ||
        s.maxGap > maxBins)
        fail(tr("请检查 q 范围、箱宽、能量步长和补点上限。"));
    Range bounds;
    s.shiftEdges = s.shiftEdges && s.autoRange && !s.pointwise;
    QVector<double> phases;
    double first = -INFINITY, last = INFINITY;
    QString sample, edge;
    int reference = -1, omitted = 0;
    QSet<QString> seen;
    QMap<QString, int> scanOwners;
    QSet<int> repeats;
    QSet<bool> channelKinds;
    for (int i = 0; i < sources.size(); ++i) {
        const auto &src = sources[i];
        if (!src.input.enabled)
            continue;
        if (!src.error.isEmpty())
            fail(src.name + " · " + src.error);
        const auto key = sourceKey(src.input.path);
        if (seen.contains(key))
            fail(tr("同一份结果只能使用一次。请移除重复的文件或目录。"));
        seen.insert(key);
        const auto &x = src.energy;
        if (x.size() < 2 || x.size() > maxEnergy || !(src.input.scale > 0. && std::isfinite(src.input.scale)))
            fail(tr("%1 的能量轴或倍率无效。").arg(src.name));
        for (qsizetype j = 0; j < x.size(); ++j)
            if (!std::isfinite(x[j]) || (j > 0 && x[j] <= x[j - 1]))
                fail(tr("%1 的能量轴必须严格递增。").arg(src.name));
        bool inRange = false;
        for (const auto &crystal : src.crystals) {
            if (!src.selected(crystal)) {
                ++omitted;
                continue;
            }
            const auto range = coverage(src, crystal, s.pointwise, x);
            if (!std::isfinite(range.low) || !std::isfinite(range.high) || range.low < 0.)
                fail(tr("%1 · %2 的 q 无效。").arg(src.name, crystal.label));
            const double tol = 1.e-10 * s.width;
            if (!s.autoRange && (range.high < s.lower - tol || range.low > s.upper + tol)) {
                ++out.outside;
                continue;
            }
            inRange = true;
            bounds.add(range.low);
            bounds.add(range.high);
            if (s.shiftEdges)
                phases.append(std::fmod(crystal.q, s.width));
        }
        if (!inRange)
            continue;
        // The same scans can be re-exported to different folders. Such exports
        // can cover disjoint crystals, so report the shared acquisition without
        // silently treating all matching names as duplicate measurements.
        for (auto path : src.scans) {
            if (!QFileInfo(path).isAbsolute())
                continue;
            path = QDir::cleanPath(path);
#ifdef Q_OS_WIN
            path = path.toCaseFolded();
#endif
            const int firstOwner = scanOwners.value(path, -1);
            if (firstOwner < 0)
                scanOwners.insert(path, i);
            else if (firstOwner != i)
                out.warnings.append(
                    tr("S%1 和 S%2 引用了同一扫描，请检查是否重复计入。").arg(firstOwner + 1).arg(i + 1));
        }
        if (!src.sample.isEmpty()) {
            if (!sample.isEmpty() && src.sample.compare(sample, Qt::CaseInsensitive) != 0)
                fail(tr("样品名称不同（%1、%2），请只勾选同一样品的谱。").arg(sample, src.sample));
            sample = src.sample;
        } else
            out.warnings.append(tr("部分文件无样品名，请核对样品和吸收边。"));
        if (!src.edge.isEmpty()) {
            if (!edge.isEmpty() && edge != src.edge)
                fail(tr("吸收边不同（%1、%2），请分开处理。").arg(edge, src.edge));
            edge = src.edge;
        }
        if (!src.unit.isEmpty()) {
            if (!out.unit.isEmpty() && out.unit != src.unit)
                fail(tr("强度单位或 I₀ 归一化不一致（%1、%2），请分开处理。").arg(out.unit, src.unit));
            out.unit = src.unit;
        } else
            out.warnings.append(tr("部分文件未注明强度单位，请核对 I₀ 和强度标度。"));
        if (s.perScan && src.summedScans < 1)
            fail(tr("%1 未记录可靠的累加扫描数。请关闭按扫描数折算，核对后手动调整倍率。").arg(src.name));
        out.warnings.append(src.warnings);
        repeats.insert(src.summedScans);
        channelKinds.insert(src.hasCorrected);
        active.append(i);
        steps[i] = medianStep(x);
        if (reference < 0 || steps[i] > steps[reference])
            reference = i;
        first = std::max(first, x.first());
        last = std::min(last, x.last());
    }
    if (active.isEmpty())
        fail(tr("所选范围内没有可用晶体。请检查 q 表、勾选项和分箱范围。"));
    if (s.signal == Signal::Auto) {
        if (channelKinds.size() > 1)
            fail(tr("同时选中了原始谱和扣背景谱。请统一选择输入强度，或只勾选一种结果。"));
        s.signal = channelKinds.contains(true) ? Signal::Corrected : Signal::Input;
    }
    if (s.signal == Signal::Corrected && channelKinds.contains(false))
        fail(tr("部分文件没有扣背景列，请选择输入强度或取消勾选这些文件。"));
    if (repeats.size() > 1 && !s.perScan)
        out.warnings.append(tr("各状态的累加扫描数不同或未知，请核对倍率。"));
    if (omitted)
        out.warnings.append(tr("已跳过 %1 条未勾选或缺少有效几何的谱。").arg(omitted));
    if (out.unit.isEmpty())
        out.unit = "a.u.";
    out.warnings.removeDuplicates();
    if (!(last > first))
        fail(tr("所选状态没有共同能损范围，请核对能量零点和吸收边。"));
    if (s.energyStep > 0.) {
        const double count = std::floor(snap((last - first) / s.energyStep)) + 1.;
        if (!std::isfinite(count) || count > maxEnergy || first + s.energyStep <= first)
            fail(tr("能量网格过密，请增大步长。"));
        for (int j = 0; j < int(count); ++j)
            out.energy.append(std::min(first + j * s.energyStep, last));
    } else {
        // Keep native irregular sampling on the coarsest axis in the common interval.
        const auto &x = sources[reference].energy;
        const double eps = std::min(1.e-7, 1.e-6 * steps[reference]);
        for (const double e : x)
            if (e >= first - eps && e <= last + eps)
                out.energy.append(std::clamp(e, first, last));
    }
    if (out.energy.size() < 2)
        fail(tr("共同能区内不足两个能量点，请检查能区或减小能量步长。"));
    if (s.autoRange) {
        // Once the energy grid has been intersected, the discarded energy
        // tails must not enlarge the displayed q(E) range.
        if (s.pointwise) {
            bounds = {};
            for (int id : std::as_const(active)) {
                const auto &src = sources[id];
                for (const auto &crystal : src.crystals) {
                    if (!src.selected(crystal))
                        continue;
                    const auto range = coverage(src, crystal, true, out.energy);
                    bounds.add(range.low);
                    bounds.add(range.high);
                }
            }
        }
        const double origin = edgeOrigin(std::move(phases), bounds.low, s.width);
        s.lower = origin + std::floor(snap((bounds.low - origin) / s.width)) * s.width;
        s.upper =
            std::max(s.lower + s.width, origin + std::ceil(snap((bounds.high - origin) / s.width)) * s.width);
    }
    const double count = std::ceil(snap((s.upper - s.lower) / s.width));
    if (!(count >= 1. && count <= maxBins && count * out.energy.size() <= 5000000.))
        fail(tr("分箱过多。请减少 q 范围或增大步长（最多 4096 箱、500 万个网格点）。"));
    out.bins.resize(int(count));
    for (int j = 0; j < out.bins.size(); ++j) {
        auto &b = out.bins[j];
        b.low = s.lower + j * s.width;
        b.high = j + 1 == out.bins.size() ? s.upper : s.lower + (j + 1) * s.width;
        b.cells.resize(out.energy.size());
    }
}

// Welford's second moment is kept in spread until all contributors arrive.
void contribute(Cell &v, double y, double q, int n) {
    if (n == 1) {
        v.measured = y;
        v.effectiveQ = q;
        v.spread = 0.;
    } else {
        const double delta = y - v.measured;
        v.measured += delta / n;
        v.effectiveQ += (q - v.effectiveQ) / n;
        v.spread += delta * (y - v.measured);
    }
    if (!std::isfinite(v.measured) || !std::isfinite(v.spread))
        fail(tr("强度或离散度超出数值范围，请检查倍率。"));
}

void accumulate(Result &out, const Source &src, int id, double step, qsizetype &profiles,
                const std::atomic_bool &stop) {
    const auto &s = out.options;
    const double factor = src.input.scale / (s.perScan ? src.summedScans : 1);
    struct Row {
        int index;
        const Crystal *crystal;
        const QVector<double> *y;
        int fixedBin;
        int previous = -1;
    };
    QVector<Row> rows;
    for (int j = 0; j < src.crystals.size(); ++j) {
        const auto &c = src.crystals[j];
        if (!src.selected(c))
            continue;
        const auto &y = s.signal == Signal::Corrected ? c.corrected : c.intensity;
        if (y.size() != src.energy.size())
            fail(tr("%1 · %2 缺少所选强度列或数据长度错误。").arg(src.name, c.label));
        const int fixed = out.indexOf(c.q);
        if (s.pointwise || fixed >= 0)
            rows.append({j, &c, &y, fixed});
    }
    struct Group {
        int n = 0;
        double mean = 0., q = 0.;
        Part *part = nullptr;
    };
    QVector<Group> groups(out.bins.size());
    QVector<int> touched;
    for (qsizetype e = 0; e < out.energy.size(); ++e) {
        if (e % 128 == 0)
            ImageUtil::cancel(stop);
        const double x = out.energy.at(e);
        const auto loc = bracket(src.energy, x, step);
        for (auto &r : rows) {
            const double q = s.pointwise ? r.crystal->qAt(x) : r.crystal->q;
            const int k = s.pointwise ? out.indexOf(q) : r.fixedBin;
            if (k < 0)
                continue;
            auto &b = out.bins[k];
            auto &v = b.cells[e];
            v.occupied = true;
            const double value = loc.sample(*r.y);
            if (!std::isfinite(value))
                continue;
            const double intensity = value * factor;
            auto &group = groups[k];
            if (!group.part) {
                profiles += out.energy.size();
                if (profiles > 20000000)
                    fail(tr("分状态预览过大，请增大分箱宽度或能量步长。"));
                group.part = &b.parts[id];
                group.part->profile.fill(NAN, out.energy.size());
            }
            if (r.previous != k) {
                if (r.previous < 0)
                    ++out.usedCrystals;
                group.part->members.insert(r.index);
                r.previous = k;
            }
            if (!group.n)
                touched.append(k);
            ++group.n;
            group.mean += (intensity - group.mean) / group.n;
            group.q += (q - group.q) / group.n;
            if (!std::isfinite(group.mean))
                fail(tr("强度超出数值范围，请检查倍率。"));
            if (std::isnan(b.minQ) || q < b.minQ)
                b.minQ = q;
            if (std::isnan(b.maxQ) || q > b.maxQ)
                b.maxQ = q;
            ++v.crystals;
            if (!s.equalSettings)
                contribute(v, intensity, q, v.crystals);
        }
        for (const int k : std::as_const(touched)) {
            auto &group = groups[k];
            auto &v = out.bins[k].cells[e];
            group.part->profile[e] = group.mean;
            ++v.settings;
            if (s.equalSettings)
                contribute(v, group.mean, group.q, v.settings);
            group.n = 0;
            group.mean = group.q = 0.;
        }
        touched.clear();
    }
}

void fillGaps(Result &out, const std::atomic_bool &stop) {
    // Only bridge completely unoccupied runs between original measurements.
    // An invalid intensity in an occupied bin is not a missing q setting.
    for (qsizetype e = 0; e < out.energy.size(); ++e) {
        if (e % 128 == 0)
            ImageUtil::cancel(stop);
        int left = -1;
        for (int k = 0; k < out.bins.size(); ++k) {
            const auto &right = out.bins.at(k).cells.at(e);
            if (!right.occupied)
                continue;
            if (!right.crystals) {
                left = -1;
                continue;
            }
            if (left >= 0 && k > left + 1 && k - left - 1 <= out.options.maxGap) {
                const auto &a = out.bins.at(left).cells.at(e);
                for (int j = left + 1; j < k; ++j) {
                    auto &bin = out.bins[j];
                    const double t = (bin.center() - a.effectiveQ) / (right.effectiveQ - a.effectiveQ);
                    if (t > 0. && t < 1.)
                        bin.cells[e].estimate = (1. - t) * a.measured + t * right.measured;
                }
            }
            left = k;
        }
    }
}
} // namespace

bool Crystal::hasGeometry() const {
    return std::isfinite(analyzerKev) && analyzerKev > 0. && angleDeg >= 0. && angleDeg <= 180.;
}
double Crystal::qAt(double lossEv) const {
    return AnalyzerGeometry::momentumTransfer(angleDeg * pi / 180.,
                                              AnalyzerGeometry::waveNumber(analyzerKev + lossEv / 1000.),
                                              AnalyzerGeometry::waveNumber(analyzerKev));
}
bool Source::selected(const Crystal &c) const {
    return input.enabled && c.issue.isEmpty() && !input.excluded.contains(c.label);
}
int Result::indexOf(double q) const {
    const auto &s = options;
    const double tol = 1.e-10 * s.width;
    if (!std::isfinite(q) || q < s.lower - tol || q > s.upper + tol || bins.isEmpty())
        return -1;
    return std::clamp(int(std::floor(snap((q - s.lower) / s.width))), 0, int(bins.size()) - 1);
}
Result merge(const QVector<Source> &sources, Settings options, const std::atomic_bool &stop) {
    ImageUtil::cancel(stop);
    Result out;
    out.options = options;
    QVector<int> active;
    QVector<double> steps(sources.size());
    initialise(out, sources, active, steps);
    qsizetype profiles = 0;
    for (const int id : std::as_const(active))
        accumulate(out, sources[id], id, steps[id], profiles, stop);
    if (!out.usedCrystals)
        fail(tr("当前能区和 q 范围内没有有效强度。"));
    if (options.maxGap > 0)
        fillGaps(out, stop);
    for (int k = 0; k < out.bins.size(); ++k) {
        auto &b = out.bins[k];
        ImageUtil::cancel(stop);
        int invalid = 0;
        for (const auto &part : std::as_const(b.parts))
            b.crystals += int(part.members.size());
        for (auto &v : b.cells) {
            if (v.crystals) {
                const int n = options.equalSettings ? v.settings : v.crystals;
                v.spread = n > 1 ? std::sqrt(std::max(0., v.spread) / (n - 1)) : NAN;
                ++b.measured;
                b.meanQ = b.measured == 1 ? v.effectiveQ : b.meanQ + (v.effectiveQ - b.meanQ) / b.measured;
                b.overlaps += v.crystals > 1;
                b.crossSetting += v.settings > 1;
            } else if (v.occupied)
                ++invalid;
            else if (std::isfinite(v.estimate))
                ++b.estimated;
        }
        out.overlapping += b.overlaps > 0;
        out.estimated += b.estimated > 0;
        out.missing += !b.measured;
        if (b.measured < out.energy.size()) {
            const auto kind = b.measured ? Gap::Partial : invalid ? Gap::Invalid : Gap::Uncovered;
            if (out.gaps.isEmpty() || out.gaps.last().kind != kind || out.gaps.last().lastBin != k - 1)
                out.gaps.append(Gap{kind, k, k});
            auto &gap = out.gaps.last();
            gap.lastBin = k;
            gap.missing += int(out.energy.size()) - b.measured;
            gap.invalid += invalid;
            gap.estimated += b.estimated;
        }
    }
    return out;
}
} // namespace QMerge
