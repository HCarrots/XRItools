#include "AirLearning.h"
#include "AirFrame.h"
#include <Eigen/Cholesky>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace AirImage {
namespace {
using Values = std::vector<double>;
using Mask = std::vector<unsigned char>;
constexpr int directions = 16;
constexpr double pi = 3.14159265358979323846;
constexpr std::size_t stackBudget = 128 * 1024 * 1024;
constexpr int features = int(std::tuple_size_v<AirWeights>);
using Vector = Eigen::Matrix<double, features, 1>;

void check(const std::atomic_bool *cancel) {
    if (cancel && cancel->load(std::memory_order_relaxed))
        throw std::runtime_error("Cancelled");
}

struct Point {
    int x = 0, y = 0;
};
struct Pair {
    Point a, b;
    double weight;
};
using Stencil = std::vector<Pair>;

// The origin of the circular hole is (0, 0). Find detector pixels just
// OUTSIDE it, on either side of the pixel (x,y) being predicted. Training
// and inference share the same stencils, including asymmetric edge chords.
Stencil chords(int x, int y, int radius) {
    Stencil result;
    const int count = radius ? directions : 4;
    for (int k = 0; k < count; ++k) {
        const double dx = std::cos(pi * k / count), dy = std::sin(pi * k / count);
        auto end = [&](int side) {
            Point p;
            for (int r = 1;; ++r) {
                p = {int(std::round(r * dx)) * side, int(std::round(r * dy)) * side};
                const int u = x + p.x, v = y + p.y;
                if (u * u + v * v > radius * radius)
                    return p;
            }
        };
        const auto a = end(1), b = end(-1);
        const double da = std::hypot(a.x, a.y), db = std::hypot(b.x, b.y);
        result.push_back({a, b, db / (da + db)});
    }
    return result;
}

// A narrow ridge can be very bright while continuing in both directions.
// Require contrast along its strongest axis as well as a local maximum.
std::vector<Point> findCores(const Result &out, const double *sum, double threshold,
                             const std::atomic_bool *cancel) {
    const int w = out.width, h = out.height;
    const auto sm = detail::locator(out, sum, cancel);
    const auto ring = chords(0, 0, std::min(8, std::min(w, h) / 4));
    std::vector<Point> cores;
    for (int y = 0; y < h; ++y) {
        check(cancel);
        for (int x = 0; x < w; ++x) {
            const int p = y * w + x;
            const double z = sm[p];
            if (out.invalid[p] || z <= 0.)
                continue;
            bool peak = true;
            for (int j = std::max(0, y - 6); peak && j <= std::min(h - 1, y + 6); ++j)
                for (int i = std::max(0, x - 6); i <= std::min(w - 1, x + 6); ++i) {
                    const int q = j * w + i;
                    if (sm[q] > z || (sm[q] == z && q < p)) {
                        peak = false;
                        break;
                    }
                }
            if (!peak)
                continue;
            double continuation = 0.;
            int seen = 0;
            for (const auto &line : ring) {
                double v = 0.;
                int used = 0;
                for (const auto &side : {line.a, line.b}) {
                    const int i = x + side.x, j = y + side.y;
                    if (i >= 0 && i < w && j >= 0 && j < h && !out.invalid[j * w + i]) {
                        v += sm[j * w + i];
                        ++used;
                    }
                }
                if (used) {
                    continuation = std::max(continuation, v / used);
                    ++seen;
                }
            }
            if (seen && z - continuation > std::max(.18 * z, threshold * .25 * std::sqrt(z + .5)))
                cores.push_back({x, y});
        }
    }
    return cores;
}

struct Image {
    const double *counts;
    const Mask &excluded;
    int width, height;
    double get(int x, int y) const {
        if (x < 0 || x >= width || y < 0 || y >= height || excluded[y * width + x])
            return -1.;
        return counts[y * width + x];
    }
    // All features except the optional grid template are functions of
    // explicitly unmasked neighbours. Neither the centre nor its intensity
    // enters this vector, including at image borders and detector defects.
    Vector describe(int p, const Stencil &lines, double ref, bool outer = false) const {
        const int x = p % width, y = p / width;
        double sum = 0., minSum = 0., best = 0., high = 0., low = 0., closest = 0., diff = 0.;
        double across = -1., along = -1., singles = 0.;
        int n = 0, edges = 0;
        for (std::size_t k = 0; k < lines.size(); ++k) {
            const auto &line = lines[k];
            double a = get(x + line.a.x, y + line.a.y);
            double b = get(x + line.b.x, y + line.b.y);
            // If a protected core blocks one side, a continuation on the
            // available side can still indicate a ridge at this position.
            if (outer && (a < 0.) != (b < 0.)) {
                const auto step = a >= 0. ? line.a : line.b;
                const auto remote = get(x + step.x + step.x / 2, y + step.y + step.y / 2);
                if (a < 0.)
                    a = remote;
                else
                    b = remote;
            }
            if (a < 0. || b < 0.) {
                if (std::max(a, b) >= 0.) {
                    ++edges;
                    singles += std::max(a, b);
                }
                continue;
            }
            const double v = b + (a - b) * line.weight;
            const double d = std::abs(a - b);
            if (!n || d < diff) {
                diff = d;
                closest = v;
            }
            if (!k)
                across = v;
            if (2 * k == lines.size())
                along = v;
            best = std::max(best, std::min(a, b));
            high = std::max(high, v);
            low = n ? std::min(low, v) : v;
            sum += v;
            minSum += std::min(a, b);
            ++n;
        }
        Vector row = Vector::Zero();
        if (!n) {
            row[0] = edges ? singles / edges : std::max(0., ref);
        } else {
            const double mean = sum / n;
            row.head<8>() << mean, best - mean, high - mean, low - mean, closest - mean, minSum / n - mean,
                across < 0. ? 0. : across - mean, along < 0. ? 0. : along - mean;
        }
        if (ref >= 0.)
            row[8] = ref - row[0];
        if (outer) {
            // Horizontal extensions can be both narrower and fainter than
            // the oblique fan. Compare a remote strip with its two flanks.
            // The nearest sample stays outside the blind disk.
            double total = 0., balance = 0., positive = 0.;
            int sides = 0;
            for (const int side : {-1, 1}) {
                double delta = 0.;
                int count = 0;
                for (int distance = 7; distance <= 11; ++distance) {
                    const int col = x + side * distance;
                    const double mid = get(col, y), up = get(col, y - 6), down = get(col, y + 6);
                    if (mid < 0. || (up < 0. && down < 0.))
                        continue;
                    const double base = up >= 0. && down >= 0. ? .5 * (up + down) : std::max(up, down);
                    delta += mid - base;
                    ++count;
                }
                if (!count)
                    continue;
                const double r = delta / count;
                balance = sides ? std::min(balance, r) : r;
                total += r;
                positive += std::max(0., r);
                ++sides;
            }
            if (sides) {
                row[9] = total / sides;
                row[10] = positive / sides;
                row[11] = std::max(0., balance);
            }
        }
        return row;
    }
};

struct Example {
    Vector input;
    double observed;
};

// Robust ridge regression in count units. Shrink toward linear interpolation
// on sparse frames. The second pass reduces the leverage of unidentified
// positive spots. There is no DC intercept that could fabricate a dark frame.
Vector train(const std::vector<Example> &rows) {
    Vector prior = Vector::Unit(0), beta = prior;
    if (rows.size() < LearnedFrame::minSamples)
        return prior;
    for (int iter = 0; iter < 2; ++iter) {
        Eigen::Matrix<double, features, features> gram = Eigen::Matrix<double, features, features>::Zero();
        Vector rhs = Vector::Zero();
        for (const auto &row : rows) {
            const double scale = 4. + std::max(0., row.input[0]);
            double weight = 1. / std::sqrt(scale);
            if (iter) {
                const double err = std::abs(row.observed - beta.dot(row.input));
                weight *= std::min(1., (3. * std::sqrt(scale) + .15 * scale) / std::max(1., err));
            }
            gram.selfadjointView<Eigen::Lower>().rankUpdate(row.input, weight);
            rhs += (row.observed * weight) * row.input;
        }
        const double ridge = .0005 * gram.trace() + 1.e-8;
        gram.diagonal().array() += ridge;
        beta = gram.ldlt().solve(rhs + ridge * prior);
    }
    return beta;
}

// The target can be brighter or dimmer than the repeated scan. Estimate a
// non-negative gain only on off-core, non-censored observations. Reject
// unrelated fields even when a detector has the same dimensions.
void calibrate(const Image &img, const Values &reference, double ceiling, LearnedFrame &fit) {
    double sx = 0., sy = 0., xx = 0., yy = 0., xy = 0.;
    int n = 0;
    for (int p = 0; p < img.width * img.height; ++p) {
        const double x = reference[p], y = img.counts[p];
        if (img.excluded[p] || (ceiling && (y >= ceiling || x >= ceiling)))
            continue;
        sx += x;
        sy += y;
        xy += x * y;
        xx += x * x;
        yy += y * y;
        ++n;
    }
    if (n < 64 || n * xx <= sx * sx || n * yy <= sy * sy)
        return;
    fit.gridCorrelation = (n * xy - sx * sy) / std::sqrt((n * xx - sx * sx) * (n * yy - sy * sy));
    if (fit.gridCorrelation < .65)
        return;
    double gain = xy / xx;
    for (int pass = 0; pass < 2; ++pass) {
        double a = 0., b = 0.;
        for (int p = 0; p < img.width * img.height; ++p) {
            const double x = reference[p], y = img.counts[p];
            if (img.excluded[p] || x <= 0. || (ceiling && (y >= ceiling || x >= ceiling)))
                continue;
            const double model = gain * x;
            const double weight =
                std::min(1., (3. * std::sqrt(model + 1.) + .1 * model) / std::max(1., std::abs(model - y)));
            a += weight * x * y;
            b += weight * x * x;
        }
        if (b > 0.)
            gain = a / b;
    }
    fit.gridGain = gain;
}
} // namespace

