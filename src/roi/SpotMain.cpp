#include "AirImageData.h"
#include "HdfFile.h"
#include "Save.h"
#include "SpotDetection.h"
#include "SpotWeights.h"
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <iostream>
#include <stdexcept>

namespace {
QString argument(const QCommandLineParser &parser, const QString &name) {
    const auto value = parser.value(name);
    if (value.isEmpty())
        throw std::runtime_error(("Missing --" + name).toStdString());
    return value;
}

double threshold(const QCommandLineParser &parser, const QString &name) {
    bool valid = false;
    const auto value = parser.value(name).toDouble(&valid);
    if (!valid || !(value > 0. && value <= 1.))
        throw std::runtime_error("Thresholds must be in (0, 1].");
    return value;
}

void infer(const QCommandLineParser &parser) {
    const auto detector = argument(parser, "detector");
    if (detector != "D_LAMBDA" && detector != "D_MINIPIX")
        throw std::runtime_error("Unsupported detector.");
    const auto file = QFileInfo(argument(parser, "file")).canonicalFilePath();
    if (file.isEmpty() || !QFileInfo(file).isFile())
        throw std::runtime_error("Input detector file not found.");
    const auto output = argument(parser, "output"), preview = argument(parser, "preview");
    if (QFileInfo::exists(output) || QFileInfo::exists(preview) ||
        QFileInfo(output).absoluteFilePath() == QFileInfo(preview).absoluteFilePath())
        throw std::runtime_error("Use two distinct, new output paths.");
    const auto score = threshold(parser, "score"), maskThreshold = threshold(parser, "mask-threshold");
    bool valid = false;
    const int frame = parser.value("frame").toInt(&valid);
    if (!valid || frame < -1)
        throw std::runtime_error("The frame index must be at least -1.");
    const int threads = parser.value("threads").toInt(&valid);
    if (!valid || threads < 1)
        throw std::runtime_error("Supply a positive CPU thread count.");
    const auto weights = SpotRoi::readWeights(argument(parser, "weights"));
    SpotRoi::Model model(weights.parameters, threads);
    std::cout << "Reading detector data" << std::endl;
    AirImagePtr cleaned;
    if (parser.isSet("air-ml") || parser.isSet("air-grid")) {
        std::cout << "Learning detector background" << std::endl;
        AirImage::Parameters settings;
        settings.method = AirImage::Method::FrameLearned;
        const std::atomic_bool cancel{false};
        const auto range = frame < 0 ? FrameRange{} : FrameRange{frame, frame};
        const auto training = parser.isSet("air-grid") ? argument(parser, "air-grid") : QString{};
        cleaned = AirImageData::read(file, detector.mid(2), range, settings, cancel, nullptr, training);
    }
    const auto detectorImage =
        cleaned ? cleaned->raw : HdfFile::spotImage(file, "/entry/data/" + detector, frame);
    const SpotRoi::Image raw{detectorImage.values.constData(), detectorImage.width, detectorImage.height};
    std::cout << "Running Mask R-CNN" << std::endl;
    // Localization uses the short-range filtering branch. Integrate signed
    // residuals of the wider blind model without a second local median.
    const auto channels = SpotRoi::features(
        cleaned ? SpotRoi::Image{cleaned->learning->localization.data(), raw.width, raw.height} : raw);
    const auto instances = SpotRoi::detect(channels, raw.width, raw.height, float(score), float(maskThreshold),
        [&](float *tile, const SpotRoi::Consume &consume) { model.predict(tile, consume); },
        [](int completed, int total) { std::cout << "Tiles " << completed << "/" << total << std::endl; });
    QImage overlay;
    const auto spots = SpotRoi::report(raw, channels, instances, overlay, !parser.isSet("overlay-only"),
                                       cleaned ? cleaned->field.background.data() : nullptr);
    QJsonObject report{{"schema", ConfigDoc::schema(ConfigDoc::Type::RoiDetection)},
                       {"source", QDir::toNativeSeparators(file)},
                       {"detector", detector},
                       {"frame", frame},
                       {"shape_yx", QJsonArray{raw.height, raw.width}},
                       {"score_threshold", score},
                       {"mask_threshold", maskThreshold},
                       {"training", weights.training},
                       {"mask_encoding", "zero-based row-major runs [start,length]"},
                       {"spots", spots}};
    if (cleaned)
        report["air_correction"] = cleaned->metadata();
    FileCommit::commitFile(preview, [&](const QString &staged) {
        if (!overlay.save(staged, "PNG"))
            throw std::runtime_error("Cannot save spot preview.");
    });
    FileCommit::commitFile(output, [&](const QString &staged) {
        FileCommit::writeBytes(staged, QJsonDocument(report).toJson(QJsonDocument::Compact));
    });
    std::cout << "Detected " << spots.size() << " spots" << std::endl;
}
} // namespace

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("XRISpot"));
    QCoreApplication::setApplicationVersion(QStringLiteral(XRI_VERSION));
    QCommandLineParser parser;
    parser.setApplicationDescription("XRI native Mask R-CNN CPU worker");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("infer", "Run spot detection.");
    parser.addOptions({{"file", "HDF5 input.", "path"},
                       {"detector", "D_LAMBDA or D_MINIPIX.", "name"},
                       {"frame", "Frame index, -1 sums all frames.", "index", "-1"},
                       {"air-ml", "Detect on the learned localization map and measure signed net counts."},
                       {"air-grid", "Optional moving-sample training scan (implies --air-ml).", "path"},
                       {"weights", "XRI Mask R-CNN .safetensors weights.", "path"},
                       {"threads", "CPU threads.", "count", "4"},
                       {"score", "Confidence threshold.", "value", "0.55"},
                       {"mask-threshold", "Mask probability threshold.", "value", "0.5"},
                       {"overlay-only", "Leave the preview numbers to the interactive viewer."},
                       {"preview", "New PNG preview.", "path"},
                       {"output", "New JSON report.", "path"}});
    parser.process(app);
    if (parser.positionalArguments() != QStringList{"infer"})
        parser.showHelp(2);
    try {
        infer(parser);
        return 0;
    } catch (const std::exception &error) {
        std::cerr << QString::fromUtf8(error.what()).section('\n', 0, 0).left(450).toStdString() << std::endl;
        return 1;
    }
}
