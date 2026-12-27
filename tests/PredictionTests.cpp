#include "compare/SpectrumFile.h"
#include "prediction/DabaxPrediction.h"
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTest>
#include <algorithm>
#include <cmath>
#include <limits>

using namespace prediction;

class PredictionTests : public QObject {
    Q_OBJECT
  private slots:
    void formula();
    void importAndExport();
    void rejectInvalidTables();
    void dabaxShells();
    void dabaxFigure3();
};

void PredictionTests::formula() {
    const CrossSection crossSection{{280., 281., 282.}, {.5, 2.5, 0.}};
    const Factors factors{1e12, 1e-3, .5, 2e22, .02, .5, .25, .8};
    const auto rate = predict(crossSection, factors, CrossSectionUnit::Barn);
    QVERIFY(std::abs(rate[0] - 10000.) < 1e-10);
    QVERIFY(std::abs(rate[1] - 50000.) < 1e-10);
    QCOMPARE(rate[2], 0.);
    auto cm2 = crossSection;
    for (double &value : cm2.values)
        value *= 1e-24;
    QCOMPARE(predict(cm2, factors, CrossSectionUnit::Cm2)[0], rate[0]);
    auto blocked = factors;
    blocked[Efficiency] = 0.;
    QCOMPARE(predict(crossSection, blocked, CrossSectionUnit::Barn), QVector<double>({0., 0., 0.}));
    auto invalid = factors;
    invalid[Bandwidth] = 0.;
    QVERIFY_EXCEPTION_THROWN(predict(crossSection, invalid, CrossSectionUnit::Barn), QString);
    const Factors balanced{1e300, 1e-300, 1., 1e300, 1e-300, 1., 1., 1.};
    QCOMPARE(predict(crossSection, balanced, CrossSectionUnit::Cm2)[0], .5);
    auto overflow = factors;
    overflow[Flux] = std::numeric_limits<double>::max();
    QVERIFY_EXCEPTION_THROWN(predict(crossSection, overflow, CrossSectionUnit::Cm2), QString);
}

void PredictionTests::importAndExport() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto table = dir.filePath(QStringLiteral("双微分截面.any"));
    QFile file(table);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write("\xef\xbb\xbf# test\nEnergy_eV,CrossSection\n-0.5,2e-24\n0.5,4e-24\n") > 0);
    file.close();
    const auto spectrum = readCrossSection(table);
    QCOMPARE(spectrum.energyEv, QVector<double>({-.5, .5}));
    QCOMPARE(spectrum.values, QVector<double>({2e-24, 4e-24}));

    const auto output = dir.filePath("prediction.tsv");
    const QVector<double> rate{1.2345678901234568, 2.345678901234567e-9};
    writeSpectrum(output, spectrum.energyEv, rate);
    const auto comparison = compare::SpectrumFile::read(output);
    QVERIFY2(comparison.error.isEmpty(), qPrintable(comparison.error));
    QCOMPARE(comparison.defaultChannel, QStringLiteral("Intensity"));
    QCOMPARE(comparison.energy, spectrum.energyEv);
    QCOMPARE(comparison.values.first(), rate);
    QCOMPARE(compare::SpectrumFile::medianStep({280., 281., 282., 293.}), 1.);
    QCOMPARE(compare::SpectrumFile::medianStep({280., 281., 283.}), 1.5);
    QVERIFY_EXCEPTION_THROWN(writeSpectrum(dir.filePath("missing/output.tsv"), spectrum.energyEv, rate), QString);
}

void PredictionTests::rejectInvalidTables() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto table = dir.filePath("input");
    for (const auto *contents : {"280 1\n280 2\n", "280 1\n279 2\n", "280 1\n281 -1\n",
                                 "280 1\n281 nan\n", "280 1\n281 2 3\n", "280,\n281,1\n", "280 1\n"}) {
        QFile file(table);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.write(contents) > 0);
        file.close();
        QVERIFY_EXCEPTION_THROWN(readCrossSection(table), QString);
    }
}

