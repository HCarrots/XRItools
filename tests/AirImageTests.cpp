#include "AirFrame.h"
#include "AirImage.h"
#include "AirLearning.h"
#include <QtTest>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

class AirImageTests : public QObject {
    Q_OBJECT
  private slots:
    void learnedMaskedRidge() {
        using namespace AirImage;
        constexpr int w = 96, h = 72, n = w * h;
        std::vector<double> frame(n), sum(n), empty(n);
        double expected = 0.;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const int q = y * w + x;
                const double streak = 25. + 52. * std::exp(-.5 * (y - 35.) * (y - 35.) / 3.);
                const double r2 = (x - 49) * (x - 49) + (y - 35) * (y - 35);
                const double spot = 400. * std::exp(-.5 * r2 / 4.);
                frame[q] = sum[q] = streak + spot + (x + y) % 3;
                if (r2 <= 16.)
                    expected += spot;
            }
        const auto original = sum;
        LearnedReducer model(sum.data(), w, h, 2, {});
        model.add(5, empty.data(), w, h);
        model.add(6, frame.data(), w, h);
        const auto [result, info] = std::move(model).finish(sum.data());
        QVERIFY(sum == original && frame == original);
        QCOMPARE(result.frames.front().input, 0.);
        QCOMPARE(result.frames.front().estimated, 0.);
        QCOMPARE(result.frames[1].index, std::uint64_t(6));
        QCOMPARE(info.protectedPeaks, 1);
        QVERIFY(info.fits[1].samples > 100);
        QVERIFY(result.excluded[35 * w + 49]);
        double recovered = 0., before = 0., after = 0.;
        for (int p = 0; p < n; ++p) {
            QCOMPARE(info.netFrames[p], 0.);
            QCOMPARE(info.backgroundFrames[p], 0.);
            QCOMPARE(info.netFrames[p + n], result.net[p]);
            QVERIFY(result.background[p] >= 0.);
            QVERIFY(std::abs(result.net[p] + result.background[p] - frame[p]) < 1.e-9);
            const int x = p % w, y = p / w;
            if ((x - 49) * (x - 49) + (y - 35) * (y - 35) <= 16)
                recovered += result.net[p];
            if (std::abs(x - 49) > 15 && std::abs(y - 35) < 2) {
                before += frame[p];
                after += std::abs(result.net[p]);
            }
        }
        QVERIFY(after < .1 * before);
        QVERIFY(std::abs(recovered / expected - 1.) < .15);
        QVERIFY(*std::min_element(result.net.begin(), result.net.end()) < 0.);
    }

    void excludedCoreCannotTrainItsOwnBackground() {
        using namespace AirImage;
        constexpr int w = 72, h = 60, n = w * h;
        const auto run = [&](double intensity) {
            std::vector<double> frame(n);
            for (int p = 0; p < n; ++p) {
                const int x = p % w - 38, y = p / w - 30;
                const int d2 = x * x + y * y;
                frame[p] = 10. + (y == 0 ? 30. : 0.) + (d2 <= 9 ? intensity : 0.);
            }
            LearnedReducer model(frame.data(), w, h, 1, {});
            model.add(0, frame.data(), w, h);
            return std::move(model).finish(frame.data());
        };
        const auto a = run(400.), b = run(700.);
        QCOMPARE(a.info.protectedPeaks, 1);
        QVERIFY(a.field.excluded == b.field.excluded);
        QVERIFY(a.field.background == b.field.background);
        const int center = 30 * w + 38;
        QVERIFY(std::abs(b.field.net[center] - a.field.net[center] - 300.) < 1.e-9);
        QCOMPARE(b.info.localization[center], b.field.net[center]);
        QVERIFY(b.info.localization != b.field.net);
    }

    void motionTrainingAndRejection() {
        using namespace AirImage;
        constexpr int w = 48, h = 32, n = w * h;
        std::vector<double> energies, positions, a(n), b(n), source(n);
        for (int k = 0; k < 11; ++k)
            for (double e : {9685., 9685.4}) {
                energies.push_back(e);
                positions.push_back(k);
            }
        MotionTraining trainer(w, h, energies, positions);
        for (int p = 0; p < n; ++p) {
            a[p] = 30. + p % w;
            b[p] = 40. + p % w;
            source[p] = 1.5 * (a[p] + b[p]) * .5;
        }
        for (int k = 0; k < 22; ++k) {
            auto v = k % 2 ? b : a;
            for (int j = 0; j < h; ++j)
                v[j * w + k / 2] += 250.;
            trainer.add(k, v.data(), w, h);
        }
        const auto lib = std::move(trainer).finish();
        std::vector<double> interp;
        QVERIFY(!lib.interpolate(9684., interp));
        QVERIFY(lib.interpolate(9685.2, interp));
        for (int p = 0; p < n; ++p)
            QVERIFY(std::abs(interp[p] * 1.5 - source[p]) < 1.e-8);
        auto run = [&](double e) {
            LearnedReducer model(source.data(), w, h, 1, {});
            model.add(8, source.data(), w, h, e, &lib);
            return std::move(model).finish(source.data());
        };
        const auto matched = run(9685.2);
        QCOMPARE(matched.info.matchedFrames, 1);
        QVERIFY(std::abs(matched.info.fits[0].gridGain - 1.5) < 1.e-8);
        QCOMPARE(run(9684.).info.matchedFrames, 0);
        std::reverse(source.begin(), source.end());
        const auto rejected = run(9685.2);
        QVERIFY(rejected.info.fits[0].inRange);
        QCOMPARE(rejected.info.matchedFrames, 0);
        QVERIFY(rejected.info.fits[0].gridCorrelation < 0.);
    }

    void learnedValidationAndCancellation() {
        using namespace AirImage;
        const std::vector<double> small(16, 10.);
        LearnedReducer tiny(small.data(), 4, 4, 1, {});
        tiny.add(0, small.data(), 4, 4);
        QCOMPARE(std::move(tiny).finish(small.data()).info.interpolationFrames, 1);
        std::vector<double> data(64 * 32, 20.);
        data[30] = 1022.;
        std::atomic_bool stop{true};
        QVERIFY_EXCEPTION_THROWN(LearnedReducer(data.data(), 64, 32, 1, {}, 0., &stop), std::runtime_error);
        LearnedReducer model(data.data(), 64, 32, 1, {}, 1022.);
        QVERIFY_EXCEPTION_THROWN(model.add(1, data.data(), 32, 64), std::invalid_argument);
        QVERIFY_EXCEPTION_THROWN(model.add(1, data.data(), 64, 32, 0., nullptr, &stop), std::runtime_error);
        model.add(1, data.data(), 64, 32);
        const auto result = std::move(model).finish(data.data());
        QCOMPARE(result.info.clippedReadings, std::uint64_t(1));
        QCOMPARE(result.info.clippedHits[30], 1u);
        LearnedReducer other(data.data(), 64, 32, 1, {});
        data[7] = -1.;
        QVERIFY_EXCEPTION_THROWN(other.add(0, data.data(), 64, 32), std::invalid_argument);
        QVERIFY_EXCEPTION_THROWN(MotionTraining(64, 32, {1., 2.}, {1., 1.}), std::invalid_argument);
        QVERIFY_EXCEPTION_THROWN(MotionTraining(64, 32,
                                                {1., 1., 1., 1., 1., 1., 1., 2., 2., 2., 2., 2., 2., 2.},
                                                {0., 1., 2., 3., 4., 5., 6., 0., 1., 2., 3., 4., 5., 5.}),
                                 std::invalid_argument);
    }

    void frameDarkIsNotAppliedToTheSum() {
        constexpr int w = 59, h = 35, n = w * h;
        std::vector<double> a(n), b(n), total(n, 4.), empty(n);
        for (int i = 0; i < n; ++i) {
            a[i] = (i % 2) * 4.;
            b[i] = 4. - a[i];
        }
        using namespace AirImage;
        FrameReducer stack(Method::FrameDark);
        stack.add(17, a.data(), w, h);
        stack.add(18, empty.data(), w, h);
        stack.add(19, b.data(), w, h);
        auto result = std::move(stack).finish(total.data());
        QCOMPARE(result.frames.size(), size_t(3));
        QCOMPARE(result.frames[0].index, std::uint64_t(17));
        QCOMPARE(result.frames[1].input, 0.);
        for (const auto &f : result.frames) {
            QCOMPARE(f.darkZeros, n);
            QCOMPARE(f.meanTransmission, 1.);
            QCOMPARE(f.estimated, 0.);
        }
        QVERIFY(result.net == total && result.radiance == total);
        QVERIFY(result.background == empty);
        QVERIFY(result.spots.empty());

        FrameReducer single(Method::FrameDark);
        single.add(0, total.data(), w, h);
        auto field = std::move(single).finish(total.data());
        QCOMPARE(field.frames[0].airlight, 4.);
        for (int p = 0; p < n; ++p) {
            QVERIFY(std::abs(field.background[p] - 3.8) < 1e-10);
            QVERIFY(std::abs(field.net[p] - .2) < 1e-10);
            QCOMPARE(field.radiance[p], 4.);
        }
        // At t = 0.05 the radiance floor affects the isolated highlight
        // but must not change the additive subtraction.
        total[n / 2] = 9.;
        FrameReducer highlight(Method::FrameDark);
        highlight.add(1, total.data(), w, h);
        const auto bright = std::move(highlight).finish(total.data());
        QVERIFY(std::abs(bright.net[n / 2] - 5.2) < 1e-10);
        QVERIFY(std::abs(bright.radiance[n / 2] - 54.) < 1e-10);
    }

    void guidedTransmissionAgainstDirectWindows() {
        // A dense, non-square detector image exercises nonzero dark channels,
        // corner windows and deterministic airlight ties.
        constexpr int w = 51, h = 41, n = w * h;
        std::vector<double> raw(n), dark(n), a(n), b(n), t(n);
        std::vector<int> order;
        for (int i = 0; i < n; ++i) {
            raw[i] = 20. + (i % w) / 3 + (i / w) / 5 + (i * 17 % 7);
            order.push_back(i);
        }
        const auto each = [&](int i, int r, auto visit) {
            int count = 0;
            for (int y = std::max(0, i / w - r); y <= std::min(h - 1, i / w + r); ++y)
                for (int x = std::max(0, i % w - r); x <= std::min(w - 1, i % w + r); ++x) {
                    visit(y * w + x);
                    ++count;
                }
            return double(count);
        };
        for (int i = 0; i < n; ++i) {
            dark[i] = raw[i];
            each(i, 7, [&](int k) { dark[i] = std::min(dark[i], raw[k]); });
        }
        std::stable_sort(order.begin(), order.end(), [&](int x, int y) { return dark[x] > dark[y]; });
        const double air = std::max({raw[order[0]], raw[order[1]], raw[order[2]]});
        const double peak = *std::max_element(raw.begin(), raw.end());
        for (int i = 0; i < n; ++i)
            t[i] = 1. - .95 * dark[i] / air;
        for (int i = 0; i < n; ++i) {
            double u = 0., v = 0., variance = 0., covariance = 0.;
            const double count = each(i, 20, [&](int k) {
                u += raw[k] / peak;
                v += t[k];
            });
            u /= count;
            v /= count;
            each(i, 20, [&](int k) {
                const double delta = raw[k] / peak - u;
                variance += delta * delta;
                covariance += delta * (t[k] - v);
            });
            a[i] = covariance / (variance + .001 * count);
            b[i] = v - u * a[i];
        }
        AirImage::FrameReducer reducer(AirImage::Method::FrameDark);
        reducer.add(7, raw.data(), w, h);
        auto result = std::move(reducer).finish(raw.data());
        QCOMPARE(result.frames[0].airlight, air);
        for (int i = 0; i < n; ++i) {
            double sum = 0.;
            const double count = each(i, 20, [&](int k) { sum += a[k] * raw[i] / peak + b[k]; });
            const double refined = std::clamp(sum / count, 0., 1.);
            const double net = raw[i] - air * (1. - refined);
            const double restored = (raw[i] - air) / std::max(.1, refined) + air;
            QVERIFY(std::abs(result.net[i] - net) < 1e-9);
            QVERIFY(std::abs(result.radiance[i] - restored) < 1e-9);
        }
    }

    void frameRatePreservesSignedAdditivity() {
        constexpr int w = 79, h = 64, n = w * h;
        std::vector<double> a(n), b(n), raw(n);
        for (int p = 0; p < n; ++p) {
            a[p] = (p % 3 == 0) ? 0. : 2.;
            b[p] = (p % 5 == 0) ? 0. : 1.;
        }
        a[29 * w + 41] += 14.;
        b[29 * w + 41] += 11.;
        for (int i = 0; i < n; ++i)
            raw[i] = a[i] + b[i];
        const auto original = a;
        using namespace AirImage;
        FrameReducer mixed(Method::FrameRateDark), first(Method::FrameRateDark), last(Method::FrameRateDark);
        mixed.add(3, a.data(), w, h);
        mixed.add(4, b.data(), w, h);
        first.add(3, a.data(), w, h);
        last.add(4, b.data(), w, h);
        const auto both = std::move(mixed).finish(raw.data(), 4.);
        const auto f = std::move(first).finish(a.data(), 10.);
        const auto g = std::move(last).finish(b.data());
        QVERIFY(a == original);
        QVERIFY(both.radiance.empty());
        QCOMPARE(both.frames[0].darkZeros, 0);
        QVERIFY(both.net.front() < 0.);
        QVERIFY(both.net[29 * w + 41] > 22.);
        for (int p = 0; p < n; ++p) {
            QCOMPARE(both.net[p], f.net[p] + g.net[p]);
            QCOMPARE(both.background[p], f.background[p] + g.background[p]);
            QVERIFY(std::abs(both.net[p] + both.background[p] - raw[p]) < 1e-10);
        }
    }

    void frameInputChecks() {
        using namespace AirImage;
        std::vector<double> counts(16 * 16, 1.);
        const std::atomic_bool stop{true};
        FrameReducer stack(Method::FrameDark);
        QVERIFY_EXCEPTION_THROWN(std::move(stack).finish(counts.data()), std::invalid_argument);
        QVERIFY_EXCEPTION_THROWN(stack.add(0, counts.data(), 16, 16, &stop), std::runtime_error);
        QVERIFY_EXCEPTION_THROWN(stack.add(0, nullptr, 16, 16), std::invalid_argument);
        stack.add(0, counts.data(), 16, 16);
        QVERIFY_EXCEPTION_THROWN(stack.add(1, counts.data(), 12, 16), std::invalid_argument);
        counts[0] = -1.;
        QVERIFY_EXCEPTION_THROWN(stack.add(1, counts.data(), 16, 16), std::invalid_argument);
        counts[0] = std::numeric_limits<double>::quiet_NaN();
        QVERIFY_EXCEPTION_THROWN(stack.add(1, counts.data(), 16, 16), std::invalid_argument);
    }

    void recoverSpotsOnTiltedField() {
        constexpr int w = 158, h = 108;
        const auto level = [](int x, int y) { return 290. + .23 * x + .09 * y; };
        const auto peak = [](int x, int y, int cx, int cy) {
            const int dx = x - cx, dy = y - cy;
            return std::exp(-(dx * dx / 8. + dy * dy / 18.));
        };
        std::vector<double> raw(w * h);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                // The weak spot sits near the edge of the detector.
                raw[y * w + x] = level(x, y) + 450. * peak(x, y, 87, 50) + 53. * peak(x, y, 9, 82) +
                                 4. * ((x + 2 * y) % 3 - 1);
            }
        raw[7 * w + 3] = 0.;
        raw[14 * w + 41] = 100000.;
        const auto original = raw;
        const auto field = AirImage::estimate(raw.data(), w, h);
        QVERIFY(original == raw);
        QCOMPARE(field.width, w);
        QCOMPARE(field.height, h);
        QCOMPARE(field.invalidCount, 2);
        QVERIFY(field.invalid[7 * w + 3] && field.invalid[14 * w + 41]);
        QCOMPARE(field.spots.size(), size_t(2));
        QVERIFY(std::hypot(field.spots[0].x - 87., field.spots[0].y - 50.) < .5);
        QVERIFY(std::hypot(field.spots[1].x - 9., field.spots[1].y - 82.) < .5);
        QVERIFY(field.excluded[50 * w + 87] && field.excluded[82 * w + 9]);
        QVERIFY(!field.excluded[24 * w + 62]);
        QVERIFY(field.net[50 * w + 87] > 443.);
        QVERIFY(field.net[82 * w + 9] > 47.);
        QVERIFY(field.preview[50 * w + 87] < field.net[50 * w + 87]);
        int below = 0;
        for (int p = 0; p < w * h; ++p) {
            QCOMPARE(field.net[p], raw[p] - field.background[p]);
            QVERIFY(std::abs(level(p % w, p / w) - field.background[p]) < 1.0);
            if (field.net[p] < 0.)
                ++below;
        }
        QVERIFY(below > w * h / 5);
    }

    void sparseCountsAndMissingPixels() {
        constexpr int n = 48;
        std::vector<double> raw(n * n, 0.);
        auto field = AirImage::estimate(raw.data(), n, n);
        QVERIFY(field.spots.empty());
        QVERIFY(field.net == raw);
        QCOMPARE(field.invalidCount, 0);
        raw[0] = std::numeric_limits<double>::quiet_NaN();
        raw[1] = -1.;
        raw[100] = 1.;
        field = AirImage::estimate(raw.data(), n, n);
        QVERIFY(field.spots.empty());
        QCOMPARE(field.invalidCount, 2);
        QVERIFY(std::isnan(field.net[0]));
        QVERIFY(field.excluded[0] && field.excluded[1]);
        for (double value : field.preview)
            QVERIFY(std::isfinite(value));
        // A large inactive region requires an expanded fit window.
        std::fill(raw.begin(), raw.begin() + n * 19, -1.);
        field = AirImage::estimate(raw.data(), n, n, {8, 2, 6.});
        QVERIFY(field.fallbackCount > 0);
        for (double value : field.background)
            QVERIFY(std::isfinite(value) && value >= 0.);
    }

    void invalidDataAndCancellation() {
        std::vector<double> raw(16 * 16, -1.);
        QVERIFY_EXCEPTION_THROWN(AirImage::estimate(nullptr, 16, 16), std::invalid_argument);
        QVERIFY_EXCEPTION_THROWN(AirImage::estimate(raw.data(), 16, 16), std::invalid_argument);
        std::fill(raw.begin(), raw.end(), 100.);
        QVERIFY_EXCEPTION_THROWN(AirImage::estimate(raw.data(), 16, 16, {3, 0, 6.}), std::invalid_argument);
        QVERIFY_EXCEPTION_THROWN(AirImage::estimate(raw.data(), 16, 16, {24, 33, 6.}), std::invalid_argument);
        const std::atomic_bool stop{true};
        QVERIFY_EXCEPTION_THROWN(AirImage::estimate(raw.data(), 16, 16, {}, &stop), std::runtime_error);
    }
};

QTEST_APPLESS_MAIN(AirImageTests)
#include "AirImageTests.moc"
