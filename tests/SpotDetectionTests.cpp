#include "HdfFile.h"
#include "SpotFixture.h"
#include "roi/SpotDetection.h"
#include "roi/SpotWeights.h"
#include "roi/SpotWorker.h"
#include <QProcess>
#include <QTemporaryDir>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <limits>

using namespace SpotRoi;
namespace {
QString weightsPath() {
    return QCoreApplication::applicationDirPath() + "/models/roi-maskrcnn.safetensors";
}

void rectangle(const Consume &consume, float score, int x, int y, int w, int h) {
    std::vector<float> mask(tileSize * tileSize, 0.f);
    for (int row = y; row < y + h; ++row)
        std::fill_n(mask.data() + row * tileSize + x, w, .5f);
    consume(score, mask.data());
}
} // namespace

class SpotDetectionTests : public QObject {
    Q_OBJECT
  private slots:
    void learnedBackgroundIsSubtractedExactlyOnce() {
        std::vector<double> raw(256, 40.), bg(256, 40.);
        raw[119] = 18.;
        raw[120] = 35.;
        raw[121] = 14.;
        bg[119] = 12.;
        bg[120] = 17.;
        bg[121] = 19.;
        const auto result = measure({raw.data(), 16, 16}, {.9f, {119, 120, 121}, false}, bg.data());
        QCOMPARE(result["integrated_counts"].toDouble(), 67.);
        QCOMPARE(result["net_counts"].toDouble(), 19.);
        QCOMPARE(result["background_per_pixel"].toDouble(), 16.);
        QCOMPARE(result["centroid_xy"].toArray().first().toDouble(), 7.75);
    }

