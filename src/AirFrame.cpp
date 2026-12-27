#include "AirFrame.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <string>

namespace AirImage {
namespace {
using Values = std::vector<double>;

struct Grid {
    int w, h;
    const std::atomic_bool *cancel;

    void check() const {
        if (cancel && cancel->load(std::memory_order_relaxed))
            throw std::runtime_error("Cancelled");
    }

    // Only the intersection with the real detector contributes at an edge.
    template <typename Pixel> Values mean(int r, Pixel pixel) const {
        const int stride = w + 1;
        Values integral(stride * (h + 1)), out(w * h);
        for (int y = 0; y < h; ++y) {
            check();
            double row = 0.;
            for (int x = 0; x < w; ++x) {
                row += pixel(y * w + x);
                integral[(y + 1) * stride + x + 1] = row + integral[y * stride + x + 1];
            }
        }
        for (int y = 0; y < h; ++y) {
            check();
            const int t = std::max(0, y - r), b = std::min(h, y + r + 1);
            for (int x = 0; x < w; ++x) {
                const int l = std::max(0, x - r), u = std::min(w, x + r + 1);
                out[y * w + x] = (integral[b * stride + u] - integral[t * stride + u] -
                                  integral[b * stride + l] + integral[t * stride + l]) /
                                 ((b - t) * (u - l));
            }
        }
        return out;
    }

    // Separable sliding minimum. Every sample enters and leaves the queue once.
    Values dark(const double *signal) const {
        constexpr int r = FrameReducer::patchRadius;
        Values tmp(w * h), result(w * h);
        std::vector<int> queue(std::max(w, h));
        const auto line = [&](const double *in, double *out, int n, int step) {
            check();
            int first = 0, last = 0, j = 0;
            for (int i = 0; i < n; ++i) {
                for (; j < n && j <= i + r; ++j) {
                    while (last > first && in[queue[last - 1] * step] >= in[j * step])
                        --last;
                    queue[last++] = j;
                }
                if (queue[first] < i - r)
                    ++first;
                out[i * step] = in[queue[first] * step];
            }
        };
        for (int y = 0; y < h; ++y)
            line(signal + w * y, tmp.data() + w * y, w, 1);
        for (int x = 0; x < w; ++x)
            line(tmp.data() + x, result.data() + x, h, w);
        return result;
    }

    // He, Sun & Tang, ECCV 2010, Eqs. 5, 6, 8 and Fig. 10. Working in count
    // units with epsilon multiplied by peak^2 is equivalent to guidance in [0,1].
    void refine(const double *guide, double peak, Values &transmission) const {
        constexpr int r = FrameReducer::guideRadius;
        const double eps = FrameReducer::epsilon * peak * peak;
        auto u = mean(r, [&](int i) { return guide[i]; });
        auto b = mean(r, [&](int i) { return transmission[i]; });
        auto a = mean(r, [&](int i) { return guide[i] * transmission[i]; });
        auto variance = mean(r, [&](int i) { return guide[i] * guide[i]; });
        for (int i = 0; i < w * h; ++i) {
            a[i] = (a[i] - u[i] * b[i]) / (std::max(0., variance[i] - u[i] * u[i]) + eps);
            b[i] -= a[i] * u[i];
        }
        u = mean(r, [&](int i) { return a[i]; });
        variance = mean(r, [&](int i) { return b[i]; });
        for (int i = 0; i < w * h; ++i)
            transmission[i] = std::clamp(u[i] * guide[i] + variance[i], 0., 1.);
    }

