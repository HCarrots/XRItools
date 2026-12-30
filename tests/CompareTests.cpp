#include "compare/CompareProject.h"
#include "compare/Normalization.h"
#include "compare/SpectrumFile.h"

#include "compare/ProjectWindow.h"
#include "compare/RootStyle.h"
#include "UiLanguage.h"
#include "UiTheme.h"
#include <QDragEnterEvent>
#include <QMimeData>
#include <QRawFont>
#include "compare/Export.h"
#include <QAction>
#include <QCheckBox>
#include <QRadioButton>
#include <QDir>
#include <QFileDialog>
#include <QPainter>
#include <QPdfDocument>
#include <QSvgGenerator>
#include <QSvgRenderer>
#include <QXmlStreamReader>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QScopeGuard>
#include <QTranslator>
#include <QListWidget>
#include <QLineEdit>
#include <QProgressBar>
#include <QSpinBox>
#include <QTableWidget>
#include <QPushButton>
#include <QToolButton>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>
#include <QFile>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

using namespace compare;

class CompareTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void parseTsv();
    void calculationAndSmoothing();
    void normalization();
    void edgeJump();
    void edgeFit();
    void automaticEdgeFit();
    void edgeFitFailure();
    void edgeFitProcessing();
    void larchSampling();
    void projects();
    void edgeJumpProject();
    void comparisonAndRender();
    void referenceComparisons();
    void uniqueness();
    void twoWayBinding();
    void normalizationControls();
    void legacyJumpControls();
    void undo();
    void batch();
    void groupIsolation();
    void emptyState();
    void loadFailure();
    void saveFailure();
    void layout();
    void projectWorkflow();
    void libraryScanner();
    void importProducts();
    void importDrawer();
    void reloadSourceSnapshot();
    void reloadCrystalMetadata();
    void automaticGroupWindow();
    void importArbitraryNames();
    void externalChannels();
    void referenceCsv();
    void exports();
    void figureLabelsAndPalette();
    void figureTitles();
    void exportSettings();
    void edgeJumpExport();
    void realCarbon();
    void realImportResults();
    void realLibrary();
    void languageSwitch();
};

static QString writeFile(const QTemporaryDir &directory, const QByteArray &bytes,
                         const QString &name = QStringLiteral("spectrum_data.txt")) {
    const QString path = directory.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size())
        return {};
    return path;
}

static void dropUrls(QWidget &window, const QList<QUrl> &urls) {
    QMimeData dropped;
    dropped.setUrls(urls);
    QDragEnterEvent enter(QPoint(400, 200), Qt::CopyAction, &dropped, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&window, &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop(QPointF(400, 200), Qt::CopyAction, &dropped, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&window, &drop);
    QVERIFY(drop.isAccepted());
}

void CompareTests::initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    UiTheme::configure(*qApp);
    QVERIFY(QRawFont::fromFont(RootStyle::font(14)).supportsCharacter(QLatin1Char('E')));
}
void CompareTests::parseTsv() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    auto data = SpectrumFile::read(writeFile(directory, QByteArray::fromHex("efbbbf") +
        "Intensity\t ENERGY transfer ( eV )\tHB\tHL\t\r\n2e0\t3\t1\t1\t\r\n4\t1\t2\t2\t\r\n3\t2\t2\t1\t\r\n"));
    QVERIFY2(data.error.isEmpty(), qPrintable(data.error));
    QCOMPARE(data.channels, (QStringList{"Intensity", "HB", "HL"}));
    QCOMPARE(data.defaultChannel, QString("Intensity"));
    QCOMPARE(data.energy, (QVector<double>{1, 2, 3}));
    QCOMPARE(data.values[0], (QVector<double>{4, 3, 2}));
    QCOMPARE(data.step, 1.0);
    QCOMPARE(data.warnings.size(), 1);
    data = SpectrumFile::read(writeFile(directory, "Energy(eV)\tHB\tNote\n1\t3\ta\n2\t4\tb\n"));
    QVERIFY(data.error.isEmpty());
    QVERIFY(data.defaultChannel.isEmpty());
    QCOMPARE(data.channels, QStringList{"HB"});
    data = SpectrumFile::read(writeFile(directory, "Invalid\tIntensity\n1\t3\n2\t4\n"));
    QVERIFY(!data.error.isEmpty());
    QByteArray noisy = "Energy(eV)\tIntensity\tHB\n";
    for (int i = 0; i < 99; ++i)
        noisy += QByteArray::number(i) + "\t1\t2\n";
    noisy += "100\tbad\t2\n";
    data = SpectrumFile::read(writeFile(directory, noisy));
    QVERIFY(data.error.isEmpty());
    QCOMPARE(data.skipped, 1);
    data = SpectrumFile::read(writeFile(directory, noisy + "101\t1\tinf\n"));
    QVERIFY(!data.error.isEmpty());
    QCOMPARE(data.skipped, 2);
}

void CompareTests::calculationAndSmoothing() {
    QTemporaryDir directory;
    const auto model = writeFile(directory, "# stick convolution\n! relative energy and signal\n"
        "0.0D+00  1.0D+00\n1   1\n2  1\n3  1\n4  1\n", "model.xy");
    const auto measured = writeFile(directory, "Energy(eV)\tIntensity\n280\t1\n281\t1\n282\t2\n283\t1\n284\t1\n",
                                    "spectrum_data.txt");
    auto files = QHash<QString, SpectrumFile>{{model, SpectrumFile::read(model, true)},
                                             {measured, SpectrumFile::read(measured, true)}};
    QCOMPARE(files.value(model).energy, (QVector<double>{0, 1, 2, 3, 4}));
    QVERIFY(!files.value(model).warnings.isEmpty());
    QCOMPARE(inspectImports({directory.path()}).size(), 2);
    const auto multi = writeFile(directory, "# title\n# Energy (eV)  sigma_x   sigma_y\n"
        "1.0  5.0d-1   0.4\n2    2    3\n", "model.dat");
    const auto rows = inspectImports({multi});
    QCOMPARE(rows.size(), 2);
    QCOMPARE(rows.at(0).spectrum.values.at(0).first(), .5);
    QCOMPARE(rows.at(1).column, QStringLiteral("sigma_y"));
    const auto xmu = writeFile(directory, "# omega e k mu mu0 chi\n280 0 1 2 3 4\n281 1 2 3 4 5\n", "spectrum.xmu");
    QCOMPARE(SpectrumFile::read(xmu, true).defaultChannel, QStringLiteral("mu"));
    QVERIFY(!SpectrumFile::hasHeader(writeFile(directory, "time,counts\n0,4\n1,3\n", "log.csv")));
    QVERIFY(!SpectrumFile::hasHeader(writeFile(directory, "row,x,y\nA,1,2\nE,4,5\n", "detector.csv")));
    const auto kev = SpectrumFile::read(writeFile(directory, "# energy (keV)  mu\n0.280 1D-3\n0.281 2D-3\n", "calc.dat"));
    QCOMPARE(kev.energy, (QVector<double>{280., 281.}));
    QCOMPARE(kev.values.first(), (QVector<double>{.001, .002}));

    auto project = CompareProject::create("Models");
    auto &group = project.groups.front();
    group.window = {280, 284};
    group.normalization.mode = NormalizationMode::None;
    for (const auto &path : {measured, model}) {
        SpectrumSeries item;
        item.sourcePath = path;
        item.id = newId();
        item.displayName = item.sourcePath == model ? "B" : "A";
        item.available = true;
        item.channel = "Intensity";
        if (item.sourcePath == model)
            item.energyShiftEv = 280;
        else
            item.smoothingWindow = 5;
        group.series.append(item);
    }
    group.comparison = {ComparisonMode::Difference, 0., group.series.back().id, false};
    const auto curves = prepare(group, files);
    QVERIFY2(curves[0].error.isEmpty(), qPrintable(curves[0].error));
    QCOMPARE(curves[0].raw[2], 2.);
    QVERIFY(std::abs(curves[0].smoothed[2] - (1. + 17. / 35.)) < 1e-10);
    QVERIFY(std::abs(std::abs(curves[0].compared[2]) - 17. / 35.) < 1e-10);
    QVERIFY(curves[1].smoothed.isEmpty());
    QCOMPARE(curves[1].energy, curves[0].energy);
    QCOMPARE(files.value(model).energy.front(), 0.);
    RootCanvas canvas;
    canvas.setData(group, curves);
    QString error;
    const auto tsv = directory.filePath("output.tsv");
    QVERIFY2(exportGroup(tsv, ExportFormat::Tsv, 86.36, group, canvas, error), qPrintable(error));
    QFile file(tsv);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto bytes = file.readAll();
    QVERIFY(bytes.contains("Savitzky-Golay\twindow_points\t5\torder\t2"));
    QVERIFY(bytes.contains("1_A_raw\t1_A_smoothed\t1_A_normalized"));
    QVERIFY(bytes.contains("2_B_source_energy_eV\t2_B_raw\t2_B_normalized"));
    CompareProject copy;
    QVERIFY2(CompareProject::fromState(project.state(), copy, error), qPrintable(error));
    QCOMPARE(copy.groups[0].series[0].smoothingWindow, 5);
    QCOMPARE(copy.groups[0].series[1].energyShiftEv, 280.);
    QVERIFY(curves[0].originalPoints.isEmpty());
    auto overlay = group;
    overlay.comparison.mode = ComparisonMode::Overlay;
    overlay.normalization.mode = NormalizationMode::Area;
    overlay.normalization.percent = true;
    overlay.series.first().scale = 1.5;
    overlay.series.first().offset = 2.;
    const auto plotted = prepare(overlay, files).first();
    QCOMPARE(plotted.originalPoints.size(), plotted.raw.size());
    QVERIFY(std::abs(plotted.originalPoints.at(2) - (2. + 300. / plotted.normalized.divisor)) < 1e-10);
    overlay.series.first().showOriginalPoints = false;
    const auto hidden = prepare(overlay, files).first();
    QVERIFY(hidden.originalPoints.isEmpty());
    QCOMPARE(hidden.plotted, plotted.plotted);
    group.series.front().showOriginalPoints = false;
    QVERIFY2(CompareProject::fromState(project.state(), copy, error), qPrintable(error));
    QVERIFY(!copy.groups.front().series.front().showOriginalPoints);
    group.series.front().smoothingWindow = 7;
    QVERIFY(!prepare(group, files)[0].error.isEmpty());
    group.series.front().smoothingWindow = 0;
    QCOMPARE(prepare(group, files)[0].normalized.values, curves[0].raw);
    group.series.front().smoothingWindow = 6;
    QVERIFY(!CompareProject::fromState(project.state(), copy, error));
}

void CompareTests::normalization() {
    const QVector<double> x{0, .5, 1, 1.5, 2, 2.5, 3, 3.5, 4};
    const QVector<double> constant(x.size(), 2.0);
    auto result = normalize(x, constant, {1, 3}, {});
    QVERIFY(std::abs(result.area - 4.0) < 1e-12);
    QVERIFY(std::abs(normalize(x, x, {0, 2}, {}).area - 2.0) < 1e-12);
    QVERIFY(std::abs(normalize(x, x, {-.75, 1.25}, {}).area - .78125) < 1e-12);
    QCOMPARE(normalize(x, constant, {0, 10}, {}).coverage, .4);
    result = normalize(x, constant, {4, 8}, {});
    QCOMPARE(result.coverage, 0.0);
    QVERIFY(!result.error.isEmpty());
    QVERIFY(result.values.isEmpty());
    Normalization settings;
    settings.mode = NormalizationMode::Peak;
    QCOMPARE(normalize(x, x, {.25, 1.25}, settings).divisor, 1.25);
    settings.mode = NormalizationMode::EdgeStep;
    settings.edge = {.25, 1.25};
    QCOMPARE(normalize(x, x, {0, 2}, settings).divisor, .75);
    settings.edge = {0, 4};
    QCOMPARE(normalize({0, 1, 4}, {0, 1, 5}, {0, 4}, settings).divisor, 2.0);
    settings.mode = NormalizationMode::None;
    settings.baselineEnabled = true;
    settings.baseline = {0, 2};
    QCOMPARE(normalize(x, x, {0, 2}, settings).values, QVector<double>(x.size(), 0.0));
    settings = {};
    settings.percent = true;
    QCOMPARE(normalize(x, constant, {1, 3}, settings).values.first(), 50.0);
}

void CompareTests::edgeJump() {
    const QVector<double> x{520, 521, 522, 523, 524, 525, 526};
    const QVector<double> y{1, 3, 4, 10, 5, 7, 5};
    Normalization settings;
    settings.mode = NormalizationMode::MeanJump;
    QCOMPARE(modeKey(settings.mode), QStringLiteral("edge-jump"));
    settings.percent = true;
    auto result = normalize(x, y, {520, 526}, settings);
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.preMean, 2.0);
    QCOMPARE(result.postMean, 6.0);
    QCOMPARE(result.divisor, 4.0);
    QCOMPARE(result.values, (QVector<double>{-.25, .25, .5, 2, .75, 1.25, .75}));

    // Automatic windows follow the selected energy range, including both endpoints.
    result = normalize(x, y, {521, 525}, settings);
    QCOMPARE(result.preMean, 3.0);
    QCOMPARE(result.postMean, 7.0);
    settings.preEdge = Range{520, 520.5};
    settings.postEdge = Range{525.5, 526};
    result = normalize(x, y, {520, 526}, settings);
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.preMean, 1.0);
    QCOMPARE(result.postMean, 5.0);
    QCOMPARE(result.values.at(3), 2.25);

    for (const auto invalid : {Range{520.25, 522}, Range{523.2, 523.8}, Range{526.5, 527}}) {
        settings.postEdge = invalid;
        result = normalize(x, y, {520, 526}, settings);
        QVERIFY(!result.error.isEmpty());
        QVERIFY(result.values.isEmpty());
    }
    settings.preEdge.reset();
    settings.postEdge.reset();
    QVERIFY(!normalize(x, QVector<double>(x.size(), 2.0), {520, 526}, settings).error.isEmpty());
    QVERIFY(!normalize(x, {4, 4, 8, 7, 6, 1, 1}, {520, 526}, settings).error.isEmpty());
    settings.preEdge = Range{520.2, 520.8};
    QVERIFY(!normalize(x, y, {520, 526}, settings).error.isEmpty());
    settings.preEdge.reset();

    settings.baselineEnabled = true;
    settings.baseline = {520, 521};
    result = normalize(x, {2, 3, 6, 13, 10, 11, 12}, {520, 526}, settings);
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.divisor, 4.0);
    QCOMPARE(result.values, (QVector<double>{0, 0, .5, 2, 1, 1, 1}));
}

void CompareTests::edgeFit() {
    // The exact E0 lies between samples on an irregular, high-energy grid.
    const double e0 = 10000.125;
    const QVector<double> offsets{-20, -13.75, -9, -4.5, -.5, .25, 1, 3, 8, 8.75, 11.5, 15, 23};
    QVector<double> x;
    for (double u : offsets)
        x.append(e0 + u);
    const Range window{x.first(), x.last()};
    Normalization n;
    n.mode = NormalizationMode::EdgeJump;
    QCOMPARE(modeKey(n.mode), QStringLiteral("edge-fit"));
    n.percent = true;
    n.e0 = e0;
    // The endpoints differ from the actual samples by one rounding step.
    n.preEdge = Range{std::nextafter(x.first(), e0), std::nextafter(x[2], x.first())};
    n.postEdge = Range{std::nextafter(x[8], x.last()), std::nextafter(x.last(), e0)};
    for (int order : {1, 2}) {
        n.postOrder = order;
        const double curvature = order == 1 ? 0. : .125;
        QVector<double> y, expected;
        for (double u : offsets) {
            const double excess = u <= -9 ? 0 : u < 0 ? -2 : u < 8 ? 33 : 12 + .25 * u + curvature * u * u;
            y.append(200 - .75 * u + excess);
            expected.append(excess / 12);
        }
        const auto result = normalize(x, y, window, n);
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
        QVERIFY(result.fit);
        const auto &fit = *result.fit;
        QCOMPARE(fit.preCount, 3);
        QCOMPARE(fit.postCount, 5);
        QCOMPARE(fit.order, order);
        QCOMPARE(fit.e0, e0);
        QCOMPARE(fit.preAtE0, 200.);
        QCOMPARE(fit.preSlope, -.75);
        QCOMPARE(fit.post(e0), 212.);
        QCOMPARE(fit.jump, 12.);
        QCOMPARE(result.divisor, 12.);
        QCOMPARE(fit.slope, .25);
        QCOMPARE(fit.curvature, curvature);
        QCOMPARE(result.values.size(), x.size());
        for (qsizetype i = 0; i < x.size(); ++i)
            QVERIFY(std::abs(result.values[i] - expected[i]) < 1e-11);
        // An independent baseline from another mode must not be applied again.
        auto withBaseline = n;
        withBaseline.baselineEnabled = true;
        withBaseline.baseline = {0, 1};
        const auto ignored = normalize(x, y, window, withBaseline);
        QCOMPARE(ignored.values, result.values);
        QCOMPARE(ignored.area, result.area);
    }
}

void CompareTests::automaticEdgeFit() {
    QVector<double> x, y;
    for (int i = 0; i <= 360; ++i) {
        x.append(i);
        y.append(i >= 35 ? 112. : 100.);
    }
    // The isolated spike must not be selected as the rising edge, nor removed
    // from the output by the derivative-only processing.
    y[19] = 1300.;
    Normalization n;
    n.mode = NormalizationMode::EdgeJump;
    n.preEdge = Range{0, 10};
    for (const auto &[width, degree] : {std::pair{29, 0}, {30, 1}, {299, 1}, {300, 2}}) {
        n.postEdge = Range{45., 45. + width};
        const auto result = normalize(x, y, {0, 360}, n);
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
        QVERIFY(result.fit);
        QVERIFY(std::abs(result.fit->e0 - 35.) <= 1.);
        QCOMPARE(result.fit->order, degree);
        QCOMPARE(result.divisor, 12.);
        QCOMPARE(result.values[19], 100.);
        QCOMPARE(result.values[34], 0.);
        QCOMPARE(result.values[35], 1.);
    }
}

