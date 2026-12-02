#include "compare/CompareProject.h"
#include "compare/Normalization.h"
#include "compare/SpectrumFile.h"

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
QTEST_MAIN(CompareTests)
#include "CompareTests.moc"
