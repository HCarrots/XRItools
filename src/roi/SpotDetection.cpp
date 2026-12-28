#include "SpotDetection.h"
#include <QCoreApplication>
#include <QDir>
#include <QFontDatabase>
#include <QLibrary>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace SpotRoi {
namespace {
template <typename T> T median(std::vector<T> values) {
    if (values.empty())
        return T(0);
    auto middle = values.begin() + values.size() / 2;
    std::nth_element(values.begin(), middle, values.end());
    if (values.size() % 2)
        return *middle;
    return (*std::max_element(values.begin(), middle) + *middle) * T(.5);
}

// NumPy's linear interpolation for a scalar percentile on a float32 array.
// Retain float32 intermediates, including for (1 - gamma) near the upper end.
float scale998(std::vector<float> values) {
    const double index = (values.size() - 1) * (99.8 / 100.);
    const auto lo = static_cast<size_t>(index);
    const double fraction = index - lo;
    auto lower = values.begin() + lo;
    std::nth_element(values.begin(), lower, values.end());
    float result = *lower;
    if (fraction > 0.) {
        const float upper = *std::min_element(lower + 1, values.end());
        const float delta = upper - *lower;
        result = fraction >= .5 ? upper - delta * float(1. - fraction) : *lower + delta * float(fraction);
    }
    return std::max(result, 1.f);
}

int reflected(int index, int length) {
    const int period = 2 * length;
    index %= period;
    if (index < 0)
        index += period;
    return index < length ? index : period - index - 1;
}

// scipy.ndimage.gaussian_filter(root, 8): symmetric kernel truncated at
// 4 sigma, half-sample symmetric boundaries, float32 storage after each axis.
std::vector<float> localBackground(const std::vector<float> &root, int width, int height) {
    constexpr int radius = 32;
    std::array<double, radius + 1> weights{};
    double total = 0.;
    for (int k = -radius; k <= radius; ++k) {
        weights[std::abs(k)] = std::exp(-.5 * (k * k) / (8. * 8.));
        total += weights[std::abs(k)];
    }
    for (double &weight : weights)
        weight /= total;
    std::vector<float> intermediate(root.size()), output(root.size());
    const auto axis = [&](const float *src, float *dst, int length, int stride, int lines, int offset) {
        for (int i = 0; i < length; ++i) {
            std::array<int, radius + 1> left{}, right{};
            for (int k = 1; k <= radius; ++k) {
                left[k] = reflected(i - k, length) * stride;
                right[k] = reflected(i + k, length) * stride;
            }
            for (int j = 0; j < lines; ++j) {
                const auto *line = src + j * offset;
                double sum = line[i * stride] * weights[0];
                for (int k = radius; k > 0; --k)
                    sum += (double(line[left[k]]) + line[right[k]]) * weights[k];
                dst[j * offset + i * stride] = float(sum);
            }
        }
    };
    axis(root.data(), intermediate.data(), height, width, width, 1);
    axis(intermediate.data(), output.data(), width, 1, height, width);
    return output;
}

std::vector<int> positions(int length) {
    const int last = std::max(0, length - tileSize);
    std::vector<int> offsets;
    for (int pos = 0; pos < last; pos += tileSize - overlap)
        offsets.push_back(pos);
    offsets.push_back(last);
    return offsets;
}

struct Bounds {
    int left, top, right, bottom; // half open
};

Bounds bounds(const std::vector<int> &pixels, int width) {
    Bounds box{width, pixels.front() / width, 0, pixels.back() / width + 1};
    for (int pixel : pixels) {
        box.left = std::min(box.left, pixel % width);
        box.right = std::max(box.right, pixel % width + 1);
    }
    return box;
}

// The default scipy.ndimage.label structure has four neighbors. The first
// component in row-major order wins a tie, as in bincount(...).argmax().
std::vector<int> largestComponent(const float *probability, float threshold, int w, int h,
                                  int x, int y, int width) {
    std::vector<unsigned char> pending(w * h);
    for (int row = 0; row < h; ++row)
        for (int col = 0; col < w; ++col)
            pending[row * w + col] = probability[row * tileSize + col] >= threshold;
    std::vector<int> component, largest;
    const auto push = [&](int index) {
        if (pending[index]) {
            pending[index] = 0;
            component.push_back(index);
        }
    };
    for (int i = 0; i < w * h; ++i) {
        if (!pending[i])
            continue;
        component.clear();
        push(i);
        for (size_t j = 0; j < component.size(); ++j) {
            const int p = component[j];
            if (p >= w)
                push(p - w);
            if (p % w)
                push(p - 1);
            if (p % w + 1 < w)
                push(p + 1);
            if (p + w < w * h)
                push(p + w);
        }
        if (component.size() > largest.size())
            largest.swap(component);
    }
    for (int &p : largest)
        p = (p / w + y) * width + p % w + x;
    std::sort(largest.begin(), largest.end());
    return largest;
}

bool duplicate(const std::vector<int> &a, const std::vector<int> &b) {
    auto i = a.cbegin(), j = b.cbegin();
    size_t common = 0;
    while (i != a.cend() && j != b.cend()) {
        if (*i < *j)
            ++i;
        else if (*j < *i)
            ++j;
        else {
            ++i;
            ++j;
            ++common;
        }
    }
    return double(common) >= .55 * std::min(a.size(), b.size());
}

std::vector<Instance> deduplicate(std::vector<Instance> candidates, int width, int height) {
    std::stable_sort(candidates.begin(), candidates.end(), [](const Instance &a, const Instance &b) {
        return a.clipped != b.clipped ? !a.clipped : a.score > b.score;
    });
    constexpr int cell = 64;
    const int columns = (width + cell - 1) / cell;
    std::vector<std::vector<size_t>> buckets(columns * ((height + cell - 1) / cell));
    std::vector<Instance> selected;
    std::vector<size_t> cells, nearby;
    for (auto &candidate : candidates) {
        const auto b = bounds(candidate.pixels, width);
        cells.clear();
        nearby.clear();
        for (int y = b.top / cell; y <= (b.bottom - 1) / cell; ++y)
            for (int x = b.left / cell; x <= (b.right - 1) / cell; ++x) {
                cells.push_back(y * columns + x);
                const auto &indices = buckets[cells.back()];
                nearby.insert(nearby.end(), indices.begin(), indices.end());
            }
        std::sort(nearby.begin(), nearby.end());
        nearby.erase(std::unique(nearby.begin(), nearby.end()), nearby.end());
        if (std::any_of(nearby.begin(), nearby.end(), [&](size_t i) {
                return duplicate(candidate.pixels, selected[i].pixels);
            }))
            continue;
        for (size_t index : cells)
            buckets[index].push_back(selected.size());
        selected.push_back(std::move(candidate));
    }
    return selected;
}
} // namespace