void CompareTests::edgeFitFailure() {
    const QVector<double> x{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    const QVector<double> y{10, 10, 10, 10, 15, 20, 18, 15, 14, 14, 14};
    Normalization n;
    n.mode = NormalizationMode::EdgeJump;
    n.e0 = 4.;
    n.preEdge = Range{0, 2};
    n.postEdge = Range{8, 10};
    const auto fails = [](const NormalizedSpectrum &result) {
        return !result.error.isEmpty() && result.values.isEmpty();
    };
    auto invalid = n;
    for (const auto band : {Range{1, 3}, Range{2, 5}, Range{9.5, 10}, Range{11, 12}}) {
        invalid.postEdge = band;
        QVERIFY(fails(normalize(x, y, {0, 10}, invalid)));
    }
    invalid = n;
    invalid.preEdge = Range{.5, 1.5};
    QVERIFY(fails(normalize(x, y, {0, 10}, invalid)));
    invalid = n;
    for (double energy : {2., 8., std::numeric_limits<double>::infinity()}) {
        invalid.e0 = energy;
        QVERIFY(fails(normalize(x, y, {0, 10}, invalid)));
    }
    invalid = n;
    invalid.postOrder = 2;
    QVERIFY(fails(normalize(x, y, {0, 10}, invalid)));
    invalid.e0.reset();
    invalid.postOrder.reset();
    QVERIFY(fails(normalize(x, QVector<double>(x.size(), 10.), {0, 10}, invalid)));
    auto bad = x;
    bad[1] = bad[0];
    QVERIFY(fails(normalize(bad, y, {0, 10}, n)));
    bad[1] = std::numeric_limits<double>::quiet_NaN();
    QVERIFY(fails(normalize(x, bad, {0, 10}, n)));
    // The post-edge levels are all above the baseline but the fitted line
    // extrapolates below it. A signed diagnostic must survive the rejection.
    n.postOrder = 1;
    const auto negative = normalize(x, {10, 10, 10, 10, 15, 20, 18, 15, 11, 12, 13}, {0, 10}, n);
    QVERIFY(fails(negative));
    QVERIFY(negative.fit);
    QCOMPARE(negative.fit->jump, -3.);
    QVERIFY(fails(normalize(x, QVector<double>(x.size(), 10.), {0, 10}, n)));
}

void CompareTests::larchSampling() {
    QVector<double> x, y;
    for (int i = 0; i <= 11; ++i) {
        x << i;
        y << 12. + i * .5 + (i >= 6 ? 8 : 0) + (i == 11 ? 4 : 0);
    }
    Normalization n;
    n.mode = NormalizationMode::EdgeJump;
    n.e0 = 5.5;
    n.preEdge = Range{.2, 3};
    n.postEdge = Range{7.2, 11};
    auto full = normalize(x, y, {0, 11}, n);
    QVERIFY2(full.fit, qPrintable(full.error));
    QCOMPARE(full.divisor, 9.);
    QCOMPARE(full.fit->preSamples.low, 1.);
    QCOMPARE(full.fit->postSamples.high, 11.);
    n.larchSampling = true;
    const auto ref = normalize(x, y, {0, 11}, n);
    QVERIFY2(ref.fit, qPrintable(ref.error));
    QCOMPARE(ref.fit->preSamples.low, 0.);
    QCOMPARE(ref.fit->preSamples.high, 2.);
    QCOMPARE(ref.fit->postSamples.low, 7.);
    QCOMPARE(ref.fit->postSamples.high, 10.);
    QCOMPARE(ref.divisor, 8.);
    QCOMPARE(ref.values.last(), 1.5);
    n.postEdge = Range{5.8, 10};
    const auto crossed = normalize(x, y, {0, 11}, n);
    QVERIFY(!crossed.error.isEmpty() && crossed.values.isEmpty());
    n.postEdge = Range{7.2, 11};
    for (int i = 0; i < y.size(); ++i)
        y[i] = .13 * (i - *n.e0);
    QVERIFY(normalize(x, y, {0, 11}, n).values.isEmpty());
    auto project = CompareProject::create("Sampling");
    project.groups[0].normalization = n;
    CompareProject restored;
    QString error;
    QVERIFY2(CompareProject::fromState(project.state(), restored, error), qPrintable(error));
    QVERIFY(restored.groups[0].normalization.larchSampling);
}

void CompareTests::edgeFitProcessing() {
    SpectrumFile source;
    source.channels = {"Intensity"};
    QVector<double> raw;
    for (int i = 0; i <= 30; ++i) {
        source.energy.append(i);
        raw.append(100 + 2 * i + (i >= 15 ? 20 : 0));
    }
    // SG(5, 2) propagates -3/35 of this perturbation to the first post point.
    raw[23] += 7;
    source.values.append(raw);
    SpectrumSeries series;
    series.sourcePath = "scan";
    series.available = true;
    series.channel = "Intensity";
    series.energyShiftEv = 300;
    series.smoothingWindow = 5;
    series.scale = 1.5;
    series.offset = 2;
    EnergyGroup group;
    group.series.append(series);
    group.window = {300, 330};
    group.normalization.mode = NormalizationMode::EdgeJump;
    group.normalization.e0 = 315;
    const auto curve = prepare(group, {{series.sourcePath, source}}).first();
    QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
    QVERIFY(curve.normalized.fit);
    QCOMPARE(curve.originalEnergy, source.energy);
    QCOMPARE(curve.raw, raw);
    QCOMPARE(curve.energy[25], 325.);
    QCOMPARE(curve.smoothed[25], 169.4);
    QCOMPARE(curve.normalized.fit->preAtE0, 130.);
    QCOMPARE(curve.normalized.divisor, 19.9);
    QCOMPARE(curve.originalPoints.size(), raw.size());
    QCOMPARE(curve.originalPoints[25], 2. + 1.5 * 20. / 19.9);
    QCOMPARE(curve.plotted[25], 2. + 1.5 * 19.4 / 19.9);
}

void CompareTests::projects() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto data = writeFile(directory, "Energy(eV)\tIntensity\n0\t2\n1\t2\n");
    const auto path = directory.filePath("project.compare.json");
    auto project = CompareProject::create("Edges");
    project.groups[0].name = "C K";
    project.groups[0].normalization.percent = true;
    SpectrumSeries series;
    series.id = newId();
    series.sourcePath = data;
    series.channel = "Intensity";
    series.displayName = "Carbon";
    series.colorKey = "#f02313";
    series.normalizationOverride = SeriesNormalization{{270, 300}, {}};
    project.groups[0].series.append(series);
    project.defaults = {NormalizationMode::Peak, {518, 555}, 177.8};
    const auto second = project.addGroup().id;
    QString error;
    QVERIFY2(project.save(path, error), qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto original = file.readAll();
    file.close();
    QVERIFY(original.contains("\"path\": \"spectrum_data.txt\""));
    CompareProject loaded;
    QVERIFY2(CompareProject::load(path, loaded, error), qPrintable(error));
    QCOMPARE(loaded.activeGroup, second);
    QVERIFY(loaded.groups[0].autoWindow);
    QVERIFY(loaded.groups[1].autoWindow);
    QCOMPARE(loaded.groups[0].window.low, 280.0);
    QCOMPARE(loaded.groups[0].normalization.mode, NormalizationMode::Area);
    QCOMPARE(loaded.groups[0].widthMm, 177.8);
    QVERIFY(loaded.groups[0].normalization.percent);
    QCOMPARE(loaded.groups[1].window.low, 518.0);
    QCOMPARE(loaded.groups[1].normalization.mode, NormalizationMode::Peak);
    QCOMPARE(loaded.groups[1].widthMm, 177.8);
    QCOMPARE(loaded.groups[0].series[0].sourcePath, data);
    QCOMPARE(loaded.groups[0].series[0].colorKey, QString("#f02313"));
    QCOMPARE(loaded.groups[0].series[0].normalizationOverride->window.low, 270.0);
    QVERIFY(loaded.groups[0].series[0].available);
    QVERIFY(QFile::remove(data));
    QVERIFY2(CompareProject::load(path, loaded, error), qPrintable(error));
    QCOMPARE(loaded.groups[0].series.size(), 1);
    QVERIFY(!loaded.groups[0].series[0].available);
    QVERIFY2(loaded.save(path, error), qPrintable(error));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), original);
    file.close();
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write("{\"schema\":\"xri.compare.project\",\"version\":0}");
    file.close();
    QVERIFY(!CompareProject::load(path, loaded, error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(loaded.groups.size(), 2);
}

void CompareTests::edgeJumpProject() {
    QTemporaryDir directory;
    const auto path = directory.filePath("modes.compare.json");
    auto project = CompareProject::create("Modes");
    auto &legacy = project.groups.first().normalization;
    legacy.mode = NormalizationMode::EdgeStep;
    legacy.edge = {281, 283};
    project.defaults.normalization = NormalizationMode::EdgeJump;
    auto &group = project.addGroup();
    group.normalization.percent = true;
    group.normalization.preEdge = Range{280.5, 283};
    group.normalization.postEdge = Range{302, 309.5};
    group.normalization.e0 = 286.125;
    group.normalization.postOrder = 2;
    SpectrumSeries series;
    series.id = newId();
    series.sourcePath = writeFile(directory, "Energy(eV)\tIntensity\n280\t2\n310\t4\n");
    series.channel = "Intensity";
    series.displayName = "Override";
    series.normalizationOverride = SeriesNormalization{{280, 310}, {}};
    series.normalizationOverride->settings.mode = NormalizationMode::EdgeJump;
    series.normalizationOverride->settings.postOrder = 0;
    group.series.append(series);

    QString error;
    QVERIFY2(project.save(path, error), qPrintable(error));
    CompareProject loaded;
    QVERIFY2(CompareProject::load(path, loaded, error), qPrintable(error));
    QCOMPARE(loaded.defaults.normalization, NormalizationMode::EdgeJump);
    QCOMPARE(loaded.groups.size(), 2);
    QCOMPARE(loaded.groups[0].normalization.mode, NormalizationMode::EdgeStep);
    QCOMPARE(loaded.groups[0].normalization.edge.low, 281.0);
    const auto &settings = loaded.groups[1].normalization;
    QCOMPARE(settings.mode, NormalizationMode::EdgeJump);
    QVERIFY(settings.percent && settings.preEdge && settings.postEdge);
    QCOMPARE(settings.preEdge->low, 280.5);
    QCOMPARE(settings.preEdge->high, 283.0);
    QCOMPARE(settings.postEdge->low, 302.0);
    QCOMPARE(settings.postEdge->high, 309.5);
    QVERIFY(settings.e0 && settings.postOrder);
    QCOMPARE(*settings.e0, 286.125);
    QCOMPARE(*settings.postOrder, 2);
    const auto &over = loaded.groups[1].series.first().normalizationOverride;
    QVERIFY(over);
    QCOMPARE(over->settings.mode, NormalizationMode::EdgeJump);
    QVERIFY(!over->settings.preEdge && !over->settings.postEdge);
    QVERIFY(!over->settings.e0 && over->settings.postOrder);
    QCOMPARE(*over->settings.postOrder, 0);
    CompareProject copy;
    QVERIFY2(CompareProject::fromState(loaded.state(), copy, error), qPrintable(error));
    QCOMPARE(copy.groups.at(1).normalization.e0.value_or(0), 286.125);
    QCOMPARE(copy.groups.at(1).normalization.postOrder.value_or(-1), 2);
    const auto &savedOverride = copy.groups.at(1).series.first().normalizationOverride;
    QVERIFY(savedOverride);
    QCOMPARE(savedOverride->settings.postOrder.value_or(-1), 0);
}

void CompareTests::referenceComparisons() {
    EnergyGroup group;
    group.window = {0, 4};
    group.normalization.mode = NormalizationMode::Peak;
    group.comparison.reference = "ref";
    QHash<QString, SpectrumFile> files;
    for (const auto &id : {QStringLiteral("sample"), QStringLiteral("ref")}) {
        SpectrumSeries series;
        series.id = series.sourcePath = id;
        series.displayName = id == "ref" ? "Base" : "A";
        series.channel = "Intensity";
        series.available = true;
        series.visible = id != "ref";
        series.scale = 2;
        series.offset = 1;
        group.series.append(series);
        files[id].channels = {series.channel};
    }
    files["sample"].energy = {0, 1, 2, 3, 4};
    files["sample"].values = {{8, 2, 6, 4, 2}};
    files["ref"].energy = {1, 3};
    files["ref"].values = {{0, 4}};
    QTemporaryDir directory;
    RootCanvas canvas;
    QString error;
    for (auto mode : {ComparisonMode::Ratio, ComparisonMode::Difference}) {
        const bool ratio = mode == ComparisonMode::Ratio;
        group.comparison.mode = mode;
        const auto curves = prepare(group, files);
        const auto &a = curves[0];
        QCOMPARE(a.compared.size(), 5);
        QVERIFY(std::isnan(a.compared.first()) && std::isnan(a.compared.last()));
        QVERIFY(ratio ? std::isnan(a.compared[1]) : a.compared[1] == .25);
        QCOMPARE(a.compared[2], ratio ? 1.5 : .25);
        QCOMPARE(a.plotted[2], ratio ? 4. : 1.5);
        QCOMPARE(a.compared[3], ratio ? .5 : -.5);
        QVERIFY(curves[1].plotted.isEmpty());
        QCOMPARE(curves[1].compared.size(), 2);
        QCOMPARE(curves[1].compared.last(), ratio ? 1. : 0.);
        canvas.setData(group, curves);
        QFile file(directory.filePath("comparison.tsv"));
        QVERIFY2(exportGroup(file.fileName(), ExportFormat::Tsv, 86.36, group, canvas, error), qPrintable(error));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const auto bytes = file.readAll();
        QVERIFY(bytes.contains("# reference\tref\tBase\n"));
        QVERIFY(bytes.contains(ratio ? "energy\t1_A_raw\t1_A_normalized\t1_A_ratio\t2_Base_raw\t2_Base_normalized\t2_Base_ratio\n"
                                     : "energy\t1_A_raw\t1_A_normalized\t1_A_difference\t2_Base_raw\t2_Base_normalized\t2_Base_difference\n"));
        QVERIFY(bytes.contains("\n0\t8\t1\t\t\t\t\n"));
        QVERIFY(bytes.contains(ratio ? "\n1\t2\t0.25\t\t0\t0\t\n" : "\n1\t2\t0.25\t0.25\t0\t0\t0\n"));
        QVERIFY(bytes.contains(ratio ? "\n2\t6\t0.75\t1.5\t\t\t\n" : "\n2\t6\t0.75\t0.25\t\t\t\n"));
        QVERIFY(bytes.contains(ratio ? "\n3\t4\t0.5\t0.5\t4\t1\t1\n" : "\n3\t4\t0.5\t-0.5\t4\t1\t0\n"));
    }
    group.series[1].normalizationOverride = SeriesNormalization{{1, 3}, {}};
    const auto mismatch = prepare(group, files);
    QVERIFY(mismatch[0].compared.isEmpty() && mismatch[0].plotted.isEmpty() && !mismatch[0].warnings.isEmpty());
    group.series[1].normalizationOverride = SeriesNormalization{{5, 7}, group.normalization};
    files["ref"].energy = {5, 7};
    const auto disjoint = prepare(group, files);
    QCOMPARE(disjoint[0].compared.size(), 5);
    QVERIFY(!disjoint[0].warnings.isEmpty());
    QVERIFY(std::all_of(disjoint[0].compared.cbegin(), disjoint[0].compared.cend(), [](double y) { return std::isnan(y); }));
}

void CompareTests::comparisonAndRender() {
    EnergyGroup group;
    group.window = {0, 5};
    group.normalization.mode = NormalizationMode::None;
    QHash<QString, SpectrumFile> files;
    SpectrumFile input;
    input.channels = QStringList{"Intensity"};
    input.energy = {0, 1, 2, 3, 4};
    input.values = {{2, 4, 6, 8, 10}};
    files.insert("measured", input);
    input.energy = {1, 3, 5};
    input.values = {{2, 4, 6}};
    files.insert("reference", input);
    for (const auto &name : {QString("measured"), QString("reference")}) {
        SpectrumSeries entry;
        entry.id = name;
        entry.sourcePath = name;
        entry.displayName = name;
        entry.channel = "Intensity";
        entry.colorKey = RootStyle::color(group.series.size()).name();
        entry.available = true;
        group.series.append(entry);
    }
    group.comparison.mode = ComparisonMode::Ratio;
    group.comparison.reference = "reference";
    const auto curves = prepare(group, files);
    QCOMPARE(curves[0].energy, files["measured"].energy);
    QVERIFY(std::isnan(curves[0].plotted[0]));
    QCOMPARE(curves[0].plotted[1], 2.0);
    QCOMPARE(curves[0].plotted[2], 2.0);
    QVERIFY(!curves[0].warnings.isEmpty());

    group.comparison = {ComparisonMode::Waterfall, 5., {}, true};
    const auto waterfall = prepare(group, files);
    QCOMPARE(waterfall[0].plotted[0], 7.0);
    QCOMPARE(waterfall[1].plotted[0], 2.0);
    group.window = {9, 10};
    const auto disjoint = prepare(group, files);
    QVERIFY(!disjoint[0].error.isEmpty());
    QVERIFY(disjoint[0].plotted.isEmpty());

    RootCanvas canvas;
    canvas.resize(640, 400);
    group.window = {0, 5};
    group.plot.logY = true;
    canvas.setData(group, waterfall);
    const auto image = canvas.grab().toImage();
    QCOMPARE(image.size(), QSize(640, 400));
    QTemporaryDir dir;
    const auto png = dir.filePath("figure.png");
    QVERIFY(image.save(png));
    const QImage decoded(png);
    QCOMPARE(decoded.size(), QSize(640, 400));
    int colored = 0;
    for (int y = 0; y < decoded.height(); ++y)
        for (int x = 0; x < decoded.width(); ++x) {
            const auto color = decoded.pixelColor(x, y);
            if (color.red() > color.green() + 80)
                ++colored;
        }
    QVERIFY(colored > 100);
}

static void useSettings(const QTemporaryDir &directory) {
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, "XRItools", "XRICompare");
    settings.clear();
    settings.setValue("compare/recentProjects", QStringList{});
}