void PredictionTests::dabaxShells() {
    DabaxInput input;
    input.lastEv = 4000.;
    const auto carbon = predictDabax(input);
    QCOMPARE(carbon.shells.size(), 3);
    const auto &k = carbon.shells.first();
    QCOMPARE(k.info.edge, QStringLiteral("K"));
    QCOMPARE(k.info.bindingEv, 284.7);
    QCOMPARE(k.structureFactor[569], 0.); // 284.5 eV
    QVERIFY(k.structureFactor[570] > 0.);
    QVERIFY(std::abs(carbon.momentumAu.front() / .529177210903 - 2.9502) < .002);
    // On a fixed-angle scan q varies. The reference f-sum convention removes q(E)^2 from the moment.
    const auto &energy = carbon.total.energyEv;
    double moment = 0.;
    for (qsizetype i = 0; i < energy.size(); ++i) {
        const double q = carbon.momentumAu[i];
        const double weight = (i == 0 || i == energy.size() - 1) ? .5 : 1.;
        moment += weight * input.stepEv * energy[i] * k.structureFactor[i] / (q * q);
        QCOMPARE(carbon.total.values[i], carbon.core[i] + carbon.valence[i]);
    }
    QVERIFY2(std::abs(moment / 27.211386245988 - 1.) < .015, qPrintable(QString::number(moment)));
    DabaxInput narrow = input;
    narrow.firstEv = 284.5;
    narrow.lastEv = 285.;
    const auto cut = predictDabax(narrow);
    QCOMPARE(cut.total.values, carbon.total.values.sliced(569, 2));
    narrow.composition = QStringLiteral("Xx:1");
    QVERIFY_EXCEPTION_THROWN(predictDabax(narrow), QString);
}

void PredictionTests::dabaxFigure3() {
    const auto destination = qEnvironmentVariable("XRI_DABAX_BENCHMARK_DIR");
    QTemporaryDir temporary;
    const QDir output(destination.isEmpty() ? temporary.path() : destination);
    QVERIFY(output.exists());
    // Fig. 3(a) reports the q endpoints. Set each angle using elastic q at E2=9.68 keV.
    QFile gas(output.filePath("figure3a-sqw.tsv"));
    QVERIFY(gas.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream gasStream(&gas);
    gasStream.setRealNumberPrecision(std::numeric_limits<double>::max_digits10);
    QVector<QVector<double>> sqw;
    gasStream << "energy_loss_eV";
    for (double q : {3.5, 4.7, 5.9, 7.1, 8.4}) {
        DabaxInput input;
        input.composition = QStringLiteral("C:2, H:4, O:2");
        input.angleDeg = 2. * std::asin(q * 1.973269804 / (2. * input.analyzerKev)) * 180. / 3.14159265358979323846;
        input.lastEv = 1000.;
        const auto result = predictDabax(input);
        QVector<double> total(result.total.energyEv.size(), 0.);
        for (const auto &shell : result.shells)
            for (qsizetype i = 0; i < total.size(); ++i)
                total[i] += shell.structureFactor[i];
        QVERIFY(std::all_of(total.cbegin(), total.cend(), [](double y) { return std::isfinite(y) && y >= 0; }));
        QVERIFY(*std::max_element(total.cbegin(), total.cend()) > 0.);
        sqw.append(std::move(total));
        gasStream << '\t' << q << "_inv_A";
    }
    gasStream << '\n';
    for (qsizetype i = 0; i < sqw.first().size(); ++i) {
        gasStream << i * DabaxInput{}.stepEv;
        for (const auto &spectrum : sqw)
            gasStream << '\t' << spectrum[i];
        gasStream << '\n';
    }
    gasStream.flush();
    QCOMPARE(gasStream.status(), QTextStream::Ok);
}

QTEST_GUILESS_MAIN(PredictionTests)
#include "PredictionTests.moc"