std::vector<float> features(Image image) {
    if (!image.data || image.width < 1 || image.width > 2048 || image.height < 1 || image.height > 2048)
        throw std::runtime_error("Invalid detector dimensions.");
    const int n = image.width * image.height;
    std::vector<float> root(n), channels(3 * n);
    bool finite = false;
    for (int i = 0; i < n; ++i) {
        const bool valid = std::isfinite(image.data[i]);
        finite |= valid;
        const float value = valid ? float(std::max(image.data[i], 0.)) : 0.f;
        root[i] = std::sqrt(value);
        channels[2 * n + i] = std::log1p(value);
    }
    if (!finite)
        throw std::runtime_error("The selected detector data has no finite pixels.");
    const auto local = localBackground(root, image.width, image.height);
    const float baseline = median(root);
    for (int i = 0; i < n; ++i) {
        channels[i] = std::max(root[i] - .85f * local[i], 0.f);
        channels[n + i] = std::max(root[i] - baseline, 0.f);
    }
    for (int c = 0; c < 3; ++c) {
        auto *plane = channels.data() + c * n;
        const float scale = scale998(std::vector<float>(plane, plane + n));
        for (int i = 0; i < n; ++i)
            plane[i] = std::clamp(plane[i] / scale, 0.f, 1.f);
    }
    return channels;
}