static QString makeProject(const QTemporaryDir &directory, int groupCount = 1, int seriesCount = 3) {
    auto project = CompareProject::create("Fixture");
    const auto trace = writeFile(directory, "Energy(eV)\tIntensity\n240\t1\n270\t2\n280\t3\n290\t6\n310\t4\n340\t2\n360\t2\n");
    if (trace.isEmpty())
        return {};
    for (int g = 0; g < groupCount; ++g) {
        auto &group = g == 0 ? project.groups[0] : project.addGroup();
        group.autoWindow = false;
        for (int i = 0; i < seriesCount; ++i) {
            SpectrumSeries spectrum;
            spectrum.id = newId();
            spectrum.sourcePath = trace;
            spectrum.displayName = QStringLiteral("Trace %1").arg(i + 1);
            spectrum.channel = "Intensity";
            spectrum.offset = i * .05;
            group.series.append(spectrum);
        }
    }
    project.activeGroup = project.groups.first().id;
    QString error;
    const auto path = directory.filePath("fixture.compare.json");
    return project.save(path, error) ? path : QString{};
}

static void clickChip(QListWidget *bar, int index, Qt::KeyboardModifiers mods = Qt::NoModifier) {
    QTest::mouseClick(bar->viewport(), Qt::LeftButton, mods, bar->visualItemRect(bar->item(index)).center());
}

static void dragBand(RootCanvas *canvas, QWidget *band, int dx) {
    const auto point = band->geometry().center();
    const auto end = point + QPoint(dx, 0);
    QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, point);
    QMouseEvent motion(QEvent::MouseMove, QPointF(end), QPointF(canvas->mapToGlobal(end)),
                       Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(canvas, &motion);
    QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, end);
}

static void acceptRemoval(ProjectWindow &window) {
    QTimer::singleShot(0, &window, [] {
        auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (dialog)
            dialog->button(QMessageBox::Yes)->click();
    });
}

static void pickPath(ProjectWindow &window, const QString &path) {
    QTimer::singleShot(0, &window, [path] {
        auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (!chooser)
            return;
        chooser->selectFile(path);
        static_cast<QDialog *>(chooser)->accept();
    });
}

void CompareTests::uniqueness() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory, 2)));
    window.show();
    for (const auto *name : {"AddSpectra", "ProjectMenu", "ExportMenu", "AddGroupButton", "ResetView"})
        QCOMPARE(window.findChildren<QToolButton *>(name).size(), 1);
    for (const auto *name : {"ViewModeSelector", "RatioReference", "SeriesChannel"})
        QCOMPARE(window.findChildren<QComboBox *>(name).size(), 1);
    for (const auto *name : {"NormalizeNone", "NormalizeArea", "NormalizePeak", "NormalizeEdgeJump"})
        QCOMPARE(window.findChildren<QRadioButton *>(name).size(), 1);
    for (const auto *name : {"WindowLabel", "SavedStateLabel", "CursorReadout", "SeriesSummary", "UndoHint"})
        QCOMPARE(window.findChildren<QLabel *>(name).size(), 1);
    for (const auto *name : {"AddFolder", "SaveProjectButton", "ExportPng", "BandLow", "BandHigh", "GroupNormalizationMode"})
        QVERIFY(window.findChildren<QObject *>(name).isEmpty());
    auto *groups = window.findChild<QListWidget *>("GroupList");
    QCOMPARE(groups->count(), 2);
    QVERIFY(groups->findChildren<QWidget *>("SeriesChip").isEmpty());
    const auto *axes = window.findChild<QWidget *>("AxesGroupBox");
    for (const auto *id : {"XRange", "YRange"}) {
        QCOMPARE(window.findChildren<QLineEdit *>(id).size(), 1);
        QVERIFY(axes->isAncestorOf(window.findChild<QLineEdit *>(id)));
    }
    QCOMPARE(window.findChild<QToolButton *>("ExportMenu")->menu()->actions().size(), 4);
    QCOMPARE(window.findChild<QToolButton *>("AddSpectra")->menu()->actions().size(), 2);
    QTRY_VERIFY(window.findChild<RootCanvas *>("PlotCanvas")->curves().front().normalized.area > 0);
}

void CompareTests::twoWayBinding() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory)));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *band = canvas->findChild<QWidget *>("NormalizationBand");
    auto *label = window.findChild<QLabel *>("WindowLabel");
    QTRY_VERIFY(canvas->curves().front().normalized.area > 0);
    const QString originalLabel = label->text();
    const auto original = canvas->curves().front().effective.window;
    const auto x = band->geometry().left();
    QSignalSpy preview(canvas, &RootCanvas::bandPreview);
    QElapsedTimer milliseconds;
    milliseconds.start();
    dragBand(canvas, band, 23);
    QVERIFY(milliseconds.elapsed() <= 50);
    QCOMPARE(preview.count(), 1);
    QVERIFY(label->text() != originalLabel);
    const auto dragged = canvas->curves().front().effective.window;
    QVERIFY(dragged.low > original.low);
    QVERIFY(band->geometry().left() > x);

    label->setFocus();
    QTest::keyClick(label, Qt::Key_Up);
    const auto stepped = canvas->curves().front();
    QVERIFY(std::abs(stepped.effective.window.low - dragged.low - .2) < 1e-10);
    QVERIFY(std::abs(stepped.effective.window.high - dragged.high - .2) < 1e-10);
    const auto expected = normalize(stepped.energy, stepped.raw, stepped.effective.window, stepped.effective.settings);
    QCOMPARE(stepped.normalized.values, expected.values);
    QCOMPARE(stepped.normalized.area, expected.area);
    QTest::keyClick(label, Qt::Key_Down);
    const auto again = canvas->curves().front();
    QCOMPARE(again.effective.window.low, dragged.low);
    QCOMPARE(again.normalized.values, normalize(again.energy, again.raw, dragged, again.effective.settings).values);

    QTest::mouseDClick(canvas, Qt::LeftButton, Qt::NoModifier, band->geometry().center());
    auto *popup = window.findChild<QWidget *>("BandPopover");
    QVERIFY(popup && popup->isVisible());
    QVERIFY(!QApplication::activeModalWidget());
    popup->findChild<QDoubleSpinBox *>("BandHigh")->setValue(dragged.high + 1);
    QVERIFY(std::abs(canvas->curves().front().effective.window.high - dragged.high - 1) < 1e-5);
    popup->close();
}

void CompareTests::normalizationControls() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto path = makeProject(directory, 1, 1);
    QVERIFY(!writeFile(directory, "Energy(eV)\tIntensity\n280\t2\n282\t2\n284\t2\n286\t4\n288\t10\n290\t7\n"
                                  "292\t6\n294\t5\n296\t5\n298\t5\n300\t5\n302\t5\n304\t5\n306\t6\n308\t6\n310\t6\n").isEmpty());
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.resize(1280, 800);
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *none = window.findChild<QRadioButton *>("NormalizeNone");
    auto *area = window.findChild<QRadioButton *>("NormalizeArea");
    auto *peak = window.findChild<QRadioButton *>("NormalizePeak");
    auto *jump = window.findChild<QRadioButton *>("NormalizeEdgeJump");
    auto *percent = window.findChild<QCheckBox *>("PercentDisplay");
    QVERIFY(canvas && none && area && peak && jump && percent);
    QTRY_VERIFY(canvas->curves().size() == 1 && canvas->curves().first().normalized.area > 0);
    QVERIFY(area->isChecked() && !none->isChecked() && !peak->isChecked() && !jump->isChecked());
    percent->setChecked(true);
    none->click();
    QVERIFY(none->isChecked() && !area->isChecked() && !peak->isChecked() && !jump->isChecked());
    QCOMPARE(canvas->curves().first().normalized.values, canvas->curves().first().raw);
    peak->click();
    QVERIFY(peak->isChecked() && !area->isChecked() && !none->isChecked() && !jump->isChecked());
    QCOMPARE(canvas->curves().first().normalized.divisor, 10.0);
    jump->click();
    QVERIFY(jump->isChecked() && !area->isChecked() && !none->isChecked() && !peak->isChecked());
    QVERIFY(!percent->isVisible());
    QCOMPARE(canvas->curves().size(), 1);
    const auto &curve = canvas->curves().first();
    QCOMPARE(curve.effective.settings.mode, NormalizationMode::EdgeJump);
    QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
    QVERIFY(curve.normalized.fit);
    QCOMPARE(curve.normalized.fit->order, 0);
    QCOMPARE(curve.normalized.divisor, 4.);
    QCOMPARE(curve.normalized.values.at(4), 2.0);
    auto *pre = canvas->findChild<QWidget *>("PreEdgeBand");
    auto *post = canvas->findChild<QWidget *>("PostEdgeBand");
    QVERIFY(pre && pre->isVisible() && post && post->isVisible());
    const auto capture = qEnvironmentVariable("XRI_COMPARE_ACCEPTANCE_DIRECTORY");
    if (!capture.isEmpty()) {
        QVERIFY(QDir().mkpath(capture));
        QCoreApplication::processEvents();
        QVERIFY(window.grab().save(QDir(capture).filePath("jump.png")));
    }

    auto *preLabel = window.findChild<QLabel *>("PreEdgeWindowLabel");
    auto *postLabel = window.findChild<QLabel *>("PostEdgeWindowLabel");
    QVERIFY(preLabel && preLabel->isVisible() && postLabel && postLabel->isVisible());
    const auto oldPost = postLabel->text();
    QTest::keyClick(preLabel, Qt::Key_Up);
    QCOMPARE(postLabel->text(), oldPost);
    QTest::mouseDClick(canvas, Qt::LeftButton, Qt::NoModifier, post->geometry().center());
    auto *popup = window.findChild<QWidget *>("BandPopover");
    QVERIFY(popup && popup->isVisible());
    auto *low = popup->findChild<QDoubleSpinBox *>("BandLow");
    QCOMPARE(low->value(), 305.0);
    low->setValue(302);
    popup->close();
    QVERIFY(postLabel->text() != oldPost);
    QCOMPARE(canvas->curves().first().normalized.divisor, 3.6);
    auto *energy = window.findChild<QLineEdit *>("EdgeEnergy");
    auto *order = window.findChild<QComboBox *>("PostEdgeOrder");
    auto *inspect = window.findChild<QPushButton *>("InspectEdgeFits");
    QVERIFY(energy && energy->isVisible() && energy->text().isEmpty());
    QVERIFY(order && order->isVisible() && order->currentData().toInt() == -1);
    QVERIFY(inspect && inspect->isVisible() && inspect->isEnabled());
    energy->setFocus();
    QTest::keyClicks(energy, "287.5");
    QTest::keyClick(energy, Qt::Key_Return);
    order->setCurrentIndex(order->findData(1));
    const auto fitted = canvas->curves().first().normalized;
    QVERIFY2(fitted.fit && fitted.error.isEmpty(), qPrintable(fitted.error));
    QCOMPARE(fitted.fit->e0, 287.5);
    QCOMPARE(fitted.fit->order, 1);
    QCOMPARE(fitted.fit->slope, .15);
    QCOMPARE(fitted.divisor, 3.6 + .15 * (287.5 - 306));
    inspect->click();
    auto *dialog = window.findChild<QDialog *>("EdgeFitDialog");
    QVERIFY(dialog && dialog->isVisible());
    auto *preview = dialog->findChild<RootCanvas *>("EdgeFitCanvas");
    QVERIFY(preview && preview->curves().size() == 3);
    QCOMPARE(preview->curves()[0].plotted, canvas->curves().first().raw);
    QCOMPARE(preview->curves()[1].plotted.last(), fitted.fit->preAtE0);
    QCOMPARE(preview->curves()[2].plotted.first(), fitted.fit->post(fitted.fit->e0));
    dialog->close();
    QCOMPARE(canvas->curves().first().normalized.values, fitted.values);
    QTRY_VERIFY(!window.isWindowModified());
    CompareProject saved;
    QString error;
    QVERIFY2(CompareProject::load(path, saved, error), qPrintable(error));
    const auto &settings = saved.groups.first().normalization;
    QCOMPARE(settings.mode, NormalizationMode::EdgeJump);
    QVERIFY(settings.preEdge && settings.postEdge);
    QCOMPARE(settings.preEdge->low, 280.2);
    QCOMPARE(settings.postEdge->low, 302.0);
    QCOMPARE(settings.e0.value_or(0), 287.5);
    QCOMPARE(settings.postOrder.value_or(-1), 1);
    energy->setFocus();
    energy->selectAll();
    QTest::keyClick(energy, Qt::Key_Backspace);
    QTest::keyClick(energy, Qt::Key_Return);
    QVERIFY(!canvas->curves().first().effective.settings.e0);
    order->setCurrentIndex(order->findData(-1));
    QVERIFY(!canvas->curves().first().effective.settings.postOrder);
    QCOMPARE(canvas->curves().first().normalized.divisor, 3.6);

    auto *reset = window.findChild<QLabel *>("ResetEdgeWindows");
    QVERIFY(reset && reset->isVisible());
    QVERIFY(QMetaObject::invokeMethod(reset, "linkActivated", Q_ARG(QString, "activate")));
    QVERIFY(!canvas->curves().first().effective.settings.preEdge);
    QVERIFY(!canvas->curves().first().effective.settings.postEdge);
    QCOMPARE(postLabel->text(), oldPost);
    dragBand(canvas, pre, 20);
    QVERIFY(canvas->curves().first().effective.settings.preEdge.has_value());
    QVERIFY(canvas->curves().first().effective.settings.preEdge->low > 280);
    QCOMPARE(postLabel->text(), oldPost);
    QTest::mouseDClick(postLabel, Qt::LeftButton);
    auto *editor = QApplication::activePopupWidget();
    QVERIFY(editor && editor->objectName() == "BandPopover");
    editor->findChild<QDoubleSpinBox *>("BandLow")->setValue(282);
    editor->close();
    QVERIFY(!canvas->curves().first().error.isEmpty());
    QVERIFY(canvas->curves().first().normalized.values.isEmpty());
    area->click();
    QVERIFY(!pre->isVisible() && !post->isVisible());
    QVERIFY(!energy->isVisible() && !order->isVisible() && !inspect->isVisible());
    QVERIFY(canvas->curves().first().error.isEmpty());
    QVERIFY(percent->isChecked() && percent->isVisible());
}

void CompareTests::legacyJumpControls() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto path = makeProject(directory, 1, 1);
    QVERIFY(!writeFile(directory, "Energy(eV)\tIntensity\n280\t100\n282\t101\n284\t102\n286\t105\n288\t108\n"
                                  "290\t112\n292\t115\n300\t120\n304\t122\n306\t123\n308\t124\n310\t125\n").isEmpty());
    QString error;
    CompareProject project;
    QVERIFY2(CompareProject::load(path, project, error), qPrintable(error));
    auto &n = project.groups.first().normalization;
    n.mode = NormalizationMode::MeanJump;
    n.baselineEnabled = true;
    n.baseline = {280, 284};
    n.preEdge = Range{282, 286};
    n.postEdge = Range{304, 310};
    QVERIFY2(project.save(path, error), qPrintable(error));

    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *legacy = window.findChild<QRadioButton *>("NormalizeLegacyMeanJump");
    auto *jump = window.findChild<QRadioButton *>("NormalizeEdgeJump");
    auto *baseline = canvas->findChild<QWidget *>("BaselineBand");
    QVERIFY(legacy && jump && baseline);
    QTRY_VERIFY(canvas->curves().size() == 1 && !canvas->curves().first().normalized.values.isEmpty());
    QVERIFY(legacy->isChecked() && legacy->isVisible() && baseline->isVisible());
    const auto old = canvas->curves().first().normalized;
    QVERIFY(!old.fit);
    QCOMPARE(old.preMean, 2. / 3.);
    QCOMPARE(old.postMean, 10.);
    QCOMPARE(old.divisor, 10. - 2. / 3.);
    jump->click();
    const auto upgraded = canvas->curves().first();
    QVERIFY(upgraded.normalized.fit);
    QCOMPARE(upgraded.normalized.divisor, 10.);
    QCOMPARE(upgraded.normalized.fit->preSlope, .5);
    QCOMPARE(upgraded.effective.settings.preRange(upgraded.effective.window).low, 280.);
    QCOMPARE(upgraded.effective.settings.preRange(upgraded.effective.window).high, 284.);
    QCOMPARE(upgraded.effective.settings.postRange(upgraded.effective.window).low, 304.);
    QVERIFY(!baseline->isVisible() && !legacy->isVisible());
    window.activateWindow();
    canvas->setFocus();
    QTRY_COMPARE(QApplication::activeWindow(), &window);
    QTest::keyClick(canvas, Qt::Key_Z, Qt::ControlModifier);
    QVERIFY(legacy->isChecked() && baseline->isVisible());
    QCOMPARE(canvas->curves().first().normalized.values, old.values);
    QTest::keyClick(canvas, Qt::Key_Y, Qt::ControlModifier);
    QCOMPARE(canvas->curves().first().normalized.values, upgraded.normalized.values);
    QTRY_VERIFY(!window.isWindowModified());
    CompareProject saved;
    QVERIFY2(CompareProject::load(path, saved, error), qPrintable(error));
    QCOMPARE(saved.groups.first().normalization.mode, NormalizationMode::EdgeJump);
    QCOMPARE(saved.groups.first().normalization.preRange({280, 310}).high, 284.);
}

