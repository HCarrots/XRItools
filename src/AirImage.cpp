#include "AirImage.h"
#include "AirFrame.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace AirImage {
namespace {
using Values = std::vector<double>;
using Mask = std::vector<unsigned char>;
constexpr double nanValue = std::numeric_limits<double>::quiet_NaN();
constexpr double filterSigma = 1.6;
constexpr int filterRadius = 5;

void check(const std::atomic_bool *cancel) {
    if (cancel && cancel->load(std::memory_order_relaxed))
        throw std::runtime_error("Cancelled");
}

double median(Values &v) {
    if (v.empty())
        return 0.;
    auto mid = v.begin() + v.size() / 2;
    std::nth_element(v.begin(), mid, v.end());
    return *mid;
}

// Summed moments let us fit a tilted plane at every pixel without a dense
// least-squares solve per window. Re-centering at the mean of the usable
// samples avoids an edge bias when the window or spot mask is asymmetric.
struct Moments {
    double n = 0., x = 0., y = 0., xx = 0., yy = 0., xy = 0., z = 0., xz = 0., yz = 0.;
    Moments operator+(const Moments &b) const {
        return {n + b.n, x + b.x, y + b.y, xx + b.xx, yy + b.yy, xy + b.xy, z + b.z, xz + b.xz, yz + b.yz};
    }
    Moments operator-(const Moments &b) const {
        return {n - b.n, x - b.x, y - b.y, xx - b.xx, yy - b.yy, xy - b.xy, z - b.z, xz - b.xz, yz - b.yz};
    }
    double at(double u, double v) const {
        const double a = xx - x * x / n, b = xy - x * y / n, c = yy - y * y / n;
        const double d = xz - x * z / n, e = yz - y * z / n;
        const double det = a * c - b * b;
        if (det <= 1e-8 * (a + c) * (a + c))
            return z / n;
        return z / n + ((u - x / n) * (c * d - b * e) + (v - y / n) * (a * e - b * d)) / det;
    }
};

void plane(const double *counts, const Mask &mask, Result &out, int radius, double fallback,
           const std::atomic_bool *cancel) {
    const int width = out.width, height = out.height, stride = width + 1;
    std::vector<Moments> integral(stride * (height + 1));
    for (int y = 0; y < height; ++y) {
        check(cancel);
        Moments row;
        for (int x = 0; x < width; ++x) {
            const int p = y * width + x;
            if (!mask[p]) {
                const double u = x, v = y, z = counts[p];
                row = row + Moments{1., u, v, u * u, v * v, u * v, z, u * z, v * z};
            }
            integral[(y + 1) * stride + x + 1] = integral[y * stride + x + 1] + row;
        }
    }
    out.fallbackCount = 0;
    for (int y = 0; y < height; ++y) {
        check(cancel);
        for (int x = 0; x < width; ++x) {
            double fit = fallback;
            for (int r = radius;; r *= 2) {
                const int l = std::max(0, x - r), t = std::max(0, y - r);
                const int h = std::min(width, x + r + 1), b = std::min(height, y + r + 1);
                const auto local = integral[b * stride + h] - integral[t * stride + h] -
                                   integral[b * stride + l] + integral[t * stride + l];
                if (local.n >= std::max(9., .15 * (h - l) * (b - t))) {
                    fit = local.at(x, y);
                    break;
                }
                if (r == radius)
                    ++out.fallbackCount;
                if (l == 0 && t == 0 && h == width && b == height)
                    break;
            }
            out.background[y * width + x] = std::max(0., fit);
        }
    }
}

// Normalized convolution excludes defective pixels and adjusts the effective
// noise bandwidth at detector edges. Only this detection/display copy is
// smoothed. The exported signed difference is always raw minus background.
Values smooth(const Values &v, const Mask &bad, int width, int height, Values *bandwidth,
              const std::atomic_bool *cancel) {
    struct Sample {
        double sum = 0., weight = 0., square = 0.;
    };
    double kernel[filterRadius + 1];
    for (int i = 0; i <= filterRadius; ++i)
        kernel[i] = std::exp(-.5 * i * i / (filterSigma * filterSigma));
    std::vector<Sample> rows(v.size());
    for (int y = 0; y < height; ++y) {
        check(cancel);
        for (int x = 0; x < width; ++x) {
            auto &s = rows[y * width + x];
            for (int i = std::max(0, x - filterRadius); i <= std::min(width - 1, x + filterRadius); ++i) {
                const int p = y * width + i;
                if (bad[p])
                    continue;
                const double k = kernel[std::abs(x - i)];
                s.sum += k * v[p];
                s.weight += k;
                s.square += k * k;
            }
        }
    }
    Values blurred(v.size());
    for (int y = 0; y < height; ++y) {
        check(cancel);
        for (int x = 0; x < width; ++x) {
            const int p = y * width + x;
            Sample s;
            for (int j = std::max(0, y - filterRadius); j <= std::min(height - 1, y + filterRadius); ++j) {
                const double k = kernel[std::abs(y - j)];
                const auto &r = rows[j * width + x];
                s.sum += k * r.sum;
                s.weight += k * r.weight;
                s.square += k * k * r.square;
            }
            blurred[p] = s.weight > 0 ? s.sum / s.weight : 0.;
            if (bandwidth)
                (*bandwidth)[p] = s.weight > 0 ? std::sqrt(s.square) / s.weight : 1.;
        }
    }
    return blurred;
}

void protect(Mask &mask, const Values &score, int width, int height, int guard, double threshold) {
    // Dilate horizontal runs of positive candidates, preserving an extra
    // circular margin around faint tails without masking the whole detector.
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (score[y * width + x] < threshold)
                continue;
            int last = x;
            while (last + 1 < width && score[y * width + last + 1] >= threshold)
                ++last;
            for (int j = std::max(0, y - guard); j <= std::min(height - 1, y + guard); ++j) {
                const int d = int(std::sqrt(guard * guard - (j - y) * (j - y)));
                auto line = mask.begin() + j * width;
                std::fill(line + std::max(0, x - d), line + std::min(width, last + d + 1),
                          static_cast<unsigned char>(1));
            }
            x = last;
        }
    }
}

