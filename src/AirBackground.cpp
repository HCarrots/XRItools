#include "AirBackground.h"
#include "Spectroscopy.h"
#include <QBitArray>
#include <QCoreApplication>
#include <QFileInfo>
#include <algorithm>
#include <numeric>
#include <utility>

namespace {
[[noreturn]] void fail(const QString &s) {
    throw std::runtime_error(s.toUtf8().constData());
}
void check(const std::atomic_bool &cancel) {
    if (cancel.load())
        fail(QCoreApplication::translate("Spectroscopy", "已取消谱学计算。"));
}

constexpr qsizetype matrixBudget = 8'000'000;
constexpr int minTiles = 4;
constexpr int minPixels = 32;
constexpr int minTilePixels = 6;

// Fit a plane over the dark tiles with weights proportional to area. Its value at
// the aperture centroid is a linear combination of the observations. Remove tiles
// with negative leverage and refit: never extrapolate from one side of an ROI.
QVector<double> interpolation(const QVector<QPointF> &centers, const QVector<int> &areas) {
    QVector<double> weights(centers.size(), 1.);
    for (;;) {
        double x = 0., y = 0., xx = 0., yy = 0., xy = 0.;
        int count = 0;
        for (int i = 0; i < centers.size(); ++i) {
            if (weights[i] <= 0)
                continue;
            const double px = centers[i].x(), py = centers[i].y(), n = areas[i];
            x += n * px;
            y += n * py;
            xx += n * px * px;
            yy += n * py * py;
            xy += n * px * py;
            ++count;
        }
        const double det = xx * yy - xy * xy;
        if (count < minTiles || det <= 1.e-10 * xx * yy)
            return {};
        const double a = (xy * y - yy * x) / det, b = (xy * x - xx * y) / det;
        bool removed = false;
        double sum = 0.;
        for (int i = 0; i < centers.size(); ++i) {
            if (weights[i] <= 0)
                continue;
            const double w = areas[i] * (1. + a * centers[i].x() + b * centers[i].y());
            if (w <= 1.e-10) {
                removed = true;
                weights[i] = 0.;
            } else {
                weights[i] = w;
                sum += w;
            }
        }
        if (removed)
            continue;
        double invArea = 0.;
        for (int i = 0; i < weights.size(); ++i) {
            weights[i] /= sum;
            invArea += weights[i] * weights[i] / areas[i];
        }
        if (invArea > 1. / minPixels)
            return {};
        return weights;
    }
}
} // namespace

void AirSettings::validate() const {
    if (!enabled())
        return;
    if (!(scale > 0. && scale <= 100.) || (mode != AirMode::DarkNmf && mode != AirMode::Blank) ||
        (mode == AirMode::DarkNmf &&
         (gap < 0 || gap > 32 || width < 3 || width > 64 || rank < 1 || rank > 3)))
        fail(QCoreApplication::translate("AirBackground", "空气本底参数超出范围。"));
    if (mode == AirMode::Blank && !QFileInfo(blankFile).isFile())
        fail(QCoreApplication::translate("AirBackground", "请选择有效的独立空气空白扫描。"));
}

QJsonObject AirSettings::metadata() const {
    if (!enabled())
        return {};
    QJsonObject obj{{"method", mode == AirMode::Blank ? "measured_blank" : "dark_patch_nmf"},
                    {"version", 1},
                    {"scale", scale}};
    if (mode == AirMode::Blank) {
        obj["blank_file"] = QFileInfo(blankFile).absoluteFilePath();
    } else {
        obj["guard_px"] = gap;
        obj["band_px"] = width;
        obj["requested_components"] = rank;
        obj["dark_quantile"] = 0.25;
        obj["reference"] = "scan-integrated tile counts; nonnegative interpolation at mask centroid";
    }
    return obj;
}

int AirEstimate::referenceSize() const {
    int n = 0;
    for (const auto &patch : patches)
        n += int(patch.pixels.size());
    return n;
}

QJsonObject AirEstimate::diagnostics() const {
    QJsonObject obj{{"applied", applied()}};
    if (!skipped.isEmpty())
        obj["reason"] = skipped;
    if (!patches.isEmpty()) {
        obj["components"] = components;
        obj["relative_residual"] = residual;
        obj["reference_pixels"] = referenceSize();
        obj["patch_count"] = patches.size();
    }
    return obj;
}