std::vector<Instance> detect(const std::vector<float> &input, int width, int height, float score,
                             float maskThreshold, const Predict &predict, const Progress &progress) {
    const auto rows = positions(height), columns = positions(width);
    const int total = int(rows.size() * columns.size());
    int completed = 0;
    std::vector<Instance> candidates;
    std::vector<float> tile(3 * tileSize * tileSize, 0.f);
    for (int y : rows) {
        for (int x : columns) {
            const int w = std::min(width - x, tileSize), h = std::min(height - y, tileSize);
            for (int c = 0; c < 3; ++c)
                for (int row = 0; row < h; ++row)
                    std::copy_n(input.data() + (c * height + y + row) * width + x, w,
                                tile.data() + (c * tileSize + row) * tileSize);
            predict(tile.data(), [&](float confidence, const float *probability) {
                if (confidence < score)
                    return;
                auto pixels = largestComponent(probability, maskThreshold, w, h, x, y, width);
                if (pixels.size() < 8)
                    return;
                const auto box = bounds(pixels, width);
                const bool clipped = (x > 0 && box.left == x) || (y > 0 && box.top == y) ||
                                     (x + w < width && box.right == x + w) ||
                                     (y + h < height && box.bottom == y + h);
                candidates.push_back({confidence, std::move(pixels), clipped});
            });
            if (progress)
                progress(++completed, total);
        }
    }
    return deduplicate(std::move(candidates), width, height);
}

namespace {
// Equivalent to seven 4-connected dilations minus the first two, including
// the original eight-pixel clipped bounding-box margin.
double localMedian(Image image, const std::vector<int> &pixels, const Bounds &box) {
    const int x0 = std::max(0, box.left - 8), y0 = std::max(0, box.top - 8);
    const int w = std::min(image.width, box.right + 8) - x0;
    const int h = std::min(image.height, box.bottom + 8) - y0;
    std::vector<unsigned char> visited(w * h);
    std::vector<int> front, next;
    for (int p : pixels) {
        const int i = (p / image.width - y0) * w + p % image.width - x0;
        visited[i] = 1;
        front.push_back(i);
    }
    const auto push = [&](int i) {
        if (!visited[i]) {
            visited[i] = 1;
            next.push_back(i);
        }
    };
    std::vector<double> ring;
    for (int distance = 1; distance <= 7; ++distance) {
        next.clear();
        for (int i : front) {
            if (i >= w)
                push(i - w);
            if (i % w)
                push(i - 1);
            if (i % w + 1 < w)
                push(i + 1);
            if (i + w < w * h)
                push(i + w);
        }
        front.swap(next);
        if (distance > 2) {
            for (int i : front) {
                const double v = image.data[(y0 + i / w) * image.width + x0 + i % w];
                if (std::isfinite(v))
                    ring.push_back(v);
            }
        }
    }
    return median(std::move(ring));
}

// Pairwise summation used by NumPy for a contiguous double precision vector.
double sum(const double *first, size_t n) {
    if (n < 8)
        return std::accumulate(first, first + n, -0.);
    if (n > 128) {
        const size_t left = (n / 2) & ~size_t(7);
        return sum(first, left) + sum(first + left, n - left);
    }
    double a[8];
    std::copy_n(first, 8, a);
    size_t i = 8;
    for (; i + 7 < n; i += 8)
        for (int k = 0; k < 8; ++k)
            a[k] += first[i + k];
    double result = ((a[0] + a[1]) + (a[2] + a[3])) + ((a[4] + a[5]) + (a[6] + a[7]));
    return std::accumulate(first + i, first + n, result);
}

QJsonArray encodeRuns(const std::vector<int> &pixels) {
    QJsonArray runs;
    for (size_t first = 0; first < pixels.size();) {
        size_t last = first + 1;
        while (last < pixels.size() && pixels[last] == pixels[last - 1] + 1)
            ++last;
        runs.append(QJsonArray{pixels[first], int(last - first)});
        first = last;
    }
    return runs;
}

// Use the same ILP64 OpenBLAS C interfaces used by the reference environment
// for geometry.T @ geometry and numpy.linalg.eigh. Even an equivalent closed
// form can round differently or select a different axis for a symmetric mask.
struct EllipseSolver {
    using Syrk = void (*)(int, int, int, int64_t, int64_t, double, const double *, int64_t, double, double *, int64_t);
    using Eigh = int64_t (*)(int, char, char, int64_t, double *, int64_t, double *);
    QLibrary library;
    Syrk syrk;
    Eigh eigh;

