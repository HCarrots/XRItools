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

QTEST_MAIN(CompareTests)
#include "CompareTests.moc"
