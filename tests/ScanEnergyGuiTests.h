#pragma once
#include "MainWindow.h"
#include "ScientificPlot.h"
#include "SpectroscopyDialog.h"
#include "SpectrumFixture.h"
#include "SpectrumPlot.h"
#include <QtTest>
#include <QtWidgets>

namespace ScanEnergyGuiTests {
inline void workflow() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto elastic = SpectrumFixture::create(temp.path(), true);
    const auto sample = SpectrumFixture::create(temp.path(), false, false, true, false, {{1, 12}, true});
    MainWindow window;
    window.resize(1160, 720);
    window.show();
    window.openFile(sample);
    auto *alert = window.findChild<QLabel *>("BrowserEnergyWarning");
    auto *next = window.findChild<QToolButton *>("NextEnergyIssue");
    auto *previous = window.findChild<QToolButton *>("PreviousEnergyIssue");
    auto *list = window.findChild<QToolButton *>("EnergyIssueTable");
    auto *values = window.findChild<QTableView *>("BrowserValueTable");
    auto *plot = window.findChild<ScientificPlot *>("ScientificPlot");
    auto *style = window.findChild<QComboBox *>("BrowserCurveStyle");
    QVERIFY(alert && next && previous && list && values && plot && style);
    QTRY_VERIFY(alert->isVisible() && alert->text().contains("重复 2") && alert->text().contains("跳步 2"));
    next->click();
    QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
    QCOMPARE(window.currentData().path, QString("/entry/instrument/M_DCM_B5Energy_readback"));
    QVERIFY(plot->drawsPoints() && previous->isVisible());
    QCOMPARE(plot->data().values.size(), 81);
    QCOMPARE(plot->data().values[0], plot->data().values[1]);
    next->click();
    QCOMPARE(plot->highlightedSample(), QPoint(1, 0));
    list->click();
    QVERIFY(values->isVisible());
    QCOMPARE(values->currentIndex().row(), 1);
    QCOMPARE(values->model()->columnCount(), 3);
    QCOMPARE(values->model()->index(1, 1).data().toDouble(), 0.);
    QCOMPARE(values->model()->index(1, 2).data().toString(), QStringLiteral("重复"));
    QVERIFY(values->model()->index(1, 0).data(Qt::BackgroundRole).isValid());
    next->click();
    QCOMPARE(values->currentIndex().row(), 2);
    QCOMPARE(values->model()->index(2, 2).data().toString(), QStringLiteral("疑似跳步"));
    previous->click();
    previous->click();
    QCOMPARE(values->currentIndex().row(), 13);
    values->setCurrentIndex(values->model()->index(5, 1));
    QCOMPARE(plot->highlightedSample(), QPoint(5, 0));
    QVERIFY(alert->text().contains("索引 5"));
    next->click();
    QCOMPARE(values->currentIndex().row(), 12);
    list->click();
    QVERIFY(plot->isVisible());
    QCOMPARE(plot->highlightedSample(), QPoint(12, 0));
    next->click();
    QCOMPARE(plot->highlightedSample(), QPoint(13, 0));
    style->setCurrentIndex(1);
    QVERIFY(!plot->drawsPoints());
    style->setCurrentIndex(0);
    window.selectPath("/entry/data/D_SiC_Current1");
    QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
    QVERIFY(!plot->drawsPoints() && alert->isVisible() && !list->isVisible());
    QCOMPARE(values->model()->columnCount(), 1);
    window.openFile(elastic);
    window.selectPath("/entry/instrument/M_DCM_B5Energy_readback");
    QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
    QVERIFY(!alert->isVisible() && !plot->drawsPoints());
    window.closeAllFiles();
    QVERIFY(!alert->isVisible());