void CompareTests::undo() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory)));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *bar = window.findChild<QListWidget *>("SeriesBar");
    auto *hint = window.findChild<QLabel *>("UndoHint");
    QTRY_VERIFY(canvas->curves().front().normalized.area > 0);
    QVERIFY(hint->isHidden());
    QStringList order;
    for (const auto &curve : canvas->curves())
        order.append(curve.style.id);
    clickChip(bar, 1);
    acceptRemoval(window);
    QTest::keyClick(bar, Qt::Key_Delete);
    QCOMPARE(canvas->curves().size(), 2);
    QVERIFY(hint->isVisible());
    window.activateWindow();
    bar->setFocus();
    QTRY_COMPARE(QApplication::activeWindow(), &window);
    QTest::keyClick(bar, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(canvas->curves().size(), 3);
    for (int i = 0; i < order.size(); ++i)
        QCOMPARE(canvas->curves()[i].style.id, order[i]);
    QTest::keyClick(bar, Qt::Key_Y, Qt::ControlModifier);
    QCOMPARE(canvas->curves().size(), 2);
    QTest::keyClick(bar, Qt::Key_Z, Qt::ControlModifier);
    const auto original = canvas->curves().front().effective.window;
    dragBand(canvas, canvas->findChild<QWidget *>("NormalizationBand"), 21);
    QVERIFY(canvas->curves().front().effective.window.low > original.low);
    QTest::keyClick(canvas, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(canvas->curves().front().effective.window.low, original.low);
    QCOMPARE(canvas->curves().front().effective.window.high, original.high);
    QTRY_VERIFY(!window.isWindowModified());
}

void CompareTests::batch() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory)));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *bar = window.findChild<QListWidget *>("SeriesBar");
    QTRY_VERIFY(canvas->curves().front().normalized.area > 0);
    clickChip(bar, 1);
    clickChip(bar, 2, Qt::ControlModifier);
    clickChip(bar, 0, Qt::ControlModifier);
    QCOMPARE(bar->selectedItems().size(), 3);
    window.findChild<QToolButton *>("SeriesColor5")->click();
    for (const auto &[index, color] : {std::pair{1, 5}, {2, 6}, {0, 0}})
        QCOMPARE(canvas->curves()[index].style.colorKey, RootStyle::color(color).name());
    window.findChild<QDoubleSpinBox *>("SeriesOffset")->setValue(.55);
    for (const auto &curve : canvas->curves())
        QCOMPARE(curve.style.offset, .55);
    window.findChild<QCheckBox *>("SeriesVisible")->setChecked(false);
    for (const auto &curve : canvas->curves())
        QVERIFY(!curve.style.visible);
    QTest::keyClick(bar, Qt::Key_Z, Qt::ControlModifier);
    for (const auto &curve : canvas->curves())
        QVERIFY(curve.style.visible);
}

void CompareTests::groupIsolation() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory, 2)));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *area = window.findChild<QRadioButton *>("NormalizeArea");
    auto *peak = window.findChild<QRadioButton *>("NormalizePeak");
    auto *groups = window.findChild<QListWidget *>("GroupList");
    auto *bar = window.findChild<QListWidget *>("SeriesBar");
    QTRY_VERIFY(canvas->curves().front().normalized.area > 0);
    peak->click();
    const auto original = canvas->curves().front().effective.window;
    dragBand(canvas, canvas->findChild<QWidget *>("NormalizationBand"), 20);
    const auto modified = canvas->curves().front().effective.window;
    QVERIFY(modified.low != original.low);
    clickChip(bar, 0);
    auto *scale = window.findChild<QCheckBox *>("AutoScale");
    scale->setChecked(false);
    const auto zoom = canvas->view();
    QVERIFY(zoom);
    groups->setCurrentRow(1);
    QVERIFY(area->isChecked() && !peak->isChecked());
    QCOMPARE(canvas->curves().front().effective.window.low, original.low);
    QVERIFY(!canvas->view());
    QVERIFY(bar->selectedItems().isEmpty());
    groups->setCurrentRow(0);
    QVERIFY(peak->isChecked() && !area->isChecked());
    QCOMPARE(canvas->curves().front().effective.window.low, modified.low);
    QCOMPARE(bar->selectedItems().size(), 1);
    QVERIFY(canvas->view());
    QCOMPARE(canvas->view()->x.low, zoom->x.low);
}

void CompareTests::emptyState() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    window.show();
    for (const auto *id : {"NewProject", "OpenProject", "RecentProjects"}) {
        auto *control = window.findChild<QPushButton *>(id);
        QVERIFY(control && control->isVisible());
        QVERIFY(!control->visibleRegion().isEmpty());
    }
}

void CompareTests::loadFailure() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory, 1, 0)));
    window.show();
    auto *summary = window.findChild<QLabel *>("SeriesSummary");
    QCOMPARE(summary->property("missing").toInt(), 0);
    dropUrls(*window.findChild<QLineEdit *>("GroupName"), {QUrl::fromLocalFile(directory.filePath("absent.txt"))});
    QTRY_COMPARE(summary->property("missing").toInt(), 1);
    auto *trigger = window.findChild<QLabel *>("ProblemsIndicator");
    QVERIFY(trigger && trigger->isVisible());
    QVERIFY(QMetaObject::invokeMethod(trigger, "linkActivated", Q_ARG(QString, "activate")));
    auto *problems = window.findChild<QListWidget *>("ProblemList");
    QVERIFY(problems->isVisible());
    QCOMPARE(problems->count(), 1);
    QVERIFY(problems->item(0)->toolTip().contains(directory.filePath("absent.txt")));
    QVERIFY(!QApplication::activeModalWidget());
    problems->window()->hide();
}

void CompareTests::saveFailure() {
    QTemporaryDir directory;
    useSettings(directory);
    QTemporaryDir projectDirectory(directory.filePath("project-XXXXXX"));
    const auto path = makeProject(projectDirectory, 1, 0);
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    const auto moved = projectDirectory.path() + "-away";
    QVERIFY(QDir().rename(projectDirectory.path(), moved));
    window.findChild<QRadioButton *>("NormalizePeak")->click();
    auto *retry = window.findChild<QLabel *>("RetrySave");
    QTRY_VERIFY(retry->isVisible());
    QVERIFY(window.isWindowModified());
    QVERIFY(!QApplication::activeModalWidget());
    QVERIFY(QDir().rename(moved, projectDirectory.path()));
    QVERIFY(QMetaObject::invokeMethod(retry, "linkActivated", Q_ARG(QString, "activate")));
    QVERIFY(retry->isHidden());
    QVERIFY(!window.isWindowModified());
    CompareProject stored;
    QString error;
    QVERIFY2(CompareProject::load(path, stored, error), qPrintable(error));
    QCOMPARE(stored.groups.front().normalization.mode, NormalizationMode::Peak);
}

void CompareTests::layout() {
    QTemporaryDir directory;
    useSettings(directory);
    auto check = [](ProjectWindow &window, const char *id) {
        auto *control = window.findChild<QWidget *>(id);
        QVERIFY2(control && control->isVisible() && !control->visibleRegion().isEmpty(), id);
    };
    const auto path = makeProject(directory, 5);
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    QTRY_VERIFY(window.findChild<RootCanvas *>("PlotCanvas")->curves().front().normalized.area > 0);
    window.resize(1280, 800);
    QCoreApplication::processEvents();
    const auto capture = qEnvironmentVariable("XRI_COMPARE_ACCEPTANCE_DIRECTORY");
    if (!capture.isEmpty()) {
        QVERIFY(QDir().mkpath(capture));
        QVERIFY(window.grab().save(QDir(capture).filePath("workspace.png")));
    }
    for (const auto *id : {"SavedStateLabel", "ProjectMenu", "AddGroupButton", "AddSpectra", "ExportMenu",
                           "GroupList", "SeriesBar", "ViewModeSelector", "AutoScale", "ResetView", "Grid", "LogY",
                           "GroupName", "GroupTitle", "GroupPalette", "WindowLabel", "NormalizeNone", "NormalizeArea", "NormalizePeak",
                           "NormalizeEdgeJump", "PercentDisplay", "PlotCanvas"})
        check(window, id);
    const auto visibleControls = [&window] {
        int n = 0;
        for (const auto *widget : window.findChildren<QWidget *>())
            if (widget->isVisible() && !widget->visibleRegion().isEmpty() &&
                (qobject_cast<const QAbstractButton *>(widget) || qobject_cast<const QComboBox *>(widget)))
                ++n;
        return n;
    };
    // One palette picker serves the entire group, regardless of the number of spectra.
    constexpr int withPalette = 16, foldedWithPalette = 13;
    QVERIFY(visibleControls() <= withPalette);
    auto *mode = window.findChild<QComboBox *>("ViewModeSelector");
    mode->setCurrentIndex(1);
    check(window, "WaterfallOffset");
    mode->setCurrentIndex(2);
    check(window, "RatioReference");
    QVERIFY(visibleControls() <= withPalette);
    for (const auto *id : {"AdvancedGroupBoxToggle", "AxesGroupBoxToggle"}) {
        auto *toggle = window.findChild<QLabel *>(id);
        QVERIFY(QMetaObject::invokeMethod(toggle, "linkActivated", Q_ARG(QString, "activate")));
        QCoreApplication::processEvents();
        QVERIFY(visibleControls() <= foldedWithPalette);
    }
    window.resize(1024, 640);
    QCoreApplication::processEvents();
    emit window.findChild<QLabel *>("AxesGroupBoxToggle")->linkActivated("activate");
    window.findChild<QRadioButton *>("NormalizeEdgeJump")->click();
    QCoreApplication::processEvents();
    for (const auto *id : {"GroupTitle", "GroupPalette", "NormalizeEdgeJump", "EdgeEnergy", "PostEdgeOrder", "InspectEdgeFits"}) {
        check(window, id);
        const auto *control = window.findChild<QWidget *>(id);
        QVERIFY2(control->width() >= control->minimumSizeHint().width(), id);
        QCOMPARE(control->visibleRegion().boundingRect().width(), control->width());
    }
    window.findChild<QRadioButton *>("NormalizeArea")->click();
    for (const auto *widget : window.findChildren<QWidget *>())
        if (widget->isVisible())
            QVERIFY(widget->width() >= 0 && widget->height() >= 0);
    mode->setCurrentIndex(4);
    const auto tiles = window.findChildren<QWidget *>("OverviewTile");
    QCOMPARE(tiles.size(), 5);
    for (auto *tile : tiles)
        QTRY_VERIFY(tile->isVisible() && !tile->visibleRegion().isEmpty());
    if (!capture.isEmpty())
        QVERIFY(window.grab().save(QDir(capture).filePath("overview.png")));
    QTest::mouseClick(tiles[3], Qt::LeftButton);
    QCOMPARE(mode->currentIndex(), 0);
    window.findChild<QAction *>("ToggleNavigation")->trigger();
    window.findChild<QAction *>("ToggleInspector")->trigger();
    QVERIFY(window.findChild<QWidget *>("GroupNavigation")->isHidden());
    QVERIFY(window.findChild<QWidget *>("Inspector")->isHidden());
    QVERIFY(window.close());
    QSettings stored(QSettings::IniFormat, QSettings::UserScope, "XRItools", "XRICompare");
    QCOMPARE(stored.value("compare/layout/leftCollapsed").toBool(), true);
    QCOMPARE(stored.value("compare/layout/rightCollapsed").toBool(), true);
    ProjectWindow reopened;
    QVERIFY(reopened.openProject(path));
    reopened.show();
    QVERIFY(reopened.findChild<QWidget *>("GroupNavigation")->isHidden());
    QVERIFY(reopened.findChild<QWidget *>("Inspector")->isHidden());
    QCOMPARE(reopened.size(), QSize(1024, 640));
    QTRY_VERIFY(!reopened.findChild<QProgressBar *>("LoadProgress")->isVisible());
}

static void acceptImport(ProjectWindow &window, bool currentTarget = false, bool includeDuplicates = false) {
    QTRY_VERIFY(window.findChild<QTableWidget *>("ImportTable") && window.findChild<QTableWidget *>("ImportTable")->isVisible());
    auto *table = window.findChild<QTableWidget *>("ImportTable");
    const auto target = window.findChild<QListWidget *>("GroupList")->currentItem();
    for (int i = 0; i < table->rowCount(); ++i) {
        if (includeDuplicates && table->item(i, 0)->flags().testFlag(Qt::ItemIsUserCheckable))
            table->item(i, 0)->setCheckState(Qt::Checked);
        if (currentTarget && target)
            if (auto *cell = table->cellWidget(i, 6))
                if (auto *combo = cell->findChild<QComboBox *>("ImportTarget"))
                    combo->setCurrentIndex(combo->findData(target->data(Qt::UserRole)));
    }
    auto *apply = window.findChild<QPushButton *>("ApplyImport");
    QVERIFY(apply && apply->isEnabled());
    apply->click();
    QTRY_VERIFY(!window.findChild<QWidget *>("ImportDrawer") || !window.findChild<QWidget *>("ImportDrawer")->isVisible());
}

static QByteArray nearTable(const QStringList &groups, bool corrected = true, double low = 277, double high = 311) {
    QString data = "Energy Transfer (eV)";
    for (const auto &group : groups) {
        data += '\t' + group + "_input";
        data += '\t' + group + "_background_polynomial";
        data += '\t' + group + "_background_total";
        if (corrected)
            data += '\t' + group + "_corrected";
    }
    data += '\n';
    for (int i = 0; i < 3; ++i) {
        data += QString::number(low + (high - low) / 2 * i);
        for (int j = 0; j < groups.size(); ++j) {
            data += QStringLiteral("\t%1\t1\t1").arg(i + j + 4);
            if (corrected)
                data += QStringLiteral("\t%1").arg(i + j + 3);
        }
        data += '\n';
    }
    return data.toUtf8();
}

void CompareTests::libraryScanner() {
    QTemporaryDir directory;
    QVERIFY(QDir(directory.path()).mkpath("other"));
    const auto summary = writeFile(directory, "Energy(eV)\tIntensity\tVB\tHB\n520\t8\t6\t2\n540\t9\t5\t4\n", "spectrum_data.txt");
    const auto table = writeFile(directory, "Energy(eV)\tVB-A1\tHB-B2\n520\t6\t2\n540\t5\t4\n", "spectrum_all_data.txt");
    const QByteArray same = "Energy(eV)\tIntensity\n520\t6\n540\t5\n";
    const auto single = writeFile(directory, same, "VB-A1_data.txt");
    const auto other = writeFile(directory, same, "other/VB-A1_data.txt");
    QVERIFY(!writeFile(directory, "", "other/spectrum_rois.txt").isEmpty());
    QVERIFY(!writeFile(directory, "crystal\tq_ave_A^-1\tdq_ave_A^-1\tadd\nHB-B2\t8.2\t.3\t0\nVB-A1\t9\t.1\t1\n",
                       "spectrum_rois.txt").isEmpty());
    QVERIFY(!writeFile(directory, R"({"scans":[{"file":"42_scan_20261022041852_2.nxs"},{"file":"44_scan_20261022052309_1.nxs"}]})",
                       "spectrum_info.json").isEmpty());
    auto rows = inspectImports({summary});
    QCOMPARE(rows.size(), 3);
    QCOMPARE(rows[0].product, Product::Stack);
    QVERIFY(rows[0].defaultChecked && rows[0].columns.size() == 3 && !rows[0].source.q);
    QCOMPARE(rows[0].source.scans, (QStringList{"42_2", "44_1"}));
    QCOMPARE(rows[0].edgeHint, QStringLiteral("O_K"));
    QVERIFY(rows[0].source.edge.isEmpty() && !rows[0].source.edgeConfirmed);
    QCOMPARE(rows[1].product, Product::Module);
    QVERIFY(!rows[1].defaultChecked && !rows[1].source.q && !rows[1].source.dq);
    QCOMPARE(rows[1].columns, QStringList{"VB"});
    selectImportChannel(rows[0], "VB");
    QCOMPARE(rows[0].source.module, QStringLiteral("VB"));
    selectImportChannel(rows[0], "Intensity");
    QVERIFY(rows[0].source.module.isEmpty());
    rows = inspectImports({table});
    QCOMPARE(rows.size(), 2);
    QCOMPARE(rows[0].name, QStringLiteral("42+44 · VB-A1"));
    QVERIFY(rows[0].defaultChecked && rows[0].error.isEmpty() && rows[0].spectrum.warnings.isEmpty());
    QCOMPARE(rows[0].source.q, std::optional<double>(9.0));
    QCOMPARE(rows[0].source.dq, std::optional<double>(.1));
    QVERIFY(!rows[1].source.q && !rows[1].source.dq);
    rows = inspectImports({single});
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows[0].column, QStringLiteral("Intensity"));
    QCOMPARE(rows[0].source.crystal, QStringLiteral("VB-A1"));
    auto crystals = [&directory] {
        QVector<ImportRow> result;
        for (const auto &row : inspectImports({directory.path()}))
            if (row.product == Product::Crystal)
                result.append(row);
        return result;
    };
    rows = crystals();
    QCOMPARE(rows.size(), 3);
    QVERIFY(!rows[0].defaultChecked && !rows[1].defaultChecked);
    QCOMPARE(rows[2].source.path, other);
    QVERIFY(rows[2].defaultChecked && !rows[2].source.q && rows[2].source.scans.isEmpty());
    QCOMPARE(writeFile(directory, "Energy(eV)\tIntensity\n520\t6\n540\t7\n", "VB-A1_data.txt"), single);
    rows = crystals();
    QCOMPARE(rows.size(), 4);
    QVERIFY(std::any_of(rows.cbegin(), rows.cend(), [&](const ImportRow &r) {
        return r.source.path == single && r.error.isEmpty() && !sourceWarning(r.source).isEmpty();
    }));
    QVERIFY(QFile::remove(table));
    rows = crystals();
    QCOMPARE(rows.size(), 2);
    const auto near = writeFile(directory, nearTable({"VB-A1"}), "near.txt");
    rows = inspectImports({near});
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows[0].product, Product::NearEdge);
    QCOMPARE(rows[0].column, QStringLiteral("VB-A1_corrected"));
    QCOMPARE(rows[0].source.detectorGroup, QStringLiteral("VB-A1"));
}