    EllipseSolver() {
        const auto bin = QDir(QCoreApplication::applicationDirPath());
        library.setFileName(bin.absoluteFilePath("xri_openblas64"));
        // The test executable runs beside XRI, one directory above the worker.
        if (!library.load())
            library.setFileName(bin.absoluteFilePath("helpers/xri_openblas64"));
        syrk = reinterpret_cast<Syrk>(library.resolve("scipy_cblas_dsyrk64_"));
        eigh = reinterpret_cast<Eigh>(library.resolve("scipy_LAPACKE_dsyevd64_"));
        if (!syrk || !eigh)
            throw std::runtime_error("Missing or incompatible XRI OpenBLAS ILP64 runtime.");
    }

    std::array<double, 3> solve(const std::vector<int> &pixels, int width, double x, double y) const {
        std::vector<double> geometry;
        geometry.reserve(2 * pixels.size());
        for (int p : pixels) {
            geometry.push_back(p % width - x);
            geometry.push_back(p / width - y);
        }
        constexpr int rowMajor = 101, colMajor = 102, upper = 121, transpose = 112;
        double matrix[4]{}, eigenvalues[2]{};
        syrk(rowMajor, upper, transpose, 2, int64_t(pixels.size()), 1., geometry.data(), 2, 0., matrix, 2);
        matrix[2] = matrix[1];
        for (double &entry : matrix)
            entry /= double(pixels.size());
        if (eigh(colMajor, 'V', 'L', 2, matrix, 2, eigenvalues))
            throw std::runtime_error("The spot covariance eigensolver did not converge.");
        double angle = std::fmod(std::atan2(matrix[3], matrix[2]) * (180. / std::acos(-1.)), 180.);
        if (angle < 0.)
            angle += 180.;
        return {4. * std::sqrt(std::max(eigenvalues[1], 0.)), 4. * std::sqrt(std::max(eigenvalues[0], 0.)), angle};
    }
};
} // namespace

QJsonObject measure(Image image, const Instance &spot, const double *background) {
    const auto &pixels = spot.pixels;
    const auto box = bounds(pixels, image.width);
    const auto bg = background ? 0. : localMedian(image, pixels, box);
    const int count = int(pixels.size());
    double x = 0., y = 0., wx = 0., wy = 0.;
    std::vector<double> values(count), net(count), weights(count);
    for (int i = 0; i < count; ++i) {
        const int p = pixels[i], col = p % image.width, row = p / image.width;
        values[i] = std::isfinite(image.data[p]) ? image.data[p] : bg;
        net[i] = values[i] - (background ? background[p] : bg);
        const double w = std::max(net[i], 0.);
        wx += col * w;
        wy += row * w;
        weights[i] = w;
        x += col;
        y += row;
    }
    x /= count;
    y /= count;
    // np.average reduces the contiguous weights pairwise, while the two
    // columns of weighted coordinates are accumulated in row order.
    const double weight = sum(weights.data(), weights.size());
    const double cx = weight > 0. ? wx / weight : x;
    const double cy = weight > 0. ? wy / weight : y;

    // The equivalent-ellipse covariance is purely geometric, not count weighted.
    static const EllipseSolver solver;
    const auto [major, minor, angle] = solver.solve(pixels, image.width, x, y);
    const double gross = sum(values.data(), values.size()), corrected = sum(net.data(), net.size());
    if (!std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(bg) || !std::isfinite(gross) ||
        !std::isfinite(corrected))
        throw std::runtime_error("Non-finite spot measurement.");
    return {{"score", double(spot.score)},
            {"bbox_xyxy", QJsonArray{box.left, box.top, box.right, box.bottom}},
            {"mask_area", count},
            {"centroid_xy", QJsonArray{cx, cy}},
            {"integrated_counts", gross},
            {"net_counts", corrected},
            {"background_per_pixel", background ? (gross - corrected) / count : bg},
            {"ellipse_major_px", major},
            {"ellipse_minor_px", minor},
            {"ellipse_angle_deg", angle},
            {"mask_runs", encodeRuns(pixels)}};
}