    SpectroscopyDialog work(elastic);
    work.show();
    QVERIFY(work.loadRois(temp.filePath("test.roi.json")));
    work.addScans({sample});
    auto *warning = work.findChild<QLabel *>("SpectrumScanWarning");
    auto *advance = work.findChild<QPushButton *>("NextSpectrumStep");
    auto *steps = work.findChild<QTabWidget *>("SpectroscopySteps");
    QVERIFY(warning && advance && steps);
    for (int target = 1; target <= 4; ++target) {
        advance->click();
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QCOMPARE(steps->currentIndex(), target);
        QCOMPARE(warning->isVisible(), target >= 3);
    }
    QVERIFY(work.hasResult() && warning->text().contains("重复 2") && warning->text().contains("空帧 1"));
    QVERIFY(warning->toolTip().contains("[1, 12]"));
    QVERIFY(!QApplication::activeModalWidget());
    auto *elasticFilter = work.findChild<QCheckBox *>("OmitZeroElasticFirstFrame");
    auto *atScan = work.findChild<QCheckBox *>("OmitZeroFirstFrame");
    auto *atSum = work.findChild<QCheckBox *>("OmitZeroFirstFrameAtSum");
    auto *omitted = work.findChild<QLabel *>("FirstFrameSummary");
    auto *xrs = work.findChild<SpectrumPlot *>("XrsSpectrum");
    auto *i0 = work.findChild<SpectrumPlot *>("I0Spectrum");
    auto *raw = work.findChild<SpectrumPlot *>("CombinedSpectrum");
    auto *pick = work.findChild<QComboBox *>("RawResultSpectrum");
    auto *sum = work.findChild<QPushButton *>("CombineSpectrum");
    QVERIFY(elasticFilter && atScan && atSum && omitted && xrs && i0 && raw && pick && sum);
    QVERIFY(elasticFilter->isChecked() && atScan->isChecked() && atSum->isChecked());
    for (auto *box : {elasticFilter, atScan, atSum}) {
        QCOMPARE(box->text(), QStringLiteral("剔除首帧"));
        QVERIFY(!box->toolTip().contains("零计数"));
    }
    QVERIFY(omitted->isVisible() && omitted->text().contains("3 个"));
    QVERIFY(!omitted->text().contains("零计数"));
    QCOMPARE(xrs->curves().first().x.size(), 80);
    QCOMPARE(xrs->curves().last().y.size(), 80);
    QCOMPARE(i0->curves().first().x.size(), 81);
    pick->setCurrentIndex(pick->findData(0));
    QCOMPARE(raw->curves().last().x.size(), 80);
    QCOMPARE(raw->curves().last().y.size(), 80);
    pick->setCurrentText(QStringLiteral("总谱"));
    const auto defaultTotal = work.result().total;
    atSum->click();
    QVERIFY(!atScan->isChecked() && work.hasScans() && work.hasCalibration() && !work.hasResult());
    QCOMPARE(xrs->curves().first().y.size(), 81);
    QCOMPARE(xrs->curves().first().y.first(), 0.);
    sum->click();
    QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
    QVERIFY(work.hasResult());
    QCOMPARE(pick->currentText(), QStringLiteral("总谱"));
    const auto keepState = work.sampleState();
    SpectroscopyDialog kept;
    kept.restoreSampleState("scan", keepState);
    QVERIFY(!kept.findChild<QCheckBox *>("OmitZeroFirstFrame")->isChecked());
    QCOMPARE(kept.result().total, work.result().total);
    auto legacyState = keepState;
    auto record = keepState["measurements"].toArray().first().toObject();
    auto parameters = record["parameters"].toObject();
    parameters.remove("omit_zero_first_frame");
    parameters.remove("omit_zero_elastic_first_frame");
    record["parameters"] = parameters;
    auto session = record["session"].toObject();
    session.remove("sample_omit_zero_first_applied");
    session.remove("elastic_omit_zero_first_applied");
    record["session"] = session;
    legacyState["measurements"] = QJsonArray{record};
    SpectroscopyDialog legacy;
    legacy.restoreSampleState("scan", legacyState);
    QVERIFY(legacy.findChild<QCheckBox *>("OmitZeroFirstFrameAtSum")->isChecked());
    QVERIFY(legacy.findChild<QLabel *>("FirstFrameSummary")->text().contains("旧结果"));
    QCOMPARE(legacy.result().total, work.result().total);
    work.selectStep(3);
    atScan->click();
    QVERIFY(atSum->isChecked() && !work.hasResult() && work.hasScans());
    QCOMPARE(xrs->curves().first().y.size(), 80);
    work.selectStep(4);
    sum->click();
    QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
    QCOMPARE(work.result().total, defaultTotal);
    QCOMPARE(pick->currentText(), QStringLiteral("总谱"));
    const auto state = work.sampleState();
    SpectroscopyDialog restored;
    restored.show();
    restored.restoreSampleState("scan", state);
    QCOMPARE(restored.findChild<QLabel *>("SpectrumScanWarning")->text(), warning->text());
    QCOMPARE(restored.result().total, work.result().total);
    QCOMPARE(restored.findChild<QLabel *>("FirstFrameSummary")->text(), omitted->text());
    work.selectStep(0);
    auto *files = work.findChild<QListWidget *>("XrsFiles");
    QVERIFY(files && files->count() == 1);
    files->item(0)->setCheckState(Qt::Unchecked);
    QVERIFY(!warning->isVisible());

    QTemporaryDir cache;
    QVERIFY(cache.isValid());
    SpectroscopyDialog retry(SpectrumFixture::create(cache.path(), true, false, true, false, {{1}, true}));
    retry.show();
    QVERIFY(retry.loadRois(cache.filePath("test.roi.json")));
    retry.addScans({sample});
    auto *check = retry.findChild<QLabel *>("SpectrumScanWarning");
    auto *again = retry.findChild<QPushButton *>("CalculateSpectrumMask");
    auto *fraction = retry.findChild<QDoubleSpinBox *>("MaskFilterFraction");
    auto *go = retry.findChild<QPushButton *>("NextSpectrumStep");
    QVERIFY(check && again && fraction && go);
    go->click();
    QTRY_VERIFY_WITH_TIMEOUT(!retry.isBusy(), 10000);
    QVERIFY(check->isVisible() && check->text().contains("重复 1") && check->text().contains("空帧 1"));
    auto originalWarning = check->text();
    fraction->setValue(fraction->value() + fraction->singleStep());
    QVERIFY(again->isEnabled());
    again->click();
    QTRY_VERIFY_WITH_TIMEOUT(!retry.isBusy(), 10000);
    QVERIFY(check->isVisible());
    QCOMPARE(check->text(), originalWarning);
}
} // namespace ScanEnergyGuiTests