void collectSpots(Result &out, const Values &score, double threshold, const Values *baseline = nullptr) {
    const int width = out.width, height = out.height;
    std::vector<int> candidates;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const int p = y * width + x;
            if (score[p] < threshold || out.invalid[p])
                continue;
            bool peak = true;
            for (int j = std::max(0, y - 2); peak && j <= std::min(height - 1, y + 2); ++j)
                for (int i = std::max(0, x - 2); i <= std::min(width - 1, x + 2); ++i) {
                    const int q = j * width + i;
                    if (!out.invalid[q] && (score[q] > score[p] || (score[q] == score[p] && q < p))) {
                        peak = false;
                        break;
                    }
                }
            if (peak)
                candidates.push_back(p);
        }
    std::sort(candidates.begin(), candidates.end(),
              [&](int a, int b) { return score[a] == score[b] ? a < b : score[a] > score[b]; });
    Mask taken(score.size());
    for (int p : candidates) {
        if (taken[p])
            continue;
        const int x = p % width, y = p / width;
        const double floor = baseline ? (*baseline)[p] : 0.;
        double mass = 0., u = 0., v = 0.;
        for (int j = std::max(0, y - 10); j <= std::min(height - 1, y + 10); ++j)
            for (int i = std::max(0, x - 10); i <= std::min(width - 1, x + 10); ++i) {
                const int q = j * width + i;
                const int r2 = (i - x) * (i - x) + (j - y) * (j - y);
                if (r2 <= 100)
                    taken[q] = 1;
                if (r2 > 49 || out.invalid[q])
                    continue;
                const double weight = std::max(0., out.preview[q] - floor);
                mass += weight;
                u += i * weight;
                v += j * weight;
            }
        if (mass > 0.)
            out.spots.push_back({u / mass, v / mass, out.preview[p] - floor, score[p]});
    }
}

double inspectCounts(Result &out, const double *counts, const std::atomic_bool *cancel) {
    check(cancel);
    const int width = out.width, height = out.height;
    const int n = width * height;
    out.invalid.assign(n, 0);
    Values values, differences;
    values.reserve(n);
    differences.reserve(2 * n);
    for (int y = 0; y < height; ++y) {
        check(cancel);
        for (int x = 0; x < width; ++x) {
            const int p = y * width + x;
            const double z = counts[p];
            if (!std::isfinite(z) || z < 0.) {
                out.invalid[p] = 1;
                continue;
            }
            if (x && !out.invalid[p - 1])
                differences.push_back(std::abs(z - counts[p - 1]));
            if (y && !out.invalid[p - width])
                differences.push_back(std::abs(z - counts[p - width]));
            values.push_back(z);
        }
    }
    if (values.empty())
        throw std::invalid_argument("No valid detector counts");
    const double typical = median(values);
    out.noise = std::max(std::sqrt(typical), median(differences) / .95387255);
    // Isolated zeros inside a high-count field are inappropriate fit samples.
    // Preserve genuine zeros in sparse data and preserve all raw counts.
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const int p = y * width + x;
            if (out.invalid[p] || (counts[p] > 0. && counts[p] < typical + 10. * out.noise))
                continue;
            const int l = std::max(0, x - 1), r = std::min(width - 1, x + 1);
            const int t = std::max(0, y - 1), b = std::min(height - 1, y + 1);
            int high = 0, valid = 0;
            double highest = 0.;
            for (int j = t; j <= b; ++j)
                for (int i = l; i <= r; ++i) {
                    const double z = counts[j * width + i];
                    if ((i == x && j == y) || !std::isfinite(z) || z < 0.)
                        continue;
                    high += (z >= 25.);
                    ++valid;
                    highest = std::max(highest, z);
                }
            if (valid && ((counts[p] == 0. && high * 2 > valid) ||
                          counts[p] > 2. * highest + 10. * std::sqrt(highest + 1.)))
                out.invalid[p] = 1;
        }
    out.invalidCount = int(std::count(out.invalid.begin(), out.invalid.end(), 1));
    out.excluded = out.invalid;
    return typical;
}
} // namespace