    // XRI low-count option only. The minimum of noisy local means is biased
    // low. Estimate one offset on the square-root scale from same-frame tiles.
    // A median limits the influence of a minority of spot-bearing tiles.
    double offset(const double *counts, const Values &background) const {
        constexpr int side = FrameReducer::tileSide;
        Values shifts;
        for (int y = 0; y < h; y += side) {
            check();
            const int b = std::min(h, y + side);
            for (int x = 0; x < w; x += side) {
                const int u = std::min(w, x + side);
                double raw = 0., base = 0.;
                for (int j = y; j < b; ++j)
                    for (int i = x; i < u; ++i) {
                        raw += counts[j * w + i];
                        base += background[j * w + i];
                    }
                shifts.push_back((std::sqrt(raw) - std::sqrt(base)) / std::sqrt((b - y) * (u - x)));
            }
        }
        auto mid = shifts.begin() + shifts.size() / 2;
        std::nth_element(shifts.begin(), mid, shifts.end());
        return shifts.size() % 2 ? *mid : .5 * (*mid + *std::max_element(shifts.begin(), mid));
    }
};

double airlight(const double *input, const Values &dark, bool allZero) {
    const int n = int(dark.size()), k = (n + 999) / 1000;
    // The top 0.1% of the dark channel, ties in detector order.
    if (allZero)
        return *std::max_element(input, input + k);
    std::vector<int> indices(n);
    std::iota(indices.begin(), indices.end(), 0);
    std::nth_element(indices.begin(), indices.begin() + k, indices.end(),
                     [&](int a, int b) { return dark[a] == dark[b] ? a < b : dark[a] > dark[b]; });
    double peak = 0.;
    for (int i = 0; i < k; ++i)
        peak = std::max(peak, input[indices[i]]);
    return peak;
}
} // namespace

FrameReducer::FrameReducer(Method method) : method_(method) {
    if (method != Method::FrameDark && method != Method::FrameRateDark)
        throw std::invalid_argument("Expected a frame-wise dark-channel method");
}

void FrameReducer::add(std::uint64_t index, const double *counts, int width, int height,
                       const std::atomic_bool *cancel) {
    if (!counts || width < 4 || height < 4 || width > 2048 || height > 2048)
        throw std::invalid_argument("Expected a detector image between 4 x 4 and 2048 x 2048");
    const Grid grid{width, height, cancel};
    grid.check();
    const bool low = method_ == Method::FrameRateDark;
    const int n = width * height;
    if (sum_.frames.empty()) {
        sum_.width = width;
        sum_.height = height;
        sum_.background.assign(n, 0.);
        sum_.net.assign(n, 0.);
        if (!low)
            sum_.radiance.assign(n, 0.);
    } else if (width != sum_.width || height != sum_.height) {
        throw std::invalid_argument("Detector size changed within the stack");
    }
    FrameInfo info;
    info.index = index;
    double peak = 0.;
    for (int i = 0; i < n; ++i) {
        if (!std::isfinite(counts[i]) || counts[i] < 0.)
            throw std::invalid_argument("Dark channel requires finite non-negative counts in frame " +
                                        std::to_string(index));
        peak = std::max(peak, counts[i]);
        info.input += counts[i];
        info.zeros += counts[i] == 0.;
    }

    Values rates;
    if (low)
        rates = grid.mean(rateRadius, [&](int i) { return counts[i]; });
    const double *signal = low ? rates.data() : counts;
    auto transmission = grid.dark(signal);
    info.darkZeros = int(std::count(transmission.begin(), transmission.end(), 0.));
    const bool noDarkSignal = info.darkZeros == n;
    info.airlight = airlight(signal, transmission, noDarkSignal);
    // Single-channel version of He, Sun & Tang, CVPR 2009. A flat zero
    // dark channel gives t=1, invariant under either refinement. This also
    // covers all-zero frames without dividing by zero or dropping the frame.
    if (noDarkSignal) {
        for (int p = 0; p < n; ++p) {
            sum_.net[p] += counts[p];
            if (!low)
                sum_.radiance[p] += counts[p];
        }
        info.residual = info.input;
        sum_.frames.push_back(info);
        return;
    }
    for (double &value : transmission)
        value = 1. - omega * value / info.airlight;
    grid.refine(counts, peak, transmission);
    info.meanTransmission = std::accumulate(transmission.begin(), transmission.end(), 0.) / n;
    Values background(n);
    for (int p = 0; p < n; ++p)
        background[p] = info.airlight * (1. - transmission[p]);
    if (low)
        info.rootOffset = grid.offset(counts, background);

    // Subtract in the original, unsmoothed frame. Do not clamp a negative
    // residual or multiply it by inverse transmission before summation.
    grid.check();
    for (int p = 0; p < n; ++p) {
        double estimate = background[p];
        if (low && estimate > 0.) {
            const double root = std::max(0., std::sqrt(estimate) + info.rootOffset);
            estimate = root * root;
        }
        const double net = counts[p] - estimate;
        sum_.net[p] += net;
        sum_.background[p] += estimate;
        info.estimated += estimate;
        info.residual += net;
        if (!low)
            sum_.radiance[p] +=
                (counts[p] - info.airlight) / std::max(tFloor, transmission[p]) + info.airlight;
    }
    sum_.frames.push_back(info);
}
} // namespace AirImage