    void detectorFrames() {
        QTemporaryDir dir;
        const auto path = dir.filePath("stack.nxs");
        const auto file = H5Fcreate(path.toUtf8().constData(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);
        QVERIFY(file >= 0);
        QVector<double> stack;
        for (int frame = 0; frame < 37; ++frame)
            stack.append({double(frame), 1., 2., 3.});
        SpectrumFixture::dataset(file, "/entry/data/D_MINIPIX", {37, 2, 2}, stack);
        SpectrumFixture::dataset(file, "/entry/data/invalid", {2, 2}, {1., 2., 3., 4.});
        H5Fclose(file);
        const auto detector = QStringLiteral("/entry/data/D_MINIPIX");
        QCOMPARE(HdfFile::spotImage(path, detector, -1).values, (QVector<double>{666., 37., 74., 111.}));
        QCOMPARE(HdfFile::spotImage(path, detector, 36).values, (QVector<double>{36., 1., 2., 3.}));
        QVERIFY_EXCEPTION_THROWN(HdfFile::spotImage(path, detector, -2), std::runtime_error);
        QVERIFY_EXCEPTION_THROWN(HdfFile::spotImage(path, detector, 37), std::runtime_error);
        QVERIFY_EXCEPTION_THROWN(HdfFile::spotImage(path, "/entry/data/invalid", 0), std::runtime_error);
        QVERIFY_EXCEPTION_THROWN(HdfFile::spotImage(path, "/missing", -1), std::runtime_error);
    }

    void featuresAndPadding() {
        const double invalid = std::numeric_limits<double>::quiet_NaN();
        QVERIFY_EXCEPTION_THROWN(features({&invalid, 1, 1}), std::runtime_error);
        const double raw[] = {0., -1., invalid, 10.};
        const auto input = features({raw, 2, 2});
        QCOMPARE(input.size(), size_t(12));
        for (int c = 0; c < 3; ++c) {
            const auto offset = c * 4;
            for (int i = 0; i < 3; ++i)
                QCOMPARE(input[offset + i], 0.f);
            QCOMPARE(input[offset + 3], 1.f);
        }
        int calls = 0;
        const auto found = detect(input, 2, 2, .55f, .5f, [&](float *tile, const Consume &consume) {
            ++calls;
            for (int c = 0; c < 3; ++c) {
                auto channel = tile + c * tileSize * tileSize;
                QCOMPARE(channel[tileSize + 1], 1.f);
                QCOMPARE(std::count(channel, channel + tileSize * tileSize, 0.f), tileSize * tileSize - 1);
            }
            rectangle(consume, .99f, 0, 0, 8, 8); // padded pixels never count
        });
        QCOMPARE(calls, 1);
        QVERIFY(found.empty());
    }

    void thresholdsAndConnectivity() {
        const int w = 28, h = 12;
        const auto found = detect(std::vector<float>(3 * w * h), w, h, .55f, .5f,
            [](float *, const Consume &consume) {
                rectangle(consume, std::nextafter(.55f, 0.f), 0, 6, 4, 2);
                rectangle(consume, .9f, 0, 9, 7, 1);
                std::vector<float> mask(tileSize * tileSize);
                std::fill_n(mask.data(), 8, .5f);
                // Two equally sized regions touching only at a corner.
                std::fill_n(mask.data() + tileSize + 8, 8, .5f);
                consume(.55f, mask.data());
            });
        QCOMPARE(found.size(), size_t(1));
        QCOMPARE(found[0].pixels.size(), size_t(8));
        QCOMPARE(found[0].pixels.back(), 7);
        QVERIFY(!found[0].clipped);
    }

    void tilePreferenceAndDuplicateLimit() {
        int calls = 0, progress = 0;
        const auto merged = detect(std::vector<float>(3 * 260 * 100), 260, 100, .55f, .5f,
            [&](float *, const Consume &consume) {
                if (++calls == 1)
                    rectangle(consume, .99f, 186, 21, 6, 2);
                else
                    rectangle(consume, .70f, 118, 21, 10, 2); // final tile starts at x=68
            }, [&](int n, int total) { progress = n; QCOMPARE(total, 2); });
        QCOMPARE(progress, 2);
        QCOMPARE(merged.size(), size_t(1));
        QCOMPARE(merged.front().pixels.size(), size_t(20));
        QCOMPARE(merged.front().pixels.front(), 21 * 260 + 186);
        QCOMPARE(merged.front().score, .70f);
        const auto filtered = detect(std::vector<float>(3 * 60 * 4), 60, 4, .55f, .5f,
            [](float *, const Consume &consume) {
                rectangle(consume, .99f, 0, 1, 20, 1);
                rectangle(consume, .98f, 9, 1, 20, 1);  // 11/20, duplicate
                rectangle(consume, .97f, 10, 1, 20, 1); // 10/20, keep
            });
        QCOMPARE(filtered.size(), size_t(2));
        QCOMPARE(filtered.back().score, .97f);
    }

    void backgroundAndCentroid() {
        constexpr int w = 29, h = 21;
        std::vector<double> frame(w * h, 55.);
        const Instance spot{.75f, {9*w+11, 9*w+12, 9*w+13, 9*w+14, 10*w+11, 10*w+12, 10*w+13, 10*w+14}, false};
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const int distance = std::max({11-x, x-14, 0}) + std::max({9-y, y-10, 0});
                if (!distance || (distance >= 3 && distance <= 7))
                    frame[y*w+x] = 2.;
            }
        }
        const Image image{frame.data(), w, h};
        const auto flat = measure(image, spot);
        QCOMPARE(flat["background_per_pixel"].toDouble(), 2.);
        QCOMPARE(flat["centroid_xy"].toArray(), (QJsonArray{12.5, 9.5}));
        QCOMPARE(flat["bbox_xyxy"].toArray(), (QJsonArray{11, 9, 15, 11}));
        QCOMPARE(flat["mask_runs"].toArray(), (QJsonArray{QJsonArray{272, 4}, QJsonArray{301, 4}}));
        frame[spot.pixels.front()] = 10.;
        frame[spot.pixels.back()] = std::numeric_limits<double>::quiet_NaN();
        const auto weighted = measure(image, spot);
        QCOMPARE(weighted["centroid_xy"].toArray(), (QJsonArray{11, 9}));
        QCOMPARE(weighted["integrated_counts"].toDouble(), 24.);
        QCOMPARE(weighted["net_counts"].toDouble(), 8.);
        QCOMPARE(weighted["ellipse_major_px"], flat["ellipse_major_px"]);
        QCOMPARE(weighted["ellipse_angle_deg"], flat["ellipse_angle_deg"]);
    }

    void weightsValidation() {
        const auto loaded = readWeights(weightsPath());
        QCOMPARE(loaded.parameters.size(), size_t(40));
        size_t count = 0;
        for (const auto &item : loaded.parameters)
            count += item.second.values.size();
        QCOMPARE(count, size_t(152594));
        QTemporaryDir dir;
        QFile f(weightsPath());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const auto valid = f.readAll();
        const auto payload = 8 + qFromLittleEndian<quint64>(valid.constData());
        QVERIFY(payload < quint64(valid.size()));
        const auto reject = [&](const QByteArray &bytes) {
            QFile model(dir.filePath("bad.safetensors"));
            QVERIFY(model.open(QIODevice::WriteOnly));
            QCOMPARE(model.write(bytes), bytes.size());
            model.close();
            QVERIFY_EXCEPTION_THROWN(readWeights(model.fileName()), std::runtime_error);
        };
        reject(valid.chopped(1));
        reject(valid + 'x');
        reject(QByteArray(8, char(0xff)));
        auto bad = valid;
        qToLittleEndian<quint32>(0x7fc00000u, bad.data() + payload); // NaN
        reject(bad);
        bad = valid;
        bad.replace("backbone.0.bias", "backbone.8.bias");
        reject(bad);
        bad = valid;
        bad.replace("\"F32\"", "\"F16\"");
        reject(bad);
    }

