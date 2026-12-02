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
#include <QDir>
#include <QFileDialog>
#include <QPdfDocument>
#include <QSvgRenderer>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QScopeGuard>
#include <QTranslator>
#include <QTreeWidget>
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
    void normalization();
    void projects();
    void comparisonAndRender();
    void windowGroups();
    void automaticGroupWindow();
    void importArbitraryNames();
    void exports();
    void realCarbon();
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

static void dropUrls(ProjectWindow &window, const QList<QUrl> &urls) {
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
    QCOMPARE(loaded.groups[0].widthMm, 86.36);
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

void CompareTests::windowGroups() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    const auto signal = writeFile(directory, "Energy(eV)\tIntensity\n280\t2\n290\t3\n310\t2\n");
    const auto path = directory.filePath("groups.compare.json");
    auto project = CompareProject::create("Groups");
    SpectrumSeries series;
    series.id = newId();
    series.sourcePath = signal;
    series.channel = "Intensity";
    series.displayName = "Trace";
    project.groups[0].series.append(series);
    project.defaults = {NormalizationMode::Peak, {500, 520}, 177.8};
    auto &manual = project.addGroup();
    manual.autoWindow = false;
    manual.series.append(series);
    QString error;
    QVERIFY2(project.save(path, error), qPrintable(error));
    // A v0.6.1 project has no autoWindow field, and its window is manual.
    QFile legacy(path);
    QVERIFY(legacy.open(QIODevice::ReadOnly));
    auto bytes = legacy.readAll();
    legacy.close();
    QVERIFY(bytes.contains("\"autoWindow\": false,"));
    bytes.replace("\"autoWindow\": false,", "");
    QVERIFY(legacy.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(legacy.write(bytes), bytes.size());
    legacy.close();

    ProjectWindow window;
    QVERIFY(window.openProject(path));
    auto *tree = window.findChild<QTreeWidget *>("compareProjectTree");
    auto *low = window.findChild<QDoubleSpinBox *>("compareWindowLow");
    auto *high = window.findChild<QDoubleSpinBox *>("compareWindowHigh");
    auto *mode = window.findChild<QComboBox *>("compareNormalization");
    auto *automatic = window.findChild<QCheckBox *>("compareAutoWindow");
    auto *canvas = static_cast<RootCanvas *>(window.findChild<QWidget *>("compareCanvas"));
    QVERIFY(tree && low && high && mode && automatic && canvas);
    QVERIFY(!automatic->isChecked());
    QCOMPARE(low->value(), 500.0);
    QCOMPARE(mode->currentIndex(), int(NormalizationMode::Peak));
    QVERIFY(!canvas->curves()[0].error.isEmpty());
    tree->setCurrentItem(tree->topLevelItem(0)->child(0));
    QVERIFY(automatic->isChecked());
    QCOMPARE(low->value(), 280.0);
    QCOMPARE(high->value(), 310.0);
    QCOMPARE(mode->currentIndex(), int(NormalizationMode::Area));
    QVERIFY(canvas->curves()[0].error.isEmpty());
    QVERIFY(window.isWindowModified());
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWindowModified(), 2000);
    CompareProject reopened;
    QVERIFY(CompareProject::load(path, reopened, error));
    QCOMPARE(reopened.activeGroup, project.groups[0].id);
    QVERIFY(QFile::remove(signal));
    QVERIFY(window.openProject(path));
    const auto *missing = tree->topLevelItem(0)->child(0)->child(0);
    QVERIFY(missing->text(0).contains(QStringLiteral("缺失")));
    QCOMPARE(missing->foreground(0).color(), QColor("#656f79"));
    QVERIFY(canvas->curves()[0].plotted.isEmpty());
}