void CompareTests::importProducts() {
    QTemporaryDir directory;
    QVERIFY(QDir(directory.path()).mkpath("level1/a/b/c/d"));
    QVERIFY(QDir(directory.path()).mkpath("level2"));
    const QByteArray stack = "Energy(eV)\tIntensity\tVB\tVU\n277\t9\t4\t5\n284\t13\t7\t6\n311\t14\t6\t8\n";
    const auto full = writeFile(directory, stack, "level1/spectrum_data.txt");
    const auto partial = writeFile(directory, stack, "level2/spectrum_data.txt");
    QVERIFY(!writeFile(directory, R"({"schema":"xri.run","status":"completed"})", "level1/run.json").isEmpty());
    QVERIFY(!writeFile(directory, R"({"edge_group":"C_K","sample_name":"Diamond","energy_step_eV":0.2,"normalize_xrs":true,"normalize_elastic":false,"modules":["VB","VU"]})", "level1/spectrum_info.json").isEmpty());
    QVERIFY(!writeFile(directory, R"({"edge_group":"C_K","sample_name":"Graphite","normalize_xrs":false})", "level2/spectrum_info.json").isEmpty());
    const auto first = writeFile(directory, nearTable({"VU"}), "near_C_K_vu.txt");
    const auto second = writeFile(directory, nearTable({"VB"}), "near_C_K_vb.txt");
    const auto both = writeFile(directory, nearTable({"VB","VU"}), "near_C_K_mixed.txt");
    const auto raw = writeFile(directory, nearTable({"VB"}, false), "near_C_K_raw.txt");
    const auto attach = writeFile(directory, "{}", "example.roi.json");
    const auto h5 = writeFile(directory, "placeholder", "example.h5");
    const auto other = writeFile(directory, "not spectroscopy", "notes.md");
    const auto depth3 = writeFile(directory, nearTable({"VB"}), "level1/a/b/depth3.txt");
    const auto tooDeep = writeFile(directory, nearTable({"VB"}), "level1/a/b/c/depth4.txt");
    const auto rows = inspectImports({directory.path()});
    const auto matching = [&rows](const QString &path) {
        QVector<ImportRow> result;
        for (const auto &row : rows)
            if (row.source.path == path)
                result.append(row);
        return result;
    };
    QCOMPARE(matching(full).size(), 3);
    QCOMPARE(matching(partial).size(), 3);
    QCOMPARE(matching(full).at(1).product, Product::Module);
    QCOMPARE(matching(full).at(1).column, QString("VB"));
    QVERIFY(!matching(full).at(1).defaultChecked);
    QCOMPARE(matching(full).front().product, Product::Stack);
    QCOMPARE(matching(full).front().source.level, MetadataLevel::Complete);
    QCOMPARE(matching(full).front().source.edge, QStringLiteral("C_K"));
    QCOMPARE(matching(full).front().source.sample, QStringLiteral("Diamond"));
    QCOMPARE(matching(full).front().source.step, std::optional<double>(.2));
    QCOMPARE(matching(full).front().source.normalizeXrs, std::optional<bool>(true));
    QCOMPARE(matching(full).front().source.normalizeElastic, std::optional<bool>(false));
    QCOMPARE(matching(partial).front().source.level, MetadataLevel::Partial);
    QVERIFY(mixedI0({matching(full).front().source, matching(partial).front().source}));
    const auto vu = matching(first), vb = matching(second), mixed = matching(both);
    QCOMPARE(vu.size(), 1);
    QCOMPARE(vb.size(), 1);
    QCOMPARE(mixed.size(), 2);
    QCOMPARE(vu[0].product, Product::NearEdge);
    QCOMPARE(vu[0].name, QStringLiteral("near_C_K_vu · VU corrected"));
    QCOMPARE(vb[0].name, QStringLiteral("near_C_K_vb · VB corrected"));
    QCOMPARE(mixed[0].name, QStringLiteral("near_C_K_mixed · VB corrected"));
    QCOMPARE(mixed[1].name, QStringLiteral("near_C_K_mixed · VU corrected"));
    QCOMPARE(matching(raw).front().column, QStringLiteral("VB_input"));
    QCOMPARE(vu[0].source.level, MetadataLevel::Inferred);
    QCOMPARE(vu[0].edgeHint, QStringLiteral("C_K"));
    QVERIFY(vu[0].source.edge.isEmpty());
    QCOMPARE(matching(attach).front().product, Product::Attachment);
    QCOMPARE(matching(h5).front().product, Product::Attachment);
    QCOMPARE(matching(other).front().product, Product::Unknown);
    QCOMPARE(matching(depth3).size(), 1);
    QVERIFY(matching(tooDeep).isEmpty());

    const auto unsorted = writeFile(directory, "Energy(eV)\tIntensity\n299\t2\n298\t4\n", "unsorted.txt");
    const auto nonfinite = writeFile(directory, "Energy(eV)\tIntensity\n298\t2\n299\tnan\n300\t5\n", "nonfinite.txt");
    for (const auto &path : {unsorted, nonfinite})
        QVERIFY(!inspectImports({path}).front().error.isEmpty());

    useSettings(directory);
    auto project = CompareProject::create("Metadata");
    auto &target = project.groups.front();
    target.name = "C_K";
    target.autoWindow = false;
    target.window = {500, 520};
    const auto destination = directory.filePath("metadata.compare.json");
    QString error;
    QVERIFY(project.save(destination, error));
    ProjectWindow window;
    QVERIFY(window.openProject(destination));
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(full), QUrl::fromLocalFile(partial), QUrl::fromLocalFile(first)});
    QTRY_VERIFY(window.findChild<QTableWidget *>("ImportTable"));
    auto *table = window.findChild<QTableWidget *>("ImportTable");
    for (const auto &[row, level] : {std::pair{0, MetadataLevel::Complete}, {1, MetadataLevel::Partial}, {2, MetadataLevel::Inferred}})
        QCOMPARE(table->item(row, 2)->data(Qt::UserRole).toInt(), int(level));
    auto *targetChoice = table->cellWidget(0, 6)->findChild<QComboBox *>("ImportTarget");
    QCOMPARE(targetChoice->currentData().toString(), QStringLiteral("@unclassified"));
    table->item(1, 0)->setCheckState(Qt::Checked);
    auto *i0 = window.findChild<QLabel *>("ImportI0Warning");
    QVERIFY(i0->isVisible());
    window.findChild<QPushButton *>("ApplyImport")->click();
    QVERIFY(window.findChild<QLabel *>("GroupImportWarning")->isVisible());
}

void CompareTests::importDrawer() {
    QTemporaryDir directory;
    useSettings(directory);
    QVERIFY(QDir(directory.path()).mkpath("bad"));
    const auto data = nearTable({"VU"});
    const auto first = writeFile(directory, data, "near_C_K_a.txt");
    const auto same = writeFile(directory, data, "near_C_K_b.txt");
    const auto bad = writeFile(directory, "Energy(eV)\tIntensity\tVU\n277\t3\t5\n311\t4\t7\n", "bad/spectrum_data.txt");
    const auto unknown = writeFile(directory, "anything", "notes.md");
    const auto raw = writeFile(directory, nearTable({"VB"}, false, 278.6, 311.2), "near_C_K_raw.txt");
    const auto attachment = writeFile(directory, "{}", "data.roi.json");
    const auto path = makeProject(directory, 1, 0);
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(first)});
    QTRY_VERIFY(window.findChild<QTableWidget *>("ImportTable") && window.findChild<QTableWidget *>("ImportTable")->isVisible());
    auto *table = window.findChild<QTableWidget *>("ImportTable");
    table->item(0, 0)->setText("Reviewed");
    dropUrls(window, {QUrl::fromLocalFile(same), QUrl::fromLocalFile(bad), QUrl::fromLocalFile(unknown),
                      QUrl::fromLocalFile(raw), QUrl::fromLocalFile(attachment)});
    QTRY_COMPARE(table->rowCount(), 6);
    QCOMPARE(table->item(0, 0)->text(), QStringLiteral("Reviewed"));
    QCOMPARE(table->item(0, 0)->checkState(), Qt::Checked);
    QCOMPARE(table->item(1, 0)->checkState(), Qt::Unchecked);
    QVERIFY(!table->item(2, 0)->flags().testFlag(Qt::ItemIsUserCheckable));
    QVERIFY(!table->item(3, 0)->flags().testFlag(Qt::ItemIsUserCheckable));
    QVERIFY(!table->item(2, 7)->text().isEmpty());
    QCOMPARE(table->item(0, 2)->data(Qt::UserRole).toInt(), int(MetadataLevel::Inferred));
    auto *destination = table->cellWidget(0, 6)->findChild<QComboBox *>("ImportTarget");
    QCOMPARE(destination->currentData().toString(), QStringLiteral("@unclassified"));
    auto *apply = window.findChild<QPushButton *>("ApplyImport");
    auto *confirm = window.findChild<QCheckBox *>("ConfirmMixedQuantities");
    QVERIFY(confirm->isVisible());
    QVERIFY(!apply->isEnabled());
    QVERIFY(!QApplication::activeModalWidget());
    confirm->setChecked(true);
    table->item(5, 0)->setCheckState(Qt::Checked);
    apply->click();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    QTRY_COMPARE(canvas->curves().size(), 2);
    QTRY_VERIFY(!window.isWindowModified());
    CompareProject saved;
    QString error;
    QVERIFY2(CompareProject::load(path, saved, error), qPrintable(error));
    QCOMPARE(saved.attachments.size(), 1);
    const auto &unclassified = saved.groups.back();
    QVERIFY(unclassified.unclassified);
    QCOMPARE(unclassified.window.low, 278.6);
    QCOMPARE(unclassified.window.high, 311.);
    const auto &source = unclassified.series[0].source.value();
    QCOMPARE(source.level, MetadataLevel::Inferred);
    QCOMPARE(source.sha256.size(), 64);
    QCOMPARE(source.contentSha256.size(), 64);
    QVERIFY(source.edge.isEmpty() && source.sample.isEmpty());
    QVERIFY(source.modified.isValid());
    QCOMPARE(source.size, QFileInfo(first).size());
    QCOMPARE(saved.sourceCache.size(), 2);
}

void CompareTests::reloadSourceSnapshot() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto source = writeFile(directory, nearTable({"VB"}), "sample_C_K.txt");
    const auto path = makeProject(directory, 1, 0);
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(source)});
    acceptImport(window);
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    const auto previous = canvas->curves().front().raw;
    const auto digest = canvas->curves().front().style.source->sha256;
    QTRY_VERIFY(!window.isWindowModified());
    auto revised = nearTable({"VB"});
    revised.replace("\t3\n", "\t13\n");
    QCOMPARE(writeFile(directory, revised, "sample_C_K.txt"), source);
    QVERIFY(window.openProject(path));
    QCOMPARE(canvas->curves().front().raw, previous);
    auto *bar = window.findChild<QListWidget *>("SeriesBar");
    clickChip(bar, 0);
    auto *link = window.findChild<QLabel *>("ReloadSource");
    QVERIFY(QMetaObject::invokeMethod(link, "linkActivated", Q_ARG(QString, "activate")));
    QTRY_VERIFY(window.findChild<QAction *>("KeepSourceData"));
    window.findChild<QAction *>("KeepSourceData")->trigger();
    QCOMPARE(canvas->curves().front().raw, previous);
    if (auto *menu = window.findChild<QMenu *>("ReloadSourceMenu"))
        menu->close();
    QVERIFY(QMetaObject::invokeMethod(link, "linkActivated", Q_ARG(QString, "activate")));
    QTRY_VERIFY(window.findChild<QAction *>("RefreshSourceData") && window.findChild<QMenu *>("ReloadSourceMenu")->isVisible());
    window.findChild<QAction *>("RefreshSourceData")->trigger();
    QVERIFY(canvas->curves().front().style.source->sha256 != digest);
    QVERIFY(canvas->curves().front().raw != previous);
    QTRY_VERIFY(!window.isWindowModified());
}

void CompareTests::reloadCrystalMetadata() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto path = makeProject(directory, 1, 0);
    const auto single = writeFile(directory, "Energy(eV)\tIntensity\n280\t2\n310\t3\n", "HB-A1_data.txt");
    const auto table = writeFile(directory, "Energy(eV)\tHB-A1\n280\t5\n310\t2\n", "spectrum_all_data.txt");
    const auto roi = writeFile(directory, "crystal\tq_ave\tdq_ave\nHB-A1\t4.25\t0.1\n", "spectrum_rois.txt");
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(single), QUrl::fromLocalFile(table)});
    acceptImport(window, true, true);
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    QCOMPARE(canvas->curves().size(), 2);
    QTRY_VERIFY(!window.isWindowModified());
    QVERIFY(window.openProject(path));
    QVERIFY(canvas->curves()[0].warnings.isEmpty());
    const auto old = canvas->curves()[1];
    QCOMPARE(old.style.sourcePath, single);
    QVERIFY(old.style.source->crystalConflict && !old.warnings.isEmpty());
    QCOMPARE(old.style.source->q, std::optional<double>(4.25));
    QCOMPARE(writeFile(directory, "crystal\tq_ave\tdq_ave\nHB-A1\t4.5\t0.2\n", "spectrum_rois.txt"), roi);
    clickChip(window.findChild<QListWidget *>("SeriesBar"), 1);
    auto *link = window.findChild<QLabel *>("ReloadSource");
    QVERIFY(QMetaObject::invokeMethod(link, "linkActivated", Q_ARG(QString, "activate")));
    QTRY_VERIFY(window.findChild<QAction *>("RefreshSourceData"));
    window.findChild<QAction *>("RefreshSourceData")->trigger();
    const auto updated = canvas->curves()[1];
    QCOMPARE(updated.style.source->sha256, old.style.source->sha256);
    QCOMPARE(updated.raw, old.raw);
    QCOMPARE(updated.style.source->q, std::optional<double>(4.5));
    QCOMPARE(updated.style.source->dq, std::optional<double>(.2));
    QVERIFY(updated.style.source->crystalConflict && !updated.warnings.isEmpty());
    QCOMPARE(canvas->curves()[0].style.source->q, std::optional<double>(4.25));
}

void CompareTests::automaticGroupWindow() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto path = makeProject(directory, 1, 0);
    const auto first = writeFile(directory, "Energy(eV)\tIntensity\n519.25\t2\n535\t3\n552\t2\n", "first");
    const auto higher = writeFile(directory, "Energy(eV)\tIntensity\n520.5\t2\n551\t3\n555.75\t2\n", "higher");
    const auto wider = writeFile(directory, "Energy(eV)\tIntensity\n518.125\t2\n540\t3\n563.25\t2\n", "wider");
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    auto *automatic = window.findChild<QCheckBox *>("AutomaticWindow");
    automatic->setChecked(true);
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    dropUrls(window, {QUrl::fromLocalFile(first), QUrl::fromLocalFile(higher)});
    acceptImport(window, true);
    QTRY_COMPARE(canvas->curves().size(), 2);
    QCOMPARE(canvas->curves().front().effective.window.low, 520.5);
    QCOMPARE(canvas->curves().front().effective.window.high, 552.0);
    automatic->setChecked(false);
    dropUrls(window, {QUrl::fromLocalFile(wider)});
    acceptImport(window, true);
    QTRY_COMPARE(canvas->curves().size(), 3);
    QCOMPARE(canvas->curves().front().effective.window.low, 520.5);
    automatic->setChecked(true);
    QCOMPARE(canvas->curves().front().effective.window.low, 520.5);
    QCOMPARE(canvas->curves().front().effective.window.high, 552.0);
    auto *bar = window.findChild<QListWidget *>("SeriesBar");
    clickChip(bar, 2);
    acceptRemoval(window);
    QTest::keyClick(bar, Qt::Key_Delete);
    QCOMPARE(canvas->curves().size(), 2);
    QCOMPARE(canvas->curves().front().effective.window.high, 552.0);
    QTRY_VERIFY(!window.isWindowModified());
    CompareProject loaded;
    QString error;
    QVERIFY2(CompareProject::load(path, loaded, error), qPrintable(error));
    QCOMPARE(loaded.groups.front().window.low, 520.5);
    QCOMPARE(loaded.groups.front().window.high, 552.0);
}

