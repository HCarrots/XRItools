#include "RoiReference.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QLineF>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace RoiReference {
namespace {
double median(QVector<double> &values) {
    const auto middle = values.begin() + values.size() / 2;
    std::nth_element(values.begin(), middle, values.end());
    return values.size() % 2 ? *middle : (*middle + *std::max_element(values.begin(), middle)) / 2.;
}

double distance(QPointF a, QPointF b) {
    return QLineF(a, b).length();
}

struct Nearest {
    int index = -1;
    double best = std::numeric_limits<double>::infinity(), second = best;
    void visit(int candidate, double d) {
        if (d < best) {
            second = best;
            best = d;
            index = candidate;
        } else if (d < second) {
            second = d;
        }
    }
    bool ambiguous(double radius) const {
        return second <= radius && second - best < std::max(2., 0.15 * radius);
    }
};

// A single crystal cannot drag an entire module. Use the median of reciprocal
// neighbours, then refit only if at least four and a majority agree.
QPointF moduleShift(const QVector<CrystalRoi> &seeds, int start, const QVector<Spot> &spots, int radius) {
    QVector<Nearest> owner(spots.size()), nearest(CrystalRois::ModuleSize);
    for (int i = 0; i < nearest.size(); ++i) {
        const auto &seed = seeds[start + i];
        if (seed.state != RoiState::Valid)
            continue;
        for (int j = 0; j < spots.size(); ++j) {
            const auto d = distance(spots[j].center, seed.center());
            nearest[i].visit(j, d);
            owner[j].visit(i, d);
        }
    }
    QVector<QPointF> votes;
    for (int i = 0; i < nearest.size(); ++i) {
        const auto &n = nearest[i];
        if (n.index >= 0 && n.best <= std::min(40, 2 * radius) && owner[n.index].index == i)
            votes.append(spots[n.index].center - seeds[start + i].center());
    }
    if (votes.size() < 4)
        return {};
    QVector<double> xs, ys;
    for (const auto &v : votes) {
        xs.append(v.x());
        ys.append(v.y());
    }
    const QPointF center(median(xs), median(ys));
    xs.clear();
    ys.clear();
    for (const auto &v : votes)
        if (distance(v, center) <= std::min(radius, 16)) {
            xs.append(v.x());
            ys.append(v.y());
        }
    if (xs.size() < 4 || 2 * xs.size() <= votes.size())
        return {};
    return {median(xs), median(ys)};
}
} // namespace

bool load(const QString &path, const QVector<QSize> &sizes, CrystalRois &reference, QString &error) {
    error.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }
    constexpr int limit = 1024 * 1024;
    const auto bytes = file.read(limit + 1);
    if (bytes.size() > limit) {
        error = QCoreApplication::translate("RoiReference", "参考 ROI 文件过大。");
        return false;
    }
    // A scan with only one available detector can still use that part of a
    // dual-detector reference. Never scale or swap mismatched geometries.
    const auto object = QJsonDocument::fromJson(bytes).object();
    const auto dims = object.value("detector_sizes").toArray();
    const auto convention = object.value("coordinate_convention");
    if (dims.size() != 2 ||
        (!convention.isUndefined() && convention.toString().simplified().remove(' ') != "[x1,x2),[y1,y2)")) {
        error = QCoreApplication::translate("CrystalRoi", "不是支持的 XRI ROI 方案。");
        return false;
    }
    QVector<QSize> geometry;
    for (int d = 0; d < 2; ++d) {
        const auto pair = dims.at(d).toArray();
        const QSize size(pair.at(0).toInt(-1), pair.at(1).toInt(-1));
        if (!size.isValid() || (size.isEmpty() && !size.isNull()) ||
            (!sizes.value(d).isEmpty() && !size.isEmpty() && sizes[d] != size) || size.width() > 4096 ||
            size.height() > 4096) {
            error = QCoreApplication::translate("RoiReference", "参考 ROI 与 %1 的尺寸不符。")
                        .arg(SpotRoiPlan::name(d));
            return false;
        }
        geometry.append(size);
    }
    CrystalRois next;
    if (!next.restore(bytes, geometry, &error))
        return false;
    for (int i = 0; i < next.items().size(); ++i)
        if (sizes.value(i < 60 ? 0 : 1).isEmpty())
            next.clear(i);
    if (!next.count(RoiState::Valid)) {
        error = QCoreApplication::translate("RoiReference", "当前探测器没有可用的参考位置。");
        return false;
    }
    reference = std::move(next);
    return true;
}

