#include "AirImageView.h"
#include "AirImageWorkspace.h"
#include "BondFigures.h"
#include "BondWorkspace.h"
#include "ImagingDialog.h"
#include "MainWindow.h"
#include "RoiDetectionDialog.h"
#include "RoiDialog.h"
#include "SampleBrowser.h"
#include "Save.h"
#include "SpectroscopyDialog.h"
#include "UiLanguage.h"
#include "UiTheme.h"
#include "compare/ProjectWindow.h"
#include "prediction/PredictionPage.h"
#include "qmerge/QMergePage.h"
#include <QApplication>
#include <QCheckBox>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <QTranslator>
#include <cstdio>
#include <optional>

int main(int argc, char *argv[]) {
    // A version query should also work without initializing a Qt display.
    if (argc == 2 && (qstrcmp(argv[1], "--version") == 0 || qstrcmp(argv[1], "-v") == 0)) {
        std::printf("XRI %s\n", XRI_VERSION);
        return 0;
    }
    // QApplication consumes "--session value" for its own session management
    // before QCommandLineParser runs. Keep the published XRI spelling.
    char sessionFlag[] = "--xri-session";
    for (int i = 1; i < argc && qstrcmp(argv[i], "--") != 0; ++i)
        if (qstrcmp(argv[i], "--session") == 0)
            argv[i] = sessionFlag;
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("XRI");
    QCoreApplication::setApplicationName("XRI");
    QCoreApplication::setApplicationVersion(QStringLiteral(XRI_VERSION));
    app.setWindowIcon(QIcon(QStringLiteral(":/assets/xri.png")));
#ifdef Q_OS_LINUX
    app.setDesktopFileName("io.github.HCarrots.XRItools");
#endif
    UiTheme::configure(app);
    QCommandLineParser parser;
    parser.setApplicationDescription("XRI - Synchrotron HDF5 / NeXus viewer");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("files", "HDF5 / NeXus files, a sample, workspace or legacy comparison", "[files...]");
    parser.addOption({QStringList{"xri-session", "session", "project"}, "Open an XRI project or a legacy workspace", "path"});
    parser.addOption({"language", "Switch the interface language (en or zh_CN)", "language"});
    parser.addOption({"dataset", "Select dataset path", "path"});
    parser.addOption({"frame", "Fixed dimension 0 index", "index", "0"});
    parser.addOption({"sum-frames", "Show the pixel sum of all frames or a zero-based inclusive range", "all|first:last"});
    parser.addOption({"roi-editor", "Open the shared crystal ROI page"});
    parser.addOption({"roi-profiles", "Show X/Y line profiles on the ROI page"});
    parser.addOption({"spectroscopy", "Open the spectroscopy workbench"});
    parser.addOption({"prediction", "Open Spectrum Prediction in the main window"});
    parser.addOption({"q-merge", "Open Multi-angle q Merge in the main window"});
    parser.addOption({"q-source", "Add a spectroscopy export to q Merge (repeat for more angles)", "path"});
    parser.addOption(
        {"air-scattering", "Open the Remove Air Scattering tool for detector images (default MINIPIX)"});
    parser.addOption(
        {"air-method",
         "Open the image tool with this initial method for new scans. Projects restore their saved method.",
         "plane|dcp|dcp-low|ml"});
    parser.addOption(
        {"air-grid", "Optional moving-sample energy grid for masked regression (implies ml)", "path"});
    parser.addOption({"air-export",
                      "Process one detector scan and write a new result directory without opening a window",
                      "directory"});
    parser.addOption({"compare", "Open Data Comparison, optionally with a spectrum directory as the positional argument"});
    parser.addOption({"compare-project", "Import a copy of a legacy XRICompare file", "path"});
    parser.addOption({"imaging", "Open the imaging workbench"});
    parser.addOption({"imaging-config", "Load imaging JSON configuration", "path"});
    parser.addOption({"imaging-result", "View an existing imaging result directory", "path"});
    parser.addOption({"bond-result", "Open an existing four-dimensional contrast result", "path"});
    parser.addOption({"carbon-contrast", "Start the carbon K-edge model for a direct --bond-result volume"});
    parser.addOption({"diamond-waterfall", "Show the diamond mask on the all-crystal waterfall. Use zero-based Y,Z "
                                           "indices, X limits (mm), optional background and normalization windows (eV).",
                      "iy,iz,xmin,xmax[,lo:hi,lo:hi]"});
    parser.addOption({"smoke-test", "Render current dataset and exit with verification status", "directory"});
    parser.process(app);
    const bool openAir =
        parser.isSet("air-scattering") || parser.isSet("air-method") || parser.isSet("air-grid");
    const QString training =
        parser.isSet("air-grid") ? QFileInfo(parser.value("air-grid")).absoluteFilePath() : QString();
    AirImage::Method initialAirMethod =
        training.isEmpty() ? AirImage::Method::SumPlane : AirImage::Method::FrameLearned;
    if (parser.isSet("air-method")) {
        const auto method = parser.value("air-method");
        if (method == "ml")
            initialAirMethod = AirImage::Method::FrameLearned;
        else if (!training.isEmpty())
            parser.showHelp(1);
        else if (method == "dcp")
            initialAirMethod = AirImage::Method::FrameDark;
        else if (method == "dcp-low")
            initialAirMethod = AirImage::Method::FrameRateDark;
        else if (method != "plane")
            parser.showHelp(1);
    }
    std::optional<FrameRange> sum;
    if (parser.isSet("sum-frames")) {
        const auto value = parser.value("sum-frames");
        if (value == "all")
            sum = FrameRange{};
        else {
            const auto interval = value.split(':');
            bool okFirst = false, okLast = false;
            const int first = interval.value(0).toInt(&okFirst);
            const int last = interval.value(1).toInt(&okLast);
            if (interval.size() != 2 || !okFirst || !okLast || first < 0 || last < first)
                parser.showHelp(1);
            sum = FrameRange{first, last};
        }
    }
    if (parser.isSet("smoke-test")) {
        // Automated file opens and geometry changes must not replace a user's recent folders or layout.
        StateStore::useIsolatedSettings(QDir(parser.value("smoke-test")).absoluteFilePath("settings"));
    }
    const bool carbon = parser.isSet("carbon-contrast");
    const auto waterfall = parser.value("diamond-waterfall");
    if (((carbon || parser.isSet("diamond-waterfall")) && !parser.isSet("bond-result")) ||
        (parser.isSet("diamond-waterfall") && (carbon || waterfall.isEmpty())))
        parser.showHelp(1);
    const auto requestedLanguage = parser.value("language");
    if (parser.isSet("language") && !UiLanguage::supported(requestedLanguage))
        parser.showHelp(1);
    const auto language = requestedLanguage.isEmpty() ? UiLanguage::preference() : requestedLanguage;
    QTranslator translator;
    UiLanguage::configure(app, language, translator);
    if (parser.isSet("air-export")) {
        const auto inputs = parser.positionalArguments();
        const auto dataset = parser.value("dataset");
        const auto directory = parser.value("air-export");
        if (inputs.size() != 1 || directory.isEmpty() ||
            (!dataset.isEmpty() && dataset != "/entry/data/D_MINIPIX" && dataset != "/entry/data/D_LAMBDA"))
            parser.showHelp(1);
        try {
            if (QFileInfo::exists(directory))
                throw std::runtime_error("Air export requires a new directory");
            AirImage::Parameters settings;
            settings.method = initialAirMethod;
            const auto detector = dataset == "/entry/data/D_LAMBDA" ? "LAMBDA" : "MINIPIX";
            const std::atomic_bool stop{false};
            const auto data = AirImageData::read(inputs.first(), detector, sum.value_or(FrameRange{}),
                                                 settings, stop, nullptr, training);
            data->save(directory, AirImageView::report({data}));
            std::printf("Remove Air Scattering: %s, %s, frames %d-%d, %d candidates\n",
                        qPrintable(AirImageData::methodId(settings.method)), detector, data->first(),
                        data->last(), int(data->field.spots.size()));
            return 0;
        } catch (const std::exception &e) {
            std::fprintf(stderr, "Air export failed: %s\n", e.what());
            return 2;
        }
    }
    const bool languageSaved = requestedLanguage.isEmpty() || parser.isSet("smoke-test") ||
                               UiLanguage::savePreference(language);
    MainWindow window(nullptr, [](const QStringList &arguments) {
        if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), arguments, QDir::currentPath()))
            return false;
        QCoreApplication::quit();
        return true;
    }, language);
    window.show();
    auto args = parser.positionalArguments();
    auto session = parser.value("xri-session");
    if (session.isEmpty() && args.size() == 1 && (args.first().endsWith(".xri", Qt::CaseInsensitive) ||
                                                 args.first().endsWith(".sample.json", Qt::CaseInsensitive) ||
                                                 args.first().endsWith(".workspace.json", Qt::CaseInsensitive)))
        session = args.takeFirst();
    bool startupOk = session.isEmpty() || window.openSession(session);
    if (!startupOk) {
        if (parser.isSet("smoke-test")) {
            std::fprintf(stderr, "%s\n", qPrintable(window.sessionError()));
            return 1;
        }
        QMessageBox::warning(&window, "XRI", window.sessionError());
    }
    auto comparisonPath = parser.value("compare-project");
    if (!parser.isSet("compare-project") && args.size() == 1 &&
        args.first().endsWith(".compare.json", Qt::CaseInsensitive))
        comparisonPath = args.takeFirst();
    QString comparisonDirectory;
    if (parser.isSet("compare") && comparisonPath.isEmpty() && args.size() == 1 && QFileInfo(args.first()).isDir())
        comparisonDirectory = args.takeFirst();
    if (!args.isEmpty())
        window.openFiles(args);
    if (!languageSaved)
        QMessageBox::warning(&window, QCoreApplication::translate("UiLanguage", "警告"),
                             QCoreApplication::translate("UiLanguage", "语言已切换，本次设置无法保存。"));
    if (parser.isSet("dataset"))
        window.selectPath(parser.value("dataset"));
    else if (openAir && session.isEmpty() && !args.isEmpty())
        window.selectPath("/entry/data/D_MINIPIX");
    else if (parser.isSet("frame") || (sum && session.isEmpty()) || (parser.isSet("smoke-test") && session.isEmpty()))
        window.selectDefaultDataset();
    if (parser.isSet("frame"))
        window.setSliceIndex(0, parser.value("frame").toInt());
    if (sum)
        window.setFrameSum(*sum);
    QPointer<RoiDialog> roiEditor;
    QPointer<SpectroscopyDialog> spectroscopy;
    QPointer<ImagingDialog> imaging;
    QPointer<BondWorkspace> bond;
    if (parser.isSet("imaging") || parser.isSet("imaging-config") || parser.isSet("imaging-result")) {
        imaging = window.openImaging();
        if (parser.isSet("imaging-config"))
            startupOk = imaging->importConfiguration(parser.value("imaging-config")) && startupOk;
        if (parser.isSet("imaging-result"))
            startupOk = imaging->loadResult(parser.value("imaging-result")) && startupOk;
    }
    if (parser.isSet("spectroscopy"))
        spectroscopy = window.openSpectroscopy();
    if (parser.isSet("prediction"))
        window.openPrediction();
    if (parser.isSet("q-merge") || parser.isSet("q-source"))
        window.openQMerge()->addPaths(parser.values("q-source"));
    if (openAir)
        window.openAirBackground(true, initialAirMethod, training);
    if (parser.isSet("bond-result")) {
        bond = window.openBondImaging();
        bond->openVolume(parser.value("bond-result"), carbon, waterfall);
    }
    if (parser.isSet("roi-editor") && !window.currentFile().isEmpty()) {
        roiEditor = window.openRoi();
        if (parser.isSet("roi-profiles"))
            roiEditor->findChild<QCheckBox *>("ShowRoiProfiles")->setChecked(true);
    }
    QPointer<compare::ProjectWindow> comparison;
    const bool hasComparisonProject = parser.isSet("compare-project") || !comparisonPath.isEmpty();
    if (parser.isSet("compare") || hasComparisonProject) {
        comparison = window.openDataComparison(comparisonDirectory);
        if (hasComparisonProject)
            startupOk = comparison->openProject(comparisonPath) && startupOk;
    } else if (auto *page = window.findChild<compare::ProjectWindow *>(); page && page->isVisible()) {
        comparison = page;
    }
    if (parser.isSet("smoke-test")) {
        QPointer<prediction::PredictionPage> predictionPage = window.findChild<prediction::PredictionPage *>();
        QPointer<QMergePage> qMerge;
        for (auto *page : window.findChildren<QMergePage *>())
            if (page->isVisible())
                qMerge = page;
        QPointer<AirImageWorkspace> air;
        for (auto *page : window.findChildren<AirImageWorkspace *>())
            if (page->isVisible())
                air = page;
        if (predictionPage && !predictionPage->isVisible())
            predictionPage.clear();
        QPointer<RoiDetectionDialog> automatic = window.findChild<RoiDetectionDialog *>();
        if (automatic && !automatic->isVisible())
            automatic.clear();
        auto directory = QFileInfo(parser.value("smoke-test")).absoluteFilePath();
        QDir().mkpath(directory);
        auto timer = new QTimer(&window);
        timer->setInterval(100);
        int *attempts = new int(0);
        QObject::connect(
            timer, &QTimer::timeout, &window,
            [&window, &app, timer, directory, attempts, roiEditor, spectroscopy, imaging, bond, comparison,
             predictionPage, automatic, air, qMerge, startupOk, carbon, waterfall, sum] {
                if (++*attempts > 1200) {
                    timer->stop();
                    delete attempts;
                    app.exit(2);
                    return;
                }
                if (window.isReading() || (roiEditor && roiEditor->isLoading()) || (bond && bond->isBusy()) ||
                    (comparison && comparison->isBusy()) || (predictionPage && predictionPage->isBusy()) ||
                    (qMerge && qMerge->isBusy()) ||
                    (spectroscopy && spectroscopy->isBusy()) ||
                    (automatic && automatic->isBusy()) || (air && air->isBusy()))
                    return;
                if (comparison && comparison->browsingSamples()) {
                    const auto *browser = comparison->findChild<SampleBrowser *>();
                    if (browser && browser->loading())
                        return;
                }
                timer->stop();
                delete attempts;
                auto data = window.currentData();
                const bool sumOk = !sum || (data.summedFrames && data.starts.value(0) == quint64(sum->first) &&
                    data.summedFrames == (sum->last == -1 ? data.dims.value(0) : quint64(sum->last) + 1) - sum->first);
                // A project can restore a processed spectrum without selecting a browser dataset.
                const bool restoredSpectrum = spectroscopy && spectroscopy->hasResult() && !sum;
                bool ok = startupOk && (bond ? bond->hasResult()
                                             : ((imaging && imaging->hasResult()) ||
                                                restoredSpectrum ||
                                                (sumOk && data.error.isEmpty() && !data.values.isEmpty())));
                if (qMerge)
                    ok = startupOk && qMerge->isVisible() && qMerge->window() == &window &&
                         window.grab().save(directory + "/window.png") && (!qMerge->hasSources() || qMerge->result());
                else if (comparison)
                    ok = startupOk && comparison->isVisible() && window.grab().save(directory + "/window.png");
                else if (air) {
                    const auto image = air->frame();
                    const bool imageSumOk = !sum || (image && sumOk && image->first() == sum->first &&
                        image->raw.summedFrames == data.summedFrames && image->raw.path == data.path &&
                        image->raw.sum == data.sum);
                    ok = startupOk && air->isVisible() && air->window() == &window && !air->isWindow() &&
                         window.grab().save(directory + "/window.png") && (air->source().isEmpty() || image) && imageSumOk;
                } else if (predictionPage)
                    ok = startupOk && predictionPage->isVisible() && predictionPage->window() == &window &&
                         predictionPage->hasResult() && window.grab().save(directory + "/window.png");
                else if (automatic)
                    ok = startupOk && automatic->isVisible() && automatic->window() == &window &&
                         !automatic->isWindow() && QFileInfo(automatic->source()).isFile() &&
                         window.grab().save(directory + "/window.png");
                else if (roiEditor)
                    ok = !roiEditor->isWindow() && roiEditor->window() == &window && roiEditor->isVisible() &&
                         roiEditor->imagesReady() && window.grab().save(directory + "/window.png") && ok;
                else if (bond && !waterfall.isEmpty()) {
                    auto *plot = bond->findChild<BondFigures *>("BondEnergyPosition");
                    ok = plot && plot->isVisible() && plot->hasWaterfallFill() &&
                         plot->grab().save(directory + "/waterfall.png") &&
                         window.grab().save(directory + "/waterfall_workspace.png") && ok;
                } else if (bond && carbon) {
                    auto *model = bond->findChild<BondFigures *>("BondIsosurface");
                    ok = model && model->isVisible() && model->hasMesh() &&
                         model->grab().save(directory + "/carbon_model.png") &&
                         window.grab().save(directory + "/carbon_workspace.png") && ok;
                } else if (bond) {
                    ok = window.grab().save(directory + "/voxel.png") && ok;
                    bond->selectStage(BondWorkspace::Results);
                    ok = window.grab().save(directory + "/sections.png") && ok;
                } else if (imaging || spectroscopy) {
                    auto *page = imaging ? static_cast<QWidget *>(imaging.data()) : spectroscopy.data();
                    ok = !page->isWindow() && page->window() == &window && page->isVisible() &&
                         window.grab().save(directory + "/window.png") && ok;
                } else
                    ok = window.grab().save(directory + "/window.png") && ok;
                if (air) {
                    std::printf("%s: Remove Air Scattering\n", ok ? "PASS" : "FAIL");
                    if (const auto frame = air->frame())
                        std::printf("%s %dx%d, frames %d-%d, candidates %d, invalid %d\n",
                                    qPrintable(frame->detector()), frame->field.width, frame->field.height,
                                    frame->first(), frame->last(), int(frame->field.spots.size()), frame->field.invalidCount);
                } else if (predictionPage)
                    std::printf("%s: Spectrum Prediction\n", ok ? "PASS" : "FAIL");
                else if (qMerge)
                    std::printf("%s: Multi-angle q Merge (%d bins)\n", ok ? "PASS" : "FAIL",
                                qMerge->result() ? int(qMerge->result()->bins.size()) : 0);
                else if (automatic)
                    std::printf("%s: Automatic ROI\n", ok ? "PASS" : "FAIL");
                else if (comparison) {
                    std::printf("%s: Data Comparison (%s)\n", ok ? "PASS" : "FAIL",
                                comparison->hasComparison() ? "data" : "welcome");
                    if (comparison->browsingSamples())
                        if (const auto *browser = comparison->findChild<SampleBrowser *>())
                            std::printf("Indexed spectra: %lld\n", static_cast<long long>(browser->spectrumCount()));
                } else if (restoredSpectrum)
                    std::printf("%s: Spectroscopy (restored result)\n", ok ? "PASS" : "FAIL");
                else
                    std::printf("%s: %d x %d, finite=%llu, min=%.12g, max=%.12g, mean=%.12g\n",
                                ok ? "PASS" : "FAIL", data.width, data.height,
                                static_cast<unsigned long long>(data.finiteCount), data.minimum, data.maximum,
                                data.mean);
                if (data.summedFrames)
                    std::printf("Frame sum: first=%llu, count=%llu, total=%.17g\n",
                                static_cast<unsigned long long>(data.starts.value(0)),
                                static_cast<unsigned long long>(data.summedFrames), data.sum);
                if (air && air->frame()) {
                    const auto image = air->frame();
                    std::printf("Background method: %s, frame records %d, zero dark channels %d\n",
                                qPrintable(AirImageData::methodId(image->parameters.method)),
                                int(image->field.frames.size()), image->flatFrames());
                }
                app.exit(ok ? 0 : 1);
            });
        timer->start();
    }
    return app.exec();
}