void AirSampler::prepare(const ElasticCalibration &cal, bool filtered, int detector, const AirSettings &s,
                         int frames, const std::atomic_bool &cancel) {
    m_regions.clear();
    check(cancel);
    const QSize size = cal.sizes.at(detector);
    const int w = size.width();
    const auto &active = filtered ? cal.filteredPixels : cal.pixels;
    const int start = detector == 0 ? 0 : 60, end = detector == 0 ? 60 : 75;
    const QRect bounds(QPoint(), size);
    QBitArray blocked(qsizetype(w) * size.height());
    QVector<QRect> boxes(end);
    QVector<QPointF> centers(end);
    int n = 0;
    for (int row = start; row < end; ++row) {
        if (active[row].isEmpty())
            continue;
        ++n;
        QRect box;
        QPointF center;
        for (int p : active[row]) {
            const QPoint pixel(p % w, p / w);
            box |= QRect(pixel, QSize(1, 1));
            center += pixel;
        }
        centers[row] = center / active[row].size();
        boxes[row] = box;
        // Block even excluded crystals. Using the bounding box also protects gaps
        // and holes in spectral masks from inadvertently becoming references.
        box = box.adjusted(-s.gap, -s.gap, s.gap, s.gap).intersected(bounds);
        for (int y = box.top(); y <= box.bottom(); ++y)
            blocked.fill(true, y * w + box.left(), y * w + box.right() + 1);
    }
    if (!n)
        return;
    const auto maxSide = int(std::sqrt(double(matrixBudget) / (double(n) * frames)));
    if (maxSide < 3)
        fail(QCoreApplication::translate("AirBackground", "能量点过多，空气本底矩阵超出内存限制。"));
    for (int row = start; row < end; ++row) {
        check(cancel);
        if (boxes[row].isEmpty())
            continue;
        Neighborhood region;
        region.row = row;
        region.area = int(active[row].size());
        const int halo = s.gap + s.width;
        QRect box = boxes[row].adjusted(-halo, -halo, halo, halo).intersected(bounds);
        // The standard 516 x 516 LAMBDA layout has a central gap between tiles.
        // Do not borrow counts across the gap or model a mask straddling it.
        if (!detector && size == QSize(516, 516)) {
            const QRect chip(centers[row].x() < 258 ? 0 : 260, centers[row].y() < 258 ? 0 : 260, 256, 256);
            box = chip.contains(boxes[row]) ? box.intersected(chip) : QRect{};
        }
        const int side = std::min(10, maxSide);
        const int step = std::max(4, (std::max(box.width(), box.height()) + side - 1) / side);
        for (int y = box.top(); y <= box.bottom(); y += step) {
            for (int x = box.left(); x <= box.right(); x += step) {
                Tile tile;
                for (int j = y; j < y + step && j <= box.bottom(); ++j)
                    for (int i = x; i < x + step && i <= box.right(); ++i) {
                        const int p = j * w + i;
                        if (!blocked.testBit(p)) {
                            tile.pixels.append(p);
                            tile.center += QPointF(i, j);
                        }
                    }
                if (tile.pixels.size() < minTilePixels)
                    continue;
                tile.center = tile.center / tile.pixels.size() - centers[row];
                tile.curve.resize(frames);
                region.tiles.append(std::move(tile));
            }
        }
        m_regions.append(std::move(region));
    }
}

void AirSampler::collect(int index, const double *pixels, double divisor) {
    for (auto &region : m_regions) {
        for (auto &tile : region.tiles) {
            double sum = 0.;
            for (int p : std::as_const(tile.pixels)) {
                if (pixels[p] < 0. || !std::isfinite(pixels[p]))
                    fail(QCoreApplication::translate("AirBackground",
                                                     "暗区含负值或非有限计数，请检查原始探测器数据。"));
                sum += pixels[p];
            }
            tile.counts += sum;
            tile.curve[index] = sum / divisor;
        }
    }
}

