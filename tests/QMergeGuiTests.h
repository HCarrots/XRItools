#pragma once
#include "ImagingIO.h"
#include "MainWindow.h"
#include "SpectrumPlot.h"
#include "SpectrumProcessing.h"
#include "UiLanguage.h"
#include "WorkflowUi.h"
#include "compare/ProjectWindow.h"
#include "qmerge/QMergePage.h"
#include "qmerge/QMergeView.h"
#include <QtTest>
#include <QtWidgets>

namespace QMergeGuiTests {
// Two simulated settings of the same modules. The 7-degree shift deliberately
// revisits some q values while leaving a few well-separated regions.
inline QString example(const QDir &dir, int state) {
    ProcessedSpectrum data;
    data.intensityUnit = "Intensity / |I0|";
    const QMap<QString, double> angles{{"VU", 35. + state * 7.}, {"HL", 77. + state * 9.}};
    data.processing = {{"sample_name", "Simulated C"},
                       {"target_element", "C"},
                       {"target_shell", "K"},
                       {"edge_group", "C_K"},
                       {"summed_scan_count", 1},
                       {"simulated", true},
                       {"module_angles_degrees", QJsonObject{{"VU", angles["VU"]}, {"HL", angles["HL"]}}}};
    const double step = state ? .4 : .2;
    for (int j = 0; j <= (state ? 125 : 250); ++j)
        data.energyEv.append(275. + j * step);
    for (const auto &module : angles.keys())
        for (int j = 0; j < 15; ++j) {
            const auto label = module + "-" + QChar('A' + j / 3) + QString::number(1 + j % 3);
            const double theta = AnalyzerGeometry::scatteringRadians(label, angles[module], 7.);
            QMerge::Crystal c;
            c.angleDeg = theta * (180. / 3.14159265358979323846);
            c.analyzerKev = 9.685;
            double mean = 0.;
            QVector<double> y;
            for (double e : data.energyEv) {
                const double q = c.qAt(e);
                const auto peak = [e](double x, double w) {
                    return std::exp(-.5 * std::pow((e - x) / w, 2));
                };
                mean += q / data.energyEv.size();
                y.append(1.2 + .01 * (e - 275.) +
                         (1. + state * .08) *
                             ((4.6 - .32 * q) * peak(285.4, .95) + 4.8 * peak(292.1 + .12 * q, 1.5) +
                              (1.8 + .16 * q) * peak(298., 2.2) + 1.7 * peak(308., 4.6)) +
                         .08 * std::sin(e * (2. + state * .2) + j * .9));
            }
            data.geometry.insert(label, {mean, c.analyzerKev, c.angleDeg});
            data.crystals.insert(label, y);
        }
    const auto path = dir.filePath(QString("Simulated-%1.h5").arg(state ? "42deg" : "35deg"));
    SpectrumProcessing::save(path, data);
    return path;
}

inline void workflow() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto project = temp.filePath("多角度测试.xri");
    const auto a = example(temp.path(), 0), b = example(temp.path(), 1);
    const auto shots = qEnvironmentVariable("XRI_QMERGE_SHOTS");
    if (!shots.isEmpty()) {
        QVERIFY(QDir().mkpath(shots));
        for (const auto &path : {a, b}) {
            const auto copy = QDir(shots).filePath(QFileInfo(path).fileName());
            if (!QFileInfo::exists(copy))
                QVERIFY(QFile::copy(path, copy));
        }
    }
    QTranslator translator;
    if (qEnvironmentVariable("XRI_UI_LANGUAGE") == "en")
        UiLanguage::configure(*qApp, "en", translator);
    MainWindow host;
    const int width = qEnvironmentVariableIntValue("XRI_UI_WIDTH");
    const int height = qEnvironmentVariableIntValue("XRI_UI_HEIGHT");
    host.resize(width ? width : 1220, height ? height : 760);
    host.show();
    auto capture = [&](const QString &name) {
        if (!shots.isEmpty()) {
            QTest::qWait(80);
            QVERIFY(host.grab().save(QDir(shots).filePath(name + ".png")));
        }
    };
    auto *action = host.findChild<QAction *>("OpenQMerge");
    auto *pages = host.findChild<QStackedWidget *>("ProcessingWorkspaces");
    auto *open = host.findChild<QAction *>("ImportHdfFiles");
    QVERIFY(action && !action->icon().isNull() && pages && open);
    QVERIFY(!host.findChild<QMergePage *>());
    action->trigger();
    auto *page = host.findChild<QMergePage *>("QMergeWorkspace");
    QVERIFY(page && page->isVisible() && page->window() == &host && !page->isWindow());
    QCOMPARE(pages->currentWidget(), page);
    QVERIFY(open->shortcut().isEmpty());
    auto *files = page->findChild<QTableWidget *>("QMergeFiles");
    auto *bins = page->findChild<QTableWidget *>("QMergeBins");
    auto *crystals = page->findChild<QTableWidget *>("QMergeCrystals");
    auto *plot = page->findChild<SpectrumPlot *>("QMergePlot");
    auto *chart = page->findChild<QMergeView *>("QMergeCoverage");
    auto *tabs = page->findChild<QTabWidget *>("QMergeTabs");
    auto *fill = page->findChild<QCheckBox *>("QMergeFill");
    auto *save = page->findChild<QPushButton *>("QMergeExport");
    auto *add = page->findChild<QPushButton *>("QMergeCompare");
    auto *status = page->findChild<QLabel *>("QMergeStatus");
    QVERIFY(files && bins && crystals && plot && chart && tabs && save && add && fill && status);
    QVERIFY(!page->result() && !page->isBusy() && !save->isEnabled() && !add->isEnabled());
    capture("empty");
    host.findChild<QAction *>("WorkbenchShortcuts")->trigger();
    auto *guide = host.findChild<QDialog *>("InteractionGuide");
    QVERIFY(guide && guide->isVisible());
    QCOMPARE(guide->findChild<QTabWidget *>("GuidePages")->currentIndex(),
             int(WorkflowUi::GuidePage::QMerge));
    guide->close();
    QMimeData urls;
    urls.setUrls({QUrl::fromLocalFile(a), QUrl::fromLocalFile(b)});
    QDragEnterEvent enter({100, 100}, Qt::CopyAction, &urls, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&host, &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop({100, 100}, Qt::CopyAction, &urls, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&host, &drop);
    QVERIFY(drop.isAccepted());
    QTRY_VERIFY_WITH_TIMEOUT(!page->isBusy(), 10000);
    QVERIFY2(page->result(), qPrintable(status->text()));
    QCOMPARE(files->rowCount(), 2);
    QCOMPARE(crystals->rowCount(), 60);
    QCOMPARE(page->result()->usedCrystals, 60);
    QCOMPARE(page->result()->energy.size(), 126);
    QCOMPARE(page->result()->estimated, 0);
    QVERIFY(page->result()->missing > 0);
    QCOMPARE(bins->rowCount(), int(page->result()->bins.size()));
    QCOMPARE(plot->curves().size(), 3);
    QVERIFY(add->isEnabled() && save->isEnabled() && !fill->isChecked());
    QVERIFY(!add->visibleRegion().isEmpty() && !save->visibleRegion().isEmpty());
    capture("overlap");
    auto *sourceInfo = page->findChild<QLabel *>("QMergeSourceInfo");
    QVERIFY(sourceInfo && sourceInfo->parentWidget() == files->parentWidget());
    QVERIFY(files->geometry().bottom() < sourceInfo->geometry().top());
    QVERIFY(sourceInfo->text().contains("VU 35.00°"));
    page->addPaths({a});
    QCOMPARE(files->rowCount(), 2);
    QVERIFY(!page->isBusy());
    const int focus = bins->currentRow();
    QTest::keyClick(chart, Qt::Key_Right);
    QCOMPARE(bins->currentRow(), focus + 1);
    bins->setCurrentCell(focus, 0);
    const auto expectedY = plot->curves().last().y;
    const auto expectedQ = page->result()->bins[focus].meanQ;
    add->click();
    auto *canvas = host.findChild<compare::RootCanvas *>("PlotCanvas");
    QVERIFY(canvas && canvas->isVisible());
    QCOMPARE(canvas->curves().size(), 1);
    QCOMPARE(canvas->curves()[0].raw, expectedY);
    QVERIFY(canvas->curves()[0].style.source && canvas->curves()[0].style.source->q.has_value());
    QCOMPARE(*canvas->curves()[0].style.source->q, expectedQ);
    action->trigger();
    QCOMPARE(pages->currentWidget(), page);
    fill->click();
    QVERIFY(!save->isEnabled() && !page->result());
    QTRY_VERIFY(!page->isBusy());
    QVERIFY(page->result() && page->result()->estimated > 0);
    int estimate = -1;
    for (int i = 0; i < page->result()->bins.size(); ++i)
        if (page->result()->bins[i].estimated)
            estimate = i;
    QVERIFY(estimate >= 0);
    bins->setCurrentCell(estimate, 0);
    QVERIFY(!add->isEnabled());
    QCOMPARE(plot->curves().size(), 1);
    QVERIFY(plot->curves().first().dashed);
    capture("estimated");
    tabs->setCurrentIndex(1);
    capture("map");
    auto *mode = page->findChild<QComboBox *>("QMergeMapMode");
    QVERIFY(mode && mode->isVisible() && !mode->visibleRegion().isEmpty());
    mode->setCurrentIndex(1);
    capture("map-coverage");
    tabs->setCurrentIndex(3);
    auto *gaps = page->findChild<QTableWidget *>("QMergeGaps");
    QVERIFY(gaps && gaps->isVisible());
    QCOMPARE(gaps->rowCount(), page->result()->gaps.size());
    QVERIFY(gaps->rowCount() > 0);
    capture("gaps");
    gaps->setCurrentCell(0, 0);
    QTest::keyClick(gaps, Qt::Key_Return);
    QCOMPARE(tabs->currentIndex(), 0);
    QCOMPARE(bins->currentRow(), page->result()->gaps.first().firstBin);
    tabs->setCurrentIndex(2);
    crystals->item(0, 0)->setCheckState(Qt::Unchecked);
    QTRY_VERIFY(!page->isBusy());
    QVERIFY(page->result());
    QCOMPARE(page->result()->usedCrystals, 59);
    capture("crystals");
    tabs->setCurrentIndex(0);
    files->item(1, 0)->setCheckState(Qt::Unchecked);
    QTRY_VERIFY(!page->isBusy());
    QCOMPARE(page->result()->usedCrystals, 29);
    files->item(1, 0)->setCheckState(Qt::Checked);
    QTRY_VERIFY(!page->isBusy());
    page->findChild<QDoubleSpinBox *>("QMergeScale1")->setValue(1.5);
    QTRY_VERIFY(!page->isBusy());
    auto *shift = page->findChild<QCheckBox *>("QMergeShiftEdges");
    QVERIFY(shift && shift->isEnabled() && !shift->isChecked());
    shift->click();
    QTRY_VERIFY(!page->isBusy());
    QVERIFY(page->result() && page->result()->options.shiftEdges);
    auto *assignment = page->findChild<QComboBox *>("QMergeAssignment");
    assignment->setCurrentIndex(1);
    QTRY_VERIFY(!page->isBusy());
    QVERIFY(page->result() && !page->result()->options.shiftEdges && !shift->isEnabled());
    assignment->setCurrentIndex(0);
    QTRY_VERIFY(!page->isBusy());
    QVERIFY(page->result() && page->result()->options.shiftEdges);
    const auto output = temp.filePath("q 合并结果");
    page->exportResult(output);
    QTRY_VERIFY(!page->isBusy());
    QVERIFY2(QFileInfo::exists(output + "/q_merge.h5"), qPrintable(status->text()));
    QVERIFY(QFileInfo::exists(output + "/q_estimated.tsv"));
    QVERIFY(QFileInfo::exists(output + "/q_gaps.tsv"));
    QVERIFY(host.addSample("Sample B"));
    auto *other = qobject_cast<QMergePage *>(pages->currentWidget());
    QVERIFY(other && other != page && !other->result() && !other->hasSources());
    QVERIFY(host.selectSample(0));
    QCOMPARE(pages->currentWidget(), page);
    QCOMPARE(page->result()->usedCrystals, 59);
    QVERIFY2(host.saveProjectAs(project), qPrintable(host.sessionError()));
    const auto book = SampleStore::Book::open(project);
    QCOMPARE(book.workspace["active_module"].toString(), QString("q_merge"));
    QCOMPARE(book.samples.first().state["q_merge"].toObject()["sources"].toArray().size(), 2);
    QVERIFY(!book.samples.last().state.contains("q_merge"));
    QVERIFY(host.close());
    MainWindow reopened;
    reopened.show();
    QVERIFY2(reopened.openSession(project), qPrintable(reopened.sessionError()));
    auto *restored = reopened.findChild<QMergePage *>();
    QVERIFY(restored && restored->isVisible());
    QTRY_VERIFY(!restored->isBusy());
    QVERIFY(restored->result());
    QCOMPARE(restored->result()->usedCrystals, 59);
    QCOMPARE(restored->result()->options.maxGap, 1);
    QVERIFY(restored->result()->options.shiftEdges);
    QCOMPARE(restored->findChild<QDoubleSpinBox *>("QMergeScale1")->value(), 1.5);
    QVERIFY(reopened.close());
    QMergePage quick;
    quick.addPaths({a});
    QVERIFY(quick.isBusy());
    quick.addPaths({b, a});
    QTRY_VERIFY(!quick.isBusy());
    QVERIFY(quick.result());
    QCOMPARE(quick.result()->usedCrystals, 60);

    // Legacy step 8 text carries no q itself. Keep it in the list when it
    // first fails so it can be associated with an angle-specific ROI table.
    const auto text = temp.filePath("edge.txt"), roi = temp.filePath("mapping.tsv");
    FileCommit::writeBytes(text, "Energy Transfer (eV)\tVU-C2_input\tVU-C2_corrected\n1\t5\t2\n2\t6\t3\n");
    FileCommit::writeBytes(roi, "crystal\tq_ave_A^-1\nVU-C2\t2.9\n");
    QMergePage legacy;
    legacy.show();
    legacy.setProjectResults(
        {{"measurements",
          QJsonArray{
              QJsonObject{{"name", "C_K"}, {"last_saved_results", QJsonObject{{"near_edge_text", text}}}}}}});
    auto *projectResults = legacy.findChild<QPushButton *>("QMergeProject");
    QVERIFY(projectResults && projectResults->isEnabled());
    QCOMPARE(projectResults->menu()->actions().size(), 1);
    projectResults->menu()->actions().first()->trigger();
    QTRY_VERIFY(!legacy.isBusy());
    QVERIFY(legacy.hasSources() && !legacy.result());
    auto savedState = legacy.state();
    savedState["sources"] = QJsonArray{QJsonObject{{"path", text}, {"geometry_table", roi}}};
    legacy.restore(savedState);
    QTRY_VERIFY(!legacy.isBusy());
    QVERIFY(legacy.result());
    QCOMPARE(legacy.result()->bins.first().cells.first().measured, 2.);
    auto *resetTable = legacy.findChild<QPushButton *>("QMergeAutoGeometry");
    QVERIFY(resetTable && resetTable->isVisible());
    resetTable->click();
    QTRY_VERIFY(!legacy.isBusy());
    QVERIFY(!legacy.result() && !resetTable->isVisible());
    legacy.findChild<QPushButton *>("QMergeRemove")->click();
    QTRY_VERIFY(!legacy.isBusy());
    QVERIFY(!legacy.hasSources());
}
} // namespace QMergeGuiTests
