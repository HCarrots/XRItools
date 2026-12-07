#include "compare/RootCanvas.h"
#include "prediction/PredictionWindow.h"
#include "prediction/SpectrumPrediction.h"
#include "UiLanguage.h"
#include "UiTheme.h"

#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTest>
#include <QToolButton>
#include <QTranslator>
#include <algorithm>
#include <cmath>
#include <limits>

using namespace prediction;

class PredictionTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { UiTheme::configure(*qApp); }
    void formula();
    void importAndExport();
    void rejectInvalidTables();
    void windowWorkflow();
    void dabaxShells();
    void dabaxFigure3();
    void dabaxWindow();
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

void PredictionTests::windowWorkflow() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto table = dir.filePath("input");
    QFile file(table);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write("280 1\n281 3\n") > 0);
    file.close();
    PredictionWindow window("zh_CN");
    window.resize(1024, 640);
    window.show();
    auto *button = window.findChild<QToolButton *>("PredictSpectrum");
    auto *exportButton = window.findChild<QToolButton *>("ExportSpectrum");
    QVERIFY(button);
    QVERIFY(exportButton);
    QVERIFY(!button->visibleRegion().isEmpty());
    QVERIFY(!exportButton->visibleRegion().isEmpty());
    QVERIFY(!button->isEnabled());
    QVERIFY(!exportButton->isEnabled());
    window.loadCrossSection(table);
    QVERIFY(button->isEnabled());
    auto *plot = window.findChild<QWidget *>("PredictionPlot");
    QVERIFY(plot);
    QVERIFY(plot->isVisible());
    auto *canvas = static_cast<compare::RootCanvas *>(plot);
    QCOMPARE(canvas->curves().first().plotted, QVector<double>({1., 3.}));
    for (const auto *id : {"IncidentFlux", "SolidAngle", "EnergyBandwidth", "NumberDensity", "Thickness"}) {
        auto *field = window.findChild<QLineEdit *>(id);
        QVERIFY(field);
        field->setText(QStringLiteral("2"));
    }
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(canvas->curves().first().plotted, QVector<double>({32., 96.}));
    QVERIFY(exportButton->isEnabled());
    QTranslator english;
    UiLanguage::configure(*qApp, "en", english, ":/i18n/xri_prediction_en.qm");
    QCOMPARE(english.translate("prediction::PredictionWindow", "预测"), QStringLiteral("Predict"));
    window.retranslate();
    QCOMPARE(canvas->curves().first().plotted, QVector<double>({32., 96.}));
    qApp->removeTranslator(&english);
    window.findChild<QLineEdit *>("EnergyBandwidth")->setText(QStringLiteral("3"));
    QVERIFY(!exportButton->isEnabled());
    QCOMPARE(canvas->curves().first().plotted, QVector<double>({1., 3.}));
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
    if (destination.isEmpty())
        return;
    const QDir output(destination);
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

void PredictionTests::dabaxWindow() {
    PredictionWindow window("zh_CN");
    window.resize(1024, 640);
    window.show();
    auto *source = window.findChild<QComboBox *>("CrossSectionSource");
    auto *view = window.findChild<QComboBox *>("PredictionPlotMode");
    auto *shell = window.findChild<QComboBox *>("DabaxShell");
    auto *run = window.findChild<QToolButton *>("PredictSpectrum");
    auto *exportButton = window.findChild<QToolButton *>("ExportSpectrum");
    QVERIFY(source && view && shell && run && exportButton);
    QCOMPARE(source->count(), 2);
    QCOMPARE(view->count(), 3);
    source->setCurrentIndex(1); // DABAX, instrument factors left blank
    QTest::mouseClick(run, Qt::LeftButton);
    auto *plot = static_cast<compare::RootCanvas *>(window.findChild<QWidget *>("PredictionPlot"));
    QVERIFY(plot && plot->isVisible());
    QCOMPARE(plot->curves().size(), 3);
    QVERIFY(exportButton->isEnabled());
    view->setCurrentIndex(2);
    QCOMPARE(shell->count(), 3);
    QVERIFY(shell->isVisible());
    QCOMPARE(plot->curves().size(), 1);
    QVERIFY(!view->visibleRegion().isEmpty());
    QVERIFY(!run->visibleRegion().isEmpty());
}

QTEST_MAIN(PredictionTests)
#include "PredictionTests.moc"