QJsonArray report(Image image, const std::vector<float> &channels, const std::vector<Instance> &instances,
                  QImage &preview, bool annotate, const double *background) {
    struct Measured {
        double x, y;
        QJsonObject spot;
        const std::vector<int> *pixels;
    };
    std::vector<Measured> measured;
    for (const auto &instance : instances) {
        auto object = measure(image, instance, background);
        const auto center = object["centroid_xy"].toArray();
        measured.push_back({center[0].toDouble(), center[1].toDouble(), std::move(object), &instance.pixels});
    }
    std::stable_sort(measured.begin(), measured.end(), [](const Measured &a, const Measured &b) {
        return a.y != b.y ? a.y < b.y : a.x < b.x;
    });
    preview = QImage(image.width, image.height, QImage::Format_RGB32);
    // Log scaling makes weak signed residuals dominate a corrected preview.
    // Use the root-count channel for display only on the learned route.
    const auto *display = channels.data() + (background ? 1 : 2) * image.width * image.height;
    for (int y = 0; y < image.height; ++y) {
        auto *line = reinterpret_cast<QRgb *>(preview.scanLine(y));
        for (int x = 0; x < image.width; ++x) {
            const int gray = int(std::nearbyint(display[y * image.width + x] * 200.f));
            line[x] = qRgb(gray, gray, gray);
        }
    }
    constexpr int colors[4][3] = {{34, 219, 192}, {242, 185, 60}, {233, 108, 176}, {113, 188, 255}};
    QJsonArray results;
    for (size_t i = 0; i < measured.size(); ++i) {
        auto &item = measured[i];
        item.spot["id"] = int(i + 1);
        results.append(item.spot);
        const auto &color = colors[i % 4];
        for (int p : *item.pixels) {
            auto &pixel = reinterpret_cast<QRgb *>(preview.scanLine(p / image.width))[p % image.width];
            pixel = qRgb(int(.45 * qRed(pixel) + .55 * color[0]), int(.45 * qGreen(pixel) + .55 * color[1]),
                         int(.45 * qBlue(pixel) + .55 * color[2]));
        }
    }
    // The desktop view adds its own scale-independent labels. A standalone
    // preview includes the numbers directly, even on a host without fonts.
    if (!annotate || measured.empty())
        return results;
    QPainter painter(&preview);
    painter.setRenderHint(QPainter::Antialiasing);
    QFont font;
    static const int fontId = QFontDatabase::addApplicationFont(":/assets/fonts/NotoSans-Bold.ttf");
    const auto families = QFontDatabase::applicationFontFamilies(fontId);
    if (!families.isEmpty())
        font.setFamily(families.first());
    font.setBold(true);
    font.setPixelSize(11);
    for (size_t i = 0; i < measured.size(); ++i) {
        QPainterPath text;
        text.addText(QPointF(measured[i].x + 3., measured[i].y + 12.), font, QString::number(i + 1));
        const auto bounds = text.boundingRect();
        text.translate(std::min(0., preview.width() - 1. - bounds.right()),
                       std::min(0., preview.height() - 1. - bounds.bottom()));
        painter.strokePath(text, QPen(Qt::black, 2., Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.fillPath(text, Qt::white);
    }
    return results;
}
} // namespace SpotRoi