void CompareTests::automaticGroupWindow() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto first = writeFile(directory, "Energy(eV)\tIntensity\n519.25\t2\n535\t3\n552\t2\n", "first");
    const auto higher = writeFile(directory, "Energy(eV)\tIntensity\n520.5\t2\n551\t3\n555.75\t2\n", "higher");
    const auto wider = writeFile(directory, "Energy(eV)\tIntensity\n518.125\t2\n540\t3\n563.25\t2\n", "wider");
    QVERIFY(!first.isEmpty() && !higher.isEmpty() && !wider.isEmpty());
    const auto path = directory.filePath("window.compare.json");
    QString error;
    QVERIFY2(CompareProject::create("Window").save(path, error), qPrintable(error));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    auto *automatic = window.findChild<QCheckBox *>("compareAutoWindow");
    auto *low = window.findChild<QDoubleSpinBox *>("compareWindowLow");
    auto *high = window.findChild<QDoubleSpinBox *>("compareWindowHigh");
    const auto *canvas = static_cast<RootCanvas *>(window.findChild<QWidget *>("compareCanvas"));
    QVERIFY(automatic && low && high && canvas);
    QVERIFY(automatic->isChecked());
    QVERIFY(!low->isEnabled() && !high->isEnabled());

    dropUrls(window, {QUrl::fromLocalFile(first)});
    QCOMPARE(low->value(), 519.25);
    QCOMPARE(high->value(), 552.0);
    QCOMPARE(canvas->curves().first().normalized.coverage, 1.0);
    dropUrls(window, {QUrl::fromLocalFile(higher)});
    QCOMPARE(low->value(), 519.25);
    QCOMPARE(high->value(), 555.75);
    QCOMPARE(canvas->curves().first().effective.window.high, 555.75);

    automatic->setChecked(false);
    QVERIFY(low->isEnabled() && high->isEnabled());
    high->setValue(548);
    QVERIFY(QMetaObject::invokeMethod(high, "editingFinished", Qt::DirectConnection));
    dropUrls(window, {QUrl::fromLocalFile(wider)});
    QCOMPARE(low->value(), 519.25);
    QCOMPARE(high->value(), 548.0);
    automatic->setChecked(true);
    QCOMPARE(low->value(), 518.125);
    QCOMPARE(high->value(), 563.25);

    const auto actions = window.findChildren<QAction *>();
    const auto remove = std::find_if(actions.cbegin(), actions.cend(), [](const QAction *action) {
        return action->text() == QStringLiteral("移除系列");
    });
    QVERIFY(remove != actions.cend() && (*remove)->isEnabled());
    (*remove)->trigger();
    QCOMPARE(low->value(), 519.25);
    QCOMPARE(high->value(), 555.75);
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWindowModified(), 2000);
    CompareProject loaded;
    QVERIFY2(CompareProject::load(path, loaded, error), qPrintable(error));
    QVERIFY(loaded.groups.first().autoWindow);
    QCOMPARE(loaded.groups.first().window.low, 519.25);
    QCOMPARE(loaded.groups.first().window.high, 555.75);
}