QVector<Spot> detectedSpots(const SpotRoiPlan::Detection &detection) {
    QVector<Spot> spots;
    const auto report = detection.report["spots"].toArray();
    for (int j = 0; j < detection.centers.size(); ++j) {
        const auto values = report.at(j).toObject();
        // Older reports can omit photometry. Where available, reject sparse
        // noise before using it as evidence of a module-wide translation.
        if (values["net_counts"].isDouble()) {
            const double counts = values["integrated_counts"].toDouble();
            if (values["net_counts"].toDouble() < std::max(25., 4. * std::sqrt(std::max(0., counts))))
                continue;
        }
        spots.append({detection.centers[j], j, detection.ids[j], detection.masks[j]});
    }
    return spots;
}

QVector<Spot> localPeaks(const DataSlice &image) {
    const int w = image.width, h = image.height;
    if (image.sampled || !image.error.isEmpty() || w < 3 || h < 3 || w > 4096 || h > 4096 ||
        image.values.size() != qint64(w) * h)
        return {};
    const auto &raw = image.values;
    // Drop the largest sample in each 3 x 3 neighbourhood. A single hot
    // pixel then has no peak of its own, even on a nearly dark detector.
    QVector<float> filtered(w * h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double sum = 0., high = 0.;
            int count = 0;
            for (int v = std::max(y - 1, 0); v <= std::min(y + 1, h - 1); ++v)
                for (int u = std::max(x - 1, 0); u <= std::min(x + 1, w - 1); ++u) {
                    const double value = raw[v * w + u];
                    if (!std::isfinite(value))
                        continue;
                    high = std::max(high, value);
                    sum += std::max(0., value);
                    ++count;
                }
            if (count >= 4)
                filtered[y * w + x] = float((sum - high) / (count - 1));
        }
    struct Peak {
        QPointF center;
        double contrast;
    };
    QVector<Peak> peaks;
    QVector<double> ring;
    ring.reserve(512);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int k = y * w + x;
            const double high = filtered[k];
            if (high < 3. || !std::isfinite(high))
                continue;
            bool maximum = true;
            for (int v = std::max(0, y - 3); maximum && v <= std::min(h - 1, y + 3); ++v)
                for (int u = std::max(0, x - 3); u <= std::min(w - 1, x + 3); ++u) {
                    const int j = v * w + u;
                    if (filtered[j] > high || (filtered[j] == high && j < k)) {
                        maximum = false;
                        break;
                    }
                }
            if (!maximum)
                continue;
            ring.clear();
            for (int v = std::max(0, y - 16); v <= std::min(h - 1, y + 16); ++v)
                for (int u = std::max(0, x - 16); u <= std::min(w - 1, x + 16); ++u) {
                    const int r2 = (u - x) * (u - x) + (v - y) * (v - y);
                    const auto z = raw[v * w + u];
                    if (r2 >= 121 && r2 <= 256 && std::isfinite(z))
                        ring.append(std::max(0., z));
                }
            if (ring.size() < 12)
                continue;
            const auto upper = ring.begin() + ring.size() * 9 / 10;
            std::nth_element(ring.begin(), upper, ring.end());
            const double shoulder = *upper;
            const double background = median(ring);
            for (auto &z : ring)
                z = std::abs(z - background);
            const double noise = std::max(std::sqrt(background + 1.), 1.4826 * median(ring));
            const double contrast = high - background;
            if (contrast < std::max(4. * noise, .25 * background) ||
                (high < 1.6 * shoulder && contrast < 10. * noise))
                continue;
            // Suppress small maxima along the streaks of much brighter spots.
            bool faint = false;
            for (int v = std::max(0, y - 32); !faint && v <= std::min(h - 1, y + 32); ++v)
                for (int u = std::max(0, x - 32); u <= std::min(w - 1, x + 32); ++u)
                    if (filtered[v * w + u] > 12. * high) {
                        faint = true;
                        break;
                    }
            if (faint)
                continue;
            // Recenter the window on elongated spots. Winsorize only for
            // locating the centre. Integration still uses the original counts.
            const double floor = background + std::max(2. * noise, .16 * contrast);
            QPointF center(x, y);
            for (int iteration = 0; iteration < 4; ++iteration) {
                const auto c = center.toPoint();
                QPointF weighted;
                double mass = 0.;
                int support = 0;
                for (int v = std::max(0, c.y() - 14); v <= std::min(h - 1, c.y() + 14); ++v)
                    for (int u = std::max(0, c.x() - 14); u <= std::min(w - 1, c.x() + 14); ++u) {
                        const int dx = u - c.x(), dy = v - c.y();
                        const double z = raw[v * w + u];
                        if (dx * dx + dy * dy > 196 || !std::isfinite(z) || z <= floor)
                            continue;
                        const double weight = std::min(z - background, 2. * contrast);
                        weighted += QPointF(u, v) * weight;
                        mass += weight;
                        ++support;
                    }
                if (support < 5 || mass < 25.)
                    break;
                center = weighted / mass;
                if (center.toPoint() == c || iteration == 3) {
                    peaks.append({center, contrast});
                    break;
                }
            }
        }
    std::sort(peaks.begin(), peaks.end(),
              [](const Peak &a, const Peak &b) { return a.contrast > b.contrast; });
    QVector<Spot> spots;
    for (const auto &peak : std::as_const(peaks)) {
        if (std::none_of(spots.cbegin(), spots.cend(),
                         [&](const Spot &s) { return distance(s.center, peak.center) < 8.; }))
            spots.append({peak.center, -1, 0, {}});
        if (spots.size() == 512)
            break;
    }
    return spots;
}