struct LearnedReducer::Impl {
    LearnedResult result;
    double typical = 0., threshold = 0.;
    std::uint64_t expected = 0;
    std::vector<Stencil> holes;
    Stencil near;
    Stencil detail = chords(0, 0, 0);
    std::vector<int> assignment, samples;
};

LearnedReducer::LearnedReducer(const double *sum, int w, int h, std::uint64_t count, Parameters p,
                               double ceiling, const std::atomic_bool *cancel)
    : impl_(std::make_unique<Impl>()) {
    if (!sum || w < 4 || h < 4 || w > 2048 || h > 2048 || count == 0 || p.guard < 0 || p.guard > 32 ||
        !(p.threshold >= 2. && p.threshold <= 30.) || !std::isfinite(ceiling) || ceiling < 0.)
        throw std::invalid_argument("Invalid detector image or learned-background settings");
    auto &m = *impl_;
    auto &[out, info] = m.result;
    m.threshold = p.threshold;
    m.expected = count;
    out.width = w;
    out.height = h;
    const int n = w * h;
    m.typical = detail::inspectSum(out, sum, cancel);
    const auto peaks = findCores(out, sum, m.threshold, cancel);
    info.protectedPeaks = int(peaks.size());
    info.ceiling = ceiling;
    info.clippedHits.resize(n);
    info.localization.resize(n);
    info.radius = std::min(4 + p.guard, std::min(w, h) / 4);
    const int r = info.radius;
    // Never learn the target from its immediate neighbours: even an
    // unmarked focus may cover several pixels on either side of the centre.
    m.near = chords(0, 0, std::min(6, r));
    out.net.resize(n);
    out.background.resize(n);
    m.assignment.assign(n, -1);
    std::vector<int> nearest(n, r * r + 1);
    for (int dy = -r; dy <= r; ++dy) {
        check(cancel);
        for (int dx = -r; dx <= r; ++dx) {
            const int d = dx * dx + dy * dy;
            if (d > r * r)
                continue;
            m.holes.push_back(chords(dx, dy, r));
            for (const auto &center : peaks) {
                const int x = center.x + dx, y = center.y + dy;
                if (x < 0 || x >= w || y < 0 || y >= h || d >= nearest[y * w + x])
                    continue;
                const int q = y * w + x;
                nearest[q] = d;
                m.assignment[q] = int(m.holes.size()) - 1;
                out.excluded[q] = 1;
            }
        }
    }
    out.excludedCount = int(std::count(out.excluded.begin(), out.excluded.end(), 1));
    // Deterministic stratified sample with no detector-stride aliasing.
    const int size = std::min(n, 8192);
    for (int i = 0; i < size; ++i) {
        const int first = int(std::int64_t(i) * n / size);
        const int last = int(std::int64_t(i + 1) * n / size);
        const int q = first + int(((unsigned(i) * 2654435761u) >> 8) % (last - first));
        if (!out.excluded[q])
            m.samples.push_back(q);
    }
    if (count <= stackBudget / (2 * sizeof(double) * n)) {
        info.backgroundFrames.resize(n * count);
        info.netFrames.resize(n * count);
    }
}