AirEstimate AirSampler::estimate(const Neighborhood &region, const SpectrumScan &scan,
                                 const std::atomic_bool &cancel) {
    AirEstimate out;
    const auto &s = scan.airSettings;
    QVector<double> levels;
    for (const auto &tile : region.tiles)
        levels.append(tile.counts / tile.pixels.size());
    if (levels.size() < minTiles) {
        out.skipped = QCoreApplication::translate("AirBackground", "可用暗区不足");
        return out;
    }

    // A single-frame minimum in sparse photon data is almost always zero. Use
    // the lower quartile of integrated counts per pixel, fixed across energy.
    std::sort(levels.begin(), levels.end());
    const double dark = levels[levels.size() / 4];
    if (!(dark > 0.)) {
        out.skipped = QCoreApplication::translate("AirBackground", "暗区计数不足或含无响应区域");
        return out;
    }
    QVector<QPointF> centers;
    QVector<int> areas, kept;
    for (int i = 0; i < region.tiles.size(); ++i) {
        const auto &tile = region.tiles[i];
        const auto n = int(tile.pixels.size());
        const double level = tile.counts / n;
        // Allow for counting statistics and a modest spatial gradient. Reject
        // unusually bright tails as well as inactive or obstructed regions.
        const double allowance = 3. * std::sqrt(dark / n);
        if (level <= 0. || level < .5 * dark - allowance || level > 1.45 * dark + allowance)
            continue;
        centers.append(tile.center);
        areas.append(n);
        kept.append(i);
    }
    const auto weights = interpolation(centers, areas);
    if (weights.isEmpty()) {
        out.skipped = QCoreApplication::translate("AirBackground", "暗区不足或仅在光斑一侧");
        return out;
    }

    // Learn nonnegative spectral shapes exclusively on the reference tiles.
    // Weight by sqrt(area) for the least-squares objective. Interpolate *loadings*,
    // not covariance scores, and never fit the target spectrum to the background.
    PixelSpectra data;
    data.energyKev = scan.energyKev;
    QVector<double> gains;
    for (int i = 0; i < kept.size(); ++i) {
        if (weights[i] <= 0.)
            continue;
        const auto &tile = region.tiles[kept[i]];
        const double root = std::sqrt(double(areas[i]));
        auto curve = tile.curve;
        for (double &v : curve)
            v /= root;
        data.intensity.append(std::move(curve));
        gains.append(weights[i] / root);
        out.patches.append({tile.pixels, weights[i]});
    }
    QVector<int> rows(gains.size());
    std::iota(rows.begin(), rows.end(), 0);
    int k = std::min(s.rank, int(data.energyKev.size()));
    auto nmf = decomposePixels(data, rows, UnmixMethod::NNMF, k, cancel);
    if (!nmf.converged && k > 1) {
        k = 1;
        nmf = decomposePixels(data, rows, UnmixMethod::NNMF, k, cancel);
    }
    if (!nmf.converged || !std::isfinite(nmf.relativeResidual)) {
        out.patches.clear();
        out.skipped = QCoreApplication::translate("AirBackground", "暗区 NMF 未收敛");
        return out;
    }
    out.residual = nmf.relativeResidual;
    out.components = k;
    out.background.fill(0., scan.energyKev.size());
    for (int i = 0; i < k; ++i) {
        const auto &loadings = nmf.loadings.at(i);
        const double factor =
            std::inner_product(gains.cbegin(), gains.cend(), loadings.cbegin(), 0.) * region.area * s.scale;
        for (int j = 0; j < out.background.size(); ++j)
            out.background[j] += factor * nmf.spectra.at(i).at(j);
    }
    for (double v : std::as_const(out.background))
        if (!std::isfinite(v) || v < 0.)
            fail(QCoreApplication::translate("AirBackground", "空气本底估计出现无效值。"));
    return out;
}

void AirSampler::finish(SpectrumScan &scan, const std::atomic_bool &cancel) const {
    for (const auto &region : m_regions) {
        check(cancel);
        scan.air[region.row] = estimate(region, scan, cancel);
    }
}

QVector<double> SpectrumScan::intensity(int row, bool useFilter) const {
    if (!air.isEmpty() && useFilter != airFiltered)
        fail(QCoreApplication::translate("AirBackground", "空气本底或积分参数已改变，请重新提取扫描谱。"));
    auto values = uncorrected(row, useFilter);
    if (air.isEmpty() || !air.at(row).applied())
        return values;
    const auto &background = air.at(row).background;
    if (values.size() != background.size())
        fail(QCoreApplication::translate("AirBackground", "本底与扫描的能量点数不一致。"));
    for (int i = 0; i < values.size(); ++i)
        values[i] -= background[i]; // Keep signed fluctuations, including negative net counts.
    return values;
}