void CompareTests::importArbitraryNames() {
    QTemporaryDir directory;
    useSettings(directory);
    QVERIFY(QDir(directory.path()).mkpath("batch/first/second/third"));
    const QByteArray tsv = QByteArray::fromHex("efbbbf") +
        "Intensity\t energy Transfer ( eV )\r\n2\t280\r\n3\t290\r\n2\t310\r\n";
    const auto selected = writeFile(directory, tsv, QStringLiteral("样品 1.CSV"));
    const auto dropped = writeFile(directory, tsv, QStringLiteral("sample.compare.json"));
    const auto noExtension = writeFile(directory, tsv, QStringLiteral("无后缀"));
    const auto canonical = writeFile(directory, QByteArray("Energy(eV)\tIntensity\n280\t2\n290\t3\n310\t2\n"), "batch/first/second/spectrum_data.txt");
    const auto nested = writeFile(directory, QByteArray("Energy(eV)\tIntensity\n280\t2\n290\t4\n310\t2\n"), "batch/first/second/third/spectrum_data.txt");
    QVERIFY(!writeFile(directory, tsv, "batch/other.bin").isEmpty());
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory, 1, 0)));
    window.show();
    const auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    pickPath(window, selected);
    window.findChild<QAction *>("AddFromFiles")->trigger();
    acceptImport(window, true);
    QTRY_COMPARE(canvas->curves().size(), 1);
    dropUrls(window, {QUrl::fromLocalFile(dropped), QUrl::fromLocalFile(noExtension),
                      QUrl::fromLocalFile(directory.filePath("batch"))});
    acceptImport(window, true, true);
    QTRY_COMPARE(canvas->curves().size(), 5);
    QStringList sources;
    for (const auto &curve : canvas->curves()) {
        QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
        sources.append(curve.style.sourcePath);
    }
    for (const auto &source : {selected, dropped, noExtension, canonical, nested})
        QVERIFY(sources.contains(QFileInfo(source).canonicalFilePath()));
}

void CompareTests::referenceCsv() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = writeFile(directory, QByteArray::fromHex("efbbbf") +
        "\"Signal, \"\"A\"\"\", \"Energy [eV]\",Intensity\r\n"
        "\"2.5\", \"518.2\", \"1e2\"\r\n3.5,518.4,200", "external.CSV");
    const QStringList header{"Signal, \"A\"", "Energy [eV]", "Intensity"};
    QCOMPARE(SpectrumFile::header(path), header);
    const auto data = SpectrumFile::read(path, true);
    QVERIFY2(data.error.isEmpty(), qPrintable(data.error));
    QCOMPARE(data.channels, (QStringList{"Signal, \"A\"", "Intensity"}));
    QCOMPARE(data.defaultChannel, QStringLiteral("Intensity"));
    QCOMPARE(data.energy, (QVector<double>{518.2, 518.4}));
    QCOMPARE(data.values[0], (QVector<double>{2.5, 3.5}));
    QCOMPARE(data.values[1], (QVector<double>{100, 200}));

    const auto single = writeFile(directory, "Photon energy (eV),Absorption\n530,0.3\n531,1\n", "standard.csv");
    const auto rows = inspectImports({single});
    QCOMPARE(rows.size(), 1);
    QVERIFY2(rows.front().error.isEmpty(), qPrintable(rows.front().error));
    QCOMPARE(rows.front().column, QStringLiteral("Absorption"));
    QCOMPARE(rows.front().spectrum.values.front(), (QVector<double>{.3, 1.}));
    const auto loss = writeFile(directory, "ENERGY LOSS ( eV ),Intensity\n5,1\n4,2\n", "loss");
    QVERIFY(SpectrumFile::hasHeader(loss));
    QVERIFY(!SpectrumFile::read(loss, true).error.isEmpty());
    QCOMPARE(SpectrumFile::read(loss).energy, (QVector<double>{4, 5}));
    const auto kev = SpectrumFile::read(writeFile(directory, "Energy (keV),Intensity\n1,2\n2,3\n", "kev.csv"), true);
    QCOMPARE(kev.energy, (QVector<double>{1000, 2000}));
    QVERIFY(!kev.warnings.isEmpty());
    const auto tsv = writeFile(directory, "Energy(eV)\tSignal, raw\n1\t5\n2\t7\n", "tab.csv");
    QCOMPARE(SpectrumFile::read(tsv, true).channels, QStringList{"Signal, raw"});

    const auto malformed = writeFile(directory, "\"Energy(eV)\",\"Signal\n1,2\n2,3\n", "bad-header.csv");
    QVERIFY(SpectrumFile::header(malformed).isEmpty());
    QVERIFY(!SpectrumFile::read(malformed, true).error.isEmpty());
    // A malformed row must fail even when the usual 1% invalid-value tolerance would allow it.
    QByteArray ok = "Energy(eV),Intensity\n";
    for (int i = 0; i < 100; ++i)
        ok += QByteArray::number(i) + ",2\n";
    for (const auto *bad : {"100,3,4\n", "100\n", "100,\"3\n", "100,3\"4\n", "100,\"3\"4\n"}) {
        const auto invalid = writeFile(directory, ok + bad, "bad.csv");
        const auto rejected = SpectrumFile::read(invalid, true);
        QVERIFY2(rejected.error.contains("102"), qPrintable(rejected.error));
        const auto imports = inspectImports({invalid});
        QVERIFY(!imports.isEmpty());
        QVERIFY(!imports.front().error.isEmpty());
    }
}

void CompareTests::externalChannels() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto path = makeProject(directory, 1, 0);
    QVERIFY(!writeFile(directory, R"({"sample_name":"unrelated","normalize_xrs":true,"edge_group":"C_K"})",
                       "spectrum_info.json").isEmpty());
    const auto file = writeFile(directory, "Energy [eV],MU,Intensity,Reference\n280,5,20,4\n292,8,23,6\n310,5,28,5\n", "XAS.csv");
    const auto entries = inspectImports({file});
    QCOMPARE(entries.size(), 3);
    QVERIFY(!entries[0].defaultChecked && entries[1].defaultChecked && !entries[2].defaultChecked);
    for (const auto &entry : entries) {
        QCOMPARE(entry.product, Product::External);
        QVERIFY(entry.error.isEmpty() && entry.source.sample.isEmpty() && entry.source.edge.isEmpty());
        QVERIFY(!entry.source.normalizeXrs && entry.source.module.isEmpty());
        QCOMPARE(entry.name, QStringLiteral("XAS.csv · ") + entry.column);
    }
    ProjectWindow window;
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(file)});
    QTRY_VERIFY(window.findChild<QPushButton *>("ImportSelectOnly"));
    auto *summary = window.findChild<QLabel *>("ImportSelectionSummary");
    QCOMPARE(summary->property("selectedCount").toInt(), 1);
    window.findChild<QPushButton *>("ImportSelectOnly")->click();
    QCOMPARE(summary->property("selectedCount").toInt(), 3);
    acceptImport(window, true);
    const auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    QCOMPARE(canvas->curves().size(), 3);
    QCOMPARE(canvas->curves()[0].raw[1], 8.);
    QCOMPARE(canvas->curves()[1].raw[1], 23.);
    QCOMPARE(canvas->curves()[2].raw[1], 6.);
    dropUrls(window, {QUrl::fromLocalFile(path)});
    QTRY_COMPARE(canvas->curves().size(), 0);
    QVERIFY(!window.isWindowModified());
    dropUrls(window, {QUrl::fromLocalFile(file)});
    auto *preview = window.findChild<RootCanvas *>("ImportPreview");
    QTRY_VERIFY(preview->isVisible());
    QVERIFY(window.findChild<QWidget *>("ImportDrawer")->close());
    QTRY_VERIFY(!preview->isVisible() && canvas->isVisible());
    QVERIFY(canvas->curves().isEmpty() && !window.isWindowModified());
}

void CompareTests::projectWorkflow() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    window.show();
    QTest::mouseClick(window.findChild<QPushButton *>("NewProject"), Qt::LeftButton);
    QVERIFY(!QApplication::activeModalWidget());
    const auto tsv = QByteArray("Energy(eV)\tIntensity\n240\t1\n270\t2\n280\t3\n300\t6\n350\t4\n");
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *label = window.findChild<QLabel *>("WindowLabel");
    auto *groupList = window.findChild<QListWidget *>("GroupList");
    for (int group = 0; group < 2; ++group) {
        if (group > 0)
            QTest::mouseClick(window.findChild<QToolButton *>("AddGroupButton"), Qt::LeftButton);
        QList<QUrl> paths;
        for (int i = 0; i < 3; ++i)
            paths.append(QUrl::fromLocalFile(writeFile(directory, tsv, QStringLiteral("%1_%2").arg(group).arg(i))));
        dropUrls(window, paths);
        acceptImport(window, true, true);
        QTRY_COMPARE(canvas->curves().size(), 3);
        QVERIFY(canvas->curves().front().normalized.area > 0);
        auto *band = canvas->findChild<QWidget *>("NormalizationBand");
        // Narrow the window by dragging its right endpoint into the measured span.
        const auto point = band->geometry().topRight() - QPoint(2, -5);
        const auto end = point - QPoint(20 + group * 10, 0);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, point);
        QMouseEvent move(QEvent::MouseMove, QPointF(end), QPointF(canvas->mapToGlobal(end)),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(canvas, &move);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, end);
        QVERIFY(canvas->curves().front().effective.window.high < 350);
    }
    groupList->setCurrentRow(0);
    QVERIFY(!QApplication::activeModalWidget());
    QTest::keyClick(label, Qt::Key_Z, Qt::ControlModifier);
    const auto destination = directory.filePath("Saved.compare.json");
    pickPath(window, destination);
    window.findChild<QAction *>("ProjectSaveAs")->trigger();
    QVERIFY(QFileInfo(destination).isFile());
    QVERIFY(window.openProject(destination));
    QTRY_VERIFY(canvas->curves().front().normalized.area > 0);
    QCOMPARE(groupList->count(), 2);
    QCOMPARE(canvas->curves().size(), 3);
    groupList->setCurrentRow(1);
    QCOMPARE(canvas->curves().size(), 3);
    QCOMPARE(canvas->curves().front().effective.window.high, 350.);
    QVERIFY(!QApplication::activeModalWidget());
}

void CompareTests::exports() {
    QTemporaryDir directory;
    const auto path = writeFile(directory, "Energy(eV)\tIntensity\n280\t2\n290\t4\n310\t2\n");
    EnergyGroup group;
    group.name = "Carbon";
    SpectrumSeries series;
    series.sourcePath = path;
    series.channel = "Intensity";
    series.displayName = "carbon";
    series.available = true;
    group.series.append(series);
    QHash<QString, SpectrumFile> sources{{path, SpectrumFile::read(path)}};
    RootCanvas canvas;
    canvas.setData(group, prepare(group, sources));
    QString error;

    for (const auto &[width, size] : {std::pair{86.36, QSize(1020, 714)}, std::pair{177.8, QSize(2100, 1470)}}) {
        const auto png = directory.filePath("figure.png");
        QVERIFY2(exportGroup(png, ExportFormat::Png, width, group, canvas, error), qPrintable(error));
        const QImage image(png);
        QCOMPARE(image.size(), size);
        QCOMPARE(image.dotsPerMeterX(), 11811);
        QCOMPARE(image.dotsPerMeterY(), 11811);
    }

    const auto svg = directory.filePath("figure.svg");
    QVERIFY2(exportGroup(svg, ExportFormat::Svg, 86.36, group, canvas, error), qPrintable(error));
    QSvgRenderer renderer(svg);
    QVERIFY(renderer.isValid());
    const auto pdf = directory.filePath("figure.pdf");
    QVERIFY2(exportGroup(pdf, ExportFormat::Pdf, 86.36, group, canvas, error), qPrintable(error));
    QPdfDocument document;
    QCOMPARE(document.load(pdf), QPdfDocument::Error::None);
    QCOMPARE(document.pageCount(), 1);
    QVERIFY(!document.render(0, QSize(480, 336)).isNull());

    const auto tsv = directory.filePath("spectra.tsv");
    QVERIFY2(exportGroup(tsv, ExportFormat::Tsv, 86.36, group, canvas, error), qPrintable(error));
    QFile file(tsv);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto bytes = file.readAll();
    file.close();
    QVERIFY(bytes.contains("# 1\tcarbon\tIntensity\tarea\t280\t310\t90\t1\t0"));
    QVERIFY(bytes.contains("energy\t1_carbon_raw\t1_carbon_normalized"));
    QVERIFY(bytes.contains("280\t2\t"));
    QVERIFY(!exportGroup(tsv, ExportFormat::Png, 10, group, canvas, error));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), bytes);
    const auto overview = directory.filePath("overview.svg");
    QVERIFY2(exportOverview(overview, ExportFormat::Svg, {group, group, group}, sources, error), qPrintable(error));
    QVERIFY(QSvgRenderer(overview).isValid());
}

void CompareTests::figureLabelsAndPalette() {
    QTemporaryDir directory;
    useSettings(directory);
    auto project = CompareProject::create("Figures");
    auto &group = project.groups.front();
    group.name = "B_K";
    group.normalization.mode = NormalizationMode::None;
    group.window = {160, 230};
    for (const QString &name : QStringList{"BN单晶 · B_K · 原始谱", "BN粉末", "未命名数据"}) {
        SpectrumSeries series;
        series.id = newId();
        series.displayName = name;
        series.channel = "Intensity";
        series.sourcePath = writeFile(directory, "Energy(eV)\tIntensity\n160\t2\n190\t9\n230\t5\n", series.id + ".txt");
        series.available = true;
        series.colorKey = RootStyle::seriesColor(group.series.size(), SeriesPalette::Classic).name();
        group.series.append(series);
    }
    QCOMPARE(figureTitle(group), QString("B K-edge"));
    QCOMPARE(figureLegend(group, 0), QString("BN single crystal"));
    QCOMPARE(figureLegend(group, 1), QString("BN powder"));
    QCOMPARE(figureLegend(group, 2), QString("Spectrum 3"));
    auto legacy = project.state();
    auto groups = legacy["groups"].toArray();
    auto record = groups.first().toObject();
    record.remove("palette");
    record.remove("figure");
    record["widthMm"] = 86.36;
    groups[0] = record;
    legacy["groups"] = groups;
    CompareProject loaded;
    QString error;
    QVERIFY2(CompareProject::fromState(legacy, loaded, error), qPrintable(error));
    QCOMPARE(loaded.groups.first().widthMm, 177.8);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(loaded.groups.first().series[i].colorKey, RootStyle::seriesColor(i).name());
    // Even one custom color keeps the old sequence intact.
    auto series = record["series"].toArray();
    auto custom = series[1].toObject();
    custom["color"] = "#326698";
    series[1] = custom;
    record["series"] = series;
    groups[0] = record;
    legacy["groups"] = groups;
    CompareProject preserved;
    QVERIFY2(CompareProject::fromState(legacy, preserved, error), qPrintable(error));
    QCOMPARE(preserved.groups.first().series[0].colorKey, QString("#000000"));
    QCOMPARE(preserved.groups.first().series[1].colorKey, QString("#326698"));

    ProjectWindow window;
    const auto path = directory.filePath("BN.compare.json");
    QVERIFY2(loaded.save(path, error), qPrintable(error));
    QVERIFY(window.openProject(path));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *palette = window.findChild<QComboBox *>("GroupPalette");
    QVERIFY(canvas && palette);
    QTRY_VERIFY(!canvas->curves().isEmpty() && !canvas->curves().first().plotted.isEmpty());
    const auto values = canvas->curves()[1].normalized.values;
    palette->setCurrentIndex(1);
    emit palette->activated(1);
    QCOMPARE(canvas->curves()[1].style.colorKey, RootStyle::seriesColor(1, SeriesPalette::TealViolet).name());
    QCOMPARE(canvas->curves()[1].normalized.values, values);
    clickChip(window.findChild<QListWidget *>("SeriesBar"), 2);
    auto *name = window.findChild<QLineEdit *>("SeriesLegend");
    QVERIFY(name && name->isVisible());
    QTest::keyClicks(name, "Reference BN");
    QTest::keyClick(name, Qt::Key_Return);
    QCOMPARE(canvas->curves()[2].figureLabel, QString("Reference BN"));
    QCOMPARE(canvas->curves()[2].style.displayName, QString("未命名数据"));
    QTRY_VERIFY(!window.isWindowModified());
    QVERIFY2(CompareProject::load(path, loaded, error), qPrintable(error));
    QCOMPARE(loaded.groups.first().palette, SeriesPalette::TealViolet);
    QCOMPARE(loaded.groups.first().series[2].legend, QString("Reference BN"));
    const auto svg = directory.filePath("labels.svg");
    QVERIFY2(exportGroup(svg, ExportFormat::Svg, 177.8, loaded.groups.first(), *canvas, error), qPrintable(error));
    QFile file(svg);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString xml = QString::fromUtf8(file.readAll());
    QVERIFY(validFigureText(xml));
    for (const auto *word : {"BN single crystal", "BN powder", "Reference BN", "Energy transfer (eV)"})
        QVERIFY2(xml.contains(word), word);
}

// SVG <title> is document metadata. Only painted <text> elements count here.
static QString visibleSvgText(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QXmlStreamReader xml(&file);
    QStringList labels;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == QStringLiteral("text"))
            labels.append(xml.readElementText(QXmlStreamReader::IncludeChildElements).simplified());
    }
    return xml.hasError() ? QString{} : labels.join('\n');
}