Result estimate(const double *counts, int width, int height, Parameters options,
                const std::atomic_bool *cancel) {
    if (options.method != Method::SumPlane || !counts || width < 4 || height < 4 || width > 2048 ||
        height > 2048 || options.radius < 4 || options.radius > 128 || options.guard < 0 ||
        options.guard > 32 || !(options.threshold >= 2. && options.threshold <= 30.))
        throw std::invalid_argument("Invalid detector image or background parameters");
    Result out;
    out.width = width;
    out.height = height;
    const int n = width * height;
    const double typical = inspectCounts(out, counts, cancel);
    out.net.resize(n);
    out.background.resize(n);
    Values bandwidth(n), score(n);
    const double extraVariance = std::max(0., out.noise * out.noise - typical);
    for (int pass = 0; pass < 3; ++pass) {
        plane(counts, out.excluded, out, options.radius, typical, cancel);
        if (pass == 2)
            out.background = smooth(out.background, Mask(n), width, height, nullptr, cancel);
        for (int p = 0; p < n; ++p)
            out.net[p] = std::isfinite(counts[p]) ? counts[p] - out.background[p] : nanValue;
        out.preview = smooth(out.net, out.invalid, width, height, &bandwidth, cancel);
        for (int p = 0; p < n; ++p) {
            const double uncertainty = std::sqrt(out.background[p] + extraVariance + .5) * bandwidth[p];
            score[p] = out.preview[p] / uncertainty;
        }
        if (pass != 2) {
            out.excluded = out.invalid;
            protect(out.excluded, score, width, height, options.guard, options.threshold);
        }
    }
    out.excludedCount = int(std::count(out.excluded.begin(), out.excluded.end(), 1));
    check(cancel);
    collectSpots(out, score, options.threshold);
    return out;
}

Result FrameReducer::finish(const double *rawSum, double threshold, const std::atomic_bool *cancel) && {
    if (sum_.frames.empty() || !rawSum || !(threshold >= 2. && threshold <= 30.))
        throw std::invalid_argument("Missing detector frames or invalid threshold");
    auto &out = sum_;
    const double typical = inspectCounts(out, rawSum, cancel);
    out.excludedCount = out.invalidCount;
    detail::finishMarkers(out, rawSum, typical, threshold, cancel);
    return std::move(out);
}

double detail::inspectSum(Result &out, const double *counts, const std::atomic_bool *cancel) {
    return inspectCounts(out, counts, cancel);
}

std::vector<double> detail::locator(const Result &out, const double *counts, const std::atomic_bool *cancel) {
    return smooth(Values(counts, counts + out.width * out.height), out.invalid, out.width, out.height,
                  nullptr, cancel);
}

void detail::finishMarkers(Result &out, const double *rawSum, double typical, double threshold,
                           const std::atomic_bool *cancel, const std::vector<double> *locatorInput) {
    const int w = out.width, h = out.height, n = w * h;
    Values bandwidth(n), score(n), ring(n);
    const auto &input = locatorInput ? *locatorInput : out.net;
    out.preview = smooth(input, out.invalid, w, h, &bandwidth, cancel);

    // A flat dark channel can leave the entire pedestal intact. Score markers
    // relative to a surrounding ring, never feed this into the net image.
    const double extra = std::max(0., out.noise * out.noise - typical);
    for (int y = 0; y < h; ++y) {
        check(cancel);
        for (int x = 0; x < w; ++x) {
            const int p = y * w + x;
            if (out.invalid[p] || out.preview[p] <= 0.)
                continue;
            double raw = 0., net = 0.;
            int used = 0;
            for (int j = std::max(0, y - 15); j <= std::min(h - 1, y + 15); ++j)
                for (int i = std::max(0, x - 15); i <= std::min(w - 1, x + 15); ++i) {
                    const int q = j * w + i;
                    const int rr = (x - i) * (x - i) + (y - j) * (y - j);
                    if (rr < 100 || rr > 225 || out.invalid[q])
                        continue;
                    net += input[q];
                    raw += rawSum[q];
                    ++used;
                }
            if (used < 16)
                continue;
            ring[p] = net / used;
            const double variance = (raw / used + extra + .5) * (bandwidth[p] * bandwidth[p] + 1. / used);
            score[p] = (out.preview[p] - ring[p]) / std::sqrt(variance);
        }
    }
    check(cancel);
    collectSpots(out, score, threshold, &ring);
}
} // namespace AirImage