void CompareTests::importArbitraryNames() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkpath("batch/first/second/third"));
    const QByteArray tsv = QByteArray::fromHex("efbbbf") +
        "Intensity\t energy Transfer ( eV )\r\n2\t280\r\n3\t290\r\n2\t310\r\n";
    const auto selected = writeFile(directory, tsv, QStringLiteral("样品 1.CSV"));
    const auto dropped = writeFile(directory, tsv, QStringLiteral("sample.compare.json"));
    const auto noExtension = writeFile(directory, tsv, QStringLiteral("batch/first/second/无后缀"));
    const auto otherExtension = writeFile(directory, tsv, QStringLiteral("batch/first/second/sample.bin"));
    QVERIFY(!selected.isEmpty() && !dropped.isEmpty() && !noExtension.isEmpty() && !otherExtension.isEmpty());
    QVERIFY(!writeFile(directory, tsv, "batch/first/second/third/ignored").isEmpty());
    QVERIFY(!writeFile(directory, QByteArray("\0", 1) + tsv, "batch/notes.bin").isEmpty());

    const auto path = directory.filePath("project.compare.json");
    QString error;
    QVERIFY2(CompareProject::create("Import").save(path, error), qPrintable(error));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    const auto *canvas = static_cast<RootCanvas *>(window.findChild<QWidget *>("compareCanvas"));
    QVERIFY(canvas);
    const auto actions = window.findChildren<QAction *>();
    const auto add = std::find_if(actions.cbegin(), actions.cend(), [](const QAction *action) {
        return action->text() == QStringLiteral("添加谱");
    });
    QVERIFY(add != actions.cend() && (*add)->isEnabled());

    const bool previouslyNonNative = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QTimer::singleShot(0, &window, [&] {
        auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        auto *chooser = qobject_cast<QFileDialog *>(modal);
        if (!chooser) {
            if (modal)
                modal->reject();
            QFAIL("File chooser did not open.");
        }
        QTimer::singleShot(2000, modal, &QDialog::reject);
        chooser->selectFile(selected);
        modal->accept();
    });
    (*add)->trigger();
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, previouslyNonNative);
    QCOMPARE(canvas->curves().size(), 1);
    QCOMPARE(canvas->curves().first().style.displayName, QStringLiteral("样品 1.CSV"));

    dropUrls(window, {QUrl::fromLocalFile(dropped)});
    QCOMPARE(canvas->curves().size(), 2);
    dropUrls(window, {QUrl::fromLocalFile(directory.filePath("batch"))});
    QCOMPARE(canvas->curves().size(), 4);
    for (const auto &curve : canvas->curves())
        QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWindowModified(), 2000);
    CompareProject loaded;
    QVERIFY2(CompareProject::load(path, loaded, error), qPrintable(error));
    QStringList sources;
    for (const auto &series : loaded.groups.first().series)
        sources.append(series.sourcePath);
    QCOMPARE(sources.size(), 4);
    for (const auto &source : {selected, dropped, noExtension, otherExtension})
        QVERIFY(sources.contains(QFileInfo(source).canonicalFilePath()));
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
    group.name = "C K edge";
    group.autoWindow = false;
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
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWindowModified(), 2000);
    const auto *canvas = static_cast<RootCanvas *>(window.findChild<QWidget *>("compareCanvas"));
    QVERIFY(canvas);
    QCOMPARE(canvas->curves().size(), 2);
    for (const auto &curve : canvas->curves()) {
        QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
        QCOMPARE(curve.normalized.coverage, 1.0);
        QCOMPARE(curve.plotted.size(), curve.energy.size());
        QVERIFY(curve.normalized.area > 0);
        const auto unitArea = normalize(curve.energy, curve.normalized.values, group.window, {}).area;
        QVERIFY(std::abs(unitArea - 1) < 1e-12);
    }

    if (!acceptance.isEmpty()) {
        for (const auto &[format, file] : {std::pair{ExportFormat::Png, "Carbon-K.png"},
                 {ExportFormat::Svg, "Carbon-K.svg"}, {ExportFormat::Pdf, "Carbon-K.pdf"},
                 {ExportFormat::Tsv, "Carbon-K.tsv"}})
            QVERIFY2(exportGroup(QDir(qa).filePath(file), format, 177.8, group, *canvas, error), qPrintable(error));
    }
}
void CompareTests::languageSwitch() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    const auto path = directory.filePath("Language test.compare.json");
    QString error;
    QVERIFY2(CompareProject::create("Language test").save(path, error), qPrintable(error));

    const auto previousDialogs = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    const auto restoreDialogs = qScopeGuard([previousDialogs] {
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, previousDialogs);
    });
    QTranslator chineseTranslation;
    UiLanguage::configure(*qApp, "zh_CN", chineseTranslation, ":/i18n/xri_compare_en.qm");
    QVERIFY(!chineseTranslation.isEmpty());
    QStringList arguments;
    {
        ProjectWindow chinese(nullptr, [&](const QStringList &args) {
            arguments = args;
            return true;
        });
        QVERIFY(chinese.openProject(path));
        chinese.show();
        auto *menu = chinese.findChild<QMenu *>("LanguageMenu");
        auto *english = chinese.findChild<QAction *>("Language_en");
        auto *mandarin = chinese.findChild<QAction *>("Language_zh_CN");
        QVERIFY(menu && english && mandarin);
        QCOMPARE(menu->title(), QStringLiteral("语言(&L)"));
        QVERIFY(mandarin->isChecked());

        auto *automatic = chinese.findChild<QCheckBox *>("compareAutoWindow");
        QVERIFY(automatic);
        automatic->setChecked(false);
        QVERIFY(chinese.isWindowModified());
        bool prompted = false;
        QTimer::singleShot(0, &chinese, [&] {
            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                prompted = true;
                dialog->reject();
            }
        });
        english->trigger();
        QVERIFY(prompted);
        QVERIFY(arguments.isEmpty());
        QVERIFY(chinese.isVisible() && mandarin->isChecked());
        QTRY_VERIFY_WITH_TIMEOUT(!chinese.isWindowModified(), 2000);

        english->trigger();
        QCOMPARE(arguments, (QStringList{"--language", "en", "--project", path}));
        QVERIFY(!chinese.isVisible());
    }
    QCoreApplication::removeTranslator(&chineseTranslation);

    QTranslator englishTranslation;
    UiLanguage::configure(*qApp, "en", englishTranslation, ":/i18n/xri_compare_en.qm");
    const auto removeEnglish = qScopeGuard([&englishTranslation] { QCoreApplication::removeTranslator(&englishTranslation); });
    QVERIFY(!englishTranslation.isEmpty());
    ProjectWindow english(nullptr, [&](const QStringList &args) {
        arguments = args;
        return true;
    }, "en");
    QVERIFY(english.openProject(path));
    english.show();
    auto *menu = english.findChild<QMenu *>("LanguageMenu");
    auto *englishOption = english.findChild<QAction *>("Language_en");
    auto *chineseOption = english.findChild<QAction *>("Language_zh_CN");
    auto *automatic = english.findChild<QCheckBox *>("compareAutoWindow");
    auto *normalization = english.findChild<QComboBox *>("compareNormalization");
    QVERIFY(menu && englishOption && chineseOption && automatic && normalization);
    QCOMPARE(menu->title(), QStringLiteral("&Language"));
    QCOMPARE(automatic->text(), QStringLiteral("Auto"));
    QCOMPARE(normalization->currentText(), QStringLiteral("Area"));
    QVERIFY(englishOption->isChecked());
    QVERIFY(!automatic->isChecked());
    const auto invalid = SpectrumFile::read(writeFile(directory, "X\tIntensity\n1\t2\n"));
    QVERIFY(invalid.error.startsWith("Missing the Energy Transfer"));
    chineseOption->trigger();
    QCOMPARE(arguments, (QStringList{"--language", "zh_CN", "--project", path}));
}

QTEST_MAIN(CompareTests)
#include "CompareTests.moc"