#ifdef XRI_REFERENCE_MODEL
    void originalReference() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto scan = SpotFixture::scan(dir.path());
        const auto report = dir.filePath("spot report.json");
        const auto preview = dir.filePath("preview.png");
        QCOMPARE(QFileInfo(SpotWorker::program()).dir().dirName(), QStringLiteral("helpers"));
        QVERIFY(QFileInfo(SpotWorker::program()).isExecutable());
        QProcess job;
        job.setWorkingDirectory(dir.path());
        const QStringList args{"infer", "--file", scan, "--weights", weightsPath(), "--detector",
                               "D_LAMBDA", "--output", report, "--preview", preview};
        SpotWorker::start(job, args);
        QVERIFY(job.waitForStarted());
        QVERIFY(job.waitForFinished(60000));
        QVERIFY2(job.exitCode() == 0, job.readAllStandardError().constData());
        QVERIFY(job.readAllStandardOutput().contains("Tiles 1/1"));
        QCOMPARE(QImage(preview).size(), QSize(19, 14));
        QFile file(report);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto bytes = file.readAll();
        const auto result = QJsonDocument::fromJson(bytes).object();
        file.close();
        QCOMPARE(result["shape_yx"].toArray(), (QJsonArray{14, 19}));
        QCOMPARE(result["frame"].toInt(), -1);
        QCOMPARE(result["score_threshold"].toDouble(), .55);
        QCOMPARE(result["mask_threshold"].toDouble(), .5);
        QCOMPARE(result["spots"].toArray().size(), 1);
        const auto spot = result["spots"].toArray().first().toObject();
        const auto expected = SpotFixture::reference()["expected"].toObject();
        QCOMPARE(spot.keys(), expected.keys());
        for (auto key : {"id", "mask_runs", "mask_area", "bbox_xyxy"})
            QCOMPARE(spot[key], expected[key]);
        for (auto key : {"integrated_counts", "net_counts", "background_per_pixel", "ellipse_major_px",
                         "ellipse_minor_px", "ellipse_angle_deg"})
            QCOMPARE(spot[key].toDouble(), expected[key].toDouble());
        for (int i = 0; i < 2; ++i)
            QCOMPARE(spot["centroid_xy"].toArray()[i].toDouble(), expected["centroid_xy"].toArray()[i].toDouble());
        QVERIFY(std::abs(spot["score"].toDouble() - expected["score"].toDouble()) < 1.e-6);
        SpotWorker::start(job, args);
        QVERIFY(job.waitForFinished(30000));
        QCOMPARE(job.exitCode(), 1);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), bytes);
    }
#endif
};

QTEST_GUILESS_MAIN(SpotDetectionTests)
#include "SpotDetectionTests.moc"
