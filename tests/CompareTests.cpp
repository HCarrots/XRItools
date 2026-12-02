#include "compare/CompareProject.h"
#include "compare/Normalization.h"
#include "compare/SpectrumFile.h"

#include "compare/ProjectWindow.h"
#include "compare/RootStyle.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QTreeWidget>
#include <cmath>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace compare;

class CompareTests : public QObject {
    Q_OBJECT
private slots:
    void parseTsv();
    void normalization();
    void projects();
    void comparisonAndRender();
    void windowGroups();
};

static QString writeFile(const QTemporaryDir &directory, const QByteArray &bytes) {
    const QString path = directory.filePath(QStringLiteral("spectrum_data.txt"));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size())
        return {};
    return path;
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
    project.addGroup().series.append(series);
    QString error;
    QVERIFY2(project.save(path, error), qPrintable(error));

    ProjectWindow window;
    QVERIFY(window.openProject(path));
    auto *tree = window.findChild<QTreeWidget *>("compareProjectTree");
    auto *low = window.findChild<QDoubleSpinBox *>("compareWindowLow");
    auto *high = window.findChild<QDoubleSpinBox *>("compareWindowHigh");
    auto *mode = window.findChild<QComboBox *>("compareNormalization");
    auto *canvas = static_cast<RootCanvas *>(window.findChild<QWidget *>("compareCanvas"));
    QVERIFY(tree && low && high && mode && canvas);
    QCOMPARE(low->value(), 500.0);
    QCOMPARE(mode->currentIndex(), int(NormalizationMode::Peak));
    QVERIFY(!canvas->curves()[0].error.isEmpty());
    tree->setCurrentItem(tree->topLevelItem(0)->child(0));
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
QTEST_MAIN(CompareTests)
#include "CompareTests.moc"
