#include "Absorption.h"
#include "BondDirect.h"
#include "CrystalRoi.h"
#include "Compute.h"
#include "ImagingFixture.h"
#include "ImagingFit.h"
#include "Save.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QCryptographicHash>
#include <QThread>
#include <cstring>
#include <iostream>
namespace {
int failures = 0;
void expect(bool condition, const char *text) {
    std::cout << (condition ? "PASS " : "FAIL ") << text << std::endl;
    if (!condition)
        ++failures;
}
template <class F> bool throws(F f) {
    try {
        f();
        return false;
    } catch (const std::exception &) {
        return true;
    }
}
} // namespace
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    std::atomic_bool stop{false};
    try {
        const auto args = app.arguments();
        if (args.size() >= 3 && args[1] == "--bench") {
            auto config = Imaging::loadConfig(args[2]);
            int repeat = 1, threads = 0;
            for (qsizetype i = 3; i < args.size(); i += 2) {
                bool ok = false;
                const auto value = args.value(i + 1).toInt(&ok);
                if (!ok || value < 1 || (args[i] != "--repeat" && args[i] != "--threads"))
                    ImageUtil::fail("Usage: --bench <config.json> [--threads N] [--repeat K]");
                (args[i] == "--threads" ? threads : repeat) = value;
            }
            QTemporaryDir scratch;
            if (!scratch.isValid())
                ImageUtil::fail("Cannot create benchmark output directory");
            QMap<QString, QVector<double>> milliseconds;
            QJsonObject report, phases;
            for (int i = 0; i < repeat; ++i) {
                auto runtime = config["runtime"].toObject();
                if (threads)
                    runtime["threads"] = threads;
                runtime["output_dir"] = scratch.filePath(QString::number(i));
                config["runtime"] = runtime;
                QElapsedTimer wall;
                wall.start();
                report = config.contains("direct") ? BondImaging::run(config, stop).diagnostics
                                                    : Imaging::run(config, stop).summary;
                phases = report["timings"].toObject();
                phases["total"] = QJsonObject{{"wall_ms", double(wall.nsecsElapsed()) / 1e6}, {"bytes", 0}};
                for (auto phase = phases.constBegin(); phase != phases.constEnd(); ++phase)
                    if (const auto time = phase.value().toObject().value("wall_ms"); time.isDouble())
                        milliseconds[phase.key()].append(time.toDouble());
            }
            for (auto it = milliseconds.constBegin(); it != milliseconds.constEnd(); ++it) {
                auto phase = phases[it.key()].toObject();
                phase["wall_ms"] = ImageUtil::percentile(it.value(), 50);
                phases[it.key()] = phase;
            }
            QJsonObject result{{"threads", report["threads"]}, {"repeats", repeat}, {"timings", phases}};
            for (const auto &key : {"nnls_final_iterations", "tv_iterations", "gain_fit_iterations"})
                if (report.contains(key))
                    result[key] = report[key];
            std::cout << QJsonDocument(result).toJson().constData();
            return 0;
        }
        if (argc == 4 && QString::fromLocal8Bit(argv[1]) == "--bond-reference") {
            QString ignoredOutput;
            auto config = Imaging::loadConfig(QString::fromLocal8Bit(argv[2]), &ignoredOutput);
            auto result = BondImaging::run(config, stop, [](const QString &text, int progress) {
                std::cout << progress << " " << text.toUtf8().constData() << std::endl;
            });
            const auto path = QString::fromLocal8Bit(argv[3]);
            BondImaging::saveV2(path, result, stop);
            auto reopened = BondImaging::loadV2(path);
            expect(reopened.axes == result.axes && reopened.rate == result.rate,
                   "direct four-dimensional result round-trips");
            std::cout << QJsonDocument(reopened.diagnostics).toJson().constData();
            return failures ? 1 : 0;
        }
        if (argc == 3) {
            auto command = QString::fromLocal8Bit(argv[1]), path = QString::fromLocal8Bit(argv[2]);
            if (command == "--validate-boundaries") {
                auto report = Imaging::validateBoundaries(path, stop, [](const QString &s, int) {
                    std::cerr << s.toUtf8().constData() << std::endl;
                });
                std::cout << QJsonDocument(report).toJson().constData();
                return 0;
            }
            if (command == "--compare-psf") {
                auto report = Imaging::comparePsfModels(path, stop, [](const QString &message, int) {
                    std::cerr << message.toUtf8().constData() << std::endl;
                });
                std::cout << QJsonDocument(report).toJson().constData();
                return 0;
            }
            if (command == "--validate-depth") {
                auto report = Imaging::validateDepth(path, stop, [](const QString &message, int) {
                    std::cerr << message.toUtf8().constData() << std::endl;
                });
                std::cout << QJsonDocument(report).toJson().constData();
                return 0;
            }
            if (command == "--fixture") {
                ImagingFixture::create(path);
                return 0;
            }
            QString bondOutput;
            auto config = Imaging::loadConfig(path, command == "--prepare-ixs" ? &bondOutput : nullptr);
            if (command == "--validate") {
                auto report = Imaging::validate(config, stop).report;
                std::cout << QJsonDocument(report).toJson().constData();
                return 0;
            }
            if (command == "--prepare-ixs") {
                const auto inputs = BondImaging::prepareInputs(config, stop);
                const auto spatial = BondImaging::prepareGeometry(*inputs, inputs->config, stop, [](const QString &text, int) {
                    std::cerr << text.toUtf8().constData() << std::endl;
                });
                std::cout << QJsonDocument(spatial->diagnostics).toJson().constData();
                return 0;
            }
            if (command == "--run") {
                auto result = Imaging::run(config, stop, [](const QString &text, int progress) {
                    std::cout << progress << " " << text.toUtf8().constData() << std::endl;
                });
                std::cout << QJsonDocument(result.summary).toJson().constData();
                return 0;
            }
        }
        {
            DirectVolume volume;
            volume.axes = {{1., 1.25, 1.5, 1.75}, {0., 1.}, {0., 1.}, {0., 1.}};
            volume.channelCovered.fill(true, 4);
            volume.crystals = {{"a", "VU-A1", NAN, 1.}, {"b", "VU-A2", NAN, 1.125},
                               {"c", "HL-C2", NAN, 1.25}, {"d", "VU-A3"}};
            for (qsizetype member = 0; member < volume.crystals.size(); ++member) {
                auto &rate = volume.rate.emplaceBack();
                const double analyzer = volume.crystals[member].analyzerKev;
                for (double incident : volume.axes[0])
                    for (qsizetype voxel = 0; voxel < volume.voxelCount(); ++voxel) {
                        const double value = std::isfinite(analyzer) ? 4. * (member + 1) + 8. * (incident - analyzer) : 100.;
                        rate.append(float(value + voxel));
                    }
            }
            const BondSpectralMean module(volume, "VU"), all(volume, {});
            expect(module.energyEv() == QVector<double>{0., 250., 500., 625.} &&
                       module.includedCrystals() == 2 && module.totalCrystals() == 3 &&
                       module.spectrum(volume, 1) == QVector<double>{7., 9., 11., 12.},
                   "module mean interpolates in energy loss and excludes uncalibrated crystal");
            expect(all.energyEv() == QVector<double>{0., 250., 500.} &&
                       all.spectrum(volume, 1) == QVector<double>{9., 11., 13.} &&
                       all.spectrum(volume, 1, {0, 2}) == QVector<double>{9., 13.},
                   "all-crystal mean uses the common energy-loss range and equal crystal weights");
            const auto point = all.field(volume, 125., {}, false);
            const auto difference = all.field(volume, 375., 125., false);
            const auto area = module.field(volume, 125., 562.5, true);
            expect(point.size() == 8 && point.first() == 9. && point.last() == 16. &&
                       difference == QVector<double>(8, -2.),
                   "mean fields interpolate energy loss and subtract in the requested order");
            expect(area.first() == 437.5 * 8.75 && area.last() == 437.5 * 15.75,
                   "module integration uses clipped endpoints and the shorter final interval in eV");
            expect(throws([&] { all.field(volume, 501., {}, false); }) &&
                       throws([&] { all.field(volume, 125., 125., false); }) &&
                       throws([&] { all.field(volume, 250., 125., true); }) &&
                       throws([&] { all.field(volume, 125., {}, true); }),
                   "mean fields reject extrapolation, identical difference points and invalid bounds");

            auto nonlinear = volume;
            nonlinear.rate[1][volume.voxelCount()] += 2.;
            expect(module.field(nonlinear, 125., {}, false).first() == 7.5,
                   "off-grid field interpolates the displayed mean, not each native crystal grid");
            BondSpectralSettings crystalSettings, meanSettings;
            crystalSettings.normalization = qMakePair(1., 1.25);
            meanSettings.normalization = qMakePair(0., 250.);
            const QVector<BondSpectralProcessor> processors{
                {volume.axes[0], volume.channelCovered, crystalSettings}, {volume.axes[0], volume.channelCovered, {}}};
            const BondSpectralProcessor post(module.energyEv(), module.coverage(processors), meanSettings);
            auto invalid = volume;
            invalid.rate[0][1] = NAN;
            const auto normalized = module.field(invalid, 375., {}, false, processors, post);
            const auto normalizedArea = module.field(invalid, 0., 250., true, processors, post);
            expect(std::abs(normalized[0] - 8.3 / 1625.) < 1e-12 && std::isnan(normalized[1]) &&
                       std::abs(normalizedArea[0] - 1.) < 1e-12 && std::isnan(normalizedArea[1]),
                   "mean field processes members before averaging and normalizes afterward, preserving invalid voxels");
            volume.channelCovered[1] = false;
            const auto gap = BondSpectralMean(volume, {}).spectrum(volume, 1);
            expect(std::isnan(gap.first()) && gap.last() == 13.,
                   "mean spectrum does not interpolate across missing energy channels");
            const BondSpectralMean hl(volume, "HL");
            expect(throws([&] { hl.field(volume, 125., {}, false); }) &&
                       throws([&] { hl.field(volume, -250., 500., true); }) &&
                       hl.field(volume, -250., 500., false).first() == 6.,
                   "mean fields reject gaps within interpolation or integration but allow two covered endpoints");
            volume.crystals[2].analyzerKev = 1.875;
            expect(BondSpectralMean(volume, {}).energyEv().isEmpty(),
                   "mean spectrum rejects nonoverlapping energy-loss ranges");
        }
        {
            DirectVolume v;
            v.axes = {{}, {0., .1}, {0., 1.}, {0., 1.}};
            v.crystals = {{"a", "VU-A1", NAN, 9.}, {"b", "VU-A2", NAN, 9.0005},
                          {"c", "VU-A3"}, {"d", "HL-C2", NAN, 9.}, {"e", "HL-C3", NAN, 9.}};
            for (auto &crystal : v.crystals)
                crystal.fwhmMm = .35;
            v.crystals[3].fwhmMm = .36;
            v.rate.resize(v.crystals.size());
            for (int e = 284; e <= 307; ++e) {
                v.axes[0].append(9. + e / 1000.);
                for (int i = 0; i < v.crystals.size(); ++i)
                    for (int j = 0; j < 8; ++j) {
                        float intensity = i == 1 ? 20.f : 10.f;
                        if (j >= 4)
                            intensity *= 2.f;
                        else if (e == (i == 1 ? 301 : 302))
                            intensity = 0.f;
                        else if (e <= 287)
                            intensity *= .5f;
                        if ((j % 4 == 1 && e >= 298) || (j % 4 == 2 && e >= 291 && e <= 294))
                            intensity *= .01f;
                        v.rate[i].append(i == 4 ? 1.f : intensity);
                    }
            }
            v.channelCovered.fill(true, v.axes[0].size());
            const auto contrast = [&](double sigma) {
                return BondImaging::carbonContrast(v, {0, 1, 2, 3, 4}, .35, 2., sigma, 5.);
            };
            const auto raw = contrast(0.);
            // At X=0 the individual (M, B) pairs are (6, 10) and (18, 19) after half-eV sampling.
            expect(raw.labels == QStringList{"VU-A1", "VU-A2"} &&
                       std::abs(raw.dipPercent[0] - 500. / 29.) < 1e-8 && std::abs(raw.piPercent[0] - 50.) < 1e-8 &&
                       std::abs(raw.dipPercent[4]) < 1e-8 && std::abs(raw.piPercent[4] - 100.) < 1e-8,
                   "carbon contrast selects calibrated bright narrow analyzers and sums aligned bands before ratios");
            expect(std::isnan(raw.dipPercent[1]) && std::isnan(raw.piPercent[1]) &&
                       std::isnan(raw.dipPercent[2]) && std::isnan(raw.piPercent[2]),
                   "both carbon contrasts share the sideband and reference support mask");
            const auto smooth = contrast(.025);
            const double w = std::exp(-8.) / (1. + 2. * std::exp(-8.));
            expect(std::abs(smooth.dipPercent[0] - 500. * (1. - w) / (29. + 31. * w)) < 1e-8 &&
                       std::abs(smooth.piPercent[0] - 100. * (15. + 45. * w) / (30. + 30. * w)) < 1e-8 &&
                       std::isnan(smooth.dipPercent[1]),
                   "carbon Gaussian uses physical X spacing, reflected boundaries and smoothing before division");
            expect(BondImaging::carbonContrast(v, {3, 4}, 0., 0., 0., 0.).labels == QStringList{"HL-C2", "HL-C3"} &&
                       throws([&] { BondImaging::carbonContrast(v, {}, 0., 0., 0., 0.); }) &&
                       throws([&] { BondImaging::carbonContrast(v, {2, 3, 4}, .35, 2., 0., 5.); }),
                   "carbon candidates are explicit and zero limits disable the corresponding filters");
            v.channelCovered[302 - 284] = false;
            expect(throws([&] { contrast(0.); }), "carbon windows reject missing channels");
            v.channelCovered[302 - 284] = true;
            v.crystals[0].analyzerKev = 9.01;
            expect(throws([&] { contrast(0.); }), "carbon windows reject extrapolation");
        }
        {
            BondVolume volume;
            volume.axes = {{9.7, 9.8}, {0., 1.}, {0., 1.}, {0., 1.}};
            volume.converged = {true, true};
            volume.sensitivity = {1., .01};
            volume.diagnostics["x_sensitivity_floor"] = .1;
            volume.intensity = {2., 0., -1., NAN, 2., 2., 2., 2., 3., 4., 5., 6., 3., 3., 3., 3.};
            const auto ratio = BondImaging::concentration(volume, 0, 1, NAN, stop);
            expect(ratio.valid == 1 && std::abs(ratio.fraction.first() - .5) < 1e-12 &&
                       std::abs(ratio.floor - .02) < 1e-12 &&
                       std::all_of(ratio.fraction.cbegin() + 1, ratio.fraction.cend(),
                                   [](double value) { return std::isnan(value); }),
                   "recover an analytic concentration ratio and mask invalid and unsupported voxels");
            expect(BondImaging::concentration(volume, 0, 1, 2., stop).valid == 0,
                   "a denominator equal to the floor is invalid");
            expect(throws([&] { BondImaging::concentration(volume, 0, 1, 0., stop); }),
                   "reject an explicit nonpositive denominator floor");
            volume.converged[1] = false;
            expect(throws([&] { BondImaging::concentration(volume, 0, 1, NAN, stop); }),
                   "concentration rejects an unconverged channel");
            volume.converged[1] = true;
            std::atomic_bool canceled{true};
            expect(throws([&] { BondImaging::concentration(volume, 0, 1, NAN, canceled); }),
                   "concentration calculation supports cancellation");
            volume.axes = {{9.7, 9.8}, QVector<double>(157, 0.), QVector<double>(21, 0.), QVector<double>(21, 0.)};
            volume.sensitivity.fill(1., 157);
            volume.intensity.fill(1., 2 * volume.voxelCount());
            QElapsedTimer timing;
            timing.start();
            const auto representative = BondImaging::concentration(volume, 0, 1, NAN, stop);
            std::cout << "C1 benchmark (157x21x21, automatic floor): " << double(timing.nsecsElapsed()) / 1e6
                      << " ms, " << representative.fraction.size() * sizeof(double) << " value bytes" << std::endl;
            expect(representative.valid == volume.voxelCount(), "concentration covers the representative grid");
        }
        {
            auto settings = Imaging::defaults()["psf"].toObject();
            settings["min_r_squared"] = .35;
            settings["min_peak_fraction"] = .05;
            QVector<QPoint> pixels;
            for (int row = 0; row < 35; ++row)
                for (int col = 0; col < 31; ++col)
                    pixels.append({col, row});
            QVector<double> x;
            for (int j = -5; j <= 5; ++j)
                x.append(j);
            for (auto kind : {ImagingPsf::Constant, ImagingPsf::Varying, ImagingPsf::Empirical}) {
                ImageMatrix data(pixels.size(), x.size());
                for (int j = 0; j < x.size(); ++j)
                    for (int k = 0; k < pixels.size(); ++k) {
                        const double r = pixels[k].y() - 17 - x[j], c = pixels[k].x() - 13.;
                        const double f = kind == ImagingPsf::Varying ? std::exp(.11 * x[j]) : 1.;
                        data(k, j) = 3. + 100. * f * std::exp(-.5 * (r * r / (2 * f * f) + c * c / 2.));
                        if (kind == ImagingPsf::Empirical)
                            data(k, j) +=
                                53. *
                                std::exp(-.5 * ((c - 3.4) * (c - 3.4) / 1.1 + (r - .6) * (r - .6) / 1.3));
                    }
                auto m = Imaging::fitPsf(data, pixels, x, settings, stop);
                expect(m.kind == kind, "held-out whole-ROI predictions select the known spot family");
                expect(m.selection["scored_positions"].toInt() == x.size() &&
                           m.selection["fold_rmse"].toArray().size() == x.size(),
                       "every foil image scored");
                const auto pred = Imaging::evaluatePsf(m, pixels, {.5});
                expect(pred.allFinite() && pred.minCoeff() >= 0.,
                       "selected model yields a finite nonnegative forward operator");
                if (kind == ImagingPsf::Varying) {
                    auto altered = data;
                    altered.col(5) *= 3;
                    const auto changed = Imaging::fitPsf(altered, pixels, x, settings, stop);
                    expect(
                        changed.selection["fold_rmse"]
                                .toArray()[5]
                                .toObject()["varying_gaussian"]
                                .toDouble() >
                            m.selection["fold_rmse"].toArray()[5].toObject()["varying_gaussian"].toDouble(),
                        "a held-out outlier is not fitted away");
                    QVector<double> trainX = x;
                    trainX.removeAt(5);
                    ImageMatrix training(data.rows(), data.cols() - 1);
                    training.leftCols(5) = data.leftCols(5);
                    training.rightCols(5) = data.rightCols(5);
                    const auto independent = Imaging::fitPsf(training, pixels, trainX, settings, stop);
                    const ImageMatrix forecast = Imaging::evaluatePsf(independent, pixels, {x[5]});
                    const double rmse = std::sqrt(
                        (forecast.col(0).array() + independent.calibrationOffset - altered.col(5).array())
                            .square()
                            .mean());
                    const auto logged = changed.selection["fold_rmse"].toArray()[5].toObject();
                    expect(independent.kind == ImagingPsf::Varying &&
                               std::abs(logged["varying_gaussian"].toDouble() - rmse) < 1e-9,
                           "held-out score matches a calibration built without the test image");
                    auto fixed = settings;
                    fixed["auto_select_model"] = false;
                    const auto legacy = Imaging::fitPsf(data, pixels, x, fixed, stop);
                    expect(legacy.kind == ImagingPsf::Constant && legacy.selection["status"] == "disabled",
                           "the fixed Gaussian remains available");
                    expect(legacy.selection["fold_rmse"].isUndefined(),
                           "fixed baseline skips model selection");
                }
            }
        }
        {
            ImageMatrix op(3, 2), d(3, 2), v(3, 2);
            op << 1, 0, 0, 1, 1, 0;
            d << 2, 2, 4, 4, 10, 10;
            v << 0, 99, 1, 1, 99, 0;
            auto rec = Imaging::defaults()["reconstruction"].toObject();
            rec["fit_gains"] = false;
            QJsonObject stats{{"variance_weighted", true}, {"sigma_floor", 1.}};
            auto fit = fitOperators({{"A", &op, &d, &v}}, rec, stats, stop);
            expect(
                std::abs(fit.rho(0, 0) - 2.1 / 1.01) < 1e-5 &&
                    std::abs(fit.rho(0, 1) - 10.02 / 1.01) < 1e-5 && std::abs(fit.rho(1, 0) - 4.) < 1e-5,
                "each spatial position has its own inverse-variance NNLS objective, including zero counts");
            ImagingSolverInfo info;
            auto t =
                Imaging::tv(fit.normal(), fit.b, 1, 2, {1., 1., 1.}, 0., 500, 1e-9, fit.rho, stop, &info);
            expect(info.converged && (t - fit.rho).norm() < 1e-5, "zero-lambda weighted TV agrees with WLS");
            op(2, 1) = 1.;
            auto mixed = fitOperators({{"A", &op, &d, &v}}, rec, stats, stop);
            for (int col = 0; col < 2; ++col) {
                const double u = 1. / (1. + v(0, col)), w = 1. / (1. + v(2, col)), mid = .5;
                const double h0 = u + w, h1 = mid + w, b0 = 2. * u + 10. * w, b1 = 4. * mid + 10. * w,
                             det = h0 * h1 - w * w;
                expect(std::abs(mixed.rho(0, col) - (b0 * h1 - b1 * w) / det) < 1e-5 &&
                           std::abs(mixed.rho(1, col) - (b1 * h0 - b0 * w) / det) < 1e-5,
                       "depth cross terms match independent two-by-two weighted normal equations");
            }
            ImageMatrix identity = ImageMatrix::Identity(3, 3), signal = ImageMatrix::Zero(3, 4);
            signal.row(1).setOnes();
            ImageMatrix twice = 2. * signal, vari = ImageMatrix::Ones(3, 4);
            QVector<FitObservation> obs{{"A", &identity, &signal, &vari},
                                        {"B", &identity, &twice, &vari},
                                        {"C", &identity, &signal, &vari},
                                        {"D", &identity, &twice, &vari}};
            rec["fit_gains"] = true;
            rec["anchor_roi"] = "A";
            auto gain = fitOperators(obs, rec, stats, stop);
            expect(gain.gainConverged && std::abs(gain.gains[1] - 2.) < .001,
                   "weighted crystal gains recover a known relative efficiency");
            auto config = Imaging::defaults();
            config["statistics"] = stats;
            config["reconstruction"] = rec;
            auto checked = compareCrystalGroups(obs, {{-1., 0., 1.}, {0., 1.}, {0., 1.}}, config, .01, stop);
            auto runs = checked["runs"].toArray();
            auto first = runs.first().toObject()["X"].toObject();
            expect(runs.size() == 12 && checked["converged_runs"].toInt() > 0 &&
                       std::abs(first["left_mm"].toDouble() + .5) < 1e-5 &&
                       std::abs(first["thickness_mm"].toDouble() - 1.) < 1e-5,
                   "independent crystal groups, alternate anchors, and TV reproduce known axial boundaries");
            const auto votes =
                qUncompress(QByteArray::fromBase64(checked["converged_votes"].toString().toLatin1()));
            expect(votes.size() == 12 && votes[0] == 0 && votes[4] == checked["converged_runs"].toInt(),
                   "local protrusion map counts only converged reconstructions");
        }
        {
            QTemporaryDir cacheTest;
            auto config = ImagingFixture::create(cacheTest.filePath("scan"), false, false, false, true);
            config["spatial_calibration"] = QJsonObject{{"cache_directory", cacheTest.filePath("cache")}};
            const auto first = Imaging::run(config, stop);
            const auto initial = first.summary["foil_calibration_cache"].toObject();
            auto input = config["input"].toObject();
            const auto secondSample = cacheTest.filePath("another-sample.nxs");
            expect(QFile::copy(input["sample_nxs"].toString(), secondSample), "prepare another sample for cached foil");
            input["sample_nxs"] = secondSample;
            config["input"] = input;
            config["direct"] = QJsonObject{{"geometry_source", "reference"}, {"analyzer_kev", 1.}};
            const auto bond = BondImaging::prepareGeometry(*BondImaging::prepareInputs(config, stop), config, stop);
            const auto reuse = bond->diagnostics["foil_calibration_cache"].toObject();
            config.remove("direct");
            auto runtime = config["runtime"].toObject();
            runtime["output_dir"] = cacheTest.filePath("repeat");
            config["runtime"] = runtime;
            const auto repeat = Imaging::run(config, stop);
            expect(initial["status"] == "created" && reuse["status"] == "reused" &&
                       initial["directory"] == reuse["directory"] &&
                       repeat.summary["foil_calibration_cache"].toObject()["status"] == "reused" &&
                       (repeat.primary - first.primary).norm() == 0.,
                   "3D and IXS reuse persisted optical calibration for another sample without changing the reconstruction");
            const auto secondFoil = cacheTest.filePath("another-foil.nxs");
            expect(QFile::copy(input["calibration_nxs"].toString(), secondFoil), "prepare a new foil source");
            input["calibration_nxs"] = secondFoil;
            config["input"] = input;
            config["direct"] = QJsonObject{{"geometry_source", "reference"}, {"analyzer_kev", 1.}};
            const auto updated = BondImaging::prepareGeometry(*BondImaging::prepareInputs(config, stop), config, stop);
            const auto rebuilt = updated->diagnostics["foil_calibration_cache"].toObject();
            expect(rebuilt["status"] == "created" && rebuilt["directory"] != initial["directory"],
                   "choosing another foil builds its own calibration");
        }
        auto weights = Imaging::matchedWeights({1, 2, 4}, {1, 1.5, 4});
        expect(std::abs(std::accumulate(weights.first.begin(), weights.first.end(), 0.) - 3) < 1e-12,
               "reference interpolation preserves integrated constant spectrum");
        expect(throws([&] { Imaging::matchedWeights({1, 2}, {.9, 2}); }), "no energy extrapolation");
        {
            QTemporaryDir temp;
            auto config = ImagingFixture::create(temp.filePath("crop"), false, true, true, true, false,
                                                 false, 5, {1.25, 1.75});
            config["spatial_calibration"] = QJsonObject{{"match_sample_band", true}};
            const auto result = Imaging::run(config, stop);
            const auto band = result.summary["energy_integration"].toObject();
            ImagingH5 inputs(result.directory + "/tomography_inputs.h5");
            const QString signal = "rois/1_test/D_band_pyz";
            const int centralPixel = (23 * 19 + 9) * 4;
            expect(result.summary["energy_range_kev"] == QJsonArray{1.25, 1.75} &&
                       band["discarded_sample_energies_kev"] == QJsonArray{1., 2.} &&
                       band["used_sample_frames"].toInt() == 12 && band["discarded_sample_frames"].toInt() == 9 &&
                       inputs.read("integration_energy_kev") == QVector<double>{1.25, 1.5, 1.75} &&
                       inputs.read("energy_weights_kev") == QVector<double>{0., .125, .25, .125, 0.} &&
                       inputs.read("reference_effective_energy_weights_kev") == QVector<double>{.125, .25, .125} &&
                       inputs.read(signal)[centralPixel] == 800.,
                   "3D imaging trims both ends, excludes reordered frames and repeats, and reweights the retained band");
            const auto blankPath = temp.filePath("blank.nxs");
            {
                ImagingH5 blank(blankPath, true);
                const double energy[] = {1.5, 1.75}, monitor[] = {2., 2.};
                blank.write("entry/instrument/M_DCM_B5Energy_setpoint", {2}, energy);
                blank.write("entry/data/D_SiC_Current1", {2}, monitor);
                QVector<quint64> counts(2 * 47 * 19, 10);
                blank.writeUInt("entry/data/D_LAMBDA", {2, 47, 19}, counts.constData());
            }
            auto runtime = config["runtime"].toObject();
            runtime["output_dir"] = temp.filePath("blank-output");
            config["runtime"] = runtime;
            auto stats = config["statistics"].toObject();
            stats["blank_nxs"] = blankPath;
            config["statistics"] = stats;
            const auto withBlank = Imaging::run(config, stop);
            ImagingH5 corrected(withBlank.directory + "/tomography_inputs.h5");
            expect(withBlank.summary["energy_range_kev"] == QJsonArray{1.5, 1.75} &&
                       corrected.read("energy_weights_kev") == QVector<double>{0., 0., .125, .125, 0.} &&
                       corrected.read("rois/1_test/B_band").first() == 2.5 &&
                       corrected.read("rois/1_test/B_variance").first() == .3125,
                   "a selected blank further limits the shared integration and uses the same energy weights");
            auto one = ImagingFixture::create(temp.filePath("one"), false, false, false, false, false,
                                              false, 5, {1.3, 1.7});
            auto none = ImagingFixture::create(temp.filePath("none"), false, false, false, false, false,
                                               false, 5, {3., 4.});
            one["spatial_calibration"] = config["spatial_calibration"];
            none["spatial_calibration"] = config["spatial_calibration"];
            expect(throws([&] { Imaging::validate(one, stop); }) && throws([&] { Imaging::validate(none, stop); }),
                   "explicit energy matching requires at least two covered sample points");

            const auto target = ImagingFixture::create(temp.filePath("target"));
            auto legacy = target;
            legacy.remove("spatial_calibration");
            const auto legacyPath = temp.filePath("config.resolved.json");
            ImageUtil::saveJson(legacyPath, legacy);
            expect(Imaging::loadConfig(legacyPath, nullptr, true)["spatial_calibration"].toObject()["match_sample_band"].toBool(),
                   "historical resolved results reopen with their original energy-matched calibration mode");
            none["spatial_calibration"] = QJsonObject{
                {"verification_nxs", target["input"].toObject()["calibration_nxs"]}};
            none["statistics"] = stats;
            const auto independent = Imaging::run(none, stop);
            const auto full = independent.summary["energy_integration"].toObject();
            QFile checked(independent.directory + "/spatial_response_verification.json");
            expect(checked.open(QIODevice::ReadOnly), "write spatial response verification report");
            const auto verification = QJsonDocument::fromJson(checked.readAll()).object();
            const auto spot = verification["crystals"].toObject()["1_test"].toObject();
            expect(full["calibration_mode"] == "foil-native-spatial" &&
                       full["calibration_range_kev"] == QJsonArray{3., 4.} &&
                       full["used_range_kev"] == QJsonArray{1., 2.} && full["used_sample_frames"].toInt() == 20 &&
                       full["blank_corrected_sample_energies_kev"] == QJsonArray{1.5, 1.75} &&
                       verification["status"] == "full_target_band_compared" &&
                       spot["compared_x_positions"].toInt() == 9 &&
                       spot["centroid_shift_p90_pixels"].toDouble(100.) < 1e-8 &&
                       spot["normalized_pixel_distance_p90"].toDouble(1.) < 1e-8,
                   "3D uses all sample points for disjoint foil energies and independently compares the target spots");
        }
        {
            QTemporaryDir tmp;
            auto config = ImagingFixture::create(tmp.filePath("analytic"));
            auto input = config["input"].toObject();
            expect(QFile::remove(input["calibration_nxs"].toString()), "remove the synthetic foil");
            input["calibration_nxs"] = "";
            config["input"] = input;
            auto acq = config["acquisition"].toObject();
            acq["calibration_exposure_s"] = QJsonValue{};
            config["acquisition"] = acq;
            config["roi"] = QJsonObject{{"label_overrides", QJsonObject{{"1", "VU-A1"}}}};
            config["direct"] = QJsonObject{{"analyzer_kev", 12.}, {"monitor_normalized", false},
                                          {"analytic", QJsonObject{{"magnification", 1.2}}}};
            const auto inputs = BondImaging::prepareInputs(config, stop);
            const auto geometry = BondImaging::prepareGeometry(*inputs, config, stop);
            const auto &crystal = geometry->crystals.first();
            const double radians = std::acos(-1.) / 180.;
            const double cosine = std::cos(104. * radians) * std::cos(-7. * radians);
            const double speed = 1.2 * std::sqrt(1. - cosine * cosine) / .055;
            const double waveNumberPerKev = 2. * std::acos(-1.) / 12.398419297617678;
            const auto momentum = [&](double incident) {
                return waveNumberPerKev * std::sqrt(incident * incident + 144. - 24. * incident * cosine);
            };
            expect(std::abs(crystal.rowSlope - speed) < 1e-12 && crystal.columnSlope == 0. &&
                       std::abs(crystal.mmPerPixel - 1. / speed) < 1e-12 &&
                       std::abs(crystal.angleDeg - std::acos(cosine) / radians) < 1e-12 &&
                       std::abs(crystal.qInvAngstrom - .5 * (momentum(1.) + momentum(2.))) < 1e-12,
                   "analytic_speed_formula from module and crystal position");
            const auto direct = BondImaging::run(config, stop);
            const auto selected = direct.select(0);
            const auto corrected = BondImaging::process(selected, selected.axes[0], {}, stop);
            const auto resultPath = tmp.filePath("relative.h5");
            BondImaging::saveV2(resultPath, direct, stop);
            const auto loaded = BondImaging::loadV2(resultPath);
            expect(geometry->config["direct"].toObject()["geometry_source"] == "analytic" &&
                       std::abs(crystal.rowIntercept - 23.) < 1e-12 &&
                       std::abs(crystal.columnIntercept - 9.) < 1e-12 &&
                       geometry->inputs.validation.calibration.axes.isEmpty() && !geometry->inputs.sourceRevision.contains("calibration_nxs") &&
                       geometry->inputs.validation.calibration.imageSize == geometry->inputs.validation.sample.imageSize &&
                       !corrected.isEmpty() && corrected == selected.intensity && loaded.rate == direct.rate &&
                       std::isnan(loaded.crystals.first().fwhmMm) && loaded.diagnostics["geometry_source"] == "analytic" &&
                       QFileInfo::exists(tmp.filePath("relative_inputs/bond_inputs.h5")) &&
                       !QFileInfo::exists(tmp.filePath("relative_inputs/calibration.h5")),
                   "analytic_no_calibration");
            expect(throws([&] { Imaging::run(config, stop); }) && throws([&] { Imaging::validate(config, stop); }),
                   "3D still requires a foil scan with a direct config present");
            auto incidentConfig = config;
            auto incidentSettings = config["direct"].toObject();
            incidentSettings.remove("analyzer_kev");
            incidentConfig["direct"] = incidentSettings;
            const auto incident = BondImaging::run(incidentConfig, stop);
            const auto incidentPath = tmp.filePath("incident.h5");
            BondImaging::saveV2(incidentPath, incident, stop);
            const auto loadedIncident = BondImaging::loadV2(incidentPath);
            expect(loadedIncident.axes == direct.axes && loadedIncident.rate == direct.rate &&
                       loadedIncident.crystals.first().angleDeg == crystal.angleDeg &&
                       std::isnan(loadedIncident.crystals.first().analyzerKev) &&
                       std::isnan(loadedIncident.crystals.first().qInvAngstrom),
                   "without analyzer energies analytic binning round-trips using identical incident-energy data");
            auto signedConfig = config;
            signedConfig["roi"] = QJsonObject{{"label_overrides", QJsonObject{{"1", "VU-C2"}}}};
            signedConfig["grid"] = QJsonObject{{"x_step_mm", .125}};
            auto signedSettings = QJsonObject{{"geometry_source", "analytic"}, {"analyzer_kev", 12.},
                                               {"monitor_normalized", false}};
            auto anchor = QJsonObject{{"magnification", .55}, {"anchor", "explicit"},
                                      {"row_at_x0", 3.}, {"col_at_x0", 9.}, {"x_origin_mm", 1.}};
            signedSettings["analytic"] = anchor;
            signedConfig["direct"] = signedSettings;
            const auto forward = BondImaging::run(signedConfig, stop);
            anchor["trajectory_angle_deg"] = 180.;
            signedSettings["analytic"] = anchor;
            signedConfig["direct"] = signedSettings;
            const auto backward = BondImaging::run(signedConfig, stop);
            const auto &x = forward.axes[1];
            const auto &mirror = backward.axes[1];
            const auto nx = x.size();
            bool mirrored = nx == mirror.size();
            float maximum = -1.f;
            double peak = NAN;
            for (qsizetype j = 0; mirrored && j < nx; ++j) {
                mirrored = std::abs(x[j] + mirror[nx - j - 1] - 2.) < 1e-12;
                const auto a = forward.rate.first()[forward.voxel(j, 0, 0)];
                if (a > maximum) {
                    maximum = a;
                    peak = x[j];
                }
                for (int e = 0; e < 2; ++e)
                    for (int y = 0; y < 2; ++y)
                        for (int z = 0; z < 2; ++z)
                            mirrored &= std::abs(forward.rate.first()[e * forward.voxelCount() + forward.voxel(j, y, z)] -
                                                 backward.rate.first()[e * backward.voxelCount() +
                                                                       backward.voxel(nx - j - 1, y, z)]) <= 1e-5f;
            }
            expect(mirrored && peak == 3. && forward.crystals.first().rowSlope > 0. &&
                       backward.crystals.first().rowSlope < 0. && backward.crystals.first().columnSlope == 0.,
                   "sign_convention");
        }
        {
            QTemporaryDir tmp;
            auto config = ImagingFixture::create(tmp.filePath("comparison"), false, false, false, false, false,
                                                 false, 2, {1., 2.}, false, true);
            config["psf"] = QJsonObject{{"auto_select_model", false}};
            config["roi"] = QJsonObject{{"label_overrides", QJsonObject{{"1", "VU-C2"}}}};
            const double pitch = .055;
            const double trueMagnification = std::hypot(8., 4.) * pitch;
            const double direction = std::atan2(4., 8.) * 180. / std::acos(-1.);
            auto model = QJsonObject{{"magnification", trueMagnification}, {"trajectory_angle_deg", direction},
                                     {"anchor", "explicit"}, {"row_at_x0", 23.}, {"col_at_x0", 9.},
                                     {"fwhm_px", 2.5}};
            auto direct = QJsonObject{{"geometry_source", "analytic"}, {"analyzer_kev", 12.}, {"analytic", model}};
            config["direct"] = direct;
            const auto volume = BondImaging::run(config, stop);
            const auto comparison = volume.diagnostics["geometry_reference_comparison"].toObject();
            const auto pair = comparison["crystals"].toObject()["1_VU-C2"].toObject();
            expect(comparison["status"] == "ok" && pair["sign_consistent"].toBool() &&
                       std::abs(pair["ratio"].toDouble() - 1.) < 1e-6 && volume.crystals.first().fwhmMm > 0.,
                   "analytic_vs_reference");
            const auto outputPath = tmp.filePath("compare.h5");
            BondImaging::saveV2(outputPath, volume, stop);
            for (const auto &name : {"bond_validation.json", "bond_summary.json"}) {
                QFile report(tmp.filePath(QStringLiteral("compare_inputs/") + name));
                expect(report.open(QIODevice::ReadOnly) &&
                    QJsonDocument::fromJson(report.readAll()).object()["geometry_reference_comparison"] == comparison,
                    name);
            }

            model["magnification"] = 1.;
            model["fit_magnification"] = true;
            direct["analytic"] = model;
            config["direct"] = direct;
            const auto fitted = BondImaging::run(config, stop);
            const auto magnificationFit = fitted.diagnostics["magnification_fit"].toObject();
            expect(fitted.diagnostics["geometry_source"] == "analytic" &&
                       std::abs(fitted.diagnostics["magnification"].toDouble() - trueMagnification) < 1e-6 &&
                       magnificationFit["by_crystal"].toObject().contains("1_VU-C2") && magnificationFit["mad"] == 0.,
                   "m_fit");

            model["fit_magnification"] = false;
            model["magnification"] = trueMagnification;
            model["trajectory_angle_deg"] = direction + 180.;
            direct["analytic"] = model;
            config["direct"] = direct;
            const auto mismatch = BondImaging::run(config, stop);
            expect(mismatch.diagnostics["geometry_reference_comparison"].toObject()["status"] == "mismatch" &&
                       mismatch.rate.size() == 1,
                   "misaligned reference comparison still produces analytic rates");

            model["trajectory_angle_deg"] = direction;
            direct["analytic"] = model;
            config["direct"] = direct;
            auto input = config["input"].toObject();
            input["calibration_nxs"] = tmp.filePath("absent.nxs");
            config["input"] = input;
            const auto optional = BondImaging::run(config, stop);
            expect(optional.diagnostics["geometry_reference_comparison"].toObject()["status"] == "unavailable" &&
                       optional.rate == volume.rate,
                   "unavailable optional reference leaves analytic rates unchanged");
            input["calibration_nxs"] = "";
            config["input"] = input;
            const auto &crystal = volume.crystals.first();
            QFile tableSlopes(tmp.filePath("slopes.tsv"));
            const auto rows = QStringLiteral("key\tanalyzer_kev\trow_slope\tcol_slope\n1_VU-C2\t12\t%1\t%2\n")
                .arg(crystal.rowSlope, 0, 'g', 17).arg(crystal.columnSlope, 0, 'g', 17).toUtf8();
            expect(tableSlopes.open(QIODevice::WriteOnly) && tableSlopes.write(rows) == rows.size(),
                   "write analytic slopes as a TSV");
            tableSlopes.close();
            auto explicitTable = direct;
            explicitTable["geometry_source"] = "table";
            explicitTable["geometry_table"] = tableSlopes.fileName();
            config["direct"] = explicitTable;
            const auto tabulated = BondImaging::run(config, stop);
            expect(tabulated.diagnostics["geometry_source"] == "table" && volume.axes == tabulated.axes &&
                       std::memcmp(volume.rate.first().constData(), tabulated.rate.first().constData(),
                                   volume.rate.first().size() * sizeof(float)) == 0,
                   "table_mode");

            auto changedAcq = config["acquisition"].toObject();
            changedAcq["foil_thickness_mm"] = .9;
            changedAcq["sample_exposure_s"] = 1.;
            config["acquisition"] = changedAcq;
            config["direct"] = direct;
            const auto shifted = BondImaging::run(config, stop);
            expect(shifted.diagnostics["analytic_geometry_key"] == volume.diagnostics["analytic_geometry_key"],
                   "analytic slope cache ignores exposure and foil thickness");

            QFile legacy(tmp.filePath("legacy.tsv"));
            expect(legacy.open(QIODevice::WriteOnly) &&
                       legacy.write("key\tq_inv_angstrom\ttwo_theta_deg\tanalyzer_kev\n1_VU-C2\t3\t12\t12\n") > 0,
                   "write legacy crystal angle and q columns");
            legacy.close();
            direct["geometry_table"] = legacy.fileName();
            direct["q_inv_angstrom"] = 3.;
            config["direct"] = direct;
            const auto automatic = BondImaging::run(config, stop);
            expect(std::abs(automatic.crystals.first().angleDeg - 90.) < 1e-12 &&
                       automatic.rate == shifted.rate &&
                       !automatic.diagnostics["config"].toObject()["direct"].toObject().contains("q_inv_angstrom"),
                   "legacy crystal angle and q inputs do not override computed geometry");

            config["roi"] = QJsonObject{{"label_overrides", QJsonObject{{"1", "HL-C2"}}}};
            const auto guiMetadata = BondImaging::run(config, stop);
            expect(std::abs(guiMetadata.crystals.first().angleDeg - 81.) < 1e-12,
                   "read module angles from GUI metadata when instrument metadata are absent");
            config["roi"] = QJsonObject{{"label_overrides", QJsonObject{{"1", "HB-C2"}}}};
            expect(throws([&] { BondImaging::run(config, stop); }),
                   "analytic mode reports a missing module angle instead of using legacy crystal angles");
            direct["module_angles_deg"] = QJsonObject{{"HB", 80.}};
            config["direct"] = direct;
            const auto manualModule = BondImaging::run(config, stop);
            expect(std::abs(manualModule.crystals.first().angleDeg - 80.) < 1e-12 &&
                       manualModule.diagnostics["analytic_geometry_key"] != shifted.diagnostics["analytic_geometry_key"],
                   "manual module angle fills missing metadata and changes the slope cache key");
        }
        {
            QTemporaryDir tmp;
            auto canonical = ImagingFixture::create(tmp.filePath("canonical"), false, false, false, false, false,
                                                    true, 2, {1., 2.}, true);
            const auto tablePath = tmp.filePath("geometry.tsv");
            QFile table(tablePath);
            expect(table.open(QIODevice::WriteOnly) &&
                       table.write("key\tq_inv_angstrom\tanalyzer_kev\tangle_deg\n"
                                   "1_test\t\t1\t30\n2_second\t\t2\t45\n") > 0,
                   "write two-crystal elastic geometry");
            table.close();
            canonical["direct"] = QJsonObject{{"q_geometry", tablePath}, {"geometry_source", "reference"},
                                              {"monitor_normalized", false}};
            const auto direct = BondImaging::run(canonical, stop);
            const auto v = direct.select(0);
            expect(direct.rate.size() == 2 && v.converged == QVector<bool>{true, true} &&
                       v.voxelCount() > 21 * 2 * 2 && direct.diagnostics["x_outside_reference"].toBool() &&
                       direct.dwell == QVector<double>(8, .5),
                   "direct IXS keeps two crystals and records per-cell dwell");
            const auto raw = direct.diagnostics["raw_counts_by_crystal"].toArray();
            const auto dropped = direct.diagnostics["out_of_range_counts_by_crystal"].toArray();
            const auto retained = direct.diagnostics["retained_counts_before_float32"].toArray();
            bool conserved = raw.size() == 2;
            bool aligned = true;
            for (int i = 0; i < 2; ++i) {
                const double inputCounts = raw[i].toDouble();
                conserved &= inputCounts > 0. &&
                             std::abs(retained[i].toDouble() + dropped[i].toDouble() - inputCounts) /
                                 inputCounts < 1e-12;
                const auto selected = direct.select(i);
                const auto voxels = selected.voxelCount();
                const auto a = std::accumulate(selected.intensity.cbegin(), selected.intensity.cbegin() + voxels, 0.);
                const auto b = std::accumulate(selected.intensity.cbegin() + voxels, selected.intensity.cend(), 0.);
                const double loss = 1000. * (selected.axes[0][b > a] - selected.diagnostics["analyzer_kev"].toDouble());
                aligned &= std::abs(loss) <= .2 && selected.diagnostics["units"] == "Hz/analyser/voxel";
            }
            expect(conserved, "triangle splat conserves raw counts including the discarded share");
            expect(aligned, "two elastic peaks align on their individual loss axes and keep Hz/analyser/voxel");
            auto repeated = ImagingFixture::create(tmp.filePath("repeated"), false, true, false, false, false,
                                                  true, 2, {1., 2.}, true);
            repeated["direct"] = canonical["direct"];
            const auto withThreads = [](QJsonObject config, qint64 threads) {
                auto runtime = config["runtime"].toObject();
                runtime["threads"] = threads;
                config["runtime"] = runtime;
                return config;
            };
            const auto one = BondImaging::run(withThreads(repeated, 1), stop);
            const auto eight = BondImaging::run(withThreads(repeated, 8), stop);
            bool identical = one.rate.size() == eight.rate.size() && one.axes == eight.axes &&
                             one.diagnostics["input_validation"].toObject()["sample"].toObject()["repeated_frames"].toInt() > 0;
            for (qsizetype i = 0; identical && i < one.rate.size(); ++i)
                identical = one.rate[i].size() == eight.rate[i].size() &&
                    std::memcmp(one.rate[i].constData(), eight.rate[i].constData(),
                                one.rate[i].size() * sizeof(float)) == 0;
            expect(identical, "pipeline_order_equivalence: repeated exposures preserve every rate bit at 1 and 8 threads");
            const auto singleFile = tmp.filePath("one.h5"), eightFile = tmp.filePath("eight.h5");
            BondImaging::saveV2(singleFile, one, stop);
            QThread::msleep(1100);
            BondImaging::saveV2(eightFile, eight, stop);
            const auto hash = [](const QString &path) {
                QFile file(path);
                QCryptographicHash sha(QCryptographicHash::Sha256);
                return file.open(QIODevice::ReadOnly) && sha.addData(&file) ? sha.result() : QByteArray{};
            };
            expect(!hash(singleFile).isEmpty() && hash(singleFile) == hash(eightFile),
                   "threads_determinism: full HDF5 SHA256 matches at 1 and 8 threads");
            const auto clamped = BondImaging::run(withThreads(repeated, 100000), stop);
            expect(clamped.diagnostics["threads"].toInt() == tbb::info::default_concurrency() &&
                       !clamped.diagnostics["timings"].toObject()["thread_limit"].toObject()["warning"].toString().isEmpty(),
                   "threads_clamped records the hardware cap");
            const auto inputsForCancel = BondImaging::prepareInputs(withThreads(repeated, 8), stop);
            const auto geometryForCancel = BondImaging::prepareGeometry(*inputsForCancel, inputsForCancel->config, stop);
            std::atomic_bool pipelineStop{false};
            int callbacks = 0;
            expect(throws([&] { BondImaging::prepareCounts(geometryForCancel, pipelineStop, [&](const QString &, int) {
                       ++callbacks;
                       pipelineStop.store(true);
                   }); }) && callbacks == 1 && BondImaging::prepareCounts(geometryForCancel, stop)->counts.size() == 2,
                   "cancel_joins: the ordered pipeline cancels on a token and the next run completes");
            const auto outputPath = tmp.filePath("direct.h5");
            BondImaging::saveV2(outputPath, direct, stop);
            const auto reopened = BondImaging::loadV2(outputPath);
            expect(reopened.rate == direct.rate && reopened.axes == direct.axes &&
                       reopened.dose == direct.dose && reopened.dwell == direct.dwell &&
                       reopened.select(1).intensity == direct.select(1).intensity &&
                       QFileInfo::exists(tmp.filePath("direct_inputs/bond_inputs.h5")) &&
                       QFileInfo::exists(tmp.filePath("direct_inputs/calibration.h5")) &&
                       throws([&] { BondImaging::saveV2(outputPath, direct, stop); }),
                   "v2 round-trip preserves float32 values and sample/foil dwell without overwriting");
            auto normalized = canonical;
            auto settings = normalized["direct"].toObject();
            settings["monitor_normalized"] = true;
            normalized["direct"] = settings;
            const auto divided = BondImaging::run(normalized, stop);
            expect(divided.diagnostics["I0_ref"].toDouble() == 3. &&
                       divided.select(0).diagnostics["units"].toString().contains("I0_ref=3"),
                   "monitor-normalized rate records the scan median and unit qualifier");
            expect(BondDirect::monitorReference({7., 1., 3.}, stop) == 3. &&
                       BondDirect::monitorReference({8., 2., 1., 4.}, stop) == 3. &&
                       throws([&] { BondDirect::monitorReference({}, stop); }) &&
                       throws([&] { BondDirect::monitorReference({1., NAN, 2.}, stop); }) &&
                       throws([&] { BondDirect::monitorReference({1.}, std::atomic_bool{true}); }),
                   "monitor preview uses the binning median for odd and even scans and respects cancellation");
            auto noAnalyzer = canonical;
            noAnalyzer["direct"] = QJsonObject{{"geometry_source", "reference"}, {"monitor_normalized", false}};
            const auto uncalibrated = BondImaging::run(noAnalyzer, stop);
            expect(uncalibrated.rate == direct.rate && std::isnan(uncalibrated.crystals.first().analyzerKev),
                   "reference geometry can bin without energy calibration");
            QFile incomplete(tmp.filePath("incomplete.tsv"));
            expect(incomplete.open(QIODevice::WriteOnly) && incomplete.write("1_test\t\t1\t30\n") > 0,
                   "write a geometry table missing the second crystal");
            incomplete.close();
            auto missingCrystal = canonical;
            missingCrystal["direct"] = QJsonObject{{"geometry_source", "reference"},
                                                   {"q_geometry", incomplete.fileName()}};
            const auto partial = BondImaging::run(missingCrystal, stop);
            const auto partialSources = partial.diagnostics["energy_zero_source"].toObject();
            expect(partial.crystals[0].analyzerKev == 1. && std::isnan(partial.crystals[1].analyzerKev) &&
                       partialSources["1_test"] == "table" && partialSources["2_second"] == "missing",
                   "a partial energy calibration keeps uncalibrated crystals");

            const auto elasticFile = tmp.filePath("elastic.nxs");
            constexpr int points = 81, height = 47, width = 38;
            QVector<double> elasticEnergy, monitor, detector(points * height * width, 0.);
            for (int frame = 0; frame < points; ++frame) {
                const double energy = 9.700 - frame * .0001;
                const double flux = 2. + frame * .05;
                elasticEnergy.append(energy);
                monitor.append(-flux);
                const auto peak = [energy, flux](double center) {
                    return flux * (3. + 100. / (1. + std::pow((energy - center) * 1000. / .35, 2.)));
                };
                detector[frame * height * width] = peak(9.694);
                detector[frame * height * width + 19] = peak(9.697);
            }
            const auto writeElastic = [&](const QString &path, bool withMonitor = true) {
                ImagingH5 elastic(path, true);
                elastic.write("/entry/instrument/M_DCM_B5Energy_readback", {points}, elasticEnergy.constData());
                if (withMonitor)
                    elastic.write("/entry/data/D_SiC_Current1", {points}, monitor.constData());
                elastic.write("/entry/data/D_LAMBDA", {points, height, width}, detector.constData());
            };
            writeElastic(elasticFile);
            auto elasticConfig = noAnalyzer;
            auto elasticSettings = noAnalyzer["direct"].toObject();
            elasticSettings["elastic_scan_nxs"] = elasticFile;
            elasticConfig["direct"] = elasticSettings;
            const auto elasticInputs = BondImaging::prepareInputs(elasticConfig, stop);
            const auto elasticGeometry = BondImaging::prepareGeometry(*elasticInputs, elasticInputs->config, stop);
            const auto &preview = elasticGeometry->elasticScan;
            const auto fit = elasticGeometry->elasticFits.value("1_test");
            expect(preview.energyKev == elasticEnergy && preview.energyPath == "/entry/instrument/M_DCM_B5Energy_readback" &&
                       preview.i0Path == "/entry/data/D_SiC_Current1" && preview.i0Before == preview.i0After &&
                       preview.i0After.size() == points && preview.i0After.first() == 2. && preview.i0After.last() == 6. &&
                       preview.raw.size() == 2 && std::abs(preview.raw[0].value(60) - 103.) < 1e-8 &&
                       std::abs(preview.raw[1].value(30) - 103.) < 1e-8 && fit.accepted && fit.converged &&
                       fit.fitted.size() == points && std::abs(fit.centerKev - elasticGeometry->crystals[0].analyzerKev) < 1e-12,
                   "elastic preview retains the fit input, measured energy and absolute I0 in crystal order");
            const auto calibrated = BondImaging::build(*BondImaging::prepareCounts(elasticGeometry, stop), {}, stop);
            const auto report = calibrated.diagnostics["elastic_calibration"].toObject();
            expect(calibrated.rate == direct.rate && report["monitor_normalized"].toBool() &&
                       report["crystals"].toObject()["2_second"].toObject()["accepted"].toBool() &&
                       std::abs(calibrated.crystals[0].analyzerKev - 9.694) < 1e-7 &&
                       std::abs(calibrated.crystals[1].analyzerKev - 9.697) < 1e-7,
                   "elastic scan yields separate peak centers on a descending measured energy axis");
            const auto failedPeakFile = tmp.filePath("elastic_flat_crystal.nxs");
            for (int frame = 0; frame < points; ++frame)
                detector[frame * height * width + 19] = 0.;
            writeElastic(failedPeakFile);
            elasticSettings["elastic_scan_nxs"] = failedPeakFile;
            elasticSettings["analyzer_kev"] = 9.69;
            elasticConfig["direct"] = elasticSettings;
            const auto fallback = BondImaging::run(elasticConfig, stop);
            const auto fallbackFile = tmp.filePath("elastic_result.h5");
            BondImaging::saveV2(fallbackFile, fallback, stop);
            const auto saved = BondImaging::loadV2(fallbackFile);
            const auto failedFit = saved.diagnostics["elastic_calibration"].toObject()["crystals"]
                                       .toObject()["2_second"].toObject();
            const auto sources = saved.diagnostics["energy_zero_source"].toObject();
            expect(std::abs(saved.crystals[0].analyzerKev - 9.694) < 1e-7 &&
                       saved.crystals[1].analyzerKev == 9.69 && failedFit["accepted"].isBool() &&
                       sources["1_test"] == "elastic" && sources["2_second"] == "fallback" &&
                       !failedFit["accepted"].toBool() && !failedFit["reason"].toString().isEmpty(),
                   "an unfit crystal keeps its fallback while the good fit and rejection survive the result round-trip");
            const auto noMonitorFile = tmp.filePath("elastic_no_monitor.nxs");
            writeElastic(noMonitorFile, false);
            elasticSettings["elastic_scan_nxs"] = noMonitorFile;
            elasticSettings["geometry_table"] = tablePath;
            elasticConfig["direct"] = elasticSettings;
            const auto noMonitor = BondImaging::prepareGeometry(*elasticInputs, elasticConfig, stop);
            expect(noMonitor->elasticScan.i0Path.isEmpty() &&
                       noMonitor->elasticScan.raw.value(0).value(60) == detector[60 * height * width] &&
                       !noMonitor->elasticFits.value("2_second").reason.isEmpty() &&
                       noMonitor->diagnostics["energy_zero_source"].toObject()["2_second"] == "table" &&
                       noMonitor->crystals[1].analyzerKev == 2.,
                   "missing elastic I0 preserves counts and a rejected peak prefers the table over a fallback");
            auto smallBins = canonical;
            smallBins["grid"] = QJsonObject{{"x_step_mm", 1e-6}};
            expect(throws([&] { BondImaging::run(smallBins, stop); }), "more than 4096 X bins is rejected");
            auto geometry = std::make_shared<DirectSpatial>(*BondImaging::prepareGeometry(
                *BondImaging::prepareInputs(canonical, stop), canonical, stop));
            geometry->inputs.validation.sample.dwell[0] = 0.;
            expect(throws([&] { BondImaging::prepareCounts(geometry, stop); }), "zero dwell is rejected");
            geometry->inputs.validation.sample.axes[0].resize(5000);
            geometry->inputs.validation.sample.axes[1].resize(5000);
            BondDirect::setGrid(*geometry, geometry->crystals);
            expect(geometry->diagnostics["memory_warning"].toBool() &&
                       geometry->diagnostics["estimated_peak_bytes"].toInteger() > (1LL << 30) &&
                       !geometry->x.isEmpty(),
                   "large voxel grids warn without blocking binning or allocating rates during estimation");
            BondVolume integralVolume;
            integralVolume.axes = {{1., 2., 4., 6.}, {0., 1.}, {0., 1.}, {0., 1.}};
            integralVolume.converged.fill(true, 4);
            integralVolume.sensitivity = {1., 0.};
            for (double value : {2., 6., 10., 18.})
                integralVolume.intensity.append(QVector<double>(8, value));
            integralVolume.intensity[8 + 1] = NAN;
            const auto integral = BondImaging::energyIntegral(integralVolume, integralVolume.intensity, {1.5, 5.});
            expect(integral.size() == 8 && std::abs(integral[0] - 30.5) < 1e-12 &&
                       std::isnan(integral[1]) && std::isnan(integral[4]),
                   "voxel integrals use nonuniform energy spacing and interpolated limits, preserving invalid voxels");
            const auto integrate = [&](double lo, double hi) {
                return BondImaging::energyIntegral(integralVolume, integralVolume.intensity, {lo, hi});
            };
            integralVolume.converged[1] = false;
            expect(throws([&] { integrate(1., 6.); }) && throws([&] { integrate(3., 5.); }) &&
                       throws([&] { integrate(5., 5.); }) && throws([&] { integrate(4., 6.1); }) &&
                       std::abs(integrate(4., 6.)[0] - 28.) < 1e-12,
                   "voxel integrals reject invalid bounds or missing channels, including at interpolated endpoints");
            expect(throws([&] { BondImaging::energySlice(v, v.intensity, v.axes[0], .9, true); }),
                   "4D energy interpolation rejects extrapolation");
            auto bad = v;
            bad.converged[1] = false;
            expect(throws([&] { BondImaging::energySlice(bad, bad.intensity, bad.axes[0], 1.5, true); }) &&
                       !BondImaging::energySlice(bad, bad.intensity, bad.axes[0], 2, false).isEmpty(),
                   "unconverged channels stay available for raw diagnostics only");
            auto missing = ImagingFixture::create(tmp.filePath("missing"), true);
            expect(throws([&] { BondImaging::validate(missing, stop); }),
                   "4D validation rejects missing cells");
            std::atomic_bool cancelled{true};
            expect(throws([&] { BondImaging::run(canonical, cancelled); }), "direct IXS cancels before loading");
        }
        {
            BondVolume v;
            v.axes = {{0, 1, 2, 3, 4}, {0, 2}, {0, 1}, {0, 1}};
            v.converged.fill(true, 5);
            v.sensitivity = {1, 1};
            for (int e = 0; e < 5; ++e)
                for (qsizetype i = 0; i < v.voxelCount(); ++i)
                    v.intensity.append(10 + 2 * e + (e == 2 ? (i ? 4 : -4) : 0));
            BondSpectralSettings settings{{{0, 1}, {3, 4}}, QPair<double, double>{1, 3}};
            auto corrected = BondImaging::process(v, v.axes[0], settings, stop);
            expect(std::isnan(corrected[16]) && std::abs(corrected[17] - 1) < 1e-12 &&
                       std::abs(corrected[9]) < 1e-12,
                   "per-voxel subtraction removes a linear baseline and rejects nonpositive areas");
            settings.normalization.reset();
            corrected = BondImaging::process(v, v.axes[0], settings, stop);
            const auto low = BondImaging::energySlice(v, corrected, v.axes[0], .5, true);
            const auto high = BondImaging::energySlice(v, corrected, v.axes[0], 2, true);
            expect(std::abs(high[0] - low[0] + 4.) < 1e-12 &&
                       std::abs(high[1] - low[1] - 4.) < 1e-12,
                   "4D voxel differences support interpolated energies and both signs after background subtraction");

            const QVector<double> factor{1, 2, 4, 2, 1}, valence{3, 4, 6, 4, NAN};
            for (qsizetype e = 0; e < v.axes[0].size(); ++e)
                for (qsizetype i = 0; i < v.voxelCount(); ++i)
                    v.intensity[e * v.voxelCount() + i] =
                        (i + 1) * (valence[e] + 2 + e + (e == 2 ? 6 : 0)) / factor[e];
            settings.background = {{0, 1}};
            settings.compton = BondSpectralReference{factor, {5, 7, 10, 9, NAN}, valence, {0, 1}};
            corrected = BondImaging::process(v, v.axes[0], settings, stop);
            expect(std::abs(corrected[16] - 1.5) < 1e-12 && std::abs(corrected[17] - 3.) < 1e-12 &&
                       std::abs(corrected[24]) < 1e-12 && std::isnan(corrected[32]),
                   "Compton transfer removes the matched valence and residual while retaining spatial amplitude");
            const auto comptonSlice = BondImaging::energySlice(v, corrected, v.axes[0], 2.5, true);
            const auto uncovered = BondImaging::energySlice(v, corrected, v.axes[0], 3.5, true);
            expect(std::abs(comptonSlice[1] - 1.5) < 1e-12 && std::isnan(uncovered[1]),
                   "4D Compton-corrected slices preserve interpolation and missing reference coverage");
            settings.normalization = QPair<double, double>{1, 3};
            corrected = BondImaging::process(v, v.axes[0], settings, stop);
            expect(std::abs(corrected[16] - 1.) < 1e-12 && std::abs(corrected[17] - 1.) < 1e-12,
                   "optional area normalization runs after the Compton background has been removed");
            settings.normalization = QPair<double, double>{1, 4};
            expect(throws([&] { BondImaging::process(v, v.axes[0], settings, stop); }),
                   "area normalization rejects gaps in the Compton model coverage");
            const auto mesh = BondImaging::surface(v, {0, 0, 0, 0, 2, 2, 2, 2}, .5, stop);
            expect(!mesh.isEmpty() &&
                       std::all_of(mesh.cbegin(), mesh.cend(),
                                   [](const BondTriangle &triangle) {
                                       return std::all_of(triangle.cbegin(), triangle.cend(), [](auto p) {
                                           return std::abs(p.x() - .5f) < 1e-6;
                                       });
                                   }),
                   "isosurface interpolation recovers the known physical plane X=0.5 mm");
            const QVector<SurfaceTriangle> crossed{
                SurfaceTriangle{QVector3D(-1, 0, 0), QVector3D(1, 1, 0), QVector3D(1, 0, 1)},
                SurfaceTriangle{QVector3D(2, 0, 0), QVector3D(2, 1, 0), QVector3D(2, 0, 1)}};
            const auto clipped = Isosurface::clipX(crossed, 0.f, .5f);
            bool touchesStart = false, touchesEnd = false;
            for (const auto &triangle : clipped)
                for (const auto &point : triangle) {
                    touchesStart |= point.x() == 0.f;
                    touchesEnd |= point.x() == .5f;
                }
            expect(clipped.size() == 2 && touchesStart && touchesEnd &&
                       std::all_of(clipped.cbegin(), clipped.cend(), [](const SurfaceTriangle &triangle) {
                           return std::all_of(triangle.cbegin(), triangle.cend(), [](const QVector3D &point) {
                               return point.x() >= 0.f && point.x() <= .5f;
                           });
                       }) && Isosurface::clipX(crossed, 3.f, 4.f).isEmpty(),
                   "X clipping preserves partial faces at both boundaries and excludes remote faces");
            const QVector<QVector<double>> maskedAxes{{0, 1, 2, 3}, {0, 1}, {0, 1}};
            const QVector<double> maskedField{NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN,
                                               0,   0,   0,   0,   2,   2,   2,   2};
            const auto maskedMesh =
                Isosurface::extract(maskedAxes, maskedField.constData(), maskedField.size(), .5, stop);
            expect(!maskedMesh.isEmpty() && maskedMesh.size() == mesh.size() &&
                       std::all_of(maskedMesh.cbegin(), maskedMesh.cend(), [](const SurfaceTriangle &triangle) {
                           return std::all_of(triangle.cbegin(), triangle.cend(),
                                              [](const QVector3D &p) { return std::abs(p.x() - 2.25f) < 1e-6; });
                       }),
                   "isosurface skips fully and partially masked cells while retaining valid geometry");
        }
        ImageMatrix h = ImageMatrix::Zero(2, 2), b(2, 2);
        h(0, 0) = 1;
        h(1, 1) = 1e-30;
        b << 1, 2, 1e-10, 2e-10;
        ImagingSolverInfo info;
        auto rho = Imaging::nnls(h, b, 20000, 1e-7, stop, &info);
        expect(info.converged && std::abs(rho(0, 0) - 1) < 1e-12 && rho.row(1).norm() < 1e-12,
               "NNLS projects numerical zero modes out of H and rhs");
        ImageMatrix op(20, 4), truth(4, 3);
        for (int r = 0; r < 20; ++r)
            for (int col = 0; col < 4; ++col)
                op(r, col) = .2 + std::abs(std::sin(r * 1.7 + col * 2.3));
        truth << 1, 2, .2, 3, .2, 1, .5, 1, 2, 1, .6, 3;
        ImageMatrix resolved =
            Imaging::nnls(op.transpose() * op, op.transpose() * op * truth, 20000, 1e-10, stop, &info);
        expect(info.converged && (resolved - truth).norm() < 1e-6,
               "resolved NNLS recovers known nonnegative multicolumn truth");
        ImageMatrix tvTruth(3, 4);
        tvTruth.row(0).setConstant(.2);
        tvTruth.row(1).setConstant(1);
        tvTruth.row(2).setConstant(.4);
        std::array<double, 3> tvSpacing{.5, .5, .5};
        auto objective = [&](const ImageMatrix &value) {
            auto g = Imaging::gradient(value, 2, 2, tvSpacing);
            double variation = 0;
            for (int i = 0; i < value.size(); ++i)
                variation += std::sqrt(g[0].data()[i] * g[0].data()[i] + g[1].data()[i] * g[1].data()[i] +
                                       g[2].data()[i] * g[2].data()[i]);
            return .5 * (value - tvTruth).squaredNorm() + .01 * variation;
        };
        auto tvVolume = Imaging::tv(ImageMatrix::Identity(3, 3), tvTruth, 2, 2, tvSpacing, .01, 10000, 1e-8,
                                    tvTruth, stop, &info);
        expect(info.converged && tvVolume.minCoeff() >= 0 && objective(tvVolume) < objective(tvTruth),
               "nonnegative isotropic TV converges and lowers its original objective");
        ImageMatrix volume(4, 6);
        for (int i = 0; i < volume.size(); ++i)
            volume.data()[i] = std::sin(i);
        std::array<ImageMatrix, 3> dual;
        for (int a = 0; a < 3; ++a) {
            dual[a].resize(4, 6);
            for (int i = 0; i < dual[a].size(); ++i)
                dual[a].data()[i] = std::cos(i + a);
        }
        std::array<double, 3> spacing{.07, .055, .054};
        auto grad = Imaging::gradient(volume, 2, 3, spacing);
        double left = 0;
        for (int a = 0; a < 3; ++a)
            left += (grad[a].array() * dual[a].array()).sum();
        double right = (volume.array() * Imaging::adjoint(dual, 2, 3, spacing).array()).sum();
        expect(std::abs(left - right) < 1e-10,
               "TV gradient and adjoint satisfy boundary inner-product identity");
        {
            constexpr int rows = 17, columns = 130;
            ImageMatrix packed = ImageMatrix::Zero(rows * (rows + 1) / 2, columns), rhs(rows, columns);
            for (int i = 0, pair = 0; i < rows; ++i)
                for (int j = i; j < rows; ++j, ++pair) {
                    if (i == j)
                        packed.row(pair).setConstant(2. + i * .03125);
                    else if (j == i + 1)
                        packed.row(pair).setConstant(.125);
                }
            for (Eigen::Index i = 0; i < rhs.size(); ++i)
                rhs.data()[i] = .2 + std::abs(std::sin(.017 * i));
            const auto calculate = [&](int threads) {
                Compute::Run run(QJsonObject{{"threads", threads}}, stop);
                ImagingSolverInfo nnlsInfo, tvInfo;
                auto nnls = Imaging::nnls(packed, rhs, 200, 1e-10, stop, &nnlsInfo);
                auto tv = Imaging::tv(packed, rhs, 10, 13, {.5, .6, .7}, .02, 100, 1e-8, nnls, stop, &tvInfo);
                return std::make_pair(std::move(nnls), std::move(tv));
            };
            const auto one = calculate(1), eight = calculate(8);
            const auto equal = [](const ImageMatrix &a, const ImageMatrix &b) {
                return a.rows() == b.rows() && a.cols() == b.cols() &&
                    std::memcmp(a.data(), b.data(), size_t(a.size()) * sizeof(double)) == 0;
            };
            expect(equal(one.first, eight.first) && equal(one.second, eight.second),
                   "nnls_block_equivalence: weighted 64-column products and coupled TV are bitwise invariant");
            ImageMatrix op(20, rows);
            for (int r = 0; r < op.rows(); ++r)
                for (int c = 0; c < op.cols(); ++c)
                    op(r, c) = .1 + std::abs(std::sin(1.7 * r + .31 * c));
            const ImageMatrix data = op * rhs;
            const ImageMatrix variance = data.cwiseAbs() + ImageMatrix::Ones(data.rows(), data.cols());
            const ImageMatrix second = data * 1.2;
            auto rec = Imaging::defaults()["reconstruction"].toObject();
            rec["anchor_roi"] = "A";
            rec["fit_gains"] = true;
            rec["max_gain_iterations"] = 3;
            rec["nnls_max_iterations"] = 40;
            const auto fit = [&](int threads) {
                Compute::Run run(QJsonObject{{"threads", threads}}, stop);
                return fitOperators({{"A", &op, &data, &variance}, {"B", &op, &second, &variance}},
                                    rec, QJsonObject{{"variance_weighted", true}}, stop);
            };
            const auto fitOne = fit(1), fitEight = fit(8);
            expect(equal(fitOne.h, fitEight.h) && equal(fitOne.weightedH, fitEight.weightedH) &&
                       equal(fitOne.b, fitEight.b) && fitOne.gains == fitEight.gains,
                   "weighted Gram tiles and fitted gains are bitwise invariant");
        }
        QTemporaryDir temp;
        auto config = ImagingFixture::create(temp.path());
        auto validation = Imaging::validate(config, stop);
        expect(validation.calibration.axes[0].size() == 9 && validation.sample.axes[0].size() == 2 &&
                   validation.rois[0].key == "1_test",
               "plan literal, label override and physical frame mapping");
        auto result = Imaging::run(config, stop);
        {
            auto blankPath = temp.filePath("independent-blank.nxs");
            {
                ImagingH5 blank(blankPath, true);
                const double energy[]{1., 2.}, monitor[]{2., 4.};
                blank.write("entry/instrument/M_DCM_B5Energy_setpoint", {2}, energy, false);
                blank.write("entry/data/D_SiC_Current1", {2}, monitor, false);
                QVector<quint64> counts(2 * 47 * 19);
                for (int i = 0; i < 47 * 19; ++i) {
                    counts[i] = 1 + i % 5;
                    counts[i + 47 * 19] = 2 * counts[i];
                }
                blank.writeUInt("entry/data/D_LAMBDA", {2, 47, 19}, counts.constData());
            }
            for (bool region : {false, true}) {
                auto variant = config;
                auto rt = variant["runtime"].toObject();
                rt["output_dir"] = temp.filePath(region ? "region-weighted" : "blank-weighted");
                variant["runtime"] = rt;
                auto st = variant["statistics"].toObject();
                st["variance_weighted"] = true;
                st["sigma_floor"] = .3;
                if (region)
                    st["background_yz_mm"] = QJsonArray{0, 0, -1, 0};
                else
                    st["blank_nxs"] = blankPath;
                variant["statistics"] = st;
                auto solved = Imaging::run(variant, stop);
                expect(solved.summary["sample_background_subtracted"].toBool() &&
                           solved.summary["weighted_residual_sum_squares"].isDouble() &&
                           solved.summary["variance_floors_by_roi"].toObject().contains("1_test"),
                       "main imaging workflow applies background and inverse-variance reconstruction");
                ImagingH5 inputs(solved.directory + "/tomography_inputs.h5");
                const QString p = "rois/1_test/";
                auto bg = inputs.read(p + "B_band"), bv = inputs.read(p + "B_variance");
                auto data = inputs.read(p + "D_band_pyz"), var = inputs.read(p + "D_variance_pyz"),
                     rc = inputs.read(p + "pixels_rc");
                for (int i : {0, 17, 140}) {
                    if (!region) {
                        int intensity = 1 + (int(rc[2 * i]) * 19 + int(rc[2 * i + 1])) % 5;
                        expect(std::abs(bg[i] - intensity) < 1e-9 &&
                                   std::abs(bv[i] - .375 * intensity) < 1e-9,
                               "blank dose, energy weights, detector addressing and variance match counting "
                               "model");
                    } else
                        expect(
                            std::abs(bg[4 * i] - data[4 * i + 1]) < 1e-9 &&
                                std::abs(bg[4 * i + 2] - .5 * (data[4 * i] + data[4 * i + 1])) < 1e-9 &&
                                std::abs(bv[4 * i + 2] - .25 * (var[4 * i] + var[4 * i + 1])) < 1e-9,
                            "background cells leave themselves out and independent means propagate variance");
                }
                if (!region) {
                    const auto checked = Imaging::validateDepth(solved.directory, stop);
                    expect(checked["folds"].toArray().at(4).toObject()["nnls"].isObject(),
                           "weighted foil validation uses held-out foil variances");
                }
            }
        }
        const auto folds = Imaging::validateDepth(result.directory, stop)["folds"].toArray();
        expect(folds.size() == validation.calibration.axes[0].size(),
               "one held-out reconstruction per foil position");
        const auto middle = folds[folds.size() / 2].toObject();
        const auto heldPeak = middle["nnls"].toObject();
        expect(heldPeak["bias_mm"].isDouble() && std::abs(heldPeak["bias_mm"].toDouble()) <= .11 &&
                   heldPeak["fwhm_mm"].toDouble() > 0 && middle["tv"].isObject(),
               "held-out foil recovers a localized peak using NNLS and TV");
        expect(!folds.first().toObject()["nnls"].toObject()["fwhm_mm"].isDouble(),
               "a truncated boundary peak has no measured FWHM");
        {
            QTemporaryDir independent;
            auto strict = config;
            auto psf = strict["psf"].toObject();
            psf["min_observations"] = folds.size();
            strict["psf"] = psf;
            ImageUtil::saveJson(independent.filePath("config.resolved.json"), strict);
            expect(QFile::copy(result.directory + "/tomography_inputs.h5",
                               independent.filePath("tomography_inputs.h5")),
                   "copy independent foil inputs");
            const auto excluded = Imaging::validateDepth(independent.path(), stop)["folds"].toArray();
            expect(!excluded.isEmpty() &&
                       std::all_of(excluded.begin(), excluded.end(),
                                   [](QJsonValue r) { return r.toObject().contains("error"); }),
                   "held observation never contributes to the required calibration count");
        }
        expect(!QFile::exists(temp.filePath("output/reconstruction.am")),
               "Avizo output is opt-in for existing imaging configurations");
        expect(result.primary.rows() == 21 && result.primary.cols() == 4 && result.axes[2].last() == 0,
               "full XYZ output keeps high-Z boundary");
        Eigen::Index peak;
        result.primary.col(0).maxCoeff(&peak);
        expect(std::abs(result.axes[0][peak]) < 1e-9 && std::abs(result.primary.col(0).sum() - .2) < .01,
               "point location and density recover known physical scale");
        expect(result.summary["tv_converged"].toBool() && result.primary.minCoeff() >= 0,
               "nonnegative TV convergence is reported");
        expect(throws([&] { Imaging::run(config, stop); }), "existing output directory is never overwritten");
        {
            auto bandConfig = config;
            auto runtime = bandConfig["runtime"].toObject();
            runtime["output_dir"] = temp.filePath("single");
            bandConfig["runtime"] = runtime;
            bandConfig["integration"] = QJsonObject{{"mode", "single"}, {"energy_kev", 1.}};
            const auto band = Imaging::validate(bandConfig, stop).energyBand;
            expect(band.sampleWeights == QVector<double>{1., 0.} &&
                       band.calibrationWeights == QVector<double>{1., 0., 0.},
                   "single-energy sample and foil weights match manual one-hot weights");
            const auto fixed = Imaging::run(bandConfig, stop);
            // Identical normalized channels and a unit-wide full band give the same solution.
            expect(result.primary.norm() > 0 &&
                       (fixed.primary - result.primary).norm() / result.primary.norm() < 1e-10,
                   "a unit-weight channel agrees with full on identical dose-normalized channels");
            bandConfig["integration"] = QJsonObject{{"mode", "single"}, {"energy_kev", 1.2}};
            expect(throws([&] { Imaging::validate(bandConfig, stop); }), "reject an off-grid single energy");
            bandConfig["integration"] = QJsonObject{{"mode", "single"}, {"input", "loss"}, {"loss_ev", 100.}};
            expect(throws([&] { Imaging::validate(bandConfig, stop); }), "require an analyzer energy for loss");
            bandConfig["integration"] = QJsonObject{{"mode", "single"}, {"input", "loss"}, {"loss_ev", 100.},
                                                    {"analyzer_kev", .9}};
            expect(Imaging::validate(bandConfig, stop).energyBand.sampleWeights == band.sampleWeights,
                   "convert a fixed energy loss to its measured incident energy");
            bandConfig["integration"] = QJsonObject{{"mode", "window"},
                {"windows_kev", QJsonArray{QJsonValue(QJsonArray{1., 2.})}}};
            const auto window = Imaging::validate(bandConfig, stop).energyBand;
            expect(window.sampleWeights == QVector<double>{.5, .5} &&
                       window.calibrationWeights == QVector<double>{.5, 0., .5},
                   "integrate window with a trapezoid on the retained sample points");
            bandConfig["integration"] = QJsonObject{{"mode", "window"},
                {"windows_kev", QJsonArray{QJsonArray{1., 1.5}, QJsonArray{1.4, 2.}}}};
            expect(throws([&] { Imaging::validate(bandConfig, stop); }), "reject overlapping integration windows");
            bandConfig["integration"] = QJsonObject{{"mode", "window"},
                {"windows_kev", QJsonArray{QJsonValue(QJsonArray{1., 1.2})}}};
            expect(throws([&] { Imaging::validate(bandConfig, stop); }), "require two measured points per window");
        }
        QTemporaryDir repeated;
        auto repeatedConfig = ImagingFixture::create(repeated.path(), false, true);
        auto repeatedValidation = Imaging::validate(repeatedConfig, stop);
        auto repeatedResult = Imaging::run(repeatedConfig, stop);
        expect(repeatedValidation.report["sample"].toObject()["repeated_frames"].toInt() == 1 &&
                   repeatedValidation.report["calibration"].toObject()["repeated_frames"].toInt() == 1 &&
                   (repeatedResult.primary - result.primary).norm() < 1e-9,
               "reversed frame order and repeats pool counts/dose without changing reconstruction");
        QTemporaryDir energyOuter;
        auto alternate = ImagingFixture::create(energyOuter.path(), false, false, true);
        auto detected = Imaging::validate(alternate, stop);
        expect(detected.calibration.loopOrder == QStringList({"DCM", "X"}) &&
                   detected.sample.loopOrder == QStringList({"DCM", "Z", "Y"}) &&
                   detected.calibration.axes == validation.calibration.axes &&
                   detected.sample.axes == validation.sample.axes,
               "automatic scan loops support DCM as the outer axis with canonical physical grids");
        auto loops = alternate["scan_loops"].toObject();
        loops["calibration_order"] = "DCM,X";
        loops["calibration_x_points"] = 9;
        loops["calibration_dcm_points"] = 3;
        loops["sample_order"] = "DCM,Z,Y";
        loops["sample_y_points"] = 2;
        loops["sample_z_points"] = 2;
        loops["sample_dcm_points"] = 2;
        alternate["scan_loops"] = loops;
        auto alternateResult = Imaging::run(alternate, stop);
        expect((alternateResult.primary - result.primary).norm() < 1e-9,
               "manually selected loops and point counts preserve physical reconstruction");
        {
            auto absorptionConfig = config;
            auto runtime = absorptionConfig["runtime"].toObject();
            runtime["output_dir"] = temp.filePath("unit-transmission");
            absorptionConfig["runtime"] = runtime;
            auto absorption = Imaging::defaults()["absorption"].toObject();
            absorption["enabled"] = true;
            absorption["sample_thickness_mm"] = .05;
            absorption["mu_in_per_mm"] = absorption["mu_out_per_mm"] = .2;
            absorption["foil_mu_in_per_mm"] = absorption["foil_mu_out_per_mm"] = .2;
            absorption["crystal_angles_deg"] = QJsonObject{{"1_test", 0.}};
            absorptionConfig["absorption"] = absorption;
            const auto unchanged = Imaging::run(absorptionConfig, stop);
            expect((unchanged.primary - result.primary).norm() / result.primary.norm() < 1e-12,
                   "unit relative transmission leaves the result unchanged");
            const ImagingH5 diagnostics(unchanged.directory + "/solver_diagnostics.h5");
            expect(diagnostics.read("absorption/t_rel/1_test") == QVector<double>(unchanged.axes[0].size(), 1.),
                   "save crystal/depth transmission factors with the solver data");
            absorption["sample_thickness_mm"] = 2.;
            absorption["mu_out_per_mm"] = .3;
            absorption["foil_mu_in_per_mm"] = .4;
            absorption["foil_mu_out_per_mm"] = .5;
            const auto rois = QVector<ImagingRoi>{{"1", "test", {}, "1_test"}, {"2", "other", {}, "2_other"}};
            const auto model = Absorption::build(absorption, {0., 1., 2.}, rois.mid(0, 1),
                {{"1_test", 60.}}, NAN, .5, {1.}, {1.}, stop);
            const double expected = std::exp(-.2 - .3 / .5 + (.4 + .5 / .5) * .25);
            expect(std::abs(model.tRel[0][1] - expected) < 1e-12, "slab and midplane foil transmission match Beer–Lambert");
            expect(throws([&] { Absorption::build(absorption, {0., 1., 2.}, rois, {{"1_test", 0.}}, NAN,
                           .5, {1.}, {1.}, stop); }), "require a calibrated angle for every accepted crystal");
            absorption["incidence_deg"] = 5.;
            expect(throws([&] { Absorption::configure(absorption, temp.path()); }), "reject oblique incidence");
            absorption["incidence_deg"] = 0.;
            absorption["mu_in_per_mm"] = 0.;
            expect(throws([&] { Absorption::configure(absorption, temp.path()); }), "reject a nonpositive coefficient");
            const auto tablePath = temp.filePath("absorption.csv");
            QFile table(tablePath);
            expect(table.open(QIODevice::WriteOnly) && table.write("1,0.1\n2,0.2\n") > 0,
                   "write attenuation table fixture");
            table.close();
            absorption["model"] = "table";
            absorption["mu_table"] = tablePath;
            Absorption::validateEnergies(absorption, {1.5}, 1.2, stop);
            expect(throws([&] { Absorption::validateEnergies(absorption, {2.1}, 1.2, stop); }),
                   "reject attenuation table extrapolation");
        }
        loops["sample_dcm_points"] = 3;
        alternate["scan_loops"] = loops;
        expect(throws([&] { Imaging::validate(alternate, stop); }),
               "manual point count rejects missing cells");
        loops["sample_dcm_points"] = 2;
        loops["sample_order"] = "Y,Z,DCM";
        alternate["scan_loops"] = loops;
        expect(throws([&] { Imaging::validate(alternate, stop); }),
               "manual order rejects mismatched scan plan");
        CrystalRois shared;
        for (int i = 0; i < 75; ++i)
            shared.invalidate(i);
        shared.assign(0, {0, 0, 19, 47}, {19, 47});
        auto sharedPath = temp.path() + "/shared.roi.json";
        QFile sharedFile(sharedPath);
        expect(sharedFile.open(QIODevice::WriteOnly) &&
                   sharedFile.write(shared.serialize("foil.nxs", {{19, 47}, {9, 9}})) > 0,
               "write shared 75-crystal scheme fixture");
        sharedFile.close();
        auto common = config;
        auto commonInput = common["input"].toObject();
        commonInput["roi_table"] = sharedPath;
        common["input"] = commonInput;
        common["roi"] = QJsonObject{{"excluded_ids", QJsonArray()}, {"label_overrides", QJsonObject()}};
        auto commonRec = common["reconstruction"].toObject();
        commonRec["anchor_roi"] = "0_VB-A1";
        common["reconstruction"] = commonRec;
        auto commonRuntime = common["runtime"].toObject();
        commonRuntime["output_dir"] = temp.path() + "/shared-output";
        common["runtime"] = commonRuntime;
        auto commonValidation = Imaging::validate(common, stop);
        expect(commonValidation.rois.size() == 60 && !commonValidation.rois[0].excluded &&
                   commonValidation.rois[1].excluded,
               "shared ROI adapter preserves canonical ID and invalid crystals for the selected detector");
        auto commonResult = Imaging::run(common, stop);
        expect((commonResult.primary - result.primary).norm() < 1e-9,
               "shared ROI and legacy TSV produce the same physical reconstruction");
        {
            const int omitted = 23 * 19 + 9;
            auto mask = shared.items()[0].pixels();
            mask.removeAt(omitted);
            expect(shared.assignMask(0, mask, {19, 47}), "assign nonrectangular shared ROI");
            QFile maskFile(temp.filePath("masked.roi.json"));
            expect(maskFile.open(QIODevice::WriteOnly) &&
                       maskFile.write(shared.serialize("foil.nxs", {{19, 47}, {9, 9}})) > 0,
                   "write common mask scheme");
            maskFile.close();
            auto masked = common;
            auto input = masked["input"].toObject();
            input["roi_table"] = maskFile.fileName();
            masked["input"] = input;
            auto runtime = masked["runtime"].toObject();
            runtime["output_dir"] = temp.filePath("masked-output");
            masked["runtime"] = runtime;
            const auto maskRun = Imaging::run(masked, stop);
            ImagingH5 original(commonResult.directory + "/solver_diagnostics.h5"),
                maskedDiagnostics(maskRun.directory + "/solver_diagnostics.h5");
            const auto pixelPath = QStringLiteral("rois/0_VB-A1/pixels_rc");
            const auto samplePath = QStringLiteral("rois/0_VB-A1/measured_pyz");
            auto fullMeasured = original.read(samplePath);
            auto fullPixels = original.read(pixelPath);
            const bool nonzero = fullMeasured[omitted * 4] > 0;
            fullMeasured.remove(omitted * 4, 4);
            fullPixels.remove(omitted * 2, 2);
            expect(nonzero && maskedDiagnostics.read(pixelPath) == fullPixels &&
                       maskedDiagnostics.read(samplePath) == fullMeasured,
                   "imaging reconstructs using precisely the saved mask pixels and per-frame counts");

            auto spectral = ImagingFixture::create(temp.filePath("mask-spectral"), false, false, false, true);
            input["sample_nxs"] = spectral["input"].toObject()["sample_nxs"];
            masked["input"] = input;
            auto output = masked["output"].toObject();
            output["save_diagnostics"] = true;
            masked["output"] = output;
            masked["direct"] = QJsonObject{{"geometry_source", "reference"}, {"analyzer_kev", 1.}};
            const auto maskVolume = BondImaging::run(masked, stop);
            expect(maskVolume.crystals.size() == 1 && maskVolume.crystals.first().key == "0_VB-A1" &&
                       maskVolume.crystals.first().pixels.size() == mask.size(),
                   "direct IXS projects precisely the saved mask pixels");
        }
        for (bool enabled : {false, true}) {
            auto c = config;
            auto runtime = c["runtime"].toObject();
            runtime["output_dir"] = temp.path() + (enabled ? "/tv-limited" : "/tv-disabled");
            c["runtime"] = runtime;
            auto tv = c["tv"].toObject();
            tv["enabled"] = enabled;
            tv["max_iterations"] = 1;
            c["tv"] = tv;
            auto reconstruction = c["reconstruction"].toObject();
            reconstruction["fit_gains"] = false;
            c["reconstruction"] = reconstruction;
            auto r = Imaging::run(c, stop);
            expect(r.summary["solver"] == "joint NNLS" && (r.primary - r.nnls).norm() == 0,
                   "disabled/unconverged TV uses NNLS primary without concealing status");
        }
        QTemporaryDir broken;
        auto bad = ImagingFixture::create(broken.path(), true);
        expect(throws([&] { Imaging::run(bad, stop); }) && !QFileInfo::exists(broken.path() + "/output"),
               "incomplete sample fails before creating output");
        auto wrong = config;
        auto cancelled = config;
        auto cancelledRuntime = cancelled["runtime"].toObject();
        cancelledRuntime["output_dir"] = temp.path() + "/cancelled";
        cancelled["runtime"] = cancelledRuntime;
        expect(throws([&] {
                   Imaging::run(cancelled, stop, [&](const QString &, int percent) {
                       if (percent == 3)
                           stop.store(true);
                   });
               }) &&
                   ConfigDoc::load(temp.filePath("cancelled/" + RunDirectory::manifestName())).payload["status"] ==
                       "cancelled" &&
                   !QFileInfo::exists(temp.path() + "/cancelled/reconstruction.h5"),
               "cancellation during a run preserves failure status without publishing a primary result");
        stop.store(false);
        auto tv = wrong["tv"].toObject();
        tv["smooth"] = true;
        wrong["tv"] = tv;
        expect(throws([&] { Imaging::config(wrong, temp.path()); }),
               "unknown imaging config fields rejected");
        stop.store(true);
        expect(throws([&] { Imaging::validate(config, stop); }),
               "imaging cancellation checked before file processing");
    } catch (const std::exception &e) {
        std::cerr << "ERROR " << e.what() << std::endl;
        ++failures;
    }
    return failures ? 1 : 0;
}