void CompareTests::figureTitles() {
    QTemporaryDir directory;
    useSettings(directory);
    auto project = CompareProject::create("BN");
    auto &group = project.groups.first();
    group.name = "B_K";
    group.window = {160, 230};
    SpectrumSeries series;
    series.id = newId();
    series.sourcePath = writeFile(directory, "Energy(eV)\tIntensity\n160\t2\n190\t9\n230\t5\n");
    series.available = true;
    series.channel = "Intensity";
    series.displayName = "BN粉末";
    series.legend = "Powder reference";
    group.series.append(series);
    const QHash<QString, SpectrumFile> sources{{series.sourcePath, SpectrumFile::read(series.sourcePath)}};
    const auto svg = directory.filePath("title.svg");
    const auto path = directory.filePath("titles.compare.json");
    QString error;
    RootCanvas plot;
    plot.setData(group, prepare(group, sources));
    QVERIFY(!group.figure.caption && group.figure.title.isEmpty());
    QVERIFY2(exportGroup(svg, ExportFormat::Svg, group.widthMm, group, plot, error), qPrintable(error));
    const auto automatic = visibleSvgText(svg);
    QCOMPARE(automatic.count("B K-edge"), 1);
    QCOMPARE(automatic.count("Powder reference"), 1);
    QVERIFY(!automatic.contains("Area normalized"));
    RootCanvas fit;
    fit.setEdgePreview(plot.curves().first(), figureTitle(group));
    QCOMPARE(fit.accessibleName(), QStringLiteral("B K-edge · Powder reference"));
    {
        auto narrow = group;
        narrow.figure.title = "Boron K-edge of boron nitride single crystal and powder";
        narrow.figure.legend = LegendPosition::Hidden;
        narrow.figure.fontPt = 8;
        RootCanvas single;
        single.setData(narrow, prepare(narrow, sources));
        QVERIFY2(exportGroup(svg, ExportFormat::Svg, 86.36, narrow, single, error), qPrintable(error));
        const auto wrapped = visibleSvgText(svg);
        QVERIFY(wrapped.simplified().contains(narrow.figure.title));
        QVERIFY(!wrapped.contains("Powder reference"));
        narrow.figure.title = QString(300, 'W');
        single.setData(narrow, prepare(narrow, sources));
        QVERIFY(!exportGroup(svg, ExportFormat::Svg, 86.36, narrow, single, error));
        QCOMPARE(visibleSvgText(svg), wrapped);
    }

    group.figure.title = "Boron & nitrogen";
    group.figure.caption = true;
    plot.setData(group, prepare(group, sources));
    QVERIFY2(exportGroup(svg, ExportFormat::Svg, group.widthMm, group, plot, error), qPrintable(error));
    const auto annotated = visibleSvgText(svg);
    QCOMPARE(annotated.count(group.figure.title), 1);
    QVERIFY(annotated.contains("Area normalized"));
    QVERIFY(!annotated.contains("B K-edge"));
    QCOMPARE(annotated.count("Powder reference"), 1);
    auto other = group;
    other.figure.title.clear();
    other.name = "N_K";
    QVERIFY2(exportOverview(svg, ExportFormat::Svg, {group, other}, sources, error), qPrintable(error));
    const auto overview = visibleSvgText(svg);
    QCOMPARE(overview.count(group.figure.title), 1);
    QCOMPARE(overview.count("N K-edge"), 1);

    // Check the screen renderer independently of the export renderer.
    {
        QSvgGenerator display;
        display.setFileName(svg);
        display.setSize(QSize(760, 480));
        display.setViewBox(QRect(0, 0, 760, 480));
        QPainter painter(&display);
        plot.resize(760, 480);
        plot.render(&painter);
        QVERIFY(painter.end());
    }
    QCOMPARE(visibleSvgText(svg).count(group.figure.title), 1);
    QVERIFY2(project.save(path, error), qPrintable(error));
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    auto *name = window.findChild<QLineEdit *>("GroupName");
    auto *title = window.findChild<QLineEdit *>("GroupTitle");
    QVERIFY(name && title);
    QTRY_VERIFY(!window.isBusy() && title->isVisible());
    QCOMPARE(name->text(), group.name);
    QCOMPARE(title->text(), group.figure.title);
    const auto enter = [](QLineEdit *field, const QString &text) {
        field->setFocus();
        field->selectAll();
        if (text.isEmpty())
            QTest::keyClick(field, Qt::Key_Backspace);
        else
            field->insert(text);
        QTest::keyClick(field, Qt::Key_Return);
    };
    enter(name, "N_K");
    QCOMPARE(title->text(), group.figure.title);
    enter(title, "Nitrogen K edge");
    QCOMPARE(name->text(), QStringLiteral("N_K"));
    enter(title, "中文标题");
    QCOMPARE(title->text(), QStringLiteral("Nitrogen K edge"));
    const auto record = window.comparisonState()["groups"].toArray().first().toObject();
    QCOMPARE(record["figure"].toObject()["title_en"].toString(), QStringLiteral("Nitrogen K edge"));
    QTRY_VERIFY(!window.isWindowModified());
    CompareProject restored;
    QVERIFY2(CompareProject::load(path, restored, error), qPrintable(error));
    QCOMPARE(figureTitle(restored.groups.first()), QStringLiteral("Nitrogen K edge"));
    QCOMPARE(figureLegend(restored.groups.first(), 0), series.legend);
    QCOMPARE(restored.groups.first().series.first().displayName, series.displayName);
    enter(title, {});
    QVERIFY(title->text().isEmpty());
    QCOMPARE(title->placeholderText(), QStringLiteral("N K-edge"));
    QTRY_VERIFY(!window.isWindowModified());
    QVERIFY2(CompareProject::load(path, restored, error), qPrintable(error));
    QVERIFY(restored.groups.first().figure.title.isEmpty());
    QCOMPARE(figureTitle(restored.groups.first()), QStringLiteral("N K-edge"));
}

void CompareTests::exportSettings() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto path = makeProject(directory, 2, 2);
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    QTRY_VERIFY(!canvas->curves().isEmpty() && !canvas->curves().first().plotted.isEmpty());
    auto *action = window.findChild<QAction *>("ExportImageAction");
    auto *groupTitle = window.findChild<QLineEdit *>("GroupTitle");
    QVERIFY(action && groupTitle);
    groupTitle->insert("Initial title");
    QTest::keyClick(groupTitle, Qt::Key_Return);
    bool configured = false, fileChosen = false;
    const auto chooseOutput = [&](const QString &filename) {
        QTimer::singleShot(0, &window, [&, filename] {
            auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            QVERIFY(chooser);
            auto closeFile = qScopeGuard([chooser] { if (chooser->isVisible()) chooser->reject(); });
            chooser->setDirectory(directory.path());
            if (filename.endsWith(".svg"))
                chooser->selectNameFilter("SVG (*.svg)");
            auto *edit = chooser->findChild<QLineEdit *>("fileNameEdit");
            QVERIFY(edit);
            edit->setFocus();
            edit->selectAll();
            QTest::keyClicks(edit, filename);
            fileChosen = true;
            static_cast<QDialog *>(chooser)->accept();
        });
    };
    QTimer::singleShot(0, &window, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        auto close = qScopeGuard([dialog] { if (dialog->isVisible()) dialog->reject(); });
        QCOMPARE(dialog->objectName(), QString("ExportFigureDialog"));
        auto *width = dialog->findChild<QDoubleSpinBox *>("ExportWidth");
        auto *height = dialog->findChild<QDoubleSpinBox *>("ExportHeight");
        auto *dpi = dialog->findChild<QSpinBox *>("ExportDpi");
        auto *ok = dialog->findChild<QPushButton *>("ExportSaveAs");
        auto *title = dialog->findChild<QLineEdit *>("ExportTitle");
        QVERIFY(width && height && dpi && ok && ok->isEnabled() && title);
        QCOMPARE(title->text(), QStringLiteral("Initial title"));
        title->selectAll();
        title->insert("中文标题");
        QVERIFY(!ok->isEnabled());
        title->setText(QString(300, 'W'));
        QVERIFY(!ok->isEnabled());
        title->clear();
        QVERIFY(ok->isEnabled() && !title->placeholderText().isEmpty());
        title->selectAll();
        title->insert("Carbon K-edge");
        QVERIFY(ok->isEnabled());
        width->setValue(30);
        QVERIFY(!ok->isEnabled());
        width->setValue(200);
        height->setValue(125);
        dpi->setValue(360);
        dialog->findChild<QDoubleSpinBox *>("ExportFont")->setValue(11.5);
        dialog->findChild<QDoubleSpinBox *>("ExportLineScale")->setValue(.85);
        dialog->findChild<QComboBox *>("ExportLegend")->setCurrentIndex(int(LegendPosition::Right));
        dialog->findChild<QCheckBox *>("ExportCaption")->setChecked(true);
        QVERIFY(ok->isEnabled());
        QVERIFY(dialog->findChild<QLabel *>("ExportPixels")->text().contains("2835 × 1772"));
        chooseOutput("custom.png");
        configured = true;
        ok->click();
    });
    action->trigger();
    QVERIFY(configured && fileChosen);
    const auto output = directory.filePath("custom.png");
    QTRY_VERIFY(QFileInfo::exists(output) && !window.isBusy());
    const QImage png(output);
    QCOMPARE(png.size(), QSize(2835, 1772));
    QCOMPARE(png.dotsPerMeterX(), qRound(360 / .0254));
    QTRY_VERIFY(!window.isWindowModified());
    CompareProject restored;
    QString error;
    QVERIFY2(CompareProject::load(path, restored, error), qPrintable(error));
    const auto &style = restored.groups[0].figure;
    QCOMPARE(restored.groups[0].widthMm, 200.);
    QCOMPARE(style.heightMm, 125.);
    QCOMPARE(style.dpi, 360);
    QCOMPARE(style.fontPt, 11.5);
    QCOMPARE(style.lineScale, .85);
    QCOMPARE(style.legend, LegendPosition::Right);
    QVERIFY(style.caption);
    QCOMPARE(style.title, QStringLiteral("Carbon K-edge"));
    QCOMPARE(groupTitle->text(), style.title);
    QVERIFY(restored.groups[1].figure == FigureOptions{});
    const auto savedState = window.comparisonState();
    QTimer::singleShot(0, &window, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        auto close = qScopeGuard([dialog] { if (dialog->isVisible()) dialog->reject(); });
        auto *title = dialog->findChild<QLineEdit *>("ExportTitle");
        QVERIFY(title);
        QCOMPARE(title->text(), style.title);
        QCOMPARE(dialog->findChild<QDoubleSpinBox *>("ExportWidth")->value(), 200.);
        QCOMPARE(dialog->findChild<QDoubleSpinBox *>("ExportHeight")->value(), style.heightMm);
        QCOMPARE(dialog->findChild<QSpinBox *>("ExportDpi")->value(), style.dpi);
        QCOMPARE(dialog->findChild<QDoubleSpinBox *>("ExportFont")->value(), style.fontPt);
        QCOMPARE(dialog->findChild<QDoubleSpinBox *>("ExportLineScale")->value(), style.lineScale);
        QCOMPARE(dialog->findChild<QComboBox *>("ExportLegend")->currentIndex(), int(style.legend));
        QCOMPARE(dialog->findChild<QCheckBox *>("ExportCaption")->isChecked(), style.caption);
        title->clear();
        dialog->findChild<QDoubleSpinBox *>("ExportWidth")->setValue(110);
    });
    action->trigger();
    QVERIFY(!window.isWindowModified());
    QCOMPARE(window.comparisonState(), savedState);
    QCOMPARE(window.findChild<QDoubleSpinBox *>("CustomFigureWidth")->value(), 200.);

    // Even when every dimension stays the same, a title-only change must be
    // committed after export and appear on the actual SVG, not just in its metadata.
    fileChosen = false;
    QTimer::singleShot(0, &window, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        auto close = qScopeGuard([dialog] { if (dialog->isVisible()) dialog->reject(); });
        auto *title = dialog->findChild<QLineEdit *>("ExportTitle");
        QVERIFY(title);
        title->selectAll();
        title->insert("Graphite and diamond");
        auto *ok = dialog->findChild<QPushButton *>("ExportSaveAs");
        QVERIFY(ok && ok->isEnabled());
        chooseOutput("retitled.svg");
        ok->click();
    });
    action->trigger();
    QVERIFY(fileChosen);
    const auto svg = directory.filePath("retitled.svg");
    QTRY_VERIFY(QFileInfo::exists(svg) && !window.isBusy());
    const auto rendered = visibleSvgText(svg);
    QCOMPARE(rendered.count("Graphite and diamond"), 1);
    QVERIFY(rendered.contains("Area normalized"));
    QVERIFY(!rendered.contains("Carbon K-edge"));
    QCOMPARE(groupTitle->text(), QStringLiteral("Graphite and diamond"));
    QTRY_VERIFY(!window.isWindowModified());
    CompareProject finalProject;
    QVERIFY2(CompareProject::load(path, finalProject, error), qPrintable(error));
    auto expected = style;
    expected.title = "Graphite and diamond";
    QVERIFY(finalProject.groups[0].figure == expected);
    QVERIFY(finalProject.groups[1].figure == FigureOptions{});
}

void CompareTests::edgeJumpExport() {
    QTemporaryDir directory;
    const auto path = writeFile(directory, "Energy(eV)\tIntensity\n280\t2\n290\t8\n310\t5\n");
    EnergyGroup group;
    group.normalization.mode = NormalizationMode::MeanJump;
    SpectrumSeries series;
    series.id = newId();
    series.sourcePath = path;
    series.channel = "Intensity";
    series.displayName = "carbon";
    series.available = true;
    group.series.append(series);
    QHash<QString, SpectrumFile> sources{{path, SpectrumFile::read(path)}};
    RootCanvas canvas;
    canvas.setData(group, prepare(group, sources));
    const auto tsv = directory.filePath("jump.tsv");
    QString error;
    QVERIFY2(exportGroup(tsv, ExportFormat::Tsv, 86.36, group, canvas, error), qPrintable(error));
    QFile file(tsv);
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const auto bytes = file.readAll();
    QVERIFY(bytes.contains("# normalization\tedge-jump\n"));
    QVERIFY(bytes.contains("# edge-jump\t1\tpre_eV\t280\t285\tpost_eV\t305\t310\tpre_mean\t2\tpost_mean\t5\tjump\t3\n"));
    QVERIFY(bytes.contains("energy\t1_carbon_raw\t1_carbon_normalized\n280\t2\t0\n290\t8\t2\n310\t5\t1\n"));
    file.close();

    group.normalization.mode = NormalizationMode::EdgeJump;
    group.normalization.e0 = 290;
    group.normalization.postOrder = 1;
    auto &source = sources[path];
    source.energy = {280, 282, 284, 288, 290, 306, 308, 310};
    source.values.first() = {4, 5, 6, 7, 17, 25, 26.5, 28};
    canvas.setData(group, prepare(group, sources));
    QVERIFY2(exportGroup(tsv, ExportFormat::Tsv, 86.36, group, canvas, error), qPrintable(error));
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const auto fitted = file.readAll();
    file.close();
    QVERIFY(fitted.contains("# normalization\tedge-fit\n"));
    QVERIFY(fitted.contains("# edge-fit\t1\tpre_eV\t280\t285\tpost_eV\t305\t310\t"));
    QVERIFY(fitted.contains("\te0_mode\tfixed\tpost_order_mode\t1\tnpre\t1\tnvict\t0\te0_eV\t290\tnnorm\t1\t"));
    QVERIFY(fitted.contains("\tpre_points\t3\tpost_points\t3\tpre_at_e0\t9\tpost_at_e0\t13\t"));
    QVERIFY(fitted.contains("\tpre_slope\t0.5\tresidual_slope\t0.25\tresidual_quadratic\t0\t"));
    QVERIFY(fitted.contains("\tfitted_step\t4\tjump\t4\n"));
    QVERIFY(!fitted.contains("post_mean"));
    QVERIFY(fitted.contains("288\t7\t-0.25\n290\t17\t2\n"));
    QVERIFY(fitted.contains("310\t28\t2.25\n"));

    source.values.first() = {4, 5, 6, 7, 17, 20, 22, 24};
    canvas.setData(group, prepare(group, sources));
    QVERIFY(!canvas.curves().first().error.isEmpty());
    QVERIFY2(exportGroup(tsv, ExportFormat::Tsv, 86.36, group, canvas, error), qPrintable(error));
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const auto rejected = file.readAll();
    QVERIFY(rejected.contains("\tfitted_step\t-5\tjump\t\n"));
    QVERIFY(rejected.contains("290\t17\t\n"));
}