LearnedReducer::~LearnedReducer() = default;

void LearnedReducer::add(std::uint64_t index, const double *counts, int w, int h, double energy,
                         const MotionLibrary *library, const std::atomic_bool *cancel) {
    check(cancel);
    auto &m = *impl_;
    auto &[out, info] = m.result;
    if (!counts || w != out.width || h != out.height || out.frames.size() >= m.expected ||
        (library && (w != library->width || h != library->height)))
        throw std::invalid_argument("Inconsistent detector dimensions or frame count");
    FrameInfo frame;
    frame.index = index;
    LearnedFrame fit;
    fit.energyEv = energy;
    const int n = w * h;
    for (int p = 0; p < n; ++p) {
        if (!std::isfinite(counts[p]) || counts[p] < 0. || counts[p] > 1.e20)
            throw std::invalid_argument("Expected finite non-negative detector counts in frame " +
                                        std::to_string(index));
        frame.input += counts[p];
        frame.zeros += counts[p] == 0.;
        if (info.ceiling && counts[p] >= info.ceiling) {
            ++info.clippedHits[p];
            ++fit.clipped;
        }
    }
    info.clippedReadings += fit.clipped;
    if (frame.input > 0.) {
        const Image image{counts, out.excluded, w, h};
        Values reference;
        if (library && library->interpolate(energy, reference)) {
            fit.inRange = true;
            calibrate(image, reference, info.ceiling, fit);
        }
        auto ref = [&](int p) { return fit.gridGain > 0. ? fit.gridGain * reference[p] : -1.; };
        std::vector<Example> nearRows, holeRows, detailRows;
        nearRows.reserve(m.samples.size());
        holeRows.reserve(m.samples.size());
        detailRows.reserve(m.samples.size());
        for (const int p : m.samples) {
            if (info.ceiling && counts[p] >= info.ceiling)
                continue;
            const auto shape = ((unsigned(p) * 2654435761u) >> 8) % m.holes.size();
            nearRows.push_back({image.describe(p, m.near, ref(p), true), counts[p]});
            holeRows.push_back({image.describe(p, m.holes[shape], ref(p)), counts[p]});
            detailRows.push_back({image.describe(p, m.detail, ref(p)), counts[p]});
        }
        fit.samples = int(nearRows.size());
        if (fit.samples < LearnedFrame::minSamples) {
            ++info.interpolationFrames;
            fit.gridGain = 0.;
        } else if (fit.gridGain > 0.) {
            ++info.matchedFrames;
        }
        const auto local = train(nearRows), hidden = train(holeRows), locate = train(detailRows);
        std::copy_n(local.data(), features, fit.nearWeights.begin());
        std::copy_n(hidden.data(), features, fit.holeWeights.begin());
        std::copy_n(locate.data(), features, fit.locatorWeights.begin());
        const auto bounded = [&](double v) {
            return std::max(0., info.ceiling ? std::min(info.ceiling, v) : v);
        };
        for (int p = 0; p < n; ++p) {
            if (p % 4096 == 0)
                check(cancel);
            const int k = m.assignment[p];
            const auto row = image.describe(p, k < 0 ? m.near : m.holes[k], ref(p), k < 0);
            const double bg = bounded((k < 0 ? local : hidden).dot(row));
            const double net = counts[p] - bg;
            // A shorter blind distance sharpens the contrast for segmentation
            // but attenuates faint, unmarked features. Keep it out of all
            // quantitative buffers, even at negative pixels and edges.
            info.localization[p] +=
                k >= 0 ? net : counts[p] - bounded(locate.dot(image.describe(p, m.detail, ref(p))));
            out.background[p] += bg;
            out.net[p] += net;
            frame.estimated += bg;
            frame.residual += net;
            if (!info.netFrames.empty()) {
                const auto q = out.frames.size() * n + p;
                info.backgroundFrames[q] = bg;
                info.netFrames[q] = net;
            }
        }
    }
    out.frames.push_back(frame);
    info.fits.push_back(fit);
}

LearnedResult LearnedReducer::finish(const double *rawSum, const std::atomic_bool *cancel) && {
    auto &m = *impl_;
    if (!rawSum || m.result.field.frames.size() != m.expected)
        throw std::invalid_argument("Missing frames in learning pass");
    detail::finishMarkers(m.result.field, rawSum, m.typical, m.threshold, cancel,
                          &m.result.info.localization);
    return std::move(m.result);
}
} // namespace AirImage