QVector<Proposal> suggest(int detector, const QSize &size, const CrystalRois &current,
                          const CrystalRois &reference, const QVector<int> &rows, const QVector<Spot> &spots,
                          const Options &options) {
    if (detector < 0 || detector > 1 || size.isEmpty() || options.radius < 1 || options.radius > 64)
        return {};
    const int first = SpotRoiPlan::first(detector);
    const int end = first + SpotRoiPlan::count(detector);
    const auto &working = current.items();
    auto seeds = reference.items();
    if (!options.automatic)
        for (int i = first; i < end; ++i)
            if (working[i].state == RoiState::Valid)
                seeds[i] = working[i];

    QVector<QPointF> shifts(seeds.size() / CrystalRois::ModuleSize);
    if (options.estimateShift)
        for (int i = first; i < end; i += CrystalRois::ModuleSize)
            shifts[i / CrystalRois::ModuleSize] = moduleShift(seeds, i, spots, options.radius);
    QVector<Nearest> nearest(seeds.size()), owner(spots.size());
    for (int i = first; i < end; ++i) {
        if (seeds[i].state != RoiState::Valid)
            continue;
        const auto expected = seeds[i].center() + shifts[i / CrystalRois::ModuleSize];
        for (int j = 0; j < spots.size(); ++j) {
            const double d = distance(expected, spots[j].center);
            nearest[i].visit(j, d);
            owner[j].visit(i, d);
        }
    }

    CrystalRois staged;
    QVector<Proposal> result;
    for (int row = first; row < end; ++row) {
        if (!rows.contains(row) || working[row].state == RoiState::Invalid ||
            (options.automatic && working[row].state != RoiState::Pending))
            continue;
        auto &p = result.emplaceBack();
        p.row = row;
        p.origin = seeds[row];
        p.shift = shifts[row / CrystalRois::ModuleSize];
        const auto &n = nearest[row];
        if (p.origin.state != RoiState::Valid) {
            p.issue = QCoreApplication::translate("RoiReference", "无参考位置");
        } else if (n.index < 0 || n.best > options.radius) {
            p.issue = QCoreApplication::translate("RoiReference", "附近无可靠光斑");
        } else if (owner[n.index].index != row || n.ambiguous(options.radius) ||
                   owner[n.index].ambiguous(options.radius)) {
            p.issue = QCoreApplication::translate("RoiReference", "位置有歧义");
        } else {
            p.spot = spots[n.index];
            p.residual = n.best;
            const auto delta = (p.spot.center - p.origin.center()).toPoint();
            const bool ok = options.automatic
                                ? staged.assignMask(row, p.spot.mask, size)
                                : staged.assignGeometry(row, p.origin, size, delta, options.clip);
            if (!ok) {
                p.issue = QCoreApplication::translate("RoiReference", "超出探测器");
                continue;
            }
            const auto &target = staged.items()[row];
            if (options.automatic && !QRectF(target.rect).contains(p.spot.center)) {
                p.issue = QCoreApplication::translate("RoiReference", "质心与掩膜不符");
                continue;
            }
            if (!options.automatic && target.rect.size() != p.origin.rect.size())
                p.issue = QCoreApplication::translate("RoiReference", "边缘已裁切");
            p.target = target;
        }
    }

    // The geometric nearest-neighbour check does not establish disjointness.
    // Check the real pixels, including masks retained from earlier runs.
    for (auto &p : result) {
        if (!p.available())
            continue;
        for (int i = first; i < end; ++i) {
            if (i == p.row || working[i].state != RoiState::Valid)
                continue;
            if (working[i].sharesPixels(p.target)) {
                p.issue = QCoreApplication::translate("RoiReference", "与 %1 共用像素").arg(working[i].label);
                if (options.automatic)
                    p.target = {};
                break;
            }
        }
    }
    for (int i = 0; i < result.size(); ++i) {
        auto &a = result[i];
        if (!a.available())
            continue;
        for (int j = 0; j < i; ++j) {
            auto &b = result[j];
            if (b.available() && a.target.sharesPixels(b.target)) {
                const auto conflict = QCoreApplication::translate("RoiReference", "与 %1 共用像素");
                a.issue = conflict.arg(b.origin.label);
                b.issue = conflict.arg(a.origin.label);
            }
        }
    }
    if (options.automatic)
        for (auto &p : result)
            if (!p.issue.isEmpty())
                p.target = {};
    return result;
}
} // namespace RoiReference