void CompareTests::realCarbon() {
    const auto input = qEnvironmentVariable("XRI_COMPARE_REAL_ROOT");
    if (input.isEmpty() || !QFileInfo(input).isDir())
        QSKIP("Local spectroscopy results are unavailable.");
    const QDir results(input);
    const auto diamond = results.entryList({"Diamond_C_K_raw_*"}, QDir::Dirs, QDir::Name | QDir::Reversed);
    const auto graphite = results.entryList({"graphite_C_K_raw_*"}, QDir::Dirs, QDir::Name | QDir::Reversed);
    if (diamond.isEmpty() || graphite.isEmpty())
        QSKIP("Diamond and graphite carbon K-edge samples are unavailable.");

    QTemporaryDir directory;
    const auto acceptance = qEnvironmentVariable("XRI_COMPARE_ACCEPTANCE_DIRECTORY");
    const auto qa = acceptance.isEmpty() ? directory.path() : acceptance;
    QVERIFY(QDir().mkpath(qa));
    auto project = CompareProject::create("Carbon K");
    auto &group = project.groups.first();
    group.name = "C_K";
    group.autoWindow = true;
    QString error;
    const auto projectPath = QDir(qa).filePath("Carbon-K.compare.json");
    QVERIFY2(project.save(projectPath, error), qPrintable(error));

    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    ProjectWindow window;
    QVERIFY(window.openProject(projectPath));
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(results.absoluteFilePath(diamond.first() + "/spectrum_data.txt")),
                      QUrl::fromLocalFile(results.absoluteFilePath(graphite.first() + "/spectrum_data.txt"))});
    acceptImport(window);
    const auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    QVERIFY(canvas);
    QTRY_COMPARE(canvas->curves().size(), 2);
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWindowModified(), 2000);
    for (const auto &curve : canvas->curves()) {
        QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
        QCOMPARE(curve.normalized.coverage, 1.0);
        QCOMPARE(curve.plotted.size(), curve.energy.size());
        QVERIFY(curve.normalized.area > 0);
        const auto unitArea = normalize(curve.energy, curve.normalized.values, curve.effective.window, {}).area;
        QVERIFY(std::abs(unitArea - 1) < 1e-12);
    }

    if (!acceptance.isEmpty()) {
        group.window = canvas->curves().first().effective.window;
        for (const auto &[format, file] : {std::pair{ExportFormat::Png, "Carbon-K.png"},
                 {ExportFormat::Svg, "Carbon-K.svg"}, {ExportFormat::Pdf, "Carbon-K.pdf"},
                 {ExportFormat::Tsv, "Carbon-K.tsv"}})
            QVERIFY2(exportGroup(QDir(qa).filePath(file), format, 177.8, group, *canvas, error), qPrintable(error));
    }

    window.findChild<QRadioButton *>("NormalizeEdgeJump")->click();
    for (const auto &curve : canvas->curves()) {
        QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
        QCOMPARE(curve.effective.settings.mode, NormalizationMode::EdgeJump);
        QVERIFY(curve.normalized.fit);
        const auto &fit = *curve.normalized.fit;
        const auto &effective = curve.effective;
        const auto pre = effective.settings.preRange(effective.window);
        const auto post = effective.settings.postRange(effective.window);
        QVERIFY(pre.high < fit.e0 && fit.e0 < post.low);
        const double step = fit.post(fit.e0) - fit.pre(fit.e0);
        QVERIFY(step > 0);
        QCOMPARE(curve.normalized.divisor, step);
        QCOMPARE(curve.normalized.values.size(), curve.energy.size());
        double preSum = 0., postResidual = 0.;
        qsizetype before = 0, after = 0;
        for (qsizetype i = 0; i < curve.energy.size(); ++i) {
            const double x = curve.energy[i];
            const double y = curve.normalized.values[i];
            QVERIFY(std::abs(y - (curve.raw[i] - fit.pre(x)) / step) < 1e-10);
            if (x >= pre.low - 1e-10 && x <= pre.high + 1e-10) {
                preSum += y;
                ++before;
            }
            if (x >= post.low - 1e-10 && x <= post.high + 1e-10) {
                // A sloping post-edge has unit height at E0, not unit window mean.
                postResidual += y - (fit.post(x) - fit.pre(x)) / step;
                ++after;
            }
        }
        QCOMPARE(before, fit.preCount);
        QCOMPARE(after, fit.postCount);
        QVERIFY(std::abs(preSum / before) < 1e-12);
        QVERIFY(std::abs(postResidual / after) < 1e-12);
    }
    if (!acceptance.isEmpty()) {
        group.normalization.mode = NormalizationMode::EdgeJump;
        QCoreApplication::processEvents();
        QVERIFY(window.grab().save(QDir(qa).filePath("Carbon-K-jump.png")));
        QVERIFY2(exportGroup(QDir(qa).filePath("Carbon-K-jump.tsv"), ExportFormat::Tsv, 177.8, group, *canvas, error),
                 qPrintable(error));
    }
}

void CompareTests::realImportResults() {
    const auto input = qEnvironmentVariable("XRI_COMPARE_REAL_ROOT");
    if (input.isEmpty() || !QFileInfo(input).isDir())
        QSKIP("Local spectroscopy results are unavailable.");
    const QDir directory(input);
    const auto names = directory.entryList({"black_Ni_L23_near_edge_*.txt"}, QDir::Files, QDir::Name);
    if (names.size() < 2)
        QSKIP("The two real near-edge duplicates are unavailable.");
    const auto rows = inspectImports({input});
    QVector<ImportRow> black;
    int stacks = 0, attachments = 0, unknown = 0;
    for (const auto &row : rows) {
        if (row.product == Product::Stack && row.error.isEmpty())
            ++stacks;
        if (row.product == Product::Attachment)
            ++attachments;
        if (row.product == Product::Unknown)
            ++unknown;
        const auto name = QFileInfo(row.source.path).fileName();
        if (name == names[0] || name == names[1])
            black.append(row);
    }
    QVERIFY(stacks >= 3);
    QVERIFY(attachments > 0);
    QVERIFY(unknown > 0);
    QCOMPARE(black.size(), 4);
    for (const auto &row : black) {
        QVERIFY2(row.error.isEmpty(), qPrintable(row.error));
        QCOMPARE(row.product, Product::NearEdge);
        QCOMPARE(row.source.level, MetadataLevel::Inferred);
        QCOMPARE(row.edgeHint, QStringLiteral("Si_L23"));
        QVERIFY(row.source.edge.isEmpty());
        QCOMPARE(row.spectrum.energy.size(), 339);
    }
    QCOMPARE(fingerprint(black[0].spectrum, black[0].column), fingerprint(black[2].spectrum, black[2].column));
    QCOMPARE(fingerprint(black[1].spectrum, black[1].column), fingerprint(black[3].spectrum, black[3].column));

    QTemporaryDir settings;
    useSettings(settings);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(settings, 1, 0)));
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(input)});
    QTRY_VERIFY(window.findChild<QTableWidget *>("ImportTable") && window.findChild<QTableWidget *>("ImportTable")->isVisible());
    auto *table = window.findChild<QTableWidget *>("ImportTable");
    QCOMPARE(table->rowCount(), rows.size());
    int checkedBlack = 0;
    for (int row = 0; row < table->rowCount(); ++row)
        if (table->item(row, 0)->toolTip().contains("black_Ni_L23_near_edge_") &&
            table->item(row, 0)->checkState() == Qt::Checked)
            ++checkedBlack;
    QCOMPARE(checkedBlack, 2);
    const auto acceptance = qEnvironmentVariable("XRI_COMPARE_ACCEPTANCE_DIRECTORY");
    if (!acceptance.isEmpty()) {
        QVERIFY(QDir().mkpath(acceptance));
        QVERIFY(window.grab().save(QDir(acceptance).filePath("import-review.png")));
    }
}

void CompareTests::realLibrary() {
    const auto input = qEnvironmentVariable("XRI_COMPARE_REAL_ROOT");
    const QDir results(input);
    const auto matches = results.entryList({"42_scan_20261022041852_2_spectrum_20261121*"}, QDir::Dirs);
    if (input.isEmpty() || matches.isEmpty())
        QSKIP("The 42 + 44 spectroscopy output is unavailable.");
    QTemporaryDir settings;
    useSettings(settings);
    const auto capture = qEnvironmentVariable("XRI_COMPARE_ACCEPTANCE_DIRECTORY");
    const QDir output(capture.isEmpty() ? settings.path() : capture);
    QVERIFY(QDir().mkpath(output.absolutePath()));
    const auto projectPath = output.filePath("42-44.compare.json");
    auto project = CompareProject::create("42 + 44");
    project.groups[0].name = QStringLiteral("总谱与模组");
    QString error;
    QVERIFY2(project.save(projectPath, error), qPrintable(error));
    ProjectWindow window;
    QVERIFY(window.openProject(projectPath));
    window.resize(1280, 800);
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(results.filePath(matches.first()))});
    QTRY_VERIFY_WITH_TIMEOUT(window.findChild<QWidget *>("ImportDrawer"), 15000);
    auto *summary = window.findChild<QLabel *>("ImportSelectionSummary");
    auto *kind = window.findChild<QComboBox *>("ImportTypeFilter");
    auto *module = window.findChild<QComboBox *>("ImportModuleFilter");
    auto *target = window.findChild<QComboBox *>("ImportBatchTarget");
    auto *only = window.findChild<QPushButton *>("ImportSelectOnly");
    auto *more = window.findChild<QPushButton *>("ImportSelectMore");
    auto *assign = window.findChild<QPushButton *>("ImportAssignTarget");
    QVERIFY(summary && kind && module && target && only && more && assign);
    const auto count = [summary](const char *key) { return summary->property(key).toInt(); };
    const auto screenshot = [&](const QString &name) {
        QCoreApplication::processEvents();
        return capture.isEmpty() || window.grab().save(output.filePath(name));
    };
    QCOMPARE(count("visibleCount"), 73);
    QCOMPARE(count("selectedCount"), 1);
    auto *preview = window.findChild<RootCanvas *>("ImportPreview");
    QVERIFY(preview && preview->isVisible());
    QCOMPARE(preview->curves().size(), 1);
    QCOMPARE(preview->curves().front().style.channel, QStringLiteral("Intensity"));
    QCOMPARE(preview->curves().front().raw, preview->curves().front().plotted);
    QVERIFY(window.findChild<RootCanvas *>("PlotCanvas")->curves().isEmpty());
    kind->setCurrentIndex(kind->findData("module"));
    QCOMPARE(count("visibleCount"), 5);
    QCOMPARE(count("hiddenSelectedCount"), 1);
    more->click();
    QCOMPARE(count("selectedCount"), 6);
    target->setCurrentIndex(target->findData("@current"));
    assign->click();
    kind->setCurrentIndex(kind->findData("crystal"));
    QCOMPARE(count("visibleCount"), 67);
    module->setCurrentIndex(module->findData("VU"));
    QCOMPARE(count("visibleCount"), 11);
    window.findChild<QLineEdit *>("ImportQMin")->setText("2");
    window.findChild<QLineEdit *>("ImportQMax")->setText("4");
    QCOMPARE(count("visibleCount"), 7);
    only->click();
    QCOMPARE(count("selectedCount"), 7);
    QCOMPARE(count("hiddenSelectedCount"), 0);
    QVERIFY(screenshot("42-44-filter.png"));
    auto *search = window.findChild<QLineEdit *>("ImportSearch");
    search->setText("VU-C");
    QCOMPARE(count("visibleCount"), 2);
    search->clear();
    window.findChild<QLineEdit *>("ImportQMin")->setText("3.0");
    window.findChild<QLineEdit *>("ImportQMax")->setText("3.2");
    QCOMPARE(count("visibleCount"), 2);
    only->click();
    QCOMPARE(count("selectedCount"), 2);
    QCOMPARE(preview->curves().front().style.channel, QStringLiteral("VU-C2"));
    auto *table = window.findChild<QTableWidget *>("ImportTable");
    for (int row = 0; row < table->rowCount(); ++row)
        if (!table->isRowHidden(row) && table->item(row, 0)->text().endsWith("VU-C3"))
            table->setCurrentCell(row, 0);
    QCOMPARE(preview->curves().front().style.channel, QStringLiteral("VU-C3"));
    QVERIFY(!window.isWindowModified());
    QVERIFY(screenshot("42-44-VU.png"));
    window.findChild<QPushButton *>("ImportResetFilter")->click();
    kind->setCurrentIndex(kind->findData("crystal"));
    only->click();
    target->setCurrentIndex(target->findData("@module"));
    assign->click();
    kind->setCurrentIndex(kind->findData("stack"));
    more->click();
    kind->setCurrentIndex(kind->findData("module"));
    more->click();
    QCOMPARE(count("selectedCount"), 73);
    auto *standard = window.findChild<QPushButton *>("ImportStandardGroups");
    QVERIFY(standard && standard->isVisible());
    target->setCurrentIndex(target->findData("@current"));
    assign->click();
    only->click();
    QCOMPARE(count("selectedCount"), 5);
    standard->click();
    QCOMPARE(count("selectedCount"), 73);
    QCOMPARE(count("visibleCount"), 73);
    QVERIFY(screenshot("42-44-standard.png"));
    auto *apply = window.findChild<QPushButton *>("ApplyImport");
    QVERIFY(apply->isEnabled());
    apply->click();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *groups = window.findChild<QListWidget *>("GroupList");
    QTRY_COMPARE(groups->count(), 6);
    QVERIFY(!preview->isVisible() && preview->curves().isEmpty());
    QCOMPARE(canvas->curves().size(), 6);
    QCOMPARE(canvas->curves().first().energy.size(), 185);
    QCOMPARE(canvas->curves().first().style.source->scans, (QStringList{"42_2","44_1","44_2","44_3"}));
    QCOMPARE(canvas->curves().first().effective.window.low, 518.2);
    QCOMPARE(canvas->curves().first().effective.window.high, 555.);
    QVERIFY(screenshot("42-44-modules.png"));
    for (int i = 1; i < groups->count(); ++i) {
        groups->setCurrentRow(i, QItemSelectionModel::ClearAndSelect);
        auto *sort = window.findChild<QToolButton *>("SortByQ");
        QVERIFY(sort && sort->isVisible());
        sort->click();
        double last = 0;
        QSet<QString> colors;
        for (const auto &curve : canvas->curves()) {
            colors.insert(curve.style.colorKey);
            const auto &source = curve.style.source;
            QVERIFY(source && source->q && source->dq && !source->crystal.isEmpty());
            QVERIFY(*source->q >= last);
            last = *source->q;
            QVERIFY(source->edge.isEmpty());
            QVERIFY(curve.error.isEmpty());
        }
        QCOMPARE(colors.size(), canvas->curves().size());
    }
    groups->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
    QTRY_VERIFY(!window.isWindowModified());
    CompareProject saved;
    QVERIFY2(CompareProject::load(projectPath, saved, error), qPrintable(error));
    QCOMPARE(saved.sourceCache.size(), 2);
    int total = 0;
    for (const auto &entry : saved.groups)
        total += int(entry.series.size());
    QCOMPARE(total, 73);
    // Keep the acceptance project in its default view while exercising the browser in a copy.
    const auto copy = settings.filePath("browser.compare.json");
    QVERIFY(saved.save(copy, error));
    QVERIFY(window.openProject(copy));
    groups->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
    auto *browser = window.findChild<QListWidget *>("SeriesList");
    auto *filter = window.findChild<QLineEdit *>("SeriesFilter");
    QVERIFY(browser && browser->isVisible() && filter);
    QCOMPARE(browser->count(), 14);
    filter->setText("VB-A");
    QTest::keyClick(filter, Qt::Key_Return);
    QCOMPARE(browser->selectedItems().size(), 3);
    window.findChild<QToolButton *>("ShowOnlySelected")->click();
    const auto visible = [&] {
        return std::count_if(canvas->curves().cbegin(), canvas->curves().cend(),
                             [](const PreparedSeries &c) { return c.style.visible; });
    };
    QCOMPARE(visible(), 3);
    filter->clear();
    window.findChild<QToolButton *>("ShowAllSeries")->click();
    QCOMPARE(visible(), 14);
    browser->item(0)->setCheckState(Qt::Unchecked);
    QCOMPARE(visible(), 13);
    browser->item(0)->setCheckState(Qt::Checked);
    browser->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
    window.findChild<QComboBox *>("ViewModeSelector")->setCurrentIndex(int(ComparisonMode::Difference));
    const auto reference = canvas->curves()[1].style.id;
    QCOMPARE(window.findChild<QComboBox *>("RatioReference")->currentData().toString(), reference);
    QCOMPARE(canvas->curves()[1].compared, QVector<double>(185, 0.));
    QVERIFY(screenshot("42-44-difference.png"));
    QTRY_VERIFY(!window.isWindowModified());
    QVERIFY2(CompareProject::load(copy, saved, error), qPrintable(error));
    QCOMPARE(saved.groups[1].comparison.mode, ComparisonMode::Difference);
    QCOMPARE(saved.groups[1].comparison.reference, reference);
    QVERIFY2(exportGroup(output.filePath("42-44-difference.tsv"), ExportFormat::Tsv, 177.8,
                         saved.groups[1], *canvas, error), qPrintable(error));
}

void CompareTests::languageSwitch() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto path = makeProject(directory, 1, 0);
    QStringList args;
    QString chineseLabel;
    {
        QTranslator translator;
        UiLanguage::configure(*qApp, "zh_CN", translator);
        const auto remove = qScopeGuard([&] { qApp->removeTranslator(&translator); });
        QVERIFY(!translator.isEmpty());
        ProjectWindow window(nullptr, [&](const QStringList &arguments) { args = arguments; return true; });
        QVERIFY(window.openProject(path));
        window.show();
        auto *add = window.findChild<QToolButton *>("AddSpectra");
        auto *english = window.findChild<QAction *>("Language_en");
        auto *chinese = window.findChild<QAction *>("Language_zh_CN");
        QVERIFY(add && english && chinese && chinese->isChecked());
        chineseLabel = add->text();
        QVERIFY(!chineseLabel.isEmpty());
        english->trigger();
        QCOMPARE(args, (QStringList{"--language", "en", "--project", path}));
        QVERIFY(!window.isVisible());
    }
    {
        QTranslator translator;
        UiLanguage::configure(*qApp, "en", translator);
        const auto remove = qScopeGuard([&] { qApp->removeTranslator(&translator); });
        QVERIFY(!translator.isEmpty());
        ProjectWindow window(nullptr, [&](const QStringList &arguments) { args = arguments; return true; }, "en");
        QVERIFY(window.openProject(path));
        window.show();
        auto *add = window.findChild<QToolButton *>("AddSpectra");
        auto *english = window.findChild<QAction *>("Language_en");
        auto *chinese = window.findChild<QAction *>("Language_zh_CN");
        QVERIFY(add && english && chinese && english->isChecked());
        QVERIFY(add->text() != chineseLabel);
        chinese->trigger();
        QCOMPARE(args, (QStringList{"--language", "zh_CN", "--project", path}));
    }
}

QTEST_MAIN(CompareTests)
#include "CompareTests.moc"
