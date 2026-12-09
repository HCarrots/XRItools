#include "BondFigures.h"
#include "BondWorkspace.h"
#include "ImagingDialog.h"
#include "ImagingFixture.h"
#include "MainWindow.h"
#include "PlotStyle.h"
#include "RoiDetectionDialog.h"
#include "RoiDialog.h"
#include "ScientificPlot.h"
#include "SpectroscopyDialog.h"
#include "SpectralMaskDialog.h"
#include "SpectrumFixture.h"
#include "SpectrumPlot.h"
#include "SpectrumProcessing.h"
#include "UiLanguage.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QGlyphRun>
#include <QGraphicsView>
#include <QGroupBox>
#include <QImageReader>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QTextLayout>
#include <QToolButton>
#include <QTranslator>
#include <QTreeWidget>
#include <QWheelEvent>
#include <QtTest>
#include <algorithm>
#include <cmath>
#include <type_traits>

class GuiTests : public QObject {
    Q_OBJECT

    template <typename Control>
    static void chooseWorkflowFile(Control *control, const QString &path, double seconds = 0.) {
        const bool native = !QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        QElapsedTimer deadline;
        deadline.start();
        QPointer<QFileDialog> activePicker;
        QTimer driveDialogs;
        connect(&driveDialogs, &QTimer::timeout, control, [&] {
            auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!modal)
                return;
            if (deadline.hasExpired(5000)) {
                modal->reject();
            } else if (auto *period = qobject_cast<QInputDialog *>(modal)) {
                period->setDoubleValue(seconds);
                period->accept();
            } else if (auto *picker = qobject_cast<QFileDialog *>(modal)) {
                if (activePicker != picker) {
                    activePicker = picker;
                    const QFileInfo file(path);
                    picker->setDirectory(file.absolutePath());
                    picker->selectFile(file.fileName());
                    if (auto *name = picker->findChild<QLineEdit *>("fileNameEdit"))
                        name->setText(file.fileName());
                    return;
                }
                QMetaObject::invokeMethod(picker, "accept");
            } else {
                modal->reject();
            }
        });
        driveDialogs.start(20);
        if constexpr (std::is_same_v<Control, QAction>)
            control->trigger();
        else
            control->click();
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, !native);
    }

  private slots:
    void spectroscopyPlotZoomAndSave() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        SpectrumPlot spectrum(nullptr, SpectrumPlot::Style::Spectroscopy);
        spectrum.setCurves({{"Signal", {0., 1., 2., 3., 4.}, {4., 2., 3., 1., 5.}}}, "Spectrum");
        ScientificPlot detector;
        DataSlice data;
        data.path = "/detector";
        data.width = 64;
        data.height = 32;
        data.xAxis = 1;
        data.yAxis = 0;
        data.minimum = 0.;
        data.maximum = 94.;
        data.finiteCount = data.width * data.height;
        for (int y = 0; y < data.height; ++y)
            for (int x = 0; x < data.width; ++x)
                data.values.append(x + y);
        detector.setData(data);
        for (auto *plot : {static_cast<QWidget *>(&spectrum), static_cast<QWidget *>(&detector)}) {
            plot->resize(640, 480);
            plot->show();
            QCoreApplication::processEvents();
            const auto original = plot->grab().toImage();
            QTest::mousePress(plot, Qt::LeftButton, Qt::NoModifier, QPoint(390, 302));
            QTest::mouseMove(plot, QPoint(155, 175));
            QTest::mouseRelease(plot, Qt::LeftButton, Qt::NoModifier, QPoint(155, 175));
            QVERIFY(plot->grab().toImage() != original);
            const auto filename = temp.filePath(plot == &spectrum ? "spectrum.png" : "detector.png");
            bool invoked = false;
            QTimer::singleShot(0, plot, [&] {
                if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
                    if (auto *action = menu->findChild<QAction *>("SavePlotImage"); action && action->isEnabled()) {
                        invoked = true;
                        chooseWorkflowFile(action, filename);
                    }
                    menu->close();
                }
            });
            const QPoint point(240, 230);
            QContextMenuEvent menu(QContextMenuEvent::Mouse, point, plot->mapToGlobal(point));
            QApplication::sendEvent(plot, &menu);
            QVERIFY(invoked);
            const QImage saved(filename);
            QVERIFY(!saved.isNull());
            QCOMPARE(saved.size(), plot->grab().size());
            QTest::mouseDClick(plot, Qt::LeftButton, Qt::NoModifier, QPoint(200, 210));
            QCOMPARE(plot->grab().toImage(), original);
            plot->hide();
        }
        detector.setRoiSelectionEnabled(true);
        detector.show();
        QSignalSpy rectangles(&detector, &ScientificPlot::rectangleSelected);
        QTest::mousePress(&detector, Qt::LeftButton, Qt::NoModifier, QPoint(155, 175));
        QTest::mouseRelease(&detector, Qt::LeftButton, Qt::NoModifier, QPoint(390, 302));
        QCOMPARE(rectangles.size(), 1);
    }

    void interfaceTheme() {
        const auto familiesFor = [](const QString &text) {
            QTextLayout layout(text, qApp->font());
            layout.beginLayout();
            layout.createLine().setLineWidth(1000);
            layout.endLayout();
            QStringList families;
            for (const auto &run : layout.glyphRuns())
                families.append(run.rawFont().familyName());
            families.removeDuplicates();
            return families;
        };
        QCOMPARE(familiesFor(QStringLiteral("Ab123")), QStringList{QStringLiteral("Noto Sans")});
        QCOMPARE(familiesFor(QStringLiteral("开始扫描")), QStringList{QStringLiteral("Source Han Sans CN")});
        QVERIFY(qApp->palette().color(QPalette::Active, QPalette::Highlight) == QColor("#175aa9"));
        QVERIFY(qApp->palette().color(QPalette::Disabled, QPalette::ButtonText) == QColor("#656f79"));

        const QScopedPointer<QPushButton> start(WorkflowUi::button("play", "Start\nScan", UiTheme::Tone::Ready));
        QCOMPARE(start->text(), QStringLiteral("Start Scan"));
        QVERIFY(!start->icon().isNull());
        QCOMPARE(start->property("xriTone").toString(), QStringLiteral("ready"));
        start->setEnabled(false);
        QVERIFY(!start->isEnabled());
        QPushButton direct("Stop\nCalculation");
        direct.ensurePolished();
        QCOMPARE(direct.text(), QStringLiteral("Stop Calculation"));

        QMessageBox warning(QMessageBox::Warning, "Warning", "Confirm input", QMessageBox::Yes | QMessageBox::No);
        warning.show();
        QCOMPARE(warning.property("xriTone").toString(), QStringLiteral("warning"));
        QCOMPARE(warning.button(QMessageBox::Yes)->property("xriTone").toString(), QStringLiteral("warning"));
        QMessageBox error(QMessageBox::Critical, "Error", "Read failed", QMessageBox::Ok);
        error.show();
        QCOMPARE(error.property("xriTone").toString(), QStringLiteral("stop"));
        QLabel status;
        UiTheme::setStatus(&status, QStringLiteral("读取失败"), UiTheme::Tone::Error);
        QVERIFY(status.text().startsWith(QStringLiteral("报错")));
    }
    void bilingualUi() {
        const QString key = "ui/language";
        QSettings settings;
        const auto previous = settings.value(key);
        settings.remove(key);
        {
            QTemporaryDir temp;
            const auto file = QFileInfo(SpectrumFixture::create(temp.path(), true)).canonicalFilePath();
            QStringList restartArguments;
            int launches = 0;
            bool allowRestart = false;
            MainWindow chinese(nullptr, [&](const QStringList &arguments) {
                ++launches;
                restartArguments = arguments;
                return allowRestart && UiLanguage::savePreference(arguments.value(1));
            });
            chinese.show();
            auto *menu = chinese.findChild<QMenu *>("LanguageMenu");
            auto *english = chinese.findChild<QAction *>("Language_en");
            auto *simplified = chinese.findChild<QAction *>("Language_zh_CN");
            QVERIFY(menu && english && simplified);
            QCOMPARE(menu->title(), QStringLiteral("语言(&L)"));
            chinese.openFile(file);
            chinese.selectPath("/entry/data/D_LAMBDA");
            chinese.setSliceIndex(0, 1);
            QVERIFY(chinese.isReading());
            QTimer::singleShot(0, [] {
                if (auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                    message->accept();
            });
            english->trigger();
            QCOMPARE(launches, 0);
            QVERIFY(simplified->isChecked());
            QTRY_VERIFY(!chinese.isReading());
            QTimer::singleShot(0, [] {
                if (auto *message = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                    message->accept();
            });
            english->trigger();
            QCOMPARE(launches, 1);
            QVERIFY(simplified->isChecked() && chinese.isVisible());
            QVERIFY(!QSettings().contains(key));
            allowRestart = true;
            english->trigger();
            QCOMPARE(launches, 2);
            QVERIFY(!chinese.isVisible());
            QCOMPARE(QSettings().value(key).toString(), QStringLiteral("en"));
            QCOMPARE(restartArguments, (QStringList{"--language", "en", "--dataset", "/entry/data/D_LAMBDA",
                                                    "--frame", "1", "--", file}));
        }
        QTranslator translator;
        const bool nonNative = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
        const auto restoreDialogs = qScopeGuard([nonNative] {
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nonNative);
        });
        UiLanguage::configure(*qApp, "en", translator);
        {
            int launches = 0;
            MainWindow english(nullptr, [&](const QStringList &arguments) {
                ++launches;
                return arguments == QStringList{"--language", "zh_CN"} && UiLanguage::savePreference(arguments[1]);
            });
            QCOMPARE(english.findChild<QMenu *>("FileMenu")->title(), QStringLiteral("&File"));
            QCOMPARE(english.findChild<QMenu *>("LanguageMenu")->title(), QStringLiteral("&Language"));
            auto *roiMenu = english.findChild<QMenu *>("RoiMenu");
            QVERIFY(roiMenu);
            QCOMPARE(roiMenu->title(), QStringLiteral("&ROI"));
            QCOMPARE(english.findChild<QMenu *>("AnalysisMenu")->title(), QStringLiteral("&Analysis"));
            QCOMPARE(english.findChild<QAction *>("SelectCrystalRois")->text(), QStringLiteral("Manual ROI"));
            QCOMPARE(english.findChild<QAction *>("DetectSpotRois")->text(), QStringLiteral("Detect ROIs"));
            QVERIFY(english.findChild<QAction *>("Language_en")->isChecked());
            auto *spectroscopy = english.openSpectroscopy()->findChild<QTabWidget *>("SpectroscopySteps");
            auto *imaging = english.openImaging()->findChild<QTabWidget *>("ImagingSteps");
            auto *bond = english.openBondImaging()->findChild<QTabWidget *>("BondSteps");
            QVERIFY(spectroscopy && imaging && bond);
            for (auto tabs : {spectroscopy, imaging, bond}) {
                const auto tools = tabs->cornerWidget()->findChildren<QPushButton *>();
                QVERIFY(tools.size() >= 2);
                QCOMPARE(tools[0]->text(), QStringLiteral("Load existing configuration…"));
                QCOMPARE(tools[1]->text(), QStringLiteral("Save current configuration…"));
            }
            QCOMPARE(spectroscopy->tabText(1), QStringLiteral("2 Masks and Spectral Discrimination"));
            QCOMPARE(spectroscopy->tabText(3), QStringLiteral("4 XRS and I0"));
            QCOMPARE(imaging->tabText(2), QStringLiteral("3 Input and Calibration Checks"));
            QCOMPARE(bond->tabText(1), QStringLiteral("2 Calibration and Crystals"));
            QCOMPARE(bond->tabText(2), QStringLiteral("3 Binning by Crystal"));
            QCOMPARE(bond->count(), 5);
            QCOMPARE(bond->tabText(3), QStringLiteral("4 4D Result and Voxel Spectra"));
            QCOMPARE(bond->tabText(4), QStringLiteral("5 3D Results"));
            RoiDetectionDialog masks({});
            QCOMPARE(masks.windowTitle(), QStringLiteral("Automatic Spot ROI Detection"));
            CrystalRois rois;
            QString error;
            QVERIFY(!rois.restore("{}", {}, &error));
            QCOMPARE(error, QStringLiteral("This is not a supported XRI ROI scheme."));
            auto *chinese = english.findChild<QAction *>("Language_zh_CN");
            chinese->trigger();
            QCOMPARE(launches, 1);
            QCOMPARE(QSettings().value(key).toString(), QStringLiteral("zh_CN"));
        }
        QCoreApplication::removeTranslator(&translator);
        QTranslator chineseTranslator;
        UiLanguage::configure(*qApp, "zh_CN", chineseTranslator);
        MainWindow chineseAgain;
        QCOMPARE(chineseAgain.findChild<QMenu *>("FileMenu")->title(), QStringLiteral("文件(&F)"));
        QVERIFY(chineseAgain.findChild<QAction *>("Language_zh_CN")->isChecked());
        QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        QCOMPARE(buttons.button(QDialogButtonBox::Ok)->text(), QStringLiteral("确定"));
        QCOMPARE(buttons.button(QDialogButtonBox::Cancel)->text(), QStringLiteral("取消"));
        QFileDialog fileDialog;
        fileDialog.setOption(QFileDialog::DontUseNativeDialog);
        QVERIFY(fileDialog.findChild<QLabel *>("fileNameLabel")->text().contains(QStringLiteral("文件名")));
        QCoreApplication::removeTranslator(&chineseTranslator);
        if (previous.isValid())
            settings.setValue(key, previous);
        else
            settings.remove(key);
    }
    void automaticSpotRoi() {
        const auto source = qEnvironmentVariable("XRI_ROI_ML_TEST_FILE");
        const auto python = qEnvironmentVariable("XRI_ROI_ML_PYTHON");
        const auto weights = qEnvironmentVariable("XRI_ROI_ML_WEIGHTS");
        if (source.isEmpty() || python.isEmpty() || weights.isEmpty())
            QSKIP("Optional Mask R-CNN inference requires a scan, Python environment and weights");
        MainWindow window;
        window.show();
        window.openFile(source);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        auto action = window.findChild<QAction *>("DetectSpotRois");
        QVERIFY(action);
        action->trigger();
        auto run = window.findChild<QPushButton *>("RunSpotRoiDetection");
        auto exportButton = window.findChild<QPushButton *>("ExportSpotRoiDetection");
        auto pythonEdit = window.findChild<QLineEdit *>("SpotRoiPython");
        auto weightsEdit = window.findChild<QLineEdit *>("SpotRoiWeights");
        auto results = window.findChild<QTableWidget *>("SpotRoiResults");
        auto status = window.findChild<QLabel *>("SpotRoiStatus");
        QVERIFY(run && exportButton && pythonEdit && weightsEdit && results && status);
        QVERIFY(run->isEnabled() && !exportButton->isEnabled());
        pythonEdit->setText(python);
        weightsEdit->setText(weights);
        run->click();
        QTRY_VERIFY_WITH_TIMEOUT(run->isEnabled(), 60000);
        QVERIFY2(exportButton->isEnabled(), qPrintable(status->text()));
        QVERIFY(results->rowCount() > 0);
        QVERIFY(results->item(0, 4)->text().toInt() >= 8);
        QVERIFY(results->item(0, 5)->text().toDouble() > 0.);
        const auto screenshot = qEnvironmentVariable("XRI_ROI_ML_SCREENSHOT");
        if (!screenshot.isEmpty())
            QVERIFY(run->window()->grab().save(screenshot));
        auto *match = window.findChild<QPushButton *>("MatchCurrentSpotRois");
        QVERIFY(match && match->isEnabled());
        match->click();
        auto *back = window.findChild<QPushButton *>("ReturnToSpotRoiResults");
        QVERIFY(back && back->isVisible() && !QApplication::activeModalWidget());
        back->click();
        QVERIFY(results->isVisible() && results->rowCount() > 0);
        QTemporaryDir other;
        window.openFile(SpectrumFixture::create(other.path(), true));
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        action->trigger();
        QCOMPARE(results->rowCount(), 0);
        QVERIFY(run->isEnabled() && !exportButton->isEnabled() && !match->isEnabled());
    }
    void roiInferenceScriptResource() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath(QStringLiteral("roi_maskrcnn.py"));
        QVERIFY(QFile::copy(QStringLiteral(":/scripts/roi_maskrcnn.py"), path));
        QFile script(path);
        QVERIFY(script.open(QIODevice::ReadOnly));
        const auto contents = script.readAll();
        QVERIFY(contents.contains("maskrcnn"));
        QVERIFY(contents.contains("infer"));
    }
    void matchSavedSpotRois() {
        QTemporaryDir temp;
        const auto source = SpectrumFixture::create(temp.path(), true);
        auto spot = [](int id, int x, int y, const QJsonArray &runs) {
            return QJsonObject{{"id", id}, {"centroid_xy", QJsonArray{x, y}}, {"mask_runs", runs}};
        };
        const auto report = QJsonDocument(QJsonObject{
            {"schema", "xri.roi.maskrcnn.result.v1"}, {"source", source},
            {"detector", "D_LAMBDA"}, {"shape_yx", QJsonArray{8, 8}},
            {"spots", QJsonArray{spot(1, 1, 1, QJsonArray{QJsonArray{9, 1}, QJsonArray{18, 1}}),
                                 spot(2, 5, 5, QJsonArray{QJsonValue(QJsonArray{45, 2})}),
                                 spot(3, 6, 5, QJsonArray{QJsonValue(QJsonArray{46, 1})})}}}).toJson();
        QFile detection(temp.filePath("detected.json"));
        QVERIFY(detection.open(QIODevice::WriteOnly));
        QCOMPARE(detection.write(report), report.size());
        detection.close();
        const auto output = temp.filePath("shared.roi.json");
        RoiDetectionDialog dialog(source);
        dialog.show();
        auto action = dialog.findChild<QPushButton *>("MatchSavedSpotRois");
        QVERIFY(action && action->isEnabled());
        auto pickFile = [&](QPushButton *button, const QString &path) {
            const bool nonNative = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
            QTimer driveDialog;
            QElapsedTimer deadline;
            deadline.start();
            bool selected = false;
            connect(&driveDialog, &QTimer::timeout, &dialog, [&] {
                auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!modal)
                    return;
                auto *picker = qobject_cast<QFileDialog *>(modal);
                if (!picker || deadline.hasExpired(5000)) {
                    modal->reject();
                } else if (selected) {
                    QMetaObject::invokeMethod(picker, "accept");
                } else {
                    const QFileInfo file(path);
                    picker->setDirectory(file.absolutePath());
                    picker->selectFile(file.fileName());
                    if (auto *name = picker->findChild<QLineEdit *>("fileNameEdit"))
                        name->setText(file.fileName());
                    selected = true;
                }
            });
            driveDialog.start(20);
            button->click();
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nonNative);
            return selected;
        };
        QVERIFY(pickFile(action, detection.fileName()));
        auto *table = dialog.findChild<QTableWidget *>("SpotRoiCrystalMatches");
        auto *save = dialog.findChild<QPushButton *>("SaveMatchedSpotRois");
        auto *load = dialog.findChild<QPushButton *>("LoadSpotRoiBaseline");
        auto *view = dialog.findChild<QGraphicsView *>("SpotRoiMaskView");
        auto *candidates = dialog.findChild<QComboBox *>("OverlappingSpotCandidates");
        QVERIFY(table && save && load && view && candidates);
        QVERIFY(table->isVisible() && !QApplication::activeModalWidget());
        QVERIFY(table->item(0, 2)->text().isEmpty() && !save->isEnabled());
        QVERIFY(pickFile(load, temp.filePath("test.roi.json")));
        QVERIFY(!save->isEnabled() && table->item(1, 2)->text().isEmpty());
        table->selectRow(0);
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, view->mapFromScene(6.5, 5.5));
        QVERIFY(candidates->isVisible());
        QCOMPARE(candidates->count(), 2);
        const int candidateIndex = candidates->findText(QStringLiteral("光斑 3"));
        QVERIFY(candidateIndex >= 0);
        candidates->setCurrentIndex(candidateIndex);
        QVERIFY(QMetaObject::invokeMethod(candidates, "activated", Q_ARG(int, candidateIndex)));
        QVERIFY(!candidates->isVisible());
        table->selectRow(1);
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, view->mapFromScene(1.5, 1.5));
        QCOMPARE(table->item(0, 2)->text(), QStringLiteral("3"));
        QCOMPARE(table->item(1, 2)->text(), QStringLiteral("1"));
        QVERIFY(save->isEnabled() && pickFile(save, output));
        QVERIFY(action->isVisible());
        QFile saved(output);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        CrystalRois scheme;
        QString error;
        QVERIFY2(scheme.restore(saved.readAll(), {{8, 8}, {6, 6}}, &error), qPrintable(error));
        QCOMPARE(scheme.items()[0].mask, (QVector<QPoint>{{6, 5}}));
        QCOMPARE(scheme.items()[1].mask, (QVector<QPoint>{{1, 1}, {2, 2}}));
        QCOMPARE(scheme.items()[60].rect, QRect(1, 1, 2, 2));
        QVERIFY(scheme.items()[60].mask.isEmpty());
    }
    void workflowConfigurationTools() {
        QTemporaryDir temp;
        const auto elastic = SpectrumFixture::create(temp.path(), true);
        const auto scan = SpectrumFixture::create(temp.path(), false);
        const auto reverse = SpectrumFixture::create(temp.path(), false, true);
        const auto roiPath = temp.filePath("test.roi.json");
        const auto configPath = temp.filePath("spectroscopy.config.json");
        SpectroscopyDialog spectrum(elastic);
        spectrum.show();
        QVERIFY(spectrum.loadRois(roiPath));
        auto groups = spectrum.findChild<QTableWidget *>("SpectroscopyEdgeGroups");
        auto nextStep = spectrum.findChild<QPushButton *>("NextSpectrumStep");
        auto newGroup = spectrum.findChild<QPushButton *>("AddSpectroscopyEdgeGroup");
        auto tabs = spectrum.findChild<QTabWidget *>("SpectroscopySteps");
        QVERIFY(tabs);
        auto measureCompton = tabs->widget(0)->findChild<QCheckBox *>("MeasureCompton");
        auto advanced = tabs->widget(0)->findChild<QWidget *>("SpectroscopyAdvancedInputs");
        QVERIFY(advanced);
        auto advancedToggle = advanced->findChild<QToolButton *>();
        QVERIFY(advancedToggle && !advancedToggle->isChecked());
        auto enableHf = tabs->widget(6)->findChild<QCheckBox *>("EnableBackground_hf_core");
        auto hfTable = tabs->widget(0)->findChild<QLineEdit *>("BackgroundHfTable");
        auto composition = tabs->widget(0)->findChild<QLineEdit *>("BackgroundHfComposition");
        auto hfShells = tabs->widget(0)->findChild<QLineEdit *>("BackgroundHfShells");
        auto chooseHfShells = tabs->widget(0)->findChild<QPushButton *>("ChooseSpectrumHfShells");
        auto restoreHfTable = tabs->widget(0)->findChild<QPushButton *>("RestoreDefaultHfTable");
        QVERIFY(hfTable && composition && hfShells && chooseHfShells && restoreHfTable && measureCompton && enableHf);
        QVERIFY(!tabs->widget(6)->findChild<QLineEdit *>("BackgroundHfShells"));
        QVERIFY(!tabs->widget(6)->findChild<QLineEdit *>("BackgroundHfTable"));
        QVERIFY(!tabs->widget(6)->findChild<QLineEdit *>("BackgroundHfComposition"));
        QVERIFY(hfTable->text().isEmpty() && !chooseHfShells->isEnabled());
        QVERIFY(groups && nextStep && newGroup && !nextStep->isEnabled());
        auto chooseGroup = [&](const QString &symbol, const QString &edge, bool duplicate = false) {
            bool ok = false;
            QTimer::singleShot(0, &spectrum, [&] {
                auto picker = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!picker)
                    return;
                auto atom = picker->findChild<QComboBox *>("NewEdgeGroupElement");
                auto shell = picker->findChild<QComboBox *>("NewEdgeGroupShell");
                auto name = picker->findChild<QLabel *>("NewEdgeGroupName");
                auto buttons = picker->findChild<QDialogButtonBox *>();
                if (atom && shell && name && buttons) {
                    auto create = buttons->button(QDialogButtonBox::Ok);
                    const bool initiallyDisabled = !create->isEnabled();
                    atom->setCurrentText(symbol);
                    const bool requiresShell = !create->isEnabled();
                    shell->setCurrentText(edge);
                    const auto expected = symbol + '_' + edge;
                    ok = initiallyDisabled && requiresShell &&
                         (duplicate ? !create->isEnabled() && name->text().startsWith(expected)
                                    : create->isEnabled() && name->text() == expected);
                    if (ok && !duplicate) {
                        const auto images = qEnvironmentVariable("XRI_SPECTROSCOPY_SCREENSHOTS");
                        if (!images.isEmpty() && expected == "Ni_L3")
                            ok = picker->grab().save(images + "/new-edge-group.png");
                        create->click();
                        return;
                    }
                }
                picker->reject();
            });
            newGroup->click();
            return ok;
        };
        spectrum.runStep(0);
        QVERIFY(!spectrum.isBusy() && !spectrum.hasCalibration());
        QVERIFY(chooseGroup("O", "K"));
        QCOMPARE(groups->item(0, 0)->text(), QStringLiteral("O_K"));
        QCOMPARE(hfShells->text(), QStringLiteral("O:K"));
        QVERIFY(chooseGroup("O", "K", true));
        QCOMPARE(groups->rowCount(), 1);
        QVERIFY(nextStep->isEnabled());
        QVERIFY(!measureCompton->isChecked() && !tabs->isTabEnabled(5));
        QVERIFY(!measureCompton->isVisible());
        advancedToggle->click();
        QVERIFY(measureCompton->isVisible());
        QVERIFY(!composition->isEnabled() && !hfTable->isEnabled() && !chooseHfShells->isEnabled());
        measureCompton->click();
        QVERIFY(tabs->isTabEnabled(5) && composition->isEnabled() && hfTable->isEnabled());
        QVERIFY(chooseHfShells->isEnabled() && enableHf->isChecked());
        enableHf->setChecked(false);
        composition->setText("C:1, O:2");
        bool usedBundledTable = false;
        QTimer::singleShot(0, &spectrum, [&] {
            auto picker = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!picker)
                return;
            if (auto choices = picker->findChild<QListWidget *>("SpectroscopyHfShellChoices")) {
                bool carbon = false, oxygen = false;
                for (int i = 0; i < choices->count(); ++i) {
                    auto item = choices->item(i);
                    const auto key = item->data(Qt::UserRole).toString();
                    if (key == "C:1") {
                        carbon = item->text().contains("284.7");
                        item->setCheckState(Qt::Checked);
                    }
                    if (key == "O:1") {
                        oxygen = item->text().contains("543.1") && item->checkState() == Qt::Checked;
                        item->setCheckState(Qt::Unchecked);
                    }
                }
                usedBundledTable = carbon && oxygen && picker->windowTitle().contains("O_K");
            }
            picker->done(usedBundledTable ? QDialog::Accepted : QDialog::Rejected);
        });
        chooseHfShells->click();
        QVERIFY(usedBundledTable);
        QCOMPARE(hfShells->text(), QStringLiteral("C:1"));
        auto scans = spectrum.findChild<QListWidget *>("XrsFiles");
        auto addScans = spectrum.findChild<QPushButton *>("AddSpectrumScans");
        QVERIFY(scans && addScans);
        spectrum.setAvailableFiles({scan, elastic, reverse, scan, temp.filePath("4_grid_scan_20261106000000_1.nxs")});
        auto chooseScanAction = [&](const QString &name, bool fromList, const QStringList &selection = {}) {
            QElapsedTimer elapsed;
            elapsed.start();
            bool actionChosen = false, pickerAccepted = selection.isEmpty();
            QTimer drive;
            connect(&drive, &QTimer::timeout, &spectrum, [&] {
                if (auto *picker = qobject_cast<QDialog *>(QApplication::activeModalWidget()); picker != &spectrum &&
                    picker && picker->objectName() == "SpectrumBrowserScanPicker") {
                    auto *list = picker->findChild<QListWidget *>("BrowserSpectrumScans");
                    auto *add = picker->findChild<QPushButton *>("AddSelectedBrowserScans");
                    if (!actionChosen || elapsed.hasExpired(4000) || !list || !add || list->count() != 3 ||
                        add->isEnabled()) {
                        picker->reject();
                        return;
                    }
                    for (int i = 0; i < list->count(); ++i)
                        list->item(i)->setSelected(selection.contains(list->item(i)->data(Qt::UserRole).toString()));
                    pickerAccepted = list->selectedItems().size() == selection.size() && add->isEnabled();
                    if (pickerAccepted)
                        add->click();
                    else
                        picker->reject();
                    return;
                }
                auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                if (!menu)
                    return;
                if (elapsed.hasExpired(4000)) {
                    menu->close();
                    return;
                }
                for (auto *action : menu->actions()) {
                    if (action->objectName() == name && action->isEnabled()) {
                        actionChosen = true;
                        QTimer::singleShot(0, menu, [menu, action] {
                            menu->setActiveAction(action);
                            QTest::keyClick(menu, Qt::Key_Return);
                        });
                        return;
                    }
                }
                if (!selection.isEmpty() && !menu->actions().isEmpty() && menu->actions().first()->menu()) {
                    menu->setActiveAction(menu->actions().first());
                    QTest::keyClick(menu, Qt::Key_Right);
                } else {
                    menu->close();
                }
            });
            drive.start(20);
            if (fromList) {
                const auto point = scans->count() ? scans->visualItemRect(scans->item(0)).center() : QPoint(5, 5);
                QContextMenuEvent event(QContextMenuEvent::Mouse, point, scans->viewport()->mapToGlobal(point));
                QApplication::sendEvent(scans->viewport(), &event);
            } else {
                addScans->click();
            }
            return actionChosen && pickerAccepted;
        };
        QVERIFY(chooseScanAction("ChooseBrowserSpectrumScans", false, {scan, reverse}));
        QCOMPARE(scans->count(), 2);
        QCOMPARE(scans->item(0)->checkState(), Qt::Checked);
        QCOMPARE(scans->item(1)->checkState(), Qt::Checked);
        scans->selectAll();
        QVERIFY(chooseScanAction("UncheckSelectedSpectrumScans", true));
        QCOMPARE(groups->item(0, 1)->text(), QStringLiteral("0 / 2"));
        QVERIFY(chooseScanAction("CheckSelectedSpectrumScans", true));
        QCOMPARE(groups->item(0, 1)->text(), QStringLiteral("2 / 2"));
        scans->item(1)->setCheckState(Qt::Unchecked);
        spectrum.findChild<QComboBox *>("ElasticEnergy")->setEditText("/entry/energy_custom");
        spectrum.findChild<QDoubleSpinBox *>("GlitchDropPercent")->setValue(7.5);
        spectrum.findChild<QTableWidget *>("RoiCorrections")->item(0, 1)->setText("2");
        spectrum.findChild<QLineEdit *>("BackgroundWindows_polynomial")->setText("0:1,9:10");
        spectrum.findChild<QComboBox *>("BackgroundScope")->setCurrentIndex(1);
        spectrum.findChild<QLineEdit *>("BackgroundProtectedWindows")->setText("4:6");
        spectrum.findChild<QDoubleSpinBox *>("CorrectedEnergyMinimum")->setValue(2);
        spectrum.findChild<QCheckBox *>("NormalizeComptonNearEdge")->setChecked(true);
        QVERIFY(chooseGroup("Ni", "L3"));
        QCOMPARE(scans->count(), 0);
        QCOMPARE(hfShells->text(), QStringLiteral("Ni:L3"));
        composition->setText("Ni:1, O:2");
        bool linkedNickel = false;
        QTimer::singleShot(0, &spectrum, [&] {
            auto picker = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!picker)
                return;
            if (auto choices = picker->findChild<QListWidget *>("SpectroscopyHfShellChoices")) {
                for (int i = 0; i < choices->count(); ++i) {
                    const auto item = choices->item(i);
                    if (item->checkState() == Qt::Checked)
                        linkedNickel = item->data(Qt::UserRole).toString() == "Ni:3" && item->text().contains("L23");
                }
            }
            picker->accept();
        });
        chooseHfShells->click();
        QVERIFY(linkedNickel);
        QCOMPARE(hfShells->text(), QStringLiteral("Ni:L3"));
        hfShells->setText("O:1");
        const auto customHfTable = temp.filePath("custom-profiles.dat");
        hfTable->setText(customHfTable);
        QVERIFY(restoreHfTable->isEnabled());
        restoreHfTable->click();
        QVERIFY(hfTable->text().isEmpty());
        hfTable->setText(customHfTable);
        QVERIFY(chooseScanAction("ChooseBrowserSpectrumScans", true, {reverse}));
        spectrum.findChild<QDoubleSpinBox *>("GlitchDropPercent")->setValue(3.5);
        spectrum.findChild<QLineEdit *>("BackgroundWindows_polynomial")->setText("4:8");
        spectrum.findChild<QTableWidget *>("RoiCorrections")->item(0, 1)->setText("4");
        QCOMPARE(groups->item(1, 0)->text(), QStringLiteral("Ni_L3"));
        QCOMPARE(groups->item(1, 1)->text(), QStringLiteral("1 / 1"));
        measureCompton->click();
        QVERIFY(!measureCompton->isChecked() && !tabs->isTabEnabled(5));
        groups->setCurrentCell(0, 0);
        QVERIFY(measureCompton->isChecked() && !tabs->isTabEnabled(5) && !enableHf->isChecked());
        QCOMPARE(scans->count(), 2);
        QCOMPARE(groups->item(0, 1)->text(), QStringLiteral("1 / 2"));
        const auto screenshots = qEnvironmentVariable("XRI_SPECTROSCOPY_SCREENSHOTS");
        if (!screenshots.isEmpty())
            QVERIFY(spectrum.grab().save(screenshots + "/spectroscopy-edge-groups.png"));
        auto save = tabs->cornerWidget()->findChild<QPushButton *>("SaveSpectrumConfig");
        QVERIFY(save && save->isVisible() && !save->icon().isNull());
        chooseWorkflowFile(save, configPath);
        QVERIFY2(QFileInfo::exists(configPath), qPrintable(spectrum.statusText()));
        spectrum.selectStep(1);
        QVERIFY(!save->isVisible());

        SpectroscopyDialog restored;
        restored.show();
        auto import = restored.findChild<QPushButton *>("ImportSpectrumConfig");
        QVERIFY(import && import->isVisible() && !import->icon().isNull());
        chooseWorkflowFile(import, configPath);
        QCOMPARE(restored.findChild<QLineEdit *>("ElasticFile")->text(), elastic);
        QCOMPARE(restored.findChild<QLineEdit *>("SpectrumRoiScheme")->text(), roiPath);
        auto restoredScans = restored.findChild<QListWidget *>("XrsFiles");
        QCOMPARE(restoredScans->count(), 2);
        QCOMPARE(restoredScans->item(0)->data(Qt::UserRole).toString(), scan);
        QCOMPARE(restoredScans->item(1)->data(Qt::UserRole).toString(), reverse);
        QCOMPARE(restoredScans->item(0)->checkState(), Qt::Checked);
        QCOMPARE(restoredScans->item(1)->checkState(), Qt::Unchecked);
        QCOMPARE(restored.findChild<QComboBox *>("ElasticEnergy")->currentText(), QStringLiteral("/entry/energy_custom"));
        QCOMPARE(restored.findChild<QDoubleSpinBox *>("GlitchDropPercent")->value(), 7.5);
        QCOMPARE(restored.findChild<QTableWidget *>("RoiCorrections")->item(0, 1)->text(), QStringLiteral("2"));
        QCOMPARE(restored.findChild<QLineEdit *>("BackgroundWindows_polynomial")->text(), QStringLiteral("0:1,9:10"));
        QCOMPARE(restored.findChild<QComboBox *>("BackgroundScope")->currentIndex(), 1);
        QCOMPARE(restored.findChild<QLineEdit *>("BackgroundProtectedWindows")->text(), QStringLiteral("4:6"));
        QCOMPARE(restored.findChild<QDoubleSpinBox *>("CorrectedEnergyMinimum")->value(), 2.);
        auto *normalize = restored.findChild<QCheckBox *>("NormalizeComptonNearEdge");
        auto *restoredMeasureCompton = restored.findChild<QCheckBox *>("MeasureCompton");
        QVERIFY(restoredMeasureCompton && restoredMeasureCompton->isChecked());
        QVERIFY(!restored.findChild<QCheckBox *>("EnableBackground_hf_core")->isChecked());
        QVERIFY(normalize->isChecked());
        auto restoredGroups = restored.findChild<QTableWidget *>("SpectroscopyEdgeGroups");
        QCOMPARE(restoredGroups->rowCount(), 2);
        QCOMPARE(restoredGroups->currentRow(), 0);
        QCOMPARE(restored.findChild<QLineEdit *>("BackgroundHfComposition")->text(), QStringLiteral("C:1, O:2"));
        QCOMPARE(restored.findChild<QLineEdit *>("BackgroundHfShells")->text(), QStringLiteral("C:1"));
        QVERIFY(restored.findChild<QLineEdit *>("BackgroundHfTable")->text().isEmpty());
        restoredGroups->setCurrentCell(1, 0);
        QVERIFY(!restoredMeasureCompton->isChecked());
        QCOMPARE(restored.findChild<QLineEdit *>("BackgroundHfComposition")->text(), QStringLiteral("Ni:1, O:2"));
        QCOMPARE(restored.findChild<QLineEdit *>("BackgroundHfShells")->text(), QStringLiteral("O:1"));
        QCOMPARE(restored.findChild<QLineEdit *>("BackgroundHfTable")->text(), customHfTable);
        QCOMPARE(restoredScans->count(), 1);
        QCOMPARE(restoredScans->item(0)->data(Qt::UserRole).toString(), reverse);
        QCOMPARE(restored.findChild<QDoubleSpinBox *>("GlitchDropPercent")->value(), 3.5);
        QCOMPARE(restored.findChild<QLineEdit *>("BackgroundWindows_polynomial")->text(), QStringLiteral("4:8"));
        QCOMPARE(restored.findChild<QTableWidget *>("RoiCorrections")->item(0, 1)->text(), QStringLiteral("4"));
        restoredGroups->setCurrentCell(0, 0);
        QFile config(configPath);
        QVERIFY(config.open(QIODevice::ReadOnly));
        const auto grouped = QJsonDocument::fromJson(config.readAll()).object();
        config.close();
        QCOMPARE(grouped.value("version").toInt(), 4);
        const auto groupRecords = grouped.value("groups").toArray();
        QCOMPARE(groupRecords.at(0).toObject().value("target_edge").toObject().value("element").toString(),
                 QStringLiteral("O"));
        QCOMPARE(groupRecords.at(1).toObject().value("target_edge").toObject().value("shell").toString(),
                 QStringLiteral("L3"));
        const auto resavedPath = temp.filePath("restored-group-targets.config.json");
        QVERIFY(restored.saveConfiguration(resavedPath));
        QFile resaved(resavedPath);
        QVERIFY(resaved.open(QIODevice::ReadOnly));
        const auto resavedGroups = QJsonDocument::fromJson(resaved.readAll()).object().value("groups").toArray();
        QCOMPARE(resavedGroups.at(1).toObject().value("target_edge"), groupRecords.at(1).toObject().value("target_edge"));
        auto oldGroup = groupRecords.at(1).toObject();
        auto oldTarget = oldGroup.value("target_edge").toObject();
        auto oldParameters = oldGroup.value("parameters").toObject();
        oldTarget.remove("subtraction_initialized");
        oldParameters["background_hf_shells"] = "";
        oldGroup["target_edge"] = oldTarget;
        oldGroup["parameters"] = oldParameters;
        auto oldScheme = grouped;
        oldScheme["groups"] = QJsonArray{groupRecords.at(0), oldGroup};
        oldScheme["active_group_id"] = oldGroup.value("id");
        QVERIFY(config.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QVERIFY(config.write(QJsonDocument(oldScheme).toJson()) > 0);
        config.close();
        QVERIFY(restored.importConfiguration(configPath));
        auto restoredShells = restored.findChild<QLineEdit *>("BackgroundHfShells");
        QCOMPARE(restoredShells->text(), QStringLiteral("Ni:L3"));
        restoredShells->clear();
        const auto clearedPath = temp.filePath("cleared-shells.config.json");
        QVERIFY(restored.saveConfiguration(clearedPath));
        QVERIFY(restored.importConfiguration(clearedPath));
        QVERIFY(restoredShells->text().isEmpty());
        auto legacy = groupRecords.first().toObject();
        legacy["schema"] = "xri-spectroscopy-config";
        legacy["version"] = 1;
        auto parameters = legacy.value("parameters").toObject();
        parameters.remove("compton_measured");
        parameters.remove("normalize_near_edge_by_scan_count");
        parameters.remove("background_scope");
        parameters.remove("background_protected_ev");
        parameters.remove("hf_table");
        parameters["background_enable_linear"] = false;
        parameters["low_q_linear_windows"] = parameters.take("background_windows_polynomial");
        for (const auto *key : {"background_enable_polynomial", "background_polynomial_order",
                                "result_smoothing_enabled", "result_smoothing_window_points", "result_smoothing_order"})
            parameters.remove(key);
        parameters["background_source"] = 1;
        legacy["parameters"] = parameters;
        QVERIFY(config.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QVERIFY(config.write(QJsonDocument(legacy).toJson()) > 0);
        config.close();
        QVERIFY(restored.importConfiguration(configPath));
        QCOMPARE(restoredGroups->rowCount(), 1);
        QVERIFY(restoredMeasureCompton->isChecked());
        QVERIFY(restored.findChild<QLineEdit *>("BackgroundHfTable")->text().isEmpty());
        QVERIFY(!normalize->isChecked());
        QVERIFY(!restored.findChild<QCheckBox *>("EnableBackground_polynomial")->isChecked());
        QCOMPARE(restored.findChild<QLineEdit *>("BackgroundWindows_polynomial")->text(), QStringLiteral("0:1,9:10"));
        QCOMPARE(restored.findChild<QSpinBox *>("BackgroundPolynomialOrder")->value(), 1);
        QVERIFY(!restored.findChild<QCheckBox *>("CompareSmoothedSpectrum")->isChecked());
        QCOMPARE(restored.findChild<QComboBox *>("BackgroundScope")->currentIndex(), 0);
        QVERIFY(!restored.importConfiguration(roiPath));
        QCOMPARE(restoredScans->count(), 2);
    }

    void typedIxsScanGroups() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto elastic = SpectrumFixture::create(temp.path(), true);
        const auto xrs = SpectrumFixture::create(temp.path(), false);
        const auto plasmon = SpectrumFixture::create(temp.path(), false, true);
        SpectroscopyDialog spectrum(elastic);
        spectrum.show();
        QVERIFY(spectrum.loadRois(temp.filePath("test.roi.json")));
        auto *panel = spectrum.findChild<QGroupBox *>("IxsScanGroups");
        auto *createGroup = spectrum.findChild<QPushButton *>("AddSpectroscopyEdgeGroup");
        auto *groups = spectrum.findChild<QTableWidget *>("SpectroscopyEdgeGroups");
        auto *pages = spectrum.findChild<QTabWidget *>("SpectroscopySteps");
        auto *scans = spectrum.findChild<QListWidget *>("XrsFiles");
        auto *compton = spectrum.findChild<QCheckBox *>("MeasureCompton");
        auto *next = spectrum.findChild<QPushButton *>("NextSpectrumStep");
        auto *step = spectrum.findChild<QDoubleSpinBox *>("SpectrumEnergyStep");
        QVERIFY(panel && createGroup && groups && pages && scans && compton && next && step);
        QCOMPARE(panel->title(), QStringLiteral("IXS 扫描"));

        const auto newGroup = [&](const QString &kind, const QString &name) {
            bool accepted = false;
            QTimer::singleShot(0, &spectrum, [&] {
                auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                auto *type = dialog->findChild<QComboBox *>("NewScanGroupType");
                auto *element = dialog->findChild<QComboBox *>("NewEdgeGroupElement");
                auto *title = dialog->findChild<QLineEdit *>("NewScanGroupName");
                auto *buttons = dialog->findChild<QDialogButtonBox *>();
                if (type && element && title && buttons && type->findText(kind) >= 0) {
                    type->setCurrentText(kind);
                    title->setText(name);
                    auto *confirm = buttons->button(QDialogButtonBox::Ok);
                    if (!element->isVisible() && title->isVisible() && confirm->isEnabled()) {
                        accepted = true;
                        confirm->click();
                        return;
                    }
                }
                dialog->reject();
            });
            createGroup->click();
            return accepted;
        };

        QVERIFY(spectrum.addEdgeGroup("O", "K"));
        spectrum.addScans({xrs});
        compton->setChecked(true);
        QVERIFY(pages->isTabVisible(5) && pages->isTabVisible(7));
        QVERIFY(newGroup(QStringLiteral("等离激元"), "Plasmon A"));
        QCOMPARE(groups->item(1, 3)->text(), QStringLiteral("等离激元"));
        QCOMPARE(scans->count(), 0);
        QVERIFY(!compton->isChecked());
        for (int page = 5; page <= 7; ++page)
            QVERIFY(!pages->isTabVisible(page));
        QCOMPARE(pages->tabText(3), QStringLiteral("4 IXS 与 I0"));
        spectrum.addScans({plasmon, plasmon});
        QCOMPARE(scans->count(), 1);
        for (int job : {0, 1, 2}) {
            spectrum.runStep(job);
            QTRY_VERIFY_WITH_TIMEOUT(!spectrum.isBusy(), 10000);
        }
        QVERIFY2(spectrum.hasResult(), qPrintable(spectrum.statusText()));
        const auto *extracted = spectrum.findChild<QComboBox *>("ExtractedXrsScan");
        QVERIFY(extracted);
        QCOMPARE(extracted->count(), 1);
        QCOMPARE(extracted->itemText(0), QFileInfo(plasmon).fileName());
        QCOMPARE(pages->currentIndex(), 4);
        QVERIFY(!next->isVisible());

        spectrum.selectStep(0);
        QVERIFY(newGroup(QStringLiteral("声子"), "Phonon A"));
        spectrum.addScans({xrs});
        QCOMPARE(step->value(), .001);
        QVERIFY(newGroup(QStringLiteral("其他 IXS"), "Other A"));
        spectrum.addScans({plasmon});
        auto configPath = temp.filePath("mixed.json");
        QVERIFY(spectrum.saveConfiguration(configPath));
        QFile configFile(configPath);
        QVERIFY(configFile.open(QIODevice::ReadOnly));
        const auto config = QJsonDocument::fromJson(configFile.readAll()).object();
        QCOMPARE(config.value("version").toInt(), 4);
        const auto savedGroups = config.value("groups").toArray();
        QCOMPARE(savedGroups.size(), 4);
        for (int i = 0; i < savedGroups.size(); ++i) {
            const auto group = savedGroups.at(i).toObject();
            QCOMPARE(group.value("scan_type").toString(), QStringList({"xrs", "plasmon", "phonon", "other_ixs"}).at(i));
            QCOMPARE(group.contains("target_edge"), i == 0);
        }
        SpectroscopyDialog restored;
        QVERIFY(restored.importConfiguration(configPath));
        auto *restoredGroups = restored.findChild<QTableWidget *>("SpectroscopyEdgeGroups");
        auto *restoredScans = restored.findChild<QListWidget *>("XrsFiles");
        auto *restoredPages = restored.findChild<QTabWidget *>("SpectroscopySteps");
        auto *restoredCompton = restored.findChild<QCheckBox *>("MeasureCompton");
        QVERIFY(restoredGroups && restoredScans && restoredPages && restoredCompton);
        QCOMPARE(restoredGroups->currentRow(), 3);
        QCOMPARE(restoredScans->item(0)->data(Qt::UserRole).toString(), plasmon);
        restoredGroups->setCurrentCell(0, 0);
        QCOMPARE(restoredScans->count(), 1);
        QCOMPARE(restoredScans->item(0)->data(Qt::UserRole).toString(), xrs);
        QCOMPARE(restoredPages->tabText(3), QStringLiteral("4 XRS 与 I0"));
        QVERIFY(restoredPages->isTabVisible(5) && restoredPages->isTabVisible(7) && restoredCompton->isChecked());
    }

    void workspaceSaving() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QString key = "workspace/root";
        QSettings settings;
        const auto previous = settings.value(key);
        const auto restore = qScopeGuard([&] {
            if (previous.isValid())
                settings.setValue(key, previous);
            else
                settings.remove(key);
            settings.sync();
        });
        settings.remove(key);
        settings.sync();

        MainWindow window;
        window.show();
        const auto config = ImagingFixture::create(temp.filePath("data"), false, false, false, true);
        auto imaging = window.openImaging();
        imaging->applyConfiguration(config);
        auto ixs = window.openBondImaging();
        auto directConfig = config;
        directConfig["direct"] = QJsonObject{{"geometry_source", "reference"}, {"analyzer_kev", 1.},
                                               {"validate_against_reference", false}};
        ixs->applyConfiguration(directConfig);
        auto select = window.findChild<QAction *>("SpecifyWorkspace");
        const auto chineseFolder = QStringLiteral("中文工作区");
        QVERIFY(select && QDir(temp.path()).mkdir(chineseFolder));
        const QDir workspace(temp.filePath(chineseFolder));
        chooseWorkflowFile(select, workspace.path());
        QCOMPARE(WorkspacePaths::root(), workspace.canonicalPath());
        QCOMPARE(imaging->findChild<QLabel *>("ImagingWorkspaceOutput")->text(),
                 QDir::toNativeSeparators(workspace.filePath("imaging/results")));

        const auto source = SpectrumFixture::create(temp.path(), true);
        const auto elastic = temp.filePath(QStringLiteral("弹性扫描.nxs"));
        QVERIFY(QFile::copy(source, elastic));
        const auto scan = SpectrumFixture::create(temp.path(), false);
        RoiDialog editor(elastic, "Workspace test", &window, false);
        QTRY_VERIFY_WITH_TIMEOUT(!editor.isLoading(), 10000);
        QVERIFY(editor.loadFrom(temp.filePath("test.roi.json")));
        auto saveRoi = editor.findChild<QPushButton *>("SaveCrystalRois");
        QVERIFY(saveRoi);
        saveRoi->click();
        const auto savedRoi = editor.currentSchemePath();
        QVERIFY(QFileInfo(savedRoi).isFile());
        saveRoi->click();
        QCOMPARE(QDir(workspace.filePath("ROI/config")).entryList({"*.roi.json"}, QDir::Files).size(), 2);
        QVERIFY(QDir(workspace.filePath("ROI/results")).exists());
        const auto name = WorkspacePaths::newPath(WorkspacePaths::Workflow::Roi, WorkspacePaths::Kind::Result,
                                                    QStringLiteral("中文/样品 A 42.nxs"), "spots.json");
        QVERIFY(QFileInfo(name).fileName().startsWith(QStringLiteral("样品_A_42_spots_")));

        window.openFile(elastic);
        QCOMPARE(window.currentFile(), QFileInfo(elastic).canonicalFilePath());
        window.selectPath("/entry/data/D_LAMBDA");
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QVERIFY(!window.currentData().values.isEmpty());
        auto spectrum = window.openSpectroscopy();
        QVERIFY(spectrum->loadRois(savedRoi));
        QVERIFY(spectrum->addEdgeGroup("O", "K"));
        spectrum->findChild<QLineEdit *>("SpectroscopySampleName")->setText(QStringLiteral("中文样品 A"));
        spectrum->addScans({scan});
        spectrum->findChild<QPushButton *>("SaveSpectrumConfig")->click();
        const auto savedPlans = QDir(workspace.filePath("spectroscopy/config")).entryList({"*.config.json"}, QDir::Files);
        QCOMPARE(savedPlans.size(), 1);
        QVERIFY(savedPlans.first().startsWith(QStringLiteral("中文样品_A_spectroscopy_groups_")));
        for (int step : {0, 1, 2}) {
            spectrum->runStep(step);
            QTRY_VERIFY_WITH_TIMEOUT(!spectrum->isBusy(), 10000);
        }
        QVERIFY2(spectrum->hasResult(), qPrintable(spectrum->statusText()));
        spectrum->findChild<QPushButton *>("SaveSpectrum")->click();
        const QDir spectra(workspace.filePath("spectroscopy/results"));
        const auto spectraRuns = spectra.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        QCOMPARE(spectraRuns.size(), 1);
        QVERIFY(spectraRuns.first().startsWith(QStringLiteral("中文样品_A_O_K_raw_")));
        QVERIFY(QFileInfo(spectra.filePath(spectraRuns.first() + "/spectrum_data.txt")).isFile());
        spectrum->findChild<QLineEdit *>("SpectroscopySampleName")->clear();
        spectrum->findChild<QPushButton *>("SaveSpectrum")->click();
        const auto hasRun = [&](const QString &prefix) {
            const auto names = spectra.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
            return std::any_of(names.cbegin(), names.cend(), [&](const auto &name) { return name.startsWith(prefix); });
        };
        QVERIFY(hasRun(QStringLiteral("弹性扫描_O_K_raw_")));
        spectrum->findChild<QLineEdit *>("ElasticFile")->setText(source);
        QVERIFY(spectrum->loadRois(savedRoi));
        for (int step : {-1, 0, 1, 2}) {
            spectrum->runStep(step);
            QTRY_VERIFY_WITH_TIMEOUT(!spectrum->isBusy(), 10000);
        }
        QVERIFY2(spectrum->hasResult(), qPrintable(spectrum->statusText()));
        spectrum->findChild<QPushButton *>("SaveSpectrum")->click();
        QVERIFY(hasRun(QStringLiteral("1_O_K_raw_")));
        QCOMPARE(spectra.entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 3);

        window.openImaging(0);
        auto *saveImaging = imaging->findChild<QPushButton *>("SaveImagingConfig");
        saveImaging->click();
        saveImaging->click();
        const QDir imagingConfigs(workspace.filePath("imaging/config"));
        const auto configs = imagingConfigs.entryList({"*.config.json"}, QDir::Files);
        QCOMPARE(configs.size(), 2);
        QFile first(imagingConfigs.filePath(configs[0])), second(imagingConfigs.filePath(configs[1]));
        QVERIFY(first.open(QIODevice::ReadOnly) && second.open(QIODevice::ReadOnly));
        const auto initialConfig = first.readAll();
        QCOMPARE(initialConfig, second.readAll());
        QVERIFY(!QJsonDocument::fromJson(initialConfig).object()["runtime"].toObject().contains("output_dir"));
        first.close();
        second.close();
        imaging->start();
        QTRY_VERIFY_WITH_TIMEOUT(!imaging->isBusy(), 15000);
        QVERIFY2(imaging->hasResult(), qPrintable(imaging->statusText()));
        QCOMPARE(QFileInfo(imaging->result().directory).absolutePath(), workspace.filePath("imaging/results"));
        QVERIFY(QFileInfo(QDir(imaging->result().directory).filePath("reconstruction.h5")).isFile());
        QVERIFY(!QFileInfo::exists(temp.filePath("data/output")));
        window.openImaging(0);
        saveImaging->click();
        auto updated = imagingConfigs.entryList({"*.config.json"}, QDir::Files);
        QCOMPARE(updated.size(), 3);
        for (const auto &name : configs)
            updated.removeOne(name);
        const auto updatedConfig = ConfigDoc::load(imagingConfigs.filePath(updated.first())).payload;
        QCOMPARE(updatedConfig["last_saved_results"].toObject()["reconstruction"].toString(),
                 imaging->result().directory);

        window.openBondImaging();
        ixs->findChild<QPushButton *>("SaveBondConfig")->click();
        QCOMPARE(QDir(workspace.filePath("ixs/config")).entryList({"*.config.json"}, QDir::Files).size(), 1);
        for (const auto *button : {"CheckBondInputs", "CalibrateBondGeometry", "ContinueBondGeometry",
                                  "BinBondCrystals", "SaveBondVolume"}) {
            auto control = ixs->findChild<QPushButton *>(button);
            QVERIFY(control && control->isVisible() && control->isEnabled());
            control->click();
            QTRY_VERIFY_WITH_TIMEOUT(!ixs->isBusy(), 10000);
        }
        const QDir volumes(workspace.filePath("ixs/results"));
        const auto files = volumes.entryList({"*.h5"}, QDir::Files);
        QCOMPARE(files.size(), 1);
        QCOMPARE(BondImaging::loadV2(volumes.filePath(files.first())).axes[0].size(), 2);
        QCOMPARE(ixs->findChild<QLineEdit *>("BondOutput")->text(), volumes.filePath(files.first()));
    }

    void saveOverwriteConfirmation() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto path = temp.filePath("existing.json");
        FileCommit::writeBytes(path, "{}");
        const bool nonNative = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        const auto restore = qScopeGuard([nonNative] { QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nonNative); });
        QWidget window;
        window.show();
        const auto ask = [&](SavePaths::Existing policy, QMessageBox::Icon icon) {
            QPointer<QFileDialog> chooser;
            QElapsedTimer deadline;
            deadline.start();
            QTimer respond;
            bool correctPrompt = false;
            connect(&respond, &QTimer::timeout, &window, [&] {
                auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!modal)
                    return;
                if (deadline.hasExpired(5000)) {
                    modal->reject();
                } else if (auto *picker = qobject_cast<QFileDialog *>(modal)) {
                    if (chooser != picker) {
                        chooser = picker;
                        QTimer::singleShot(0, picker, [picker] { QMetaObject::invokeMethod(picker, "accept"); });
                    } else if (correctPrompt) {
                        picker->reject();
                    }
                } else if (auto *prompt = qobject_cast<QMessageBox *>(modal)) {
                    correctPrompt = prompt->icon() == icon ||
                                    (policy == SavePaths::Existing::Confirm && prompt->icon() == QMessageBox::Warning);
                    if (policy == SavePaths::Existing::Confirm) {
                        correctPrompt &= prompt->button(QMessageBox::Yes) && prompt->button(QMessageBox::No);
                        prompt->done(QMessageBox::No);
                    } else {
                        correctPrompt &= !prompt->button(QMessageBox::Yes);
                        prompt->accept();
                    }
                }
            });
            respond.start(20);
            const auto selected = SavePaths::manualFile(&window, "Save", "JSON (*.json)", path, "json", policy);
            return correctPrompt && selected.isEmpty();
        };
        // Qt uses a question for replacement. Result collisions go straight to an error.
        QVERIFY(ask(SavePaths::Existing::Confirm, QMessageBox::Question));
        QVERIFY(ask(SavePaths::Existing::Reject, QMessageBox::Critical));
    }

    void bondWorkflow() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        auto config = ImagingFixture::create(temp.filePath("scan"), false, true, true, false, false,
                                             true, 2, {1., 2.}, true);
        config["roi"] = QJsonObject{{"label_overrides", QJsonObject{{"1", "VU-A1"}, {"2", "HL-C2"}}}};
        QFile geometry(temp.filePath("geometry.tsv"));
        QVERIFY(geometry.open(QIODevice::WriteOnly));
        QVERIFY(geometry.write("key\tanalyzer_kev\n1_VU-A1\t1\n2_HL-C2\t1.25\n") > 0);
        geometry.close();
        auto input = config["input"].toObject();
        QVERIFY(QFile::remove(input["calibration_nxs"].toString()));
        input["calibration_nxs"] = "";
        config["input"] = input;
        config["direct"] = QJsonObject{{"q_geometry", geometry.fileName()}, {"monitor_normalized", false},
                                       {"splat", "linear"}, {"store_crystals", "subset"}};
        config["reconstruction"] = QJsonObject{{"fit_gains", "legacy ignored"}, {"anchor_roi", ""},
                                               {"nnls_tolerance", -1.}};
        const auto plan = temp.filePath("legacy.config.json");
        ImageUtil::saveJson(plan, config);
        MainWindow window;
        window.resize(1250, 840);
        window.show();
        auto *work = window.openBondImaging();
        auto *source = work->findChild<QComboBox *>("BondGeometrySource");
        auto *magnification = work->findChild<QLineEdit *>("BondMagnification");
        auto *foil = work->findChild<QLineEdit *>("input.calibration_nxs");
        auto *geometrySplit = work->findChild<QSplitter *>("BondGeometrySplitter");
        auto *binSplit = work->findChild<QSplitter *>("BondBinSplitter");
        auto *spacing = work->findChild<QLineEdit *>("BondXStep");
        auto *normalize = work->findChild<QCheckBox *>("BondMonitorNormalized");
        QVERIFY(source && magnification && foil && geometrySplit && binSplit && spacing && normalize);
        QCOMPARE(geometrySplit->orientation(), Qt::Horizontal);
        QCOMPARE(binSplit->orientation(), Qt::Horizontal);
        QVERIFY(geometrySplit->widget(0)->isAncestorOf(source) && binSplit->widget(0)->isAncestorOf(spacing));
        QCOMPARE(source->count(), 3);
        QCOMPARE(source->currentData().toString(), QStringLiteral("analytic"));
        work->selectStage(BondWorkspace::Calibrate);
        QVERIFY(foil->isVisible() && foil->text().isEmpty());
        auto *tableFile = work->findChild<QLineEdit *>("BondQGeometry");
        auto *foilExposure = work->findChild<QLineEdit *>("acquisition.calibration_exposure_s");
        auto *referenceUse = work->findChild<QComboBox *>("BondReferenceUse");
        auto *referenceStatus = work->findChild<QLabel *>("BondReferenceStatus");
        auto *summary = work->findChild<QLabel *>("BondGeometrySummary");
        auto *energySource = work->findChild<QLabel *>("BondEnergySource");
        auto *moduleTable = work->findChild<QTableWidget *>("BondModuleAngles");
        QVERIFY(tableFile && foilExposure && referenceUse && referenceStatus && summary && energySource &&
                moduleTable);
        QCOMPARE(referenceUse->count(), 3);
        QCOMPARE(moduleTable->rowCount(), 5);
        // Each source reveals only its own settings; the reference file stays put in all three.
        auto *steps = work->findChild<QTabWidget *>("BondSteps");
        QVERIFY(steps);
        const auto visibleEditors = [&] {
            int count = 0;
            for (auto *editor : steps->widget(1)->findChildren<QWidget *>())
                if (editor->isVisible() && (qobject_cast<QLineEdit *>(editor) ||
                                            qobject_cast<QComboBox *>(editor) ||
                                            qobject_cast<QCheckBox *>(editor)))
                    ++count;
            return count;
        };
        QVERIFY(magnification->isVisible() && foil->isVisible());
        QVERIFY(!tableFile->isVisible() && !foilExposure->isVisible());
        QCOMPARE(visibleEditors(), 8);
        source->setCurrentIndex(source->findData("table"));
        QVERIFY(!magnification->isVisible() && tableFile->isVisible() && foil->isVisible());
        QVERIFY(!foilExposure->isVisible());
        QCOMPARE(visibleEditors(), 7);
        source->setCurrentIndex(source->findData("reference"));
        QVERIFY(foil->isVisible() && foilExposure->isVisible());
        QVERIFY(!magnification->isVisible() && !tableFile->isVisible());
        QCOMPARE(visibleEditors(), 6);
        source->setCurrentIndex(source->findData("analytic"));
        QVERIFY(magnification->isVisible() && !foilExposure->isVisible());
        QCOMPARE(visibleEditors(), 8);
        QVERIFY(work->importConfiguration(plan));
        auto *tabs = work->findChild<QTabWidget *>("BondSteps");
        auto *choices = work->findChild<QTableWidget *>("BondSpatialCrystals");
        auto *channels = work->findChild<QTableWidget *>("BondChannelInputs");
        auto *selector = work->findChild<QComboBox *>("BondCrystalChoice");
        auto *previousCrystal = work->findChild<QToolButton *>("PreviousBondCrystal");
        auto *nextCrystal = work->findChild<QToolButton *>("NextBondCrystal");
        auto *voxelSpectrum = work->findChild<SpectrumPlot *>("BondVoxelSpectrum");
        auto *analyzer = work->findChild<QDoubleSpinBox *>("BondAnalyzerReference");
        auto *loss = work->findChild<QCheckBox *>("BondShowEnergyTransfer");
        auto *map = work->findChild<QLabel *>("BondMapInfo");
        auto *mode = work->findChild<QComboBox *>("BondContrastMode");
        QVERIFY(tabs && choices && channels && selector && analyzer && loss && map && mode);
        QVERIFY(previousCrystal && nextCrystal && voxelSpectrum);
        QVERIFY(!work->findChild<QComboBox *>("BondSpectrumChoice"));
        QVERIFY(geometrySplit->widget(1)->isAncestorOf(choices) && binSplit->widget(1)->isAncestorOf(channels));
        auto *actions = work->findChild<QHBoxLayout *>("BondStepActions");
        QVERIFY(actions);
        for (const auto *name : {"CalibrateBondGeometry", "ContinueBondGeometry", "BinBondCrystals"})
            QVERIFY(actions->indexOf(work->findChild<QPushButton *>(name)) >= 0);
        QCOMPARE(tabs->count(), 5);
        auto click = [&](const char *name) {
            auto *button = work->findChild<QPushButton *>(name);
            return button && button->isEnabled() ? (button->click(), true) : false;
        };
        QVERIFY(click("CheckBondInputs"));
        QTRY_VERIFY_WITH_TIMEOUT(!work->isBusy(), 10000);
        QCOMPARE(tabs->currentIndex(), int(BondWorkspace::Calibrate));
        QVERIFY(click("CalibrateBondGeometry"));
        QTRY_VERIFY_WITH_TIMEOUT(!work->isBusy(), 10000);
        QCOMPARE(choices->columnCount(), 8);
        QVERIFY(choices->isColumnHidden(7));
        QCOMPARE(choices->rowCount(), 2);
        QVERIFY(choices->item(0, 1)->text().toDouble() > 103.);
        QCOMPARE(choices->item(1, 1)->text().toDouble(), 81.);
        QVERIFY(summary->text().contains(QStringLiteral("相对")));
        QVERIFY(energySource->text().contains(QStringLiteral("能量零点")));
        QVERIFY(referenceStatus->text().startsWith(QStringLiteral("校验")));
        QVERIFY(!work->findChild<QLineEdit *>("BondDefaultQ"));
        choices->item(1, 6)->setCheckState(Qt::Unchecked);
        auto *estimate = work->findChild<QLabel *>("BondBinMemory");
        QVERIFY(estimate && !estimate->text().isEmpty());
        choices->item(1, 6)->setCheckState(Qt::Checked);
        QVERIFY(click("ContinueBondGeometry"));
        QCOMPARE(tabs->currentIndex(), int(BondWorkspace::Bin));
        QCOMPARE(channels->rowCount(), 2);
        QVERIFY(channels->item(0, 1)->text().isEmpty() && channels->item(0, 2)->text().toDouble() > 0.);
        spacing->setText("0.0625");
        QVERIFY(QMetaObject::invokeMethod(spacing, "editingFinished", Qt::DirectConnection));
        normalize->setChecked(true);
        QVERIFY(click("BinBondCrystals"));
        QTRY_VERIFY_WITH_TIMEOUT(!work->isBusy(), 10000);
        QVERIFY2(work->hasResult(), qPrintable(work->statusText()));
        QCOMPARE(tabs->currentIndex(), int(BondWorkspace::Volume));
        auto *depth = work->findChild<QLabel *>("BondDepthLabel");
        auto *quality = work->findChild<QLabel *>("BondVolumeQuality");
        QVERIFY(depth && depth->text().contains(QStringLiteral("相对深度")));
        QVERIFY(quality && quality->text().contains(QStringLiteral("解析几何")) &&
                quality->text().contains(QStringLiteral("ROI 计数质心")) && quality->text().contains("fwhm_px"));
        QCOMPARE(channels->columnCount(), 4);
        QCOMPARE(channels->rowCount(), 2);
        QCOMPARE(selector->count(), 5);
        QVERIFY(analyzer->isReadOnly());
        QCOMPARE(analyzer->value(), 1.);
        QVERIFY(!previousCrystal->isEnabled() && nextCrystal->isEnabled());
        QVERIFY(!loss->isChecked());
        selector->setCurrentIndex(selector->findData("VU"));
        QCOMPARE(voxelSpectrum->curves().size(), 1);
        QCOMPARE(voxelSpectrum->curves().first().x, (QVector<double>{0., 1000.}));
        selector->setCurrentIndex(selector->findData("all"));
        QCOMPARE(voxelSpectrum->curves().size(), 1);
        QCOMPARE(voxelSpectrum->curves().first().x, (QVector<double>{0., 750.}));
        selector->setCurrentIndex(0);

        auto *spectralPlots = work->findChild<QTabWidget *>("BondSpectralPlots");
        auto *style = work->findChild<QComboBox *>("BondSpectralStyle");
        auto *figure = work->findChild<QWidget *>("BondEnergyPosition");
        auto *xIndex = work->findChild<QSpinBox *>("BondVoxelX");
        auto *from = work->findChild<QDoubleSpinBox *>("BondWaterfallFrom");
        auto *to = work->findChild<QDoubleSpinBox *>("BondWaterfallTo");
        QVERIFY(spectralPlots && style && figure && xIndex && from && to);
        const int layers = xIndex->maximum() + 1;
        QVERIFY(layers > 24);
        spectralPlots->setCurrentWidget(figure);
        QVERIFY(!from->isVisible());
        style->setCurrentIndex(1);
        QVERIFY(from->isVisible() && to->isVisible());
        const auto fullCaption = QStringLiteral("%1 / %1 层").arg(layers);
        QVERIFY(figure->accessibleDescription().contains(fullCaption));

        const double step = .0625;
        const double start = from->minimum() + 3 * step;
        from->setValue(start);
        to->setValue(start + 4 * step);
        QVERIFY(figure->accessibleDescription().contains(QStringLiteral("5 / %1 层").arg(layers)));
        to->setValue(start);
        QVERIFY(figure->accessibleDescription().contains(QStringLiteral("1 / %1 层").arg(layers)));
        QVERIFY(!figure->grab().isNull());
        from->setValue(start + .2 * step);
        to->setValue(start + .4 * step);
        QVERIFY(figure->accessibleDescription().contains(QStringLiteral("没有分箱层")));
        QVERIFY(click("ResetBondWaterfallRange"));
        QVERIFY(figure->accessibleDescription().contains(fullCaption));

        from->setValue(start);
        to->setValue(start + 4 * step);
        selector->setCurrentIndex(selector->findData("all"));
        QVERIFY(figure->accessibleDescription().contains(QStringLiteral("全晶体平均")));
        QVERIFY(figure->accessibleDescription().contains(QStringLiteral("2 / 2 个晶体")));
        QVERIFY(!nextCrystal->isEnabled());
        selector->setCurrentIndex(0);
        loss->setChecked(true);
        xIndex->setValue(1);
        nextCrystal->click();
        QCOMPARE(selector->currentIndex(), 1);
        QCOMPARE(analyzer->value(), 1.25);
        QCOMPARE(xIndex->value(), 1);
        QVERIFY(previousCrystal->isEnabled() && nextCrystal->isEnabled());
        previousCrystal->click();
        QCOMPARE(selector->currentIndex(), 0);
        nextCrystal->click();
        QVERIFY(figure->accessibleDescription().contains(QStringLiteral("5 / %1 层").arg(layers)));
        QVERIFY(click("ResetBondWaterfallRange"));
        QVERIFY(!work->isBusy());
        work->selectStage(BondWorkspace::Results);
        mode->setCurrentIndex(1);
        QVERIFY(map->text().contains("HL-C2") && map->text().contains("Hz/analyser/voxel"));
        auto *figures = work->findChild<QTabWidget *>("BondResultPlots");
        auto *mesh = work->findChild<BondFigures *>("BondIsosurface");
        auto *meshFrom = work->findChild<QDoubleSpinBox *>("BondModelXFrom");
        auto *meshTo = work->findChild<QDoubleSpinBox *>("BondModelXTo");
        auto *meshAxes = work->findChild<QCheckBox *>("BondModelShowAxes");
        QVERIFY(figures && mesh && meshFrom && meshTo && meshAxes);
        figures->setCurrentWidget(mesh);
        QVERIFY(meshFrom->isVisible() && meshTo->isEnabled() && meshAxes->isChecked());
        QVERIFY(click("BuildBondSurface"));
        QTRY_VERIFY_WITH_TIMEOUT(!work->isBusy(), 10000);
        QVERIFY2(mesh->hasMesh(), qPrintable(work->statusText()));
        const auto full = mesh->grab().toImage();
        meshAxes->setChecked(false);
        QVERIFY(mesh->grab().toImage() != full);
        meshTo->setValue(meshFrom->value());
        QVERIFY(mesh->grab().toImage() != full);
        QVERIFY(click("BondModelFullX"));
        QCOMPARE(meshTo->value(), meshTo->maximum());
        meshAxes->setChecked(true);
        QVERIFY(mesh->hasMesh());
        QCOMPARE(mesh->grab().toImage(), full);
        work->selectStage(BondWorkspace::Volume);
        const auto output = temp.filePath("result.h5");
        work->findChild<QLineEdit *>("BondOutput")->setText(output);
        QVERIFY(click("SaveBondVolume"));
        QTRY_VERIFY_WITH_TIMEOUT(!work->isBusy(), 10000);
        QVERIFY(QFile::exists(output));
        const auto loaded = BondImaging::loadV2(output);
        QCOMPARE(loaded.crystals.size(), 2);
        QCOMPARE(loaded.diagnostics["geometry_source"].toString(), QStringLiteral("analytic"));
        QCOMPARE(loaded.diagnostics["x_bin_mm"].toDouble(), .0625);
        QVERIFY(loaded.diagnostics["monitor_normalized"].toBool());
    }

    void bondWaterfallColorsByIntensity() {
        BondFigures figure;
        figure.resize(510, 400);
        figure.setSpectralSection(BondFigures::SpectralStyle::Waterfall, {0., 1., 2., 3.}, {0., 1.},
                                  {{0., 0., 10., 10.}, {0., 0., 10., 10.}},
                                  "eV", "Intensity", "Waterfall", std::nullopt);
        const auto pixels = figure.grab().toImage();
        bool blue = false, red = false;
        for (int y = 0; y < pixels.height(); ++y)
            for (int x = 0; x < pixels.width(); ++x) {
                const auto color = pixels.pixelColor(x, y);
                blue |= color.blue() > color.red() + 65 && color.blue() > color.green() + 55;
                red |= color.red() > color.blue() + 65 && color.red() > color.green() + 55;
            }
        QVERIFY(blue && red);
    }

    void bondMeanProcessing() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        DirectVolume volume;
        volume.axes = {{}, {0., 1.}, {0., 1.}, {0., 1.}};
        for (int i = 0; i < 7; ++i)
            volume.axes[0].append(9.28 + i / 1000.);
        volume.channelCovered.fill(true, 7);
        volume.dwell.fill(1., 28);
        volume.dose = volume.dwell;
        volume.diagnostics = {{"x_bin_mm", 1.}, {"I0_ref", 1.}, {"geometry_source", "analytic"},
                              {"x_coordinate", "relative"}, {"monitor_normalized", false},
                              {"resolution_fwhm_mm_median", QJsonValue{}},
                              {"resolution_fwhm_mm_max", QJsonValue{}},
                              {"units", "Hz/analyser/voxel"}};
        for (const auto &label : {QStringLiteral("VU-A1"), QStringLiteral("VU-A2"), QStringLiteral("HL-C2")}) {
            const int member = int(volume.crystals.size());
            CrystalGeometry crystal;
            crystal.key = crystal.label = label;
            crystal.analyzerKev = 9. + member / 1000.;
            crystal.rowSlope = crystal.mmPerPixel = 1.;
            crystal.fwhmMm = crystal.trajectoryRms = NAN;
            crystal.pixels = {{0, 0}};
            volume.crystals.append(crystal);
            auto &rate = volume.rate.emplaceBack();
            for (int i = 0; i < 7; ++i) {
                const int lossOffset = i - member;
                const int peak = lossOffset == 2 ? 4 + 2 * member : lossOffset == 3 ? 2 : 0;
                rate += QVector<float>(8, float(5 + member + lossOffset + peak));
            }
        }
        const auto file = temp.filePath("mean-spectra.h5");
        const std::atomic_bool stop{false};
        BondImaging::saveV2(file, volume, stop);
        BondWorkspace work(QString{});
        work.openVolume(file);
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QVERIFY(work.hasResult());
        auto *selector = work.findChild<QComboBox *>("BondCrystalChoice");
        auto *background = work.findChild<QLineEdit *>("BondBackground");
        auto *norm = work.findChild<QLineEdit *>("BondAreaNormalization");
        auto *linearLabel = work.findChild<QLabel *>("BondLinearWindowLabel");
        auto *apply = work.findChild<QPushButton *>("ApplyBondSpectralProcessing");
        auto *source = work.findChild<QComboBox *>("BondViewSource");
        auto *spectrum = work.findChild<SpectrumPlot *>("BondVoxelSpectrum");
        QVERIFY(selector && background && norm && linearLabel && apply && source && spectrum);
        for (const auto &group : {QStringLiteral("VU"), QStringLiteral("all")}) {
            selector->setCurrentIndex(selector->findData(group));
            QVERIFY(linearLabel->text().endsWith(" / eV"));
            QCOMPARE(source->currentIndex(), 0);
            const auto raw = spectrum->curves().first().y;
            background->setText("280:281");
            norm->setText("282:283");
            apply->click();
            QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
            QCOMPARE(source->currentIndex(), 1);
            const auto curve = spectrum->curves().last();
            QVERIFY(std::abs(curve.x[2] - 282.) < 1e-9);
            QVERIFY(std::abs(curve.y[0]) < 1e-8 && std::abs(curve.y[1]) < 1e-8);
            const double expected = group == "VU" ? 10. / 7. : 1.5;
            QVERIFY(std::abs(curve.y[2] - expected) < 1e-8);
            QVERIFY(std::abs((curve.y[2] + curve.y[3]) / 2. - 1.) < 1e-8);
            source->setCurrentIndex(0);
            QCOMPARE(spectrum->curves().last().y, raw);
        }
        ProcessedSpectrum wide;
        wide.energyEv = {277., 278., 279., 280., 281., 282., 283., 284., 285., 286.};
        wide.intensityUnit = "a.u.";
        for (const auto &crystal : volume.crystals) {
            wide.crystals.insert(crystal.label, QVector<double>(wide.energyEv.size(), 2.));
            wide.geometry.insert(crystal.label, {3., crystal.analyzerKev, 80.});
        }
        const auto reference = temp.filePath("wide.h5");
        SpectrumProcessing::save(reference, wide);
        auto *mode = work.findChild<QComboBox *>("BondBackgroundMode");
        auto *wideFile = work.findChild<QLineEdit *>("BondWideSpectrum");
        QVERIFY(mode && wideFile);
        mode->setCurrentIndex(1);
        wideFile->setText(reference);
        apply->click();
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QCOMPARE(source->currentIndex(), 1);
        QVERIFY(std::abs(spectrum->curves().last().y[2] - 1.5) < 1e-8);
        work.selectStage(BondWorkspace::Results);
        QCOMPARE(selector->currentIndex(), 0);
    }

    void bondProcessingEnergyWindows() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto file = temp.filePath("loss-windows.h5");
        constexpr double analyzer = 9.;
        const QVector<double> axis{9.28, 9.281, 9.282, 9.283, 9.284};
        const QVector<double> xyz{0., 1.}, sensitivity{1., 1.};
        const QVector<quint64> covered(5, 1);
        QVector<double> rate;
        for (const double value : {2., 3., 8., 7., 6.})
            rate += QVector<double>(8, value);
        {
            ImagingH5 hdf(file, true);
            hdf.write("/entry/bond/intensity", {5, 2, 2, 2}, rate.constData());
            hdf.write("/entry/bond/incident_energy_kev", {5}, axis.constData(), false);
            for (const QString &key : {"x_mm", "y_mm", "z_mm"})
                hdf.write("/entry/bond/" + key, {2}, xyz.constData(), false);
            hdf.write("/entry/bond/x_sensitivity", {2}, sensitivity.constData(), false);
            hdf.writeUInt("/entry/bond/channel_converged", {5}, covered.constData(), false);
            hdf.writeText("/entry/bond/diagnostics_json", QString::fromUtf8(QJsonDocument(
                QJsonObject{{"schema", "XRI.bond.v1"}, {"analyzer_kev", analyzer}}).toJson()));
        }
        BondWorkspace work(QString{});
        work.openVolume(file);
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QVERIFY(work.hasResult());
        auto *loss = work.findChild<QCheckBox *>("BondShowEnergyTransfer");
        auto *background = work.findChild<QLineEdit *>("BondBackground");
        auto *norm = work.findChild<QLineEdit *>("BondAreaNormalization");
        auto *linearLabel = work.findChild<QLabel *>("BondLinearWindowLabel");
        auto *normalizationLabel = work.findChild<QLabel *>("BondNormalizationWindowLabel");
        auto *apply = work.findChild<QPushButton *>("ApplyBondSpectralProcessing");
        auto *source = work.findChild<QComboBox *>("BondViewSource");
        auto *spectrum = work.findChild<SpectrumPlot *>("BondVoxelSpectrum");
        QVERIFY(loss && background && norm && linearLabel && normalizationLabel && apply && source && spectrum);
        background->setText("9.28:9.281, 9.284:9.284");
        loss->setChecked(true);
        QCOMPARE(background->text(), QStringLiteral("9.28:9.281, 9.284:9.284"));
        loss->setChecked(false);
        background->setText("9.28:9.281");
        norm->setText("9.282:9.283");
        loss->setChecked(true);
        QCOMPARE(background->text(), QStringLiteral("280:281"));
        QCOMPARE(norm->text(), QStringLiteral("282:283"));
        QVERIFY(linearLabel->text().endsWith(" / eV") && normalizationLabel->text().endsWith(" / eV"));
        apply->click();
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QCOMPARE(source->currentIndex(), 1);
        QCOMPARE(spectrum->curves().size(), 1);
        const auto processed = spectrum->curves().first().y;
        QVERIFY(std::abs(processed[0]) < 1e-7 && std::abs(processed[1]) < 1e-7);
        QVERIFY(std::abs(processed[2] - 4. / .003) < 1e-7);
        QVERIFY(std::abs(processed[3] - 2. / .003) < 1e-7);
        loss->setChecked(false);
        QCOMPARE(background->text(), QStringLiteral("9.28:9.281"));
        QCOMPARE(norm->text(), QStringLiteral("9.282:9.283"));
        QVERIFY(linearLabel->text().endsWith(" / keV") && normalizationLabel->text().endsWith(" / keV"));
        apply->click();
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QCOMPARE(spectrum->curves().first().y, processed);
    }

    void bondReferenceMaps() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        BondVolume volume;
        constexpr double analyzer = 9.;
        const QVector<double> e{280, 281, 282, 283, 284, 285, 286, 287};
        const QVector<double> matrix{.1, .25, .6, 1, .6, .3, .2, .1};
        const QVector<double> target{.1, .1, .15, .2, .45, 1, .55, .3};
        volume.axes = {{}, {0, 1, 2, 3, 4, 5, 6, 7}, {0, 1, 2, 3, 4, 5}, {0, 1}};
        volume.diagnostics["schema"] = "XRI.bond.v1";
        volume.sensitivity.fill(1., 8);
        volume.converged.fill(true, e.size());
        for (qsizetype i = 0; i < e.size(); ++i) {
            volume.axes[0].append(analyzer + e[i] / 1000.);
            for (int x = 0; x < 8; ++x)
                for (int y = 0; y < 6; ++y)
                    for (int z = 0; z < 2; ++z) {
                        const double coefficient = x == 2 && y > 0 ? -2. : x == 5 && y < 5 ? 2. : 0.;
                        volume.intensity.append(5 + .5 * i + (2 + .1 * y) * matrix[i] + coefficient * target[i]);
                    }
        }
        const auto path = temp.filePath("spectral-volume.h5");
        {
            ImagingH5 hdf(path, true);
            const QVector<quint64> shape{8, 8, 6, 2};
            hdf.write("/entry/bond/intensity", shape, volume.intensity.constData());
            const QStringList names{"incident_energy_kev", "x_mm", "y_mm", "z_mm"};
            for (qsizetype i = 0; i < names.size(); ++i)
                hdf.write("/entry/bond/" + names[i], {shape[i]}, volume.axes[i].constData(), false);
            hdf.write("/entry/bond/x_sensitivity", {8}, volume.sensitivity.constData(), false);
            const QVector<quint64> flags(8, 1);
            hdf.writeUInt("/entry/bond/channel_converged", {8}, flags.constData(), false);
            hdf.writeText("/entry/bond/diagnostics_json", QString::fromUtf8(QJsonDocument(volume.diagnostics).toJson()));
        }
        const auto matrixPath = temp.filePath("matrix.h5"), targetPath = temp.filePath("target.h5");
        ProcessedSpectrum ref;
        ref.energyEv = e;
        ref.intensityUnit = "a.u.";
        ref.crystals = {{"matrix", matrix}};
        SpectrumProcessing::save(matrixPath, ref);
        ref.crystals = {{"target", target}};
        SpectrumProcessing::save(targetPath, ref);

        MainWindow window;
        window.resize(1200, 840);
        window.show();
        auto work = window.openBondImaging();
        work->openVolume(path);
        QTRY_VERIFY_WITH_TIMEOUT(!work->isBusy(), 10000);
        QVERIFY(work->hasResult());
        QVERIFY(work->statusText().contains(QStringLiteral("旧格式")));
        QVERIFY(!work->findChild<QPushButton *>("SaveBondVolume")->isVisible());
        work->selectStage(BondWorkspace::Results);
        auto run = work->findChild<QPushButton *>("FitBondReferenceMaps");
        auto page = work->findChild<QWidget *>("BondReferenceMaps");
        auto figures = work->findChild<QTabWidget *>("BondResultPlots");
        auto split = work->findChild<QSplitter *>("BondResultsSplitter");
        QVERIFY(run && page && figures && split);
        figures->setCurrentWidget(page);
        QVERIFY(run->isVisible());
        QVERIFY(split->widget(0)->isAncestorOf(run) && split->widget(1)->isAncestorOf(page));
        QVERIFY(!work->findChild<QComboBox *>("BondViewSource")->isVisible());
        work->findChild<QLineEdit *>("BondMatrixReference")->setText(matrixPath);
        work->findChild<QLineEdit *>("BondTargetReference")->setText(targetPath);
        work->findChild<QDoubleSpinBox *>("BondReferenceAnalyzer")->setValue(analyzer);
        work->findChild<QDoubleSpinBox *>("BondReferenceThreshold")->setValue(.5);
        run->click();
        QTRY_VERIFY_WITH_TIMEOUT(!work->isBusy(), 10000);
        const auto residual = work->findChild<ScientificPlot *>("BondReferenceMap1");
        const auto coefficient = work->findChild<ScientificPlot *>("BondReferenceMap2");
        const auto spectra = work->findChild<SpectrumPlot *>("BondReferenceSpectra");
        QVERIFY(residual && coefficient && spectra);
        QCOMPARE(coefficient->data().finiteCount, 48u);
        const auto &map = coefficient->data().values;
        QVERIFY(std::abs(map[10] + 2.) < 1e-10 && std::abs(map[13] - 2.) < 1e-10);
        QCOMPARE(map[0], 0.);
        QVERIFY(residual->data().values[13] > .01 && residual->data().values[0] < 1e-20);
        QCOMPARE(spectra->curves().size(), 4);
        const auto dir = qEnvironmentVariable("XRI_BOND_SCREENSHOTS");
        if (!dir.isEmpty()) {
            QVERIFY(QDir().mkpath(dir));
            QVERIFY(work->grab().save(QDir(dir).filePath("reference-fit-four-panel.png")));
        }
    }
    void academicTicks() {
        for (auto range : {QPair<double, double>{0, 4095},
                           {-0.003, 0.007},
                           {9.680, 9.690},
                           {-3e6, 9e6},
                           {1e-9, 8e-9},
                           {1e8, 1e8 + 10}}) {
            auto ticks = PlotStyle::ticks(range.first, range.second);
            QVERIFY(ticks.major.size() >= 3 && ticks.major.size() <= 12);
            QStringList labels;
            double previous = -INFINITY;
            for (double v : ticks.major) {
                QVERIFY(v > previous && v >= range.first - ticks.step * 1e-8 &&
                        v <= range.second + ticks.step * 1e-8);
                auto text = PlotStyle::label(v, ticks);
                QVERIFY(!labels.contains(text));
                QVERIFY(!text.startsWith("-0.000000"));
                labels.append(text);
                previous = v;
            }
            QVERIFY(!ticks.minor.isEmpty());
        }
        auto log = PlotStyle::ticks(-4095, 4095, 5, true);
        QVERIFY(log.major.contains(0) && log.major.contains(-1000) && log.major.contains(1000));
        QVERIFY(log.major.size() <= 12);
        QVERIFY(PlotStyle::ticks(NAN, 1).major.isEmpty());
        QVERIFY(PlotStyle::ticks(1, 1).major.isEmpty());
    }
    void sharedWorkflowNavigation() {
        QTemporaryDir temp;
        auto file = SpectrumFixture::create(temp.path(), true);
        MainWindow window;
        window.show();
        auto stack = window.findChild<QStackedWidget *>("ProcessingWorkspaces");
        QVERIFY(stack);
        auto browser = stack->currentWidget();
        auto *automaticAction = window.findChild<QAction *>("DetectSpotRois");
        auto *manualAction = window.findChild<QAction *>("SelectCrystalRois");
        auto *convertTextRois = window.findChild<QAction *>("ConvertTextRois");
        auto *exportTextRois = window.findChild<QAction *>("ExportTextRois");
        auto *backToBrowser = window.findChild<QToolButton *>("BackToBrowser");
        auto *menuBar = window.menuBar();
        auto *roiMenu = window.findChild<QMenu *>("RoiMenu");
        QVERIFY(automaticAction && manualAction && convertTextRois && exportTextRois && backToBrowser && roiMenu);
        QCOMPARE(roiMenu->title(), QStringLiteral("ROI(&R)"));
        QCOMPARE(manualAction->text(), QStringLiteral("手动选取 ROI"));
        QCOMPARE(automaticAction->text(), QStringLiteral("自动识别 ROI"));
        QVERIFY(menuBar->actions().contains(roiMenu->menuAction()));
        QVERIFY(!menuBar->actions().contains(manualAction) && !menuBar->actions().contains(automaticAction));
        QCOMPARE(roiMenu->actions(), (QList<QAction *>{manualAction, automaticAction, convertTextRois, exportTextRois}));
        QVERIFY(!manualAction->menu() && !automaticAction->menu());
        auto chooseRoi = [&](QAction *action) {
            QTest::mouseClick(menuBar, Qt::LeftButton, Qt::NoModifier,
                              menuBar->actionGeometry(roiMenu->menuAction()).center());
            QTRY_VERIFY(roiMenu->isVisible());
            QTest::mouseClick(roiMenu, Qt::LeftButton, Qt::NoModifier, roiMenu->actionGeometry(action).center());
            QTRY_VERIFY(!roiMenu->isVisible());
        };
        QVERIFY(!automaticAction->isEnabled());
        automaticAction->trigger();
        QCOMPARE(stack->currentWidget(), browser);
        window.openFile(file);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QVERIFY(automaticAction->isEnabled());
        chooseRoi(automaticAction);
        auto *automatic = qobject_cast<RoiDetectionDialog *>(stack->currentWidget());
        QVERIFY(automatic && !automatic->isWindow() && !QApplication::activeModalWidget());
        QVERIFY(!automatic->findChild<QLineEdit *>("SpotRoiSource"));
        auto *sourceStatus = automatic->findChild<QLabel *>("SpotRoiStatus");
        QVERIFY(sourceStatus->text().contains(QFileInfo(file).fileName()));
        QVERIFY(automatic->findChild<QPushButton *>("RunSpotRoiDetection")->isEnabled());
        const auto second = SpectrumFixture::create(temp.path(), false);
        window.openFile(second);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QVERIFY(sourceStatus->text().contains(QFileInfo(second).fileName()));
        auto *files = window.findChild<QTreeWidget *>("BrowserFileTree");
        QVERIFY(files);
        auto *selected = files->currentItem();
        files->setCurrentItem(nullptr);
        QVERIFY(window.currentFile().isEmpty() && !automaticAction->isEnabled());
        files->setCurrentItem(selected);
        QVERIFY(!window.currentFile().isEmpty() && automaticAction->isEnabled());
        window.closeCurrentFile();
        QVERIFY(automaticAction->isEnabled());
        window.closeCurrentFile();
        QVERIFY(!automaticAction->isEnabled());
        QVERIFY(!automatic->findChild<QPushButton *>("RunSpotRoiDetection")->isEnabled());
        window.openFile(file);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QVERIFY(automaticAction->isEnabled());
        chooseRoi(manualAction);
        auto *manual = qobject_cast<RoiDialog *>(stack->currentWidget());
        QVERIFY(manual && !manual->isWindow());
        automaticAction->trigger();
        QCOMPARE(stack->currentWidget(), automatic);
        backToBrowser->click();
        QCOMPARE(stack->currentWidget(), browser);
        auto editor = window.openRoi(file);
        QCOMPARE(editor, manual);
        QTRY_VERIFY_WITH_TIMEOUT(!editor->isLoading(), 10000);
        QVERIFY(editor->imagesReady());
        QVERIFY(editor->loadFrom(temp.path() + "/test.roi.json"));
        auto saved = editor->rois().items()[0].rect;
        editor->findChild<QPushButton *>("ReturnFromRoi")->click();

        auto *analysis = window.findChild<QMenu *>("AnalysisMenu");
        auto *spectrumAction = window.findChild<QAction *>("SpectroscopyStep0");
        auto *imageAction = window.findChild<QAction *>("ImagingStep0");
        auto *bondAction = window.findChild<QAction *>("OpenBondWorkspace");
        QVERIFY(analysis && spectrumAction && imageAction && bondAction);
        QCOMPARE(analysis->actions(), (QList<QAction *>{spectrumAction, imageAction, bondAction}));
        QCOMPARE(spectrumAction->text(), QStringLiteral("谱学"));
        QCOMPARE(imageAction->text(), QStringLiteral("成像"));
        QCOMPARE(bondAction->text(), QStringLiteral("IXS 衬度分析"));
        spectrumAction->trigger();
        auto *spectrum = window.findChild<SpectroscopyDialog *>();
        QVERIFY(spectrum && spectrum->isWindow() && spectrum->isVisible() && !spectrum->isModal());
        spectrum->selectStep(2);
        auto *closeSpectrum = spectrum->findChild<QPushButton *>("CloseWorkflow");
        QVERIFY(closeSpectrum && closeSpectrum->isVisible());
        closeSpectrum->click();
        QVERIFY(!spectrum->isVisible());
        QCOMPARE(window.openSpectroscopy(), spectrum);
        QCOMPARE(spectrum->findChild<QTabWidget *>("SpectroscopySteps")->currentIndex(), 2);
        spectrum->selectStep(0);

        const auto editRoi = [&](QWidget *owner, QPushButton *button) {
            QVERIFY(button && button->isEnabled());
            bool opened = false;
            QTimer::singleShot(0, &window, [&] {
                if (auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                    if (auto *popup = qobject_cast<RoiDialog *>(modal))
                        opened = popup->isWindow() && popup->parentWidget() == owner &&
                                 popup->rois().items()[0].rect == saved;
                    modal->reject();
                }
            });
            button->click();
            QVERIFY(opened);
            QCOMPARE(stack->currentWidget(), browser);
            QVERIFY(owner->isVisible());
        };
        editRoi(spectrum, spectrum->findChild<QPushButton *>("EditSpectrumRoi"));
        imageAction->trigger();
        auto *image = window.findChild<ImagingDialog *>();
        QVERIFY(image && image->isWindow() && image->isVisible() && !image->isModal());
        image->findChild<QLineEdit *>("input.sample_nxs")->setText(file);
        editRoi(image, image->findChild<QPushButton *>("SelectImagingInputRoi"));
        auto roi = image->findChild<QLineEdit *>("input.roi_table");
        QVERIFY(QFileInfo::exists(roi->text()));
        QVERIFY(!image->findChild<QPushButton *>("RunImaging")->isVisible());
        bondAction->trigger();
        auto *bond = window.findChild<BondWorkspace *>();
        QVERIFY(bond && bond->isWindow() && bond->isVisible());
        auto bondSample = bond->findChild<QLineEdit *>("input.sample_nxs");
        auto bondRoi = bond->findChild<QLineEdit *>("input.roi_table");
        auto selectRoi = bond->findChild<QPushButton *>("SelectImagingInputRoi");
        QVERIFY(bondSample && bondRoi && selectRoi);
        bondSample->setText(file);
        editRoi(bond, selectRoi);
        QCOMPARE(bondRoi->text(), roi->text());
        QCOMPARE(stack->currentWidget(), browser);
        QVERIFY(!backToBrowser->isVisible());
        QCOMPARE(window.currentFile(), QFileInfo(file).canonicalFilePath());
        window.close();
        QVERIFY(!spectrum->isVisible() && !image->isVisible() && !bond->isVisible());
    }
    void defaultFoilIsShared() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        QSettings settings;
        const QString key = "workspace/root";
        const auto previous = settings.value(key);
        const auto restore = qScopeGuard([&] { settings.setValue(key, previous); });
        WorkspacePaths::setRoot(temp.path());
        QVERIFY(QDir(temp.path()).mkpath("Data/kapton"));
        QFile foil(temp.filePath("Data/kapton/target_kapton_55.nxs"));
        QVERIFY(foil.open(QIODevice::WriteOnly));
        foil.close();
        MainWindow window;
        auto *imaging = window.openImaging();
        auto *bond = window.openBondImaging();
        const auto expected = QDir(WorkspacePaths::root()).filePath("Data/kapton/target_kapton_55.nxs");
        QCOMPARE(imaging->findChild<QLineEdit *>("input.calibration_nxs")->text(), expected);
        QCOMPARE(imaging->findChild<QLineEdit *>("acquisition.calibration_exposure_s")->text(), QStringLiteral("0.5"));
        QVERIFY(bond->findChild<QLineEdit *>("input.calibration_nxs")->text().isEmpty());
    }

    void packagedFoilWithoutLocalCalibration() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        QSettings settings;
        const QString key = "workspace/root";
        const auto previous = settings.value(key);
        const auto restore = qScopeGuard([&] { settings.setValue(key, previous); });
        WorkspacePaths::setRoot(temp.path());
        MainWindow window;
        auto *imaging = window.openImaging();
        auto *bond = window.openBondImaging();
        const auto foil = imaging->findChild<QLineEdit *>("input.calibration_nxs")->text();
        const auto roi = imaging->findChild<QLineEdit *>("input.roi_table")->text();
        QCOMPARE(QFileInfo(foil).fileName(), QStringLiteral("target_kapton_55.calibration.h5"));
        QCOMPARE(QFileInfo(roi).fileName(), QStringLiteral("target_kapton_55.roi.json"));
        QVERIFY(QFileInfo(foil).isFile() && QFileInfo(roi).isFile());
        QCOMPARE(imaging->findChild<QLineEdit *>("acquisition.calibration_exposure_s")->text(), QStringLiteral("0.5"));
        QCOMPARE(bond->findChild<QLineEdit *>("input.roi_table")->text(), roi);
        QVERIFY(bond->findChild<QLineEdit *>("input.calibration_nxs")->text().isEmpty());
    }

    void exportLegacyRoiFromMenu() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QVector<QSize> sizes{{516, 516}, {256, 256}};
        CrystalRois rois;
        QVERIFY(rois.assign(0, QRect(10, 20, 5, 7), sizes[0]));
        QVERIFY(rois.assignMask(60, {{1, 2}, {2, 2}, {1, 3}}, sizes[1]));
        QFile source(temp.filePath("sample.roi.json"));
        QVERIFY(source.open(QIODevice::WriteOnly));
        const auto json = rois.serialize({}, sizes);
        QCOMPARE(source.write(json), json.size());
        source.close();
        QVERIFY(QDir(temp.path()).mkdir("sample_legacy_roi"));

        QSettings settings;
        const QString sourceKey = "paths/last/roi-schema", outputKey = "paths/last/roi-output";
        const auto lastSource = settings.value(sourceKey), lastOutput = settings.value(outputKey);
        const bool nonNative = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
        const auto restorePreferences = qScopeGuard([&] {
            settings.setValue(sourceKey, lastSource);
            settings.setValue(outputKey, lastOutput);
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nonNative);
        });
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        settings.setValue(sourceKey, temp.path());
        settings.setValue(outputKey, temp.path());
        MainWindow window;
        window.show();
        auto *action = window.findChild<QAction *>("ExportTextRois");
        QVERIFY(action && action->isEnabled());
        bool sawApproximation = false, sawSuccess = false;
        QElapsedTimer deadline;
        deadline.start();
        QTimer driveDialogs;
        connect(&driveDialogs, &QTimer::timeout, &window, [&] {
            auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!modal)
                return;
            if (deadline.hasExpired(5000)) {
                modal->reject();
            } else if (auto *picker = qobject_cast<QFileDialog *>(modal)) {
                if (picker->fileMode() != QFileDialog::Directory)
                    picker->selectFile(QFileInfo(source).fileName());
                QMetaObject::invokeMethod(picker, "accept");
            } else if (auto *message = qobject_cast<QMessageBox *>(modal)) {
                if (auto *confirm = message->button(QMessageBox::Yes)) {
                    sawApproximation = message->detailedText().contains("VD-A1");
                    confirm->click();
                } else {
                    sawSuccess = message->icon() == QMessageBox::Information;
                    message->accept();
                }
            }
        });
        driveDialogs.start(20);
        action->trigger();
        driveDialogs.stop();
        QVERIFY(sawApproximation && sawSuccess);
        QCOMPARE(QDir(temp.filePath("sample_legacy_roi")).entryList(QDir::Files).size(), 0);
        const QDir output(temp.filePath("sample_legacy_roi_2"));
        const auto tables = CrystalRois::exportTextTables(json);
        for (const auto &pair : {qMakePair(QString("roi_lambda.txt"), 0), qMakePair(QString("roi_minipix.txt"), 1)}) {
            QFile exported(output.filePath(pair.first));
            QVERIFY(exported.open(QIODevice::ReadOnly));
            QCOMPARE(exported.readAll(), tables[pair.second]);
        }
    }

    void workflowOverview() {
        auto directory = qEnvironmentVariable("XRI_WORKFLOW_SCREENSHOTS");
        if (directory.isEmpty())
            QSKIP("Optional workflow screenshots not requested");
        auto grid = QFileInfo(qEnvironmentVariable("XRI_TEST_FILE")).canonicalFilePath();
        auto scan = QFileInfo(grid).dir().filePath("14516_scan_20260917142117_1.nxs");
        MainWindow window;
        window.openFiles({scan, grid});
        window.resize(1440, 940);
        window.setSliceIndex(0, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QDir().mkpath(directory);
        auto capture = [&](const QString &name, QWidget &target) {
            QTest::qWait(60);
            QVERIFY(target.grab().save(directory + "/" + name + ".png"));
        };
        capture("browser", window);
        auto roi = window.openRoi(scan);
        QTRY_VERIFY_WITH_TIMEOUT(!roi->isLoading(), 15000);
        QVERIFY(roi->imagesReady());
        capture("roi", window);
        roi->findChild<QCheckBox *>("ShowRoiProfiles")->setChecked(true);
        capture("roi-profiles", window);
        auto spec = window.openSpectroscopy(0);
        spec->findChild<QLineEdit *>("ElasticFile")->setText(scan);
        if (!qEnvironmentVariable("XRI_REAL_ROI").isEmpty()) {
            QVERIFY(spec->loadRois(qEnvironmentVariable("XRI_REAL_ROI")));
            QVERIFY(spec->addEdgeGroup("C", "K"));
            spec->runStep(0);
            QTRY_VERIFY_WITH_TIMEOUT(!spec->isBusy(), 15000);
            QVERIFY(spec->hasCalibration());
        }
        for (int i = 0; i < 5; ++i) {
            spec->selectStep(i);
            capture(QString("spectrum%1").arg(i), *spec);
        }
        auto image = window.openImaging();
        if (!qEnvironmentVariable("XRI_IMAGING_CONFIG").isEmpty())
            QVERIFY(image->importConfiguration(qEnvironmentVariable("XRI_IMAGING_CONFIG")));
        if (!qEnvironmentVariable("XRI_IMAGING_RESULT").isEmpty())
            QVERIFY(image->loadResult(qEnvironmentVariable("XRI_IMAGING_RESULT")));
        const auto imagingSteps = image->findChild<QTabWidget *>("ImagingSteps");
        QVERIFY(imagingSteps);
        for (int i = 0; i < imagingSteps->count(); ++i) {
            image->selectStep(i);
            capture(QString("imaging%1").arg(i), *image);
        }
        auto *bond = window.openBondImaging();
        capture("ixs-contrast", *bond);
    }
    void fixedDataBrowserLayout() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto file = SpectrumFixture::create(temp.path(), true);
        QSettings settings;
        const QString geometryKey = "geometry", splitterKey = "browser/splitterState";
        const auto geometry = settings.value(geometryKey);
        const auto splitterState = settings.value(splitterKey);
        const auto restore = qScopeGuard([&] {
            for (const auto &entry : {qMakePair(geometryKey, geometry), qMakePair(splitterKey, splitterState)}) {
                if (entry.second.isValid())
                    settings.setValue(entry.first, entry.second);
                else
                    settings.remove(entry.first);
            }
        });
        settings.remove(splitterKey);
        MainWindow window;
        window.resize(1320, 800);
        window.show();
        QStringList labels;
        for (auto action : window.menuBar()->actions()) {
            auto label = action->text();
            label.remove(QRegularExpression("\\(&[A-Za-z]\\)"));
            labels.append(label);
        }
        QCOMPARE(labels, QStringList({QString::fromUtf8("文件"), "ROI", QString::fromUtf8("分析"),
                                      QString::fromUtf8("语言"),
                                      QString::fromUtf8("帮助")}));
        auto *stack = window.findChild<QStackedWidget *>("ProcessingWorkspaces");
        auto *browser = window.findChild<QSplitter *>("DataBrowserSplitter");
        auto *tree = window.findChild<QTreeWidget *>("BrowserFileTree");
        auto *reset = window.findChild<QToolButton *>("ResetBrowserPlot");
        auto *stats = window.findChild<QToolButton *>("BrowserStatistics");
        auto *tabs = window.findChild<QTabWidget *>("BrowserModes");
        QVERIFY(stack && browser && tree && reset && stats && tabs);
        QCOMPARE(stack->currentWidget(), browser);
        QCOMPARE(browser->orientation(), Qt::Horizontal);
        QCOMPARE(browser->count(), 2);
        QVERIFY(!browser->childrenCollapsible());
        QVERIFY(browser->widget(0)->isAncestorOf(tree) && tree->isVisible());
        QVERIFY(browser->widget(1)->isAncestorOf(reset) && reset->isVisible());
        QCOMPARE(reset->text(), QStringLiteral("重置视图"));
        QCOMPARE(stats->text(), QStringLiteral("切片统计"));
        QVERIFY(!stats->isEnabled());

        const auto dragDivider = [browser](int delta) {
            auto *handle = browser->handle(1);
            const auto center = handle->rect().center();
            QTest::mousePress(handle, Qt::LeftButton, Qt::NoModifier, center);
            QTest::mouseMove(handle, center + QPoint(delta, 0));
            QTest::mouseRelease(handle, Qt::LeftButton, Qt::NoModifier, center);
        };
        const int initialWidth = browser->sizes().first();
        dragDivider(100);
        QTRY_VERIFY(browser->sizes().first() > initialWidth + 40);
        const int widerWidth = browser->sizes().first();
        dragDivider(-55);
        QTRY_VERIFY(browser->sizes().first() < widerWidth - 20);
        const int selectedWidth = browser->sizes().first();

        window.openSpectroscopy();
        QVERIFY(tree->isVisible());
        window.openFiles({file});
        QCOMPARE(stack->currentWidget(), browser);
        QVERIFY(tree->isVisible());
        QCOMPARE(tree->topLevelItemCount(), 1);
        QCOMPARE(browser->sizes().first(), selectedWidth);
        QVERIFY(!window.isReading() && !stats->isEnabled());
        auto *root = tree->topLevelItem(0);
        QCOMPARE(root->childCount(), 0);
        QVERIFY(!root->isExpanded());
        root->setExpanded(true);
        QTRY_VERIFY(root->childCount() > 0);
        QVERIFY(window.currentData().values.isEmpty() && !stats->isEnabled());
        window.selectPath("/entry/data/D_LAMBDA");
        QTRY_VERIFY(!window.isReading());
        QVERIFY(stats->isEnabled());
        QString statistics;
        QTimer::singleShot(0, &window, [&] {
            if (auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                statistics = message->text();
                message->accept();
            }
        });
        stats->click();
        QVERIFY(statistics.contains(QStringLiteral("总和")));
        tabs->setCurrentIndex(1);
        QVERIFY(!reset->isVisible());
        window.close();
        MainWindow reopened;
        reopened.resize(window.size());
        reopened.show();
        QTRY_COMPARE(reopened.findChild<QSplitter *>("DataBrowserSplitter")->sizes().first(), selectedWidth);
    }
    void multipleBrowserFiles() {
        auto grid = QFileInfo(qEnvironmentVariable("XRI_TEST_FILE")).canonicalFilePath();
        auto scan = QFileInfo(grid).dir().filePath("14516_scan_20260917142117_1.nxs");
        if (grid.isEmpty() || !QFileInfo::exists(scan))
            QSKIP("Real browser files unavailable");
        MainWindow window;
        window.show();
        window.openFile(grid);
        window.selectPath("/entry/data/D_LAMBDA");
        window.setSliceIndex(0, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().sum, 5274719.);
        window.openFile(scan);
        QVERIFY(window.currentData().values.isEmpty());
        window.selectPath("/entry/data/D_LAMBDA");
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.openedFiles().size(), 2);
        QCOMPARE(window.currentData().sum, 37754.);
        auto tree = window.findChild<QTreeWidget *>("BrowserFileTree");
        QVERIFY(tree);
        QCOMPARE(tree->topLevelItemCount(), 2);
        auto child = [](QTreeWidgetItem *parent, const QString &name) {
            for (int i = 0; i < parent->childCount(); ++i)
                if (parent->child(i)->text(0) == name)
                    return parent->child(i);
            return static_cast<QTreeWidgetItem *>(nullptr);
        };
        auto entry = child(tree->topLevelItem(0), "entry");
        QVERIFY(entry);
        tree->topLevelItem(0)->setExpanded(true);
        entry->setExpanded(true);
        QTRY_VERIFY(child(entry, "instrument"));
        auto instrument = child(entry, "instrument");
        QVERIFY(instrument);
        instrument->setExpanded(true);
        QTRY_VERIFY(child(instrument, "M_DCM_B5Energy_setpoint"));
        auto energy = child(instrument, "M_DCM_B5Energy_setpoint");
        QVERIFY(energy);
        QCOMPARE(energy->text(1), QString("7056"));
        QCOMPARE(window.currentFile(), QFileInfo(scan).canonicalFilePath());
        tree->setCurrentItem(tree->topLevelItem(0));
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentFile(), grid);
        QCOMPARE(window.currentData().sum, 5274719.);
        QCOMPARE(window.findChild<QSpinBox *>("FrameIndex")->value(), 1000);
        window.selectPath("/entry/data/D_MINIPIX");
        window.setSliceIndex(0, 100);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().sum, 19113.);
        tree->setCurrentItem(tree->topLevelItem(1));
        tree->setCurrentItem(tree->topLevelItem(0));
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().path, QString("/entry/data/D_MINIPIX"));
        QCOMPARE(window.currentData().sum, 19113.);
        window.openFile(grid);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.openedFiles().size(), 2);
        QCOMPARE(window.findChild<QSpinBox *>("FrameIndex")->value(), 0);
        QCOMPARE(tree->topLevelItem(0)->childCount(), 0);
        QVERIFY(window.currentData().values.isEmpty());
        window.closeCurrentFile();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.openedFiles().size(), 1);
        QCOMPARE(window.currentFile(), QFileInfo(scan).canonicalFilePath());
        QCOMPARE(window.currentData().sum, 37754.);
        window.setSliceIndex(0, 50);
        window.closeAllFiles();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QVERIFY(window.openedFiles().isEmpty() && window.currentFile().isEmpty() &&
                window.currentData().values.isEmpty());
        QVERIFY(!window.findChild<QAction *>("ExportHdfFile")->isEnabled());
    }
    void startupMixedImport() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QDir database(temp.filePath("database"));
        QVERIFY(database.mkpath("nested"));
        const QFileInfo source(SpectrumFixture::create(database.path(), true));
        const auto copy = database.filePath("nested/" + source.fileName());
        QVERIFY(QFile::copy(source.filePath(), copy));
        const auto discarded = database.filePath("discarded.nxs");
        QVERIFY(QFile::copy(source.filePath(), discarded));
        const auto invalid = database.filePath("invalid.nxs");
        {
            QFile badFile(invalid);
            QVERIFY(badFile.open(QIODevice::WriteOnly));
            QCOMPARE(badFile.write("invalid HDF5"), 12);
        }
        MainWindow window;
        window.show();
        auto *showImported = window.findChild<QToolButton *>("ShowImportedFiles");
        QVERIFY(showImported && !showImported->isEnabled());

        QTimer::singleShot(0, &window, [] {
            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                dialog->reject();
        });
        window.promptToLoadData();
        QVERIFY(window.openedFiles().isEmpty());

        const bool nonNative = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        const auto restore = qScopeGuard([nonNative] {
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nonNative);
        });
        QElapsedTimer deadline;
        deadline.start();
        QTimer respond;
        QPointer<QFileDialog> activePicker;
        bool addedHdf = false, addedDatabase = false, confirmed = false, sawFileError = false;
        QStringList pending;
        connect(&respond, &QTimer::timeout, &window, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            if (deadline.hasExpired(5000)) {
                dialog->reject();
            } else if (auto *picker = qobject_cast<QFileDialog *>(dialog)) {
                if (activePicker == picker) {
                    QMetaObject::invokeMethod(picker, "accept");
                } else {
                    activePicker = picker;
                    const QFileInfo selection(picker->fileMode() == QFileDialog::Directory
                                                  ? database.path() : source.filePath());
                    picker->setDirectory(selection.absolutePath());
                    picker->selectFile(selection.fileName());
                    if (auto *name = picker->findChild<QLineEdit *>("fileNameEdit"))
                        name->setText(selection.fileName());
                }
            } else if (auto *error = qobject_cast<QMessageBox *>(dialog)) {
                sawFileError = error->icon() == QMessageBox::Critical &&
                               error->windowTitle() == QStringLiteral("报错");
                error->accept();
            } else if (dialog->objectName() == "DatabaseHdfFilePicker") {
                auto *files = dialog->findChild<QTableView *>("DatabaseHdfFiles");
                auto *select = dialog->findChild<QPushButton *>("ImportSelectedDatabaseFiles");
                if (files && select && files->model()->rowCount() == 4) {
                    files->selectAll();
                    select->click();
                }
            } else if (dialog->objectName() == "StartupDataImport") {
                auto *list = dialog->findChild<QTreeWidget *>("PendingImportFiles");
                auto *confirm = dialog->findChild<QPushButton *>("ConfirmStartupImport");
                auto *hdf = dialog->findChild<QPushButton *>("StartupImportHdf");
                auto *fromDatabase = dialog->findChild<QPushButton *>("StartupImportDatabase");
                auto *remove = dialog->findChild<QPushButton *>("RemovePendingImportFiles");
                if (!list || !confirm || !hdf || !fromDatabase || !remove)
                    return;
                if (!addedHdf && !confirm->isEnabled()) {
                    addedHdf = true;
                    QTimer::singleShot(0, hdf, &QPushButton::click);
                } else if (addedHdf && !addedDatabase && list->topLevelItemCount() == 1) {
                    addedDatabase = true;
                    QTimer::singleShot(0, fromDatabase, &QPushButton::click);
                } else if (addedDatabase && list->topLevelItemCount() == 4 && window.openedFiles().isEmpty()) {
                    for (int i = 0; i < list->topLevelItemCount(); ++i) {
                        auto *item = list->topLevelItem(i);
                        if (item->text(0) == "discarded.nxs")
                            item->setSelected(true);
                    }
                    remove->click();
                    for (int i = 0; i < list->topLevelItemCount(); ++i)
                        pending.append(list->topLevelItem(i)->text(1));
                    confirmed = confirm->isEnabled();
                    confirm->click();
                }
            }
        });
        respond.start(20);
        window.promptToLoadData();
        respond.stop();
        QVERIFY(confirmed && sawFileError);
        const auto canonicalCopy = QFileInfo(copy).canonicalFilePath();
        QCOMPARE(pending, (QStringList{QDir::toNativeSeparators(source.canonicalFilePath()),
                                      QDir::toNativeSeparators(QFileInfo(invalid).canonicalFilePath()),
                                      QDir::toNativeSeparators(canonicalCopy)}));
        QCOMPARE(window.openedFiles(), (QStringList{source.canonicalFilePath(), canonicalCopy}));
        QVERIFY(showImported->isEnabled());

        QStringList reviewedNames, reviewedPaths;
        QTimer::singleShot(0, &window, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            if (auto *list = dialog->findChild<QTreeWidget *>("ImportedBrowserFiles")) {
                for (int i = 0; i < list->topLevelItemCount(); ++i) {
                    reviewedNames.append(list->topLevelItem(i)->text(0));
                    reviewedPaths.append(list->topLevelItem(i)->text(1));
                }
            }
            dialog->reject();
        });
        showImported->click();
        QCOMPARE(reviewedNames, (QStringList{source.fileName(), source.fileName()}));
        QCOMPARE(reviewedPaths, (QStringList{pending.first(), pending.last()}));
        window.closeAllFiles();
        QVERIFY(!showImported->isEnabled());
    }
    void startupWorkspaceRestore() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        QSettings settings;
        const QString rootKey = "workspace/root";
        const auto previousRoot = settings.value(rootKey);
        const auto restoreSettings = qScopeGuard([&] {
            if (previousRoot.isValid())
                settings.setValue(rootKey, previousRoot);
            else
                settings.remove(rootKey);
        });
        const QDir source(temp.filePath(QStringLiteral("旧工作区")));
        const QDir moved(temp.filePath(QStringLiteral("新工作区")));
        QVERIFY(QDir().mkpath(source.path()));
        QVERIFY(QDir().mkpath(moved.path()));
        WorkspacePaths::setRoot(source.path());
        const auto first = SpectrumFixture::create(source.path(), true);
        const QString secondName = "another_scan.nxs", missingName = "missing_scan.nxs";
        const auto second = source.filePath(secondName);
        const auto missing = source.filePath(missingName);
        QVERIFY(QFile::copy(first, second));
        QVERIFY(QFile::copy(first, missing));
        const QString manifest = "sample.workspace.json";
        const QString lambda = "/entry/data/D_LAMBDA", mini = "/entry/data/D_MINIPIX";
        {
            MainWindow window;
            window.show();
            window.openFiles({first, second, missing});
            window.activateFile(second);
            window.selectPath(mini);
            window.setSliceIndex(0, 7);
            QTRY_COMPARE(window.currentData().path, mini);
            window.activateFile(first);
            window.selectPath(lambda);
            window.setSliceIndex(0, 23);
            QTRY_COMPARE(window.currentData().path, lambda);
            window.findChild<QTabWidget *>("BrowserModes")->setCurrentIndex(1);
            auto *save = window.findChild<QAction *>("SaveWorkspace");
            QVERIFY(save);
            chooseWorkflowFile(save, source.filePath(manifest));
            QVERIFY(QFileInfo::exists(source.filePath(manifest)));
        }
        const auto firstName = QFileInfo(first).fileName();
        for (const auto &name : {manifest, firstName, secondName})
            QVERIFY(QFile::copy(source.filePath(name), moved.filePath(name)));
        QVERIFY(!QFileInfo::exists(moved.filePath(missingName)));
        const QString unrelated = "roi.json";
        {
            QFile invalid(moved.filePath(unrelated));
            QVERIFY(invalid.open(QIODevice::WriteOnly));
            QCOMPARE(invalid.write("{}"), 2);
        }

        MainWindow reopened;
        reopened.show();
        const bool nonNative = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        const auto restoreAttribute = qScopeGuard([nonNative] {
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nonNative);
        });
        QElapsedTimer deadline;
        deadline.start();
        QTimer respond;
        int pickerAttempts = 0;
        bool reportedInvalid = false, reportedMissing = false;
        connect(&respond, &QTimer::timeout, &reopened, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            if (deadline.hasExpired(7000)) {
                dialog->reject();
            } else if (auto *picker = qobject_cast<QFileDialog *>(dialog)) {
                picker->setDirectory(moved.path());
                picker->selectFile(reportedInvalid ? manifest : unrelated);
                QMetaObject::invokeMethod(picker, "accept");
            } else if (auto *error = qobject_cast<QMessageBox *>(dialog)) {
                reportedInvalid |= error->icon() == QMessageBox::Critical &&
                                   error->text() == QStringLiteral("无法恢复工作区。");
                reportedMissing |= error->icon() == QMessageBox::Critical && error->text().contains(missingName);
                error->accept();
            } else if (dialog->objectName() == "StartupDataImport" &&
                       pickerAttempts == int(reportedInvalid)) {
                if (auto *restore = dialog->findChild<QPushButton *>("StartupRestoreWorkspace")) {
                    ++pickerAttempts;
                    QTimer::singleShot(0, restore, &QPushButton::click);
                }
            }
        });
        respond.start(20);
        reopened.promptToLoadData();
        respond.stop();
        QCOMPARE(pickerAttempts, 2);
        QVERIFY(reportedInvalid && reportedMissing);
        QCOMPARE(WorkspacePaths::root(), moved.canonicalPath());
        const auto restoredFirst = QFileInfo(moved.filePath(firstName)).canonicalFilePath();
        const auto restoredSecond = QFileInfo(moved.filePath(secondName)).canonicalFilePath();
        QCOMPARE(reopened.openedFiles(), (QStringList{restoredFirst, restoredSecond}));
        QCOMPARE(reopened.currentFile(), restoredFirst);
        QTRY_COMPARE(reopened.currentData().path, lambda);
        QCOMPARE(reopened.findChild<QSpinBox *>("FrameIndex")->value(), 23);
        QCOMPARE(reopened.findChild<QTabWidget *>("BrowserModes")->currentIndex(), 1);
        reopened.activateFile(restoredSecond);
        QTRY_COMPARE(reopened.currentData().path, mini);
        QCOMPARE(reopened.findChild<QSpinBox *>("FrameIndex")->value(), 7);
    }
    void databaseFolderImport() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto source = SpectrumFixture::create(temp.path(), true);
        const QDir root(temp.filePath("database"));
        QVERIFY(root.mkpath("nested/level2"));
        QVERIFY(root.mkpath("directory.h5"));
        const QStringList paths{"01.nxs", "02.h5", "03.HDF5", "nested/04.hdf", "nested/level2/05.nx5"};
        for (const auto &path : paths)
            QVERIFY(QFile::copy(source, root.filePath(path)));
        QVERIFY(QFile::copy(source, root.filePath("nested/ignored.txt")));

        MainWindow window;
        window.show();
        auto action = window.findChild<QAction *>("ImportDatabaseHdfFiles");
        QVERIFY(action && window.findChild<QMenu *>("FileMenu")->actions().contains(action));
        const bool nonNative = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        QSettings settings;
        const auto previous = settings.value("databaseDirectory");
        const auto restore = qScopeGuard([&] {
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nonNative);
            if (previous.isValid())
                settings.setValue("databaseDirectory", previous);
            else
                settings.remove("databaseDirectory");
        });
        QTimer respond;
        QElapsedTimer deadline;
        deadline.start();
        bool pickedFolder = false, testedSelection = false;
        int found = 0, afterShift = 0, afterCtrl = 0;
        struct ProgressProbe final : QObject {
            int expected = 0;
            bool started = false;
            QVector<int> steps;

            bool eventFilter(QObject *object, QEvent *event) override {
                if (event->type() != QEvent::Show || object->objectName() != "DataImportProgress")
                    return false;
                auto *bar = qobject_cast<QProgressBar *>(object);
                if (bar && !started) {
                    started = bar->value() == 0 && bar->maximum() == expected;
                    connect(bar, &QProgressBar::valueChanged, this, [this](int value) {
                        if (value > 0)
                            steps.append(value);
                    });
                }
                return false;
            }
        } progress;
        // Observe the initial value at Show, before its asynchronous file checks can finish.
        qApp->installEventFilter(&progress);
        const auto removeProbe = qScopeGuard([&] { qApp->removeEventFilter(&progress); });
        QString nestedDirectory;
        connect(&respond, &QTimer::timeout, &window, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            if (deadline.hasExpired(5000)) {
                dialog->reject();
                return;
            }
            if (dialog->findChild<QProgressBar *>("DataImportProgress"))
                return;
            if (auto *picker = qobject_cast<QFileDialog *>(dialog)) {
                if (pickedFolder) {
                    QMetaObject::invokeMethod(picker, "accept");
                } else {
                    picker->setDirectory(temp.path());
                    picker->selectFile("database");
                    if (auto *name = picker->findChild<QLineEdit *>("fileNameEdit"))
                        name->setText("database");
                    pickedFolder = true;
                }
                return;
            }
            if (testedSelection)
                return;
            auto *list = dialog->findChild<QTableView *>("DatabaseHdfFiles");
            auto *import = dialog->findChild<QPushButton *>("ImportSelectedDatabaseFiles");
            if (!list || !import || list->model()->rowCount() == 0)
                return;
            found = list->model()->rowCount();
            if (found != paths.size()) {
                dialog->reject();
                return;
            }
            const auto click = [list](int row, Qt::KeyboardModifiers modifiers) {
                const auto index = list->model()->index(row, 0);
                list->scrollTo(index);
                QTest::mouseClick(list->viewport(), Qt::LeftButton, modifiers, list->visualRect(index).center());
            };
            nestedDirectory = list->model()->index(4, 1).data().toString();
            click(0, Qt::NoModifier);
            click(2, Qt::ShiftModifier);
            afterShift = list->selectionModel()->selectedRows().size();
            click(1, Qt::ControlModifier);
            click(4, Qt::ControlModifier);
            afterCtrl = list->selectionModel()->selectedRows().size();
            progress.expected = afterCtrl;
            testedSelection = import->isEnabled();
            if (testedSelection)
                import->click();
            else
                dialog->reject();
        });
        respond.start(5);
        action->trigger();
        respond.stop();
        QVERIFY(pickedFolder && testedSelection);
        QCOMPARE(found, 5);
        QCOMPARE(afterShift, 3);
        QCOMPARE(afterCtrl, 3);
        QVERIFY(progress.started);
        QCOMPARE(progress.steps, (QVector<int>{1, 2, 3}));
        QCOMPARE(nestedDirectory, QDir::toNativeSeparators("nested/level2"));
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.openedFiles(),
                 (QStringList{root.filePath(paths[0]), root.filePath(paths[2]), root.filePath(paths[4])}));
    }

    void browserFileExport() {
        QTemporaryDir temp;
        auto config = ImagingFixture::create(temp.path());
        Q_UNUSED(config);
        auto source = temp.path() + "/sample.nxs", other = temp.path() + "/foil.nxs",
             out = temp.path() + "/exported.h5";
        MainWindow window;
        window.openFiles({other, source});
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        int warnings = 0;
        const auto dismissWarning = [&] {
            if (auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                if (message->icon() == QMessageBox::Warning && message->windowTitle() == QStringLiteral("警告"))
                    ++warnings;
                message->accept();
            }
        };
        QTimer::singleShot(0, &window, dismissWarning);
        QVERIFY(!window.exportFile(source));
        QTimer::singleShot(0, &window, dismissWarning);
        QVERIFY(!window.exportFile(other));
        QCOMPARE(warnings, 2);
        QVERIFY(!window.exportError().isEmpty());
        QVERIFY(window.statusBar()->currentMessage() != window.exportError());
        QVERIFY(window.exportFile(out));
        window.closeCurrentFile();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isExporting(), 10000);
        QVERIFY2(window.exportError().isEmpty(), qPrintable(window.exportError()));
        auto digest = [](const QString &path) {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
                return QByteArray();
            return QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256);
        };
        QVERIFY(!digest(out).isEmpty());
        QCOMPARE(digest(source), digest(out));
        window.openFile(out);
        window.selectPath("/entry/data/D_LAMBDA");
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().dims, QVector<quint64>({8, 47, 19}));
        QCOMPARE(window.openedFiles().size(), 2);
        auto *tabs = window.findChild<QTabWidget *>("BrowserModes");
        QVERIFY(tabs);
        tabs->setCurrentIndex(1);
        QCOMPARE(tabs->currentIndex(), 1);
    }
    void imagingWorkflow() {
        QTemporaryDir temp;
        auto config = ImagingFixture::create(temp.path(), false, false, false, false, /*spatial=*/true);
        auto output = config["output"].toObject();
        output["plots"] = true;
        config["output"] = output;
        MainWindow window;
        auto action = window.findChild<QAction *>("ImagingStep0");
        QVERIFY(action && action->isEnabled());
        action->trigger();
        auto dialog = window.findChild<ImagingDialog *>();
        QVERIFY(dialog);
        dialog->applyConfiguration(config);
        auto *localStatus = dialog->findChild<QLabel *>("ImagingStatus");
        QVERIFY(localStatus && localStatus->isVisible());
        QVERIFY(localStatus->text().isEmpty());
        auto *band = dialog->findChild<QComboBox *>("integration.mode");
        auto *energy = dialog->findChild<QLineEdit *>("integration.energy_kev");
        auto *windows = dialog->findChild<QLineEdit *>("integration.windows_kev");
        QVERIFY(band && energy && windows);
        QVERIFY(!energy->isEnabled() && !windows->isEnabled());
        band->setCurrentIndex(band->findData("single"));
        QVERIFY(energy->isEnabled() && !windows->isEnabled());
        energy->setText("1");
        QCOMPARE(dialog->configuration()["integration"].toObject()["energy_kev"].toDouble(), 1.);
        band->setCurrentIndex(band->findData("window"));
        QVERIFY(!energy->isEnabled() && windows->isEnabled());
        windows->setText("[[1,2]]");
        QVERIFY(dialog->configuration()["integration"].toObject()["windows_kev"].isArray());
        dialog->applyConfiguration(config);
        auto steps = dialog->findChild<QTabWidget *>("ImagingSteps");
        auto avizo = dialog->findChild<QCheckBox *>("output.save_avizo");
        QVERIFY(steps && avizo && !avizo->isChecked());
        QCOMPARE(steps->tabText(3), QStringLiteral("4 剖面分析"));
        QCOMPARE(steps->tabText(4), QStringLiteral("5 三维模型"));
        QCOMPARE(steps->tabText(5), QStringLiteral("6 日志"));
        auto buildModel = dialog->findChild<QPushButton *>("BuildImagingModel");
        auto saveGif = dialog->findChild<QPushButton *>("SaveImagingModelGif");
        QVERIFY(buildModel && !buildModel->isEnabled() && saveGif && !saveGif->isEnabled());
        avizo->setChecked(true);
        auto order = dialog->findChild<QComboBox *>("scan_loops.sample_order");
        auto points = dialog->findChild<QSpinBox *>("scan_loops.sample_dcm_points");
        QVERIFY(order && points && order->count() == 7);
        order->setCurrentIndex(order->findData(QStringLiteral("Y,Z,DCM")));
        points->setValue(2);
        auto loops = dialog->configuration()["scan_loops"].toObject();
        QCOMPARE(loops["sample_order"].toString(), QStringLiteral("Y,Z,DCM"));
        QCOMPARE(loops["sample_dcm_points"].toInt(), 2);
        QVERIFY(loops["sample_y_points"].isNull());
        auto *absorption = dialog->findChild<QCheckBox *>("absorption.enabled");
        auto *absorptionModel = dialog->findChild<QComboBox *>("absorption.model");
        auto *mu = dialog->findChild<QLineEdit *>("absorption.mu_in_per_mm");
        auto *muTable = dialog->findChild<QLineEdit *>("absorption.mu_table");
        QVERIFY(absorption && absorptionModel && mu && muTable);
        QVERIFY(!absorption->isChecked() && !absorptionModel->isEnabled());
        absorption->setChecked(true);
        QVERIFY(absorptionModel->isEnabled() && mu->isEnabled() && !muTable->isEnabled());
        absorptionModel->setCurrentIndex(absorptionModel->findData("table"));
        QVERIFY(!mu->isEnabled() && muTable->isEnabled());
        absorption->setChecked(false);
        QVERIFY(!muTable->isEnabled());
        auto validate = dialog->findChild<QPushButton *>("ValidateImaging"),
             run = dialog->findChild<QPushButton *>("RunImaging");
        QVERIFY(validate && run);
        QTest::mouseClick(validate, Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        auto rois = dialog->findChild<QTableWidget *>("ImagingRois");
        QVERIFY(rois && rois->rowCount() == 1);
        QVERIFY(!dialog->hasResult());
        QVERIFY(!QFileInfo::exists(temp.path() + "/output"));
        QTest::mouseClick(run, Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 15000);
        QVERIFY2(dialog->hasResult(), qPrintable(dialog->statusText()));
        dialog->selectStep(5);
        auto *logSplit = steps->widget(5)->findChild<QSplitter *>("ImagingLogSplitter");
        auto *logToggle = steps->widget(5)->findChild<QToolButton *>("ImagingLogSplitterToggle");
        auto *logChoices = steps->widget(5)->findChild<QListWidget *>("ImagingLogSections");
        auto *log = steps->widget(5)->findChild<QPlainTextEdit *>("ImagingLog");
        auto *summary = steps->widget(5)->findChild<QPlainTextEdit *>("ImagingSummary");
        QVERIFY(logSplit && logToggle && logChoices && log && summary);
        QCOMPARE(logSplit->orientation(), Qt::Horizontal);
        QVERIFY(logSplit->widget(0)->isAncestorOf(logChoices) && logSplit->widget(1)->isAncestorOf(log));
        QCOMPARE(logChoices->currentRow(), 0);
        QCOMPARE(logChoices->currentItem()->text(), QStringLiteral("运行日志"));
        QVERIFY(log->isVisible() && log->isReadOnly() && log->toPlainText().contains("Completed:"));
        const auto savedLog = log->toPlainText();
        logChoices->setCurrentRow(1);
        QVERIFY(!log->isVisible() && summary->isVisible() && summary->toPlainText().contains("shape_xyz"));
        logToggle->click();
        QTRY_VERIFY(!logChoices->isVisible());
        QVERIFY(summary->isVisible());
        logToggle->click();
        QTRY_VERIFY(logChoices->isVisible());
        logChoices->setCurrentRow(0);
        if (const auto screenshots = qEnvironmentVariable("XRI_WORKFLOW_SCREENSHOTS"); !screenshots.isEmpty())
            QVERIFY(dialog->grab().save(screenshots + "/imaging-log.png"));
        dialog->selectStep(3);
        {
            const auto outputDir = temp.filePath("output");
            ImagingH5 hdf(outputDir + "/reconstruction.h5");
            const auto voxels = hdf.read("reinterp_insect_ck");
            QVERIFY(voxels[40] != voxels[41] && voxels[41] != voxels[42]);
            QFile mesh(outputDir + "/reconstruction.am");
            QVERIFY(mesh.open(QIODevice::ReadOnly));
            QByteArray header;
            while (!mesh.atEnd()) {
                const auto line = mesh.readLine();
                if (line == "@1\n")
                    break;
                header += line;
            }
            QVERIFY(header.startsWith("# AmiraMesh BINARY-LITTLE-ENDIAN 2.1\n"));
            QVERIFY(header.contains("define Lattice 21 2 2\n"));
            QVERIFY(header.contains("BoundingBox -1 1 0 1 -1 0,"));
            QVERIFY(header.contains("Coordinates \"mm\""));
            const auto payload = mesh.readAll();
            QCOMPARE(payload.size(), qsizetype(21 * 2 * 2 * 4));
            QDataStream stream(payload);
            stream.setByteOrder(QDataStream::LittleEndian);
            stream.setFloatingPointPrecision(QDataStream::SinglePrecision);
            for (int z = 0; z < 2; ++z)
                for (int y = 0; y < 2; ++y)
                    for (int x = 0; x < 21; ++x) {
                        float voxel;
                        stream >> voxel;
                        QCOMPARE(double(voxel), voxels[(x * 2 + y) * 2 + z]);
                    }
            QCOMPARE(stream.status(), QDataStream::Ok);
        }
        QImage diagnostic(temp.path() + "/output/diagnostics.png");
        QVERIFY(!diagnostic.isNull() && diagnostic.dotsPerMeterX() >= 11800);
        if (!qEnvironmentVariable("XRI_WORKFLOW_SCREENSHOTS").isEmpty())
            QVERIFY(diagnostic.save(qEnvironmentVariable("XRI_WORKFLOW_SCREENSHOTS") + "/diagnostic.png"));
        auto image = dialog->findChild<ScientificPlot *>("ImagingVolume");
        QVERIFY(image && !image->data().values.isEmpty());
        QVERIFY(dialog->result().summary["tv_converged"].toBool());
        auto profile = steps->widget(3)->findChild<QSplitter *>("ImagingProfileSplitter");
        auto plane = dialog->findChild<QComboBox *>("ImagingPlane");
        auto display = dialog->findChild<QComboBox *>("ImagingDisplay");
        auto slice = dialog->findChild<QSpinBox *>("ImagingSlice");
        QVERIFY(profile && plane && display && slice);
        QCOMPARE(profile->orientation(), Qt::Horizontal);
        QCOMPARE(profile->count(), 2);
        QVERIFY(profile->widget(0)->isAncestorOf(plane) && profile->widget(0)->isAncestorOf(slice));
        QVERIFY(profile->widget(1)->isAncestorOf(image));
        auto profileToggle = profile->findChild<QToolButton *>("ImagingProfileSplitterToggle");
        QVERIFY(profileToggle);
        profileToggle->click();
        QTRY_VERIFY(!profile->widget(0)->isVisible() && image->isVisible());
        profileToggle->click();
        QTRY_VERIFY(plane->isVisible());
        plane->setCurrentText("XY");
        display->setCurrentIndex(1);
        QVERIFY(!slice->isEnabled() && !image->data().values.isEmpty());
        display->setCurrentIndex(0);
        QVERIFY(slice->isEnabled());
        slice->setValue(slice->maximum());
        QVERIFY(!image->data().values.isEmpty());
        if (const auto screenshots = qEnvironmentVariable("XRI_WORKFLOW_SCREENSHOTS"); !screenshots.isEmpty())
            QVERIFY(dialog->grab().save(screenshots + "/profile-analysis.png"));
        dialog->selectStep(4);
        auto modelSplit = steps->widget(4)->findChild<QSplitter *>("ImagingModelSplitter");
        auto model = dialog->findChild<BondFigures *>("ImagingModel");
        auto modelSource = dialog->findChild<QComboBox *>("ImagingModelSource");
        auto threshold = dialog->findChild<QLineEdit *>("ImagingModelThreshold");
        QVERIFY(modelSplit && model && modelSource && threshold && model->isVisible() && buildModel->isEnabled());
        QCOMPARE(modelSplit->orientation(), Qt::Horizontal);
        QCOMPARE(modelSplit->count(), 2);
        QVERIFY(modelSplit->widget(0)->isAncestorOf(modelSource) &&
                modelSplit->widget(0)->isAncestorOf(threshold) &&
                modelSplit->widget(0)->isAncestorOf(saveGif));
        QVERIFY(modelSplit->widget(1)->isAncestorOf(model));
        QCOMPARE(modelSource->count(), 3);
        const auto validThreshold = threshold->text();
        auto depth = dialog->findChild<QLabel *>("ImagingDepthReadout");
        auto validateDepth = dialog->findChild<QPushButton *>("ValidateImagingDepth");
        auto depthReport = dialog->findChild<QPushButton *>("ImagingDepthReport");
        QVERIFY(depth && validateDepth && depthReport && validateDepth->isEnabled());
        const QString initialDepth = depth->text();
        QTest::mouseClick(model, Qt::LeftButton, Qt::NoModifier, QPoint(86, model->height() - 64));
        QVERIFY(depth->text() != initialDepth && depth->text().contains("X = -1 mm"));
        validateDepth->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 30000);
        QVERIFY(depthReport->isEnabled() && depth->text().contains("FWHM"));
        auto comparePsf = dialog->findChild<QPushButton *>("CompareImagingPsf");
        auto psfSelection = dialog->findChild<QLabel *>("ImagingPsfSelection");
        QVERIFY(comparePsf && comparePsf->isEnabled() && psfSelection);
        dialog->selectStep(5);
        QVERIFY(!comparePsf->isVisible());
        logChoices->setCurrentRow(3);
        QVERIFY(comparePsf->isVisible() && logSplit->widget(0)->isAncestorOf(comparePsf) && psfSelection->isVisible());
        comparePsf->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 30000);
        QVERIFY(psfSelection->text().contains(QStringLiteral("本次标定比较推荐")));
        QVERIFY(QFileInfo::exists(temp.path() + "/output/psf_model_comparison.json"));
        QVERIFY(QFileInfo::exists(temp.path() + "/output/depth_validation.json"));
        logChoices->setCurrentRow(0);
        dialog->selectStep(4);
        threshold->setText("-1");
        buildModel->click();
        QVERIFY(!dialog->isBusy() && dialog->statusText().contains(QStringLiteral("阈值须介于")));
        threshold->setText(validThreshold);
        buildModel->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY2(dialog->statusText().contains(QStringLiteral("等值面已生成")), qPrintable(dialog->statusText()));
        if (const auto screenshots = qEnvironmentVariable("XRI_WORKFLOW_SCREENSHOTS"); !screenshots.isEmpty())
            QVERIFY(dialog->grab().save(screenshots + "/model-analysis.png"));
        // Start on the background so the gesture cannot select the projected depth axis.
        const QPoint origin(24, 24), end = origin + QPoint(95, 30);
        const auto initial = model->grab().toImage();
        const auto selectedDepth = depth->text();
        QTest::mousePress(model, Qt::LeftButton, Qt::NoModifier, origin);
        QMouseEvent drag(QEvent::MouseMove, end, model->mapToGlobal(end), Qt::NoButton, Qt::LeftButton,
                         Qt::NoModifier);
        QApplication::sendEvent(model, &drag);
        QTest::mouseRelease(model, Qt::LeftButton, Qt::NoModifier, end);
        QVERIFY(model->grab().toImage() != initial);
        QCOMPARE(depth->text(), selectedDepth);
        QTest::mouseDClick(model, Qt::LeftButton, Qt::NoModifier, origin);
        QCOMPARE(model->grab().toImage(), initial);

        auto *meshFrom = dialog->findChild<QDoubleSpinBox *>("ImagingModelXFrom");
        auto *meshTo = dialog->findChild<QDoubleSpinBox *>("ImagingModelXTo");
        auto *meshAxes = dialog->findChild<QCheckBox *>("ImagingModelShowAxes");
        auto *fullX = dialog->findChild<QPushButton *>("ImagingModelFullX");
        QVERIFY(meshFrom && meshTo && meshAxes && fullX && saveGif->isEnabled());
        const auto fullExport = model->rotationFrames(QSize(160, 160))(0.);
        meshAxes->setChecked(false);
        QVERIFY(!depth->isVisible() && model->grab().toImage() != initial);
        meshTo->setValue(meshFrom->value());
        const auto firstLayer = model->rotationFrames(QSize(160, 160));
        if (firstLayer) {
            QVERIFY(firstLayer(0.) != fullExport);
        } else {
            QVERIFY(!saveGif->isEnabled());
        }
        fullX->click();
        QCOMPARE(meshTo->value(), meshTo->maximum());
        QCOMPARE(model->rotationFrames(QSize(160, 160))(0.), fullExport);
        meshAxes->setChecked(true);
        QVERIFY(depth->isVisible() && saveGif->isEnabled());

        const auto gifBase = temp.filePath(QStringLiteral("模型旋转"));
        chooseWorkflowFile(saveGif, gifBase, 2.5);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 15000);
        QVERIFY2(dialog->statusText().contains(QStringLiteral("旋转 GIF 已保存")), qPrintable(dialog->statusText()));
        const auto viewAfterExport = model->grab().toImage();
        QTest::mouseDClick(model, Qt::LeftButton, Qt::NoModifier, origin);
        QCOMPARE(model->grab().toImage(), viewAfterExport);
        const auto gifPath = gifBase + ".gif";
        QVERIFY2(QFileInfo::exists(gifPath), qPrintable(dialog->statusText()));
        QImageReader gif(gifPath);
        QVERIFY2(gif.canRead(), qPrintable(gif.errorString()));
        const int frames = gif.imageCount();
        QCOMPARE(frames, 60);
        QCOMPARE(gif.loopCount(), -1);
        QImage firstFrame;
        bool moved = false;
        int duration = 0;
        for (int i = 0; i < frames; ++i) {
            const auto frame = gif.read().convertToFormat(QImage::Format_RGB32);
            QVERIFY2(!frame.isNull(), qPrintable(gif.errorString()));
            duration += gif.nextImageDelay();
            if (i == 0) {
                QCOMPARE(frame.size(), QSize(720, 720));
                firstFrame = frame;
                int surfacePixels = 0;
                for (int y = 0; y < frame.height(); ++y) {
                    const auto *line = reinterpret_cast<const QRgb *>(frame.constScanLine(y));
                    for (int x = 0; x < frame.width(); ++x) {
                        const QRgb pixel = line[x];
                        if (pixel == qRgb(255, 255, 255))
                            continue;
                        QVERIFY(qRed(pixel) < qGreen(pixel) && qGreen(pixel) < qBlue(pixel));
                        ++surfacePixels;
                    }
                }
                QVERIFY(surfacePixels > 0);
            } else {
                moved = moved || frame != firstFrame;
            }
        }
        QVERIFY(moved);
        QCOMPARE(duration, 2500);

        const auto canceledGif = temp.filePath("canceled.gif");
        chooseWorkflowFile(saveGif, canceledGif, 6.);
        auto cancel = dialog->findChild<QPushButton *>("CancelImaging");
        QVERIFY(dialog->isBusy() && cancel && cancel->isEnabled());
        cancel->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 15000);
        QVERIFY2(dialog->statusText().contains(QStringLiteral("已取消 GIF 导出")), qPrintable(dialog->statusText()));
        QVERIFY(!QFileInfo::exists(canceledGif) && saveGif->isEnabled());

        dialog->hide();
        window.openImaging(3);
        QCOMPARE(window.findChild<ImagingDialog *>(), dialog);
        QVERIFY(dialog->hasResult());
        auto file = dialog->findChild<QLineEdit *>("input.sample_nxs");
        QVERIFY(file);
        file->setText(temp.path() + "/other.nxs");
        QVERIFY(!dialog->hasResult() && image->data().values.isEmpty());
        QVERIFY(dialog->loadResult(temp.path() + "/output"));
        QCOMPARE(log->toPlainText(), savedLog);
        QVERIFY(dialog->hasResult());
        QVERIFY(depthReport->isEnabled() && depth->text().contains("FWHM"));
        QVERIFY(avizo->isChecked());
        dialog->selectStep(4);
        modelSource->setCurrentIndex(modelSource->findData(1));
        buildModel->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY2(dialog->statusText().contains(QStringLiteral("等值面已生成")), qPrintable(dialog->statusText()));
        dialog->selectStep(3);
        auto open = dialog->findChild<QPushButton *>("OpenImagingHdf");
        QVERIFY(open);
        QTest::mouseClick(open, Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().path, QString("/reinterp_insect_ck"));
        QCOMPARE(window.currentData().dims, QVector<quint64>({21, 2, 2}));
    }
    void imagingWeightedBoundaryWorkflow() {
        QTemporaryDir tmp;
        auto c = ImagingFixture::create(tmp.path(), false, false, false, false, true, true);
        auto stats = c["statistics"].toObject();
        stats["variance_weighted"] = true;
        stats["sigma_floor"] = 1.;
        stats["background_yz_mm"] = QJsonArray{0, 0, -1, 0};
        c["statistics"] = stats;
        auto output = c["output"].toObject();
        output["save_diagnostics"] = false;
        c["output"] = output;
        ImagingDialog dialog;
        dialog.show();
        dialog.applyConfiguration(c);
        auto w = dialog.findChild<QCheckBox *>("statistics.variance_weighted");
        QVERIFY(w && w->isChecked());
        QCOMPARE(dialog.configuration()["statistics"].toObject(), stats);
        dialog.start();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 30000);
        QVERIFY2(dialog.hasResult(), qPrintable(dialog.statusText()));
        QVERIFY(dialog.result().summary["sample_background_subtracted"].toBool());
        auto run = dialog.findChild<QPushButton *>("ValidateImagingBoundaries");
        auto view = dialog.findChild<QPushButton *>("ShowImagingBoundaries");
        QVERIFY(run && run->isEnabled() && view && !view->isEnabled());
        run->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 30000);
        QVERIFY2(view->isEnabled(), qPrintable(dialog.statusText()));
        const QString savedDirectory = dialog.result().directory;
        QVERIFY(dialog.loadResult(savedDirectory));
        QVERIFY(view->isEnabled());
        bool inspected = false;
        QTimer::singleShot(0, &dialog, [&] {
            auto report = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!report)
                return;
            auto table = report->findChild<QTableWidget *>();
            auto plot = report->findChild<ScientificPlot *>();
            inspected = table && table->rowCount() == 8 && plot && !plot->data().values.isEmpty();
            report->accept();
        });
        view->click();
        QVERIFY(inspected);
    }
    void imagingRealResult() {
        auto path = qEnvironmentVariable("XRI_IMAGING_RESULT");
        if (path.isEmpty())
            QSKIP("Optional real imaging result not requested");
        ImagingDialog dialog;
        dialog.show();
        auto config = qEnvironmentVariable("XRI_IMAGING_CONFIG");
        if (!config.isEmpty()) {
            QVERIFY(dialog.importConfiguration(config));
            dialog.start(true);
            QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 15000);
        }
        QVERIFY2(dialog.loadResult(path), qPrintable(dialog.statusText()));
        if(QFileInfo::exists(path+"/boundary_stability.json")) {
            auto show=dialog.findChild<QPushButton *>("ShowImagingBoundaries");
            QVERIFY(show && show->isEnabled());
            bool inspected=false;
            QTimer::singleShot(0, &dialog, [&] {
                auto report = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!report)
                    return;
                auto table = report->findChild<QTableWidget *>();
                auto slice = report->findChild<QSpinBox *>();
                auto plot = report->findChild<ScientificPlot *>();
                if (table && table->rowCount() > 0 && slice && plot) {
                    for (int i = 0; i <= slice->maximum() && plot->data().values.isEmpty(); ++i)
                        slice->setValue(i);
                    inspected = !plot->data().values.isEmpty();
                    const auto snapshots = qEnvironmentVariable("XRI_IMAGING_SCREENSHOTS");
                    if (!snapshots.isEmpty() && QDir().mkpath(snapshots))
                        report->grab().save(snapshots + "/boundaries.png");
                }
                report->accept();
            });
            show->click();
            QVERIFY(inspected);
        }
        auto directory = qEnvironmentVariable("XRI_IMAGING_SCREENSHOTS");
        if (!directory.isEmpty()) {
            QVERIFY(QDir().mkpath(directory));
            auto steps = dialog.findChild<QTabWidget *>("ImagingSteps");
            auto buildModel = dialog.findChild<QPushButton *>("BuildImagingModel");
            QVERIFY(steps && buildModel);
            dialog.selectStep(4);
            buildModel->click();
            QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 15000);
            QVERIFY2(dialog.statusText().contains(QStringLiteral("等值面已生成")),
                     qPrintable(dialog.statusText()));
            for (int tab = 0; tab < steps->count(); ++tab) {
                dialog.selectStep(tab);
                QTest::qWait(50);
                QVERIFY(dialog.grab().save(directory + QString("/step%1.png").arg(tab)));
            }
        }
    }
    void spectroscopyRealCalibration() {
        auto roi = qEnvironmentVariable("XRI_REAL_ROI");
        if (roi.isEmpty())
            QSKIP("Optional real ROI calibration not requested");
        auto file = QFileInfo(qEnvironmentVariable("XRI_TEST_FILE"))
                        .dir()
                        .filePath("14516_scan_20260917142117_1.nxs");
        SpectroscopyDialog dialog(file);
        dialog.show();
        QVERIFY(dialog.loadRois(roi));
        QVERIFY(dialog.addEdgeGroup("C", "K"));
        auto *advance = dialog.findChild<QPushButton *>("NextSpectrumStep");
        auto *pages = dialog.findChild<QTabWidget *>("SpectroscopySteps");
        advance->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 30000);
        QVERIFY2(pages->currentIndex() == 1, qPrintable(dialog.statusText()));
        QVERIFY(!dialog.hasCalibration());
        QVERIFY(dialog.findChild<ScientificPlot *>("LambdaMaskPreview")->data().sum > 0);
        advance->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 15000);
        QVERIFY2(dialog.hasCalibration(), qPrintable(dialog.statusText()));
        auto fits = dialog.findChild<QTableWidget *>("ElasticFits");
        QVERIFY(fits);
        // Calibration already selects the first accepted crystal.
        const auto elasticPlot = pages->widget(2)->findChild<SpectrumPlot *>();
        QVERIFY(elasticPlot && !elasticPlot->curves().first().x.isEmpty());
        QCOMPARE(elasticPlot->curves().first().draw, SpectrumCurve::Draw::Samples);
        QCOMPARE(elasticPlot->curves().last().draw, SpectrumCurve::Draw::Line);
        auto directory = qEnvironmentVariable("XRI_SPECTROSCOPY_SCREENSHOTS");
        if (!directory.isEmpty()) {
            QVERIFY(QDir().mkpath(directory));
            dialog.selectStep(2);
            QTest::qWait(50);
            QVERIFY(dialog.grab().save(directory + "/real-elastic.png"));
            dialog.selectStep(1);
            QTest::qWait(50);
            QVERIFY(dialog.grab().save(directory + "/real-masks.png"));
        }
        const auto dir = QFileInfo(file).dir();
        const auto files = dir.entryList({"14517_scan_*.nxs", "14524_scan_*.nxs"}, QDir::Files, QDir::Name);
        if (files.size() == 2) {
            dialog.addScans({dir.filePath(files[0]), dir.filePath(files[1])});
            dialog.selectStep(3);
            dialog.findChild<QPushButton *>("ExtractSpectrum")->click();
            QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 30000);
            QVERIFY2(dialog.hasScans(), qPrintable(dialog.statusText()));
            auto *scan = dialog.findChild<QComboBox *>("ExtractedXrsScan");
            auto *plot = dialog.findChild<SpectrumPlot *>("I0Spectrum");
            const int badPoint[] = {120, 36};
            for (int i = 0; i < 2; ++i) {
                scan->setCurrentIndex(i);
                const auto &curves = plot->curves();
                QCOMPARE(curves.size(), 3);
                const int p = badPoint[i];
                QCOMPARE(curves[2].x, QVector<double>{curves[0].x[p]});
                QVERIFY(curves[1].y[p] > curves[0].y[p]);
                qInfo() << files[i] << "point" << p + 1 << curves[0].y[p] << "->" << curves[1].y[p];
            }
            if (!directory.isEmpty())
                QVERIFY(dialog.grab().save(directory + "/real-i0.png"));
        }
    }
    void spectralMaskRealScan() {
        const QString elastic = qEnvironmentVariable("XRI_MASK_ELASTIC");
        const QString reference = qEnvironmentVariable("XRI_MASK_REFERENCE");
        if (elastic.isEmpty() || reference.isEmpty())
            QSKIP("Optional real spectral-mask scans");
        std::atomic_bool cancel{false};
        for (const QString &detector : {QStringLiteral("D_LAMBDA"), QStringLiteral("D_MINIPIX")}) {
            const auto projection = HdfFile::sumFrames(elastic, "/entry/data/" + detector, cancel);
            QVERIFY2(projection.error.isEmpty(), qPrintable(projection.error));
            QVERIFY(!projection.values.isEmpty());
            const int peak = int(std::max_element(projection.values.cbegin(), projection.values.cend()) -
                                 projection.values.cbegin());
            const QSize size(projection.width, projection.height);
            const QRect box = QRect(peak % size.width() - 6, peak / size.width() - 6, 13, 13)
                                  .intersected(QRect(QPoint(), size));
            CrystalRoi roi{detector, detector, box, RoiState::Valid, {}};
            SpectrumSettings settings;
            settings.normalizeXrs = !qEnvironmentVariableIsSet("XRI_MASK_COUNTS_ONLY");
            SpectralMaskDialog dialog(settings, {roi}, {{detector, size}}, 0, {reference}, nullptr);
            dialog.show();
            dialog.findChild<QPushButton *>("DecomposePixels")->click();
            const auto *components = dialog.findChild<QComboBox *>("SampleComponent");
            const auto counts = HdfFile::sumFrames(reference, "/entry/data/" + detector, cancel);
            QVERIFY2(counts.error.isEmpty(), qPrintable(counts.error));
            const auto pixels = roi.pixels();
            const bool hasCounts = std::any_of(pixels.cbegin(), pixels.cend(), [&](const QPoint &p) {
                return counts.values[p.y() * size.width() + p.x()] > 0;
            });
            if (!hasCounts) {
                QCOMPARE(components->count(), 0);
                QVERIFY(!dialog.findChild<QPushButton *>("ApplySpectralMask")->isEnabled());
                QVERIFY(dialog.findChild<QPushButton *>("KeepOriginalRoi")->isEnabled());
                QVERIFY(!dialog.findChild<QPushButton *>("UpdateOriginalRoi")->isEnabled());
                QCOMPARE(dialog.findChild<QLabel *>("SpectralMaskStatus")->text(),
                         QStringLiteral("候选像素在参考扫描中没有信号。"));
                continue;
            }
            QVERIFY2(components->count() == 2,
                     qPrintable(dialog.findChild<QLabel *>("SpectralMaskStatus")->text()));
            const auto selection = dialog.selection();
            QVERIFY(!selection.pixels.isEmpty());
            qInfo() << detector << box << selection.provenance;
            const auto directory = qEnvironmentVariable("XRI_SPECTROSCOPY_SCREENSHOTS");
            if (!directory.isEmpty()) {
                QDir().mkpath(directory);
                QVERIFY(dialog.grab().save(directory + "/spectral-" + detector + ".png"));
            }
        }
    }
    void spectralMaskWorkflow() {
        QTemporaryDir temp;
        const auto elastic = SpectrumFixture::create(temp.path(), true);
        const auto reference = SpectrumFixture::create(temp.path(), false);
        MainWindow window;
        window.openFile(elastic);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        auto &workbench = *window.openSpectroscopy();
        QVERIFY(workbench.loadRois(temp.filePath("test.roi.json")));
        QVERIFY(workbench.addEdgeGroup("O", "K"));
        workbench.addScans({reference});
        auto *advance = workbench.findChild<QPushButton *>("NextSpectrumStep");
        auto *calculateMask = workbench.findChild<QPushButton *>("CalculateSpectrumMask");
        auto *resetMask = workbench.findChild<QPushButton *>("ResetSpectrumMask");
        auto *maskFraction = workbench.findChild<QDoubleSpinBox *>("MaskFilterFraction");
        auto *localStatus = workbench.findChild<QLabel *>("SpectrumStatus");
        auto *pages = workbench.findChild<QTabWidget *>("SpectroscopySteps");
        auto *source = workbench.findChild<QComboBox *>("MaskPreviewSource");
        QVERIFY(advance && pages && source && calculateMask && resetMask && maskFraction && localStatus);
        QVERIFY(calculateMask->isHidden() && resetMask->isHidden() && localStatus->isVisible());
        advance->click();
        QTRY_VERIFY_WITH_TIMEOUT(!workbench.isBusy(), 10000);
        QCOMPARE(pages->currentIndex(), 1);
        QVERIFY(calculateMask->isVisible() && calculateMask->geometry().right() < advance->geometry().left());
        QVERIFY(resetMask->isVisible() && resetMask->geometry().right() < calculateMask->geometry().left());
        QVERIFY(!workbench.hasCalibration());
        QCOMPARE(source->currentIndex(), 1);
        auto *lambda = pages->widget(1)->findChild<ScientificPlot *>("LambdaMaskPreview");
        auto *mini = pages->widget(1)->findChild<ScientificPlot *>("MiniPixMaskPreview");
        QVERIFY(lambda && mini);
        QCOMPARE(lambda->data().sum, 4.);
        QCOMPARE(mini->data().sum, 2.);
        auto *corrections = workbench.findChild<QTableWidget *>("RoiCorrections");
        QVERIFY(corrections);
        corrections->setCurrentCell(5, 0); // Invalid row falls back directly to first valid crystal.
        auto *open = workbench.findChild<QPushButton *>("OpenSpectralMask");
        QVERIFY(open);
        bool finished = false;
        int revisedCount = 0;
        QTimer::singleShot(0, [&] {
            auto *dialog = workbench.findChild<SpectralMaskDialog *>("SpectralMaskDialog");
            if (!dialog) {
                if (auto *other = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                    other->reject();
                return;
            }
            auto close = qScopeGuard([dialog] { if (dialog->isVisible()) dialog->close(); });
            auto *previous = dialog->findChild<QPushButton *>("PreviousSpectralCrystal");
            auto *next = dialog->findChild<QPushButton *>("NextSpectralCrystal");
            auto *apply = dialog->findChild<QPushButton *>("ApplySpectralMask");
            auto *decomposeAll = dialog->findChild<QPushButton *>("DecomposeAllSpectralMasks");
            auto *applyBatch = dialog->findChild<QPushButton *>("ApplyBatchSpectralMask");
            auto *threshold = dialog->findChild<QDoubleSpinBox *>("CovarianceThreshold");
            auto *component = dialog->findChild<QComboBox *>("SampleComponent");
            auto *thresholdMode = dialog->findChild<QComboBox *>("CovarianceThresholdMode");
            auto *picker = dialog->findChild<QListWidget *>("SpectralCrystal");
            auto *update = dialog->findChild<QPushButton *>("UpdateOriginalRoi");
            auto *keep = dialog->findChild<QPushButton *>("KeepOriginalRoi");
            QVERIFY(picker && update && keep && decomposeAll && applyBatch && component && thresholdMode);
            QVERIFY(!update->isEnabled() && !keep->isEnabled() && !apply->isEnabled());
            QVERIFY(decomposeAll->isEnabled() && !applyBatch->isEnabled());
            QCOMPARE(picker->count(), 3);
            QVERIFY(!previous->isEnabled());
            QCOMPARE(dialog->currentRow(), 0);
            dialog->findChild<QPushButton *>("DecomposePixels")->click();
            QVERIFY(apply->isEnabled());
            next->click();
            QCOMPARE(dialog->currentRow(), 1);
            QCOMPARE(component->count(), 0);
            QVERIFY(!apply->isEnabled());
            decomposeAll->click();
            QVERIFY(apply->isEnabled() && !decomposeAll->isEnabled());
            const auto movedReference = reference + ".cache-test";
            QVERIFY(QFile::rename(reference, movedReference));
            const auto restoreReference = qScopeGuard([&] { QFile::rename(movedReference, reference); });
            previous->click();
            QCOMPARE(dialog->currentRow(), 0);
            QVERIFY(apply->isEnabled());
            auto *iterate = dialog->findChild<QPushButton *>("IterateSpectralMask");
            if (iterate->isEnabled())
                iterate->click();
            threshold->setValue(.15);
            const auto draft = dialog->selection();
            QVERIFY(!draft.pixels.isEmpty());
            dialog->activateWindow();
            QTRY_VERIFY(dialog->isActiveWindow());
            QTest::keyClick(dialog, Qt::Key_Right, Qt::AltModifier);
            QTRY_COMPARE(dialog->currentRow(), 1);
            QCOMPARE(dialog->findChild<QComboBox *>("SpectralReference")->currentText(), reference);
            QVERIFY(apply->isEnabled());
            threshold->setValue(.3);
            QTest::keyClick(dialog, Qt::Key_Left, Qt::AltModifier);
            QTRY_COMPARE(dialog->currentRow(), 0);
            QCOMPARE(threshold->value(), .15);
            QCOMPARE(dialog->selection().pixels, draft.pixels);
            QCOMPARE(dialog->selection().provenance, draft.provenance);
            apply->click();
            QCOMPARE(dialog->currentRow(), 1);
            QCOMPARE(threshold->value(), .3);
            QVERIFY(!update->isEnabled());
            QVERIFY(!corrections->item(0, 0)->text().endsWith(QStringLiteral("✓")));
            const auto directory = qEnvironmentVariable("XRI_SPECTROSCOPY_SCREENSHOTS");
            if (!directory.isEmpty()) {
                QDir().mkpath(directory);
                QVERIFY(dialog->grab().save(directory + "/crystal-navigation.png"));
            }
            next->click();
            QCOMPARE(dialog->currentRow(), 60); // Cross from LAMBDA to MINIPIX, skipping invalid ROIs.
            QVERIFY(!next->isEnabled());
            QVERIFY(apply->isEnabled());
            QVERIFY(!update->isEnabled());
            component->setCurrentIndex(1);
            thresholdMode->setCurrentIndex(1);
            threshold->setValue(-1e20);
            QVERIFY(applyBatch->isEnabled());
            applyBatch->click();
            QCOMPARE(dialog->currentRow(), 60);
            QVERIFY(update->isEnabled());
            QCOMPARE(dialog->acceptedMasks().size(), 3);
            QCOMPARE(dialog->acceptedMasks()[0].provenance, draft.provenance);
            for (int r : {1, 60}) {
                const auto batchRound = dialog->acceptedMasks()[r].provenance["rounds"].toArray().last().toObject();
                QCOMPARE(batchRound["target_component_1based"].toInt(), 2);
                QCOMPARE(batchRound["threshold_mode"].toString(), QStringLiteral("absolute"));
            }
            picker->setCurrentRow(1);
            QCOMPARE(component->currentIndex(), 1);
            QCOMPARE(threshold->value(), -1e20);
            keep->click();
            QVERIFY(!dialog->acceptedMasks().contains(1));
            picker->setCurrentRow(0);
            QVERIFY(update->isEnabled());
            threshold->setValue(.16);
            QVERIFY(!update->isEnabled());
            component->setCurrentIndex(1);
            thresholdMode->setCurrentIndex(1);
            threshold->setValue(-1e20);
            QVERIFY(apply->isEnabled());
            apply->click();
            QVERIFY(update->isEnabled());
            QCOMPARE(dialog->acceptedMasks().size(), 2);
            QCOMPARE(dialog->acceptedMasks()[0].provenance["rounds"].toArray().last().toObject()
                         .value("target_component_1based").toInt(), 2);
            picker->setCurrentRow(2);
            component->setCurrentIndex(0);
            thresholdMode->setCurrentIndex(0);
            threshold->setValue(.99);
            revisedCount = dialog->selection().pixels.size();
            QCOMPARE(revisedCount, 1);
            apply->click();
            QVERIFY(update->isEnabled());
            update->click();
            finished = true;
        });
        open->click();
        QVERIFY(finished);
        QCOMPARE(mini->data().sum, double(revisedCount));
        QVERIFY(workbench.statusText().contains(QStringLiteral("参数暂停生效")));
        QVERIFY(!corrections->item(1, 0)->text().endsWith(QStringLiteral("✓")));
        for (const int row : {0, 60})
            QVERIFY(corrections->item(row, 0)->text().endsWith(QStringLiteral("✓")));
        advance->click();
        QTRY_VERIFY_WITH_TIMEOUT(!workbench.isBusy(), 10000);
        QVERIFY2(workbench.hasCalibration(), qPrintable(workbench.statusText()));
        QCOMPARE(pages->currentIndex(), 2);
        auto *fits = pages->widget(2)->findChild<QTableWidget *>();
        QCOMPARE(fits->item(60, 1)->text(), QString("4 / %1").arg(revisedCount));
        QCOMPARE(fits->item(1, 1)->text(), QString("4 / 4"));
        workbench.selectStep(1);
        bool reviewedAgain = false;
        QTimer::singleShot(0, [&] {
            auto *dialog = workbench.findChild<SpectralMaskDialog *>();
            auto close = qScopeGuard([dialog] { dialog->reject(); });
            auto *run = dialog->findChild<QPushButton *>("DecomposePixels");
            auto *runAll = dialog->findChild<QPushButton *>("DecomposeAllSpectralMasks");
            auto *keep = dialog->findChild<QPushButton *>("KeepOriginalRoi");
            auto *update = dialog->findChild<QPushButton *>("UpdateOriginalRoi");
            auto *referenceBox = dialog->findChild<QComboBox *>("SpectralReference");
            QVERIFY(!update->isEnabled());
            runAll->click();
            for (int i = 0; i < 3; ++i) {
                QVERIFY(keep->isEnabled());
                keep->click();
            }
            QVERIFY(update->isEnabled());
            QVERIFY(dialog->acceptedMasks().isEmpty());
            referenceBox->setCurrentText(temp.filePath("missing.nxs"));
            run->click();
            QVERIFY(!keep->isEnabled() && !update->isEnabled());
            reviewedAgain = true;
        });
        open->click();
        QVERIFY(reviewedAgain && workbench.hasCalibration());

        maskFraction->setValue(.05);
        QCOMPARE(mini->data().sum, double(revisedCount));
        QVERIFY(workbench.hasCalibration());
        QVERIFY(!advance->isEnabled() && !pages->isTabEnabled(2));
        advance->click();
        QCOMPARE(pages->currentIndex(), 1);
        QVERIFY(workbench.statusText().contains(QStringLiteral("当前使用谱分解掩膜")));
        corrections->item(0, 1)->setText("invalid");
        calculateMask->click();
        QVERIFY(!workbench.isBusy() && workbench.hasCalibration() && !advance->isEnabled());
        QCOMPARE(mini->data().sum, double(revisedCount));
        QVERIFY(workbench.statusText().contains(QStringLiteral("ROI 修正必须为整数")));
        corrections->item(0, 1)->setText("0");

        auto *cancelMask = workbench.findChild<QPushButton *>("CancelSpectrumCalculation");
        QVERIFY(cancelMask);
        calculateMask->click();
        QVERIFY(workbench.isBusy() && cancelMask->isEnabled());
        cancelMask->click();
        QTRY_VERIFY_WITH_TIMEOUT(!workbench.isBusy(), 10000);
        QVERIFY(!advance->isEnabled() && workbench.hasCalibration());
        QCOMPARE(mini->data().sum, double(revisedCount));

        const auto plan = temp.filePath("spectral-mask-plan.json");
        QVERIFY(workbench.saveConfiguration(plan));
        auto verifySwitch = [&](const QString &configuration, bool pending) {
            SpectroscopyDialog restored;
            QVERIFY(restored.importConfiguration(configuration));
            auto *restoredNext = restored.findChild<QPushButton *>("NextSpectrumStep");
            auto *restoredTabs = restored.findChild<QTabWidget *>("SpectroscopySteps");
            restoredNext->click();
            QTRY_VERIFY_WITH_TIMEOUT(!restored.isBusy(), 10000);
            auto *restoredPreview = restored.findChild<ScientificPlot *>("MiniPixMaskPreview");
            QCOMPARE(restoredTabs->currentIndex(), 1);
            QCOMPARE(restoredNext->isEnabled(), !pending);
            if (pending)
                QVERIFY(restoredPreview->data().values.isEmpty() && !restoredTabs->isTabEnabled(2));
            else
                QCOMPARE(restoredPreview->data().sum, double(revisedCount));
            restored.findChild<QPushButton *>("CalculateSpectrumMask")->click();
            QTRY_VERIFY_WITH_TIMEOUT(!restored.isBusy(), 10000);
            QCOMPARE(restoredPreview->data().sum, 3.);
            QVERIFY(restoredNext->isEnabled() && restoredTabs->isTabEnabled(2));
        };
        const auto roiPath = temp.filePath("test.roi.json");
        const auto movedRoi = temp.filePath("moved.roi.json");
        QVERIFY(QFile::rename(roiPath, movedRoi));
        verifySwitch(plan, true);
        QVERIFY(QFile::rename(movedRoi, roiPath));

        QFile savedPlan(plan);
        QVERIFY(savedPlan.open(QIODevice::ReadOnly));
        auto oldPlan = QJsonDocument::fromJson(savedPlan.readAll()).object();
        auto groups = oldPlan["groups"].toArray();
        auto group = groups[0].toObject();
        QVERIFY(group.contains("base_roi_snapshot"));
        group.remove("base_roi_snapshot");
        group.remove("manual_calculation_pending");
        groups[0] = group;
        oldPlan["groups"] = groups;
        QFile legacy(temp.filePath("legacy-spectral-mask-plan.json"));
        QVERIFY(legacy.open(QIODevice::WriteOnly));
        QVERIFY(legacy.write(QJsonDocument(oldPlan).toJson()) > 0);
        legacy.close();
        verifySwitch(legacy.fileName(), false);

        resetMask->click();
        QTRY_VERIFY_WITH_TIMEOUT(!workbench.isBusy(), 10000);
        QVERIFY(!workbench.hasCalibration() && advance->isEnabled());
        QCOMPARE(lambda->data().sum, 8.);
        QCOMPARE(mini->data().sum, 4.);
        QCOMPARE(maskFraction->value(), .05);
        QCOMPARE(source->currentText(), QStringLiteral("原始 ROI 区域"));
        for (const int row : {0, 60})
            QVERIFY(!corrections->item(row, 0)->text().endsWith(QStringLiteral("✓")));
        QVERIFY(workbench.statusText().contains(QStringLiteral("当前使用原始 ROI")));
        if (const auto screenshots = qEnvironmentVariable("XRI_WORKFLOW_SCREENSHOTS"); !screenshots.isEmpty())
            QVERIFY(workbench.grab().save(screenshots + "/reset-masks.png"));
        const auto resetPlan = temp.filePath("original-roi-plan.json");
        QVERIFY(workbench.saveConfiguration(resetPlan));
        {
            SpectroscopyDialog restored;
            QVERIFY(restored.importConfiguration(resetPlan));
            auto *next = restored.findChild<QPushButton *>("NextSpectrumStep");
            next->click();
            QTRY_VERIFY_WITH_TIMEOUT(!restored.isBusy(), 10000);
            QCOMPARE(restored.findChild<ScientificPlot *>("MiniPixMaskPreview")->data().sum, 4.);
            next->click();
            QTRY_VERIFY_WITH_TIMEOUT(!restored.isBusy(), 10000);
            QVERIFY2(restored.hasCalibration(), qPrintable(restored.statusText()));
        }
        advance->click();
        QTRY_VERIFY_WITH_TIMEOUT(!workbench.isBusy(), 10000);
        QVERIFY2(workbench.hasCalibration(), qPrintable(workbench.statusText()));
        QCOMPARE(fits->item(60, 1)->text(), QStringLiteral("4 / 4"));
        advance->click();
        QTRY_VERIFY_WITH_TIMEOUT(!workbench.isBusy(), 10000);
        QVERIFY2(workbench.hasScans(), qPrintable(workbench.statusText()));
        workbench.selectStep(1);
        calculateMask->click();
        QTRY_VERIFY_WITH_TIMEOUT(!workbench.isBusy(), 10000);
        QVERIFY(!workbench.hasCalibration());
        QCOMPARE(pages->currentIndex(), 1);
        QVERIFY(advance->isEnabled() && pages->isTabEnabled(2));
        QCOMPARE(mini->data().sum, 3.);
        QCOMPARE(lambda->data().sum, 6.);
        QVERIFY(!corrections->item(60, 0)->text().endsWith(QStringLiteral("✓")));
        QVERIFY(workbench.statusText().contains(QStringLiteral("已应用参数掩膜")));
        resetMask->click();
        QTRY_VERIFY_WITH_TIMEOUT(!workbench.isBusy(), 10000);
        QCOMPARE(mini->data().sum, 4.);
        QCOMPARE(lambda->data().sum, 8.);
    }
    void spectroscopyWorkflow() {
        QTemporaryDir temp;
        auto elastic = SpectrumFixture::create(temp.path(), true);
        auto xrs = SpectrumFixture::create(temp.path(), false);
        auto reverse = SpectrumFixture::create(temp.path(), false, true);
        MainWindow window;
        window.openFile(elastic);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        auto action = window.findChild<QAction *>("SpectroscopyStep0");
        QVERIFY(action && action->isEnabled());
        action->trigger();
        auto dialog = window.findChild<SpectroscopyDialog *>();
        QVERIFY(dialog);
        QVERIFY(dialog->loadRois(temp.path() + "/test.roi.json"));
        QVERIFY(dialog->addEdgeGroup("O", "K"));
        dialog->addScans({xrs, reverse});
        auto next = dialog->findChild<QPushButton *>("NextSpectrumStep");
        auto edgeGroups = dialog->findChild<QTableWidget *>("SpectroscopyEdgeGroups");
        auto fitPeak = dialog->findChild<QPushButton *>("FitElasticPeaks");
        auto extract = dialog->findChild<QPushButton *>("ExtractSpectrum");
        auto combine = dialog->findChild<QPushButton *>("CombineSpectrum");
        auto save = dialog->findChild<QPushButton *>("SaveSpectrum");
        QVERIFY(next && fitPeak && extract && combine && save);
        QVERIFY(!dialog->findChild<QPushButton *>("CalibrateSpectrum"));
        QVERIFY(!extract->isEnabled() && !combine->isEnabled() && !save->isEnabled());
        dialog->selectStep(1);
        QVERIFY(next->isVisible() && !fitPeak->isVisible() && !extract->isVisible());
        QTest::mouseClick(next, Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY2(dialog->hasCalibration(), qPrintable(dialog->statusText()));
        auto *tabs = dialog->findChild<QTabWidget *>("SpectroscopySteps");
        auto *elasticSplit = dialog->findChild<QSplitter *>("ElasticResultsSplitter");
        QVERIFY(elasticSplit && elasticSplit->orientation() == Qt::Horizontal);
        QVERIFY(fitPeak->isVisible() && fitPeak->x() < next->x());
        auto *fitThreshold = dialog->findChild<QDoubleSpinBox *>("ElasticMinimumRSquared");
        QVERIFY(fitThreshold);
        fitThreshold->setValue(.75);
        QVERIFY(!next->isEnabled() && !tabs->isTabEnabled(3));
        dialog->selectStep(3);
        QCOMPARE(tabs->currentIndex(), 2);
        fitPeak->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY(dialog->hasCalibration() && fitPeak->isVisible() && next->isEnabled());
        QVERIFY(extract->isEnabled());
        auto editor = window.openRoi(elastic, temp.path() + "/test.roi.json");
        QTRY_VERIFY_WITH_TIMEOUT(!editor->isLoading(), 10000);
        QVERIFY(editor->imagesReady());
        editor->findChild<QPushButton *>("ReturnFromRoi")->click();
        QVERIFY(dialog->hasCalibration());
        dialog->selectStep(2);
        QTest::mouseClick(next, Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY2(dialog->hasScans(), qPrintable(dialog->statusText()));
        QCOMPARE(tabs->currentIndex(), 3);
        auto *plot = dialog->findChild<SpectrumPlot *>("I0Spectrum");
        auto *repair = dialog->findChild<QCheckBox *>("RepairXrsGlitches");
        auto *drop = dialog->findChild<QDoubleSpinBox *>("GlitchDropPercent");
        QVERIFY(repair->isVisible() && drop->value() == 5. && !fitPeak->isVisible());
        QCOMPARE(plot->curves().size(), 3);
        repair->click();
        QVERIFY(!dialog->hasScans() && !drop->isEnabled() && !next->isEnabled());
        extract->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY(next->isEnabled());
        QCOMPARE(plot->curves().size(), 2);
        QCOMPARE(plot->curves()[0].y, plot->curves()[1].y);
        repair->click();
        QVERIFY(!dialog->hasScans() && !next->isEnabled());
        extract->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY(next->isEnabled());
        QTest::mouseClick(next, Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY2(dialog->hasResult(), qPrintable(dialog->statusText()));
        QVERIFY(edgeGroups);
        QCOMPARE(edgeGroups->item(0, 2)->text(), QStringLiteral("已叠加"));
        QCOMPARE(tabs->currentIndex(), 4);
        QCOMPARE(plot->curves().size(), 3);
        QVERIFY(save->isEnabled());
        auto *qMaximum = dialog->findChild<QDoubleSpinBox *>("SpectrumQMaximum");
        QVERIFY(qMaximum);
        qMaximum->setFocus();
        QTest::keyClick(qMaximum, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClicks(qMaximum, "9.9");
        QCOMPARE(qMaximum->value(), 9.9);
        QVERIFY(!next->isEnabled() && !tabs->isTabEnabled(6) && !save->isEnabled());
        combine->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY(dialog->hasResult() && next->isEnabled());
        auto curve = dialog->findChild<SpectrumPlot *>("CombinedSpectrum");
        QVERIFY(curve && !curve->curves().isEmpty());
        auto *rawChoice = dialog->findChild<QComboBox *>("RawResultSpectrum");
        auto *rawPrevious = dialog->findChild<QToolButton *>("PreviousRawResultSpectrum");
        auto *rawNext = dialog->findChild<QToolButton *>("NextRawResultSpectrum");
        QVERIFY(rawChoice && rawPrevious && rawNext);
        QVERIFY(!rawPrevious->isEnabled() && rawNext->isEnabled());
        QCOMPARE(curve->curves().size(), dialog->result().modules.size() + 1);
        QCOMPARE(curve->curves().constFirst().y, dialog->result().total);
        const auto verifyModules = [&](int firstModule) {
            int index = firstModule;
            for (auto module = dialog->result().modules.cbegin(); module != dialog->result().modules.cend(); ++module) {
                const auto &series = curve->curves().at(index++);
                if (module.key() == "VB" || module.key() == "VD") {
                    QCOMPARE(series.name, module.key());
                    QCOMPARE(series.draw, SpectrumCurve::Draw::Samples);
                    QCOMPARE(series.y, module.value());
                } else {
                    QVERIFY(std::all_of(module.value().cbegin(), module.value().cend(), [](double y) { return y == 0.; }));
                    QCOMPARE(series.name, SpectroscopyDialog::tr("%1（失效）").arg(module.key()));
                    QCOMPARE(series.draw, SpectrumCurve::Draw::LegendOnly);
                    QVERIFY(series.y.isEmpty());
                }
            }
        };
        verifyModules(1);
        rawNext->click();
        QCOMPARE(rawChoice->currentText(), QStringLiteral("各模组谱"));
        QCOMPARE(curve->curves().size(), dialog->result().modules.size());
        verifyModules(0);
        rawNext->click();
        QCOMPARE(rawChoice->currentText(), QStringLiteral("全部单晶体谱"));
        QCOMPARE(curve->curves().size(), 3);
        rawPrevious->click();
        QCOMPARE(rawChoice->currentText(), QStringLiteral("各模组谱"));
        rawChoice->setCurrentIndex(rawChoice->findData("VB"));
        QCOMPARE(curve->curves().size(), 1);
        QCOMPARE(curve->curves().first().y, dialog->result().modules.value("VB"));
        const int vbCrystals = rawChoice->findData("crystals:VB");
        const int vdCrystals = rawChoice->findData("crystals:VD");
        const int vuCrystals = rawChoice->findData("crystals:VU");
        QVERIFY(vbCrystals >= 0 && vdCrystals >= 0 && vuCrystals >= 0);
        rawChoice->setCurrentIndex(vbCrystals);
        QCOMPARE(curve->curves().size(), 2);
        for (int r = 0; r < 2; ++r) {
            QVERIFY(curve->curves()[r].name.startsWith("VB-"));
            QCOMPARE(curve->curves()[r].x, dialog->result().energyTransferEv);
            QCOMPARE(curve->curves()[r].y, dialog->result().crystals[r]);
        }
        rawChoice->setCurrentIndex(vdCrystals);
        QCOMPARE(curve->curves().size(), 1);
        QVERIFY(curve->curves().constFirst().name.startsWith("VD-"));
        QCOMPARE(curve->curves().constFirst().y, dialog->result().crystals[60]);
        rawChoice->setCurrentIndex(vuCrystals);
        QCOMPARE(curve->curves().size(), 1);
        QCOMPARE(curve->curves().constFirst().draw, SpectrumCurve::Draw::LegendOnly);
        QVERIFY(!curve->grab().isNull());
        rawChoice->setCurrentIndex(rawChoice->count() - 1);
        QVERIFY(rawPrevious->isEnabled() && !rawNext->isEnabled());
        QCOMPARE(curve->curves().first().name, QStringLiteral("扫描叠加"));
        rawChoice->setCurrentIndex(0);
        auto *splitter = dialog->findChild<QSplitter *>("SpectrumResultsSplitter");
        auto *toggle = dialog->findChild<QToolButton *>("ToggleSpectrumParameters");
        auto *parameters = dialog->findChild<QWidget *>("SpectrumResultParameters");
        QVERIFY(splitter && toggle && parameters && parameters->isVisible());
        QCOMPARE(toggle->iconSize(), QSize(12, 12));
        QVERIFY(!toggle->icon().isNull() && toggle->autoRaise());
        QCOMPARE(splitter->orientation(), Qt::Horizontal);
        const int expandedWidth = splitter->width();
        toggle->click();
        QTRY_VERIFY(!parameters->isVisible() && splitter->width() > expandedWidth);
        QVERIFY(dialog->hasResult());
        const auto resultImages = qEnvironmentVariable("XRI_SPECTROSCOPY_SCREENSHOTS");
        if (!resultImages.isEmpty())
            QVERIFY(dialog->grab().save(resultImages + "/result-collapsed.png"));
        toggle->click();
        QTRY_VERIFY(parameters->isVisible());
        if (!resultImages.isEmpty())
            QVERIFY(dialog->grab().save(resultImages + "/result-expanded.png"));
        QVERIFY(std::abs(dialog->result().total[10] -
                         15 * (10 + .5 * dialog->result().energyTransferEv[10])) < 1e-5);
        auto acquisition = dialog->findChild<QComboBox *>("ComptonAcquisition");
        auto *peakSplit = dialog->findChild<QSplitter *>("ComptonPeakSplitter");
        auto loadWide = dialog->findChild<QPushButton *>("LoadComptonWideSpectrum");
        auto peakPlot = dialog->findChild<SpectrumPlot *>("ComptonPeakSpectrum");
        auto peakCrystal = dialog->findChild<QComboBox *>("ComptonPeakCrystal");
        auto peakCoverage = dialog->findChild<QLabel *>("ComptonPeakCoverage");
        auto spliceInfo = dialog->findChild<QLabel *>("ComptonSpliceInfo");
        auto limitPeak = dialog->findChild<QCheckBox *>("LimitComptonPeakRange");
        auto normalizeNear = dialog->findChild<QCheckBox *>("NormalizeComptonNearEdge");
        auto peakLo = dialog->findChild<QDoubleSpinBox *>("ComptonPeakMinimum");
        auto peakHi = dialog->findChild<QDoubleSpinBox *>("ComptonPeakMaximum");
        auto splice = dialog->findChild<QPushButton *>("SpliceComptonPeak");
        auto fullScan = dialog->findChild<QPushButton *>("ApplyComptonFullScan");
        auto fitBackground = dialog->findChild<QPushButton *>("SubtractCurrentBackground");
        auto fitStatus = dialog->findChild<QPushButton *>("OpenBackgroundFitStatus");
        auto backgroundInput = dialog->findChild<QLabel *>("BackgroundInputInfo");
        auto backgroundPlot = dialog->findChild<SpectrumPlot *>("MomentumBackgroundDiagnostics");
        auto backgroundSidebar = dialog->findChild<QWidget *>("BackgroundParameters");
        auto toggleBackground = dialog->findChild<QToolButton *>("ToggleBackgroundParameters");
        auto corrected = dialog->findChild<SpectrumPlot *>("CorrectedCrystalSpectrum");
        auto scope = dialog->findChild<QComboBox *>("BackgroundScope");
        auto diagnostic = dialog->findChild<QComboBox *>("BackgroundDiagnosticCrystal");
        auto previousPreview = dialog->findChild<QToolButton *>("PreviousBackgroundPreview");
        auto nextPreview = dialog->findChild<QToolButton *>("NextBackgroundPreview");
        auto fitPolynomial = dialog->findChild<QPushButton *>("FitBackground_polynomial");
        auto fitCompton = dialog->findChild<QPushButton *>("FitBackground_compton_peak");
        auto enableCompton = dialog->findChild<QCheckBox *>("EnableBackground_compton_peak");
        auto enableAsym = dialog->findChild<QCheckBox *>("EnableBackground_asymmetry");
        auto enableHf = dialog->findChild<QCheckBox *>("EnableBackground_hf_core");
        auto enablePolynomial = dialog->findChild<QCheckBox *>("EnableBackground_polynomial");
        auto polynomialOrder = dialog->findChild<QSpinBox *>("BackgroundPolynomialOrder");
        auto measureCompton = dialog->findChild<QCheckBox *>("MeasureCompton");
        auto protectedWindows = dialog->findChild<QLineEdit *>("BackgroundProtectedWindows");
        auto backgroundResults = dialog->findChild<QComboBox *>("BackgroundResultView");
        auto *nearChoice = dialog->findChild<QComboBox *>("BackgroundResultSpectrum");
        auto *nearPrevious = dialog->findChild<QToolButton *>("PreviousNearEdgeSpectrum");
        auto *nearNext = dialog->findChild<QToolButton *>("NextNearEdgeSpectrum");
        auto *smoothSpectrum = dialog->findChild<QCheckBox *>("CompareSmoothedSpectrum");
        auto *smoothingWindow = dialog->findChild<QSpinBox *>("SpectrumSmoothingWindow");
        auto *smoothingOrder = dialog->findChild<QSpinBox *>("SpectrumSmoothingOrder");
        auto comptonWindows = dialog->findChild<QLineEdit *>("BackgroundWindows_compton_peak");
        QVERIFY(acquisition && peakSplit && loadWide && peakPlot && peakCrystal && peakCoverage && spliceInfo &&
                normalizeNear && limitPeak && peakLo && peakHi && splice && fitBackground && corrected &&
                backgroundInput && backgroundPlot && scope && diagnostic && fitPolynomial && fitCompton &&
                enableCompton && enableAsym && enableHf && enablePolynomial && measureCompton && protectedWindows &&
                backgroundResults && comptonWindows);
        QVERIFY(previousPreview && nextPreview && fitStatus);
        QVERIFY(!dialog->findChild<QPushButton *>("RunMomentumBackground"));
        QVERIFY(!dialog->findChild<QListWidget *>("BackgroundBatchTargets"));
        QVERIFY(nearChoice && nearPrevious && nearNext && fullScan);
        QVERIFY(polynomialOrder && smoothSpectrum && smoothingWindow && smoothingOrder);
        QVERIFY(backgroundSidebar && toggleBackground);
        QCOMPARE(fitBackground->parentWidget(), next->parentWidget());
        QVERIFY(!fitBackground->isVisible());
        QVERIFY(!dialog->findChild<QPushButton *>("FitComptonPeak"));
        QVERIFY(!dialog->findChild<QComboBox *>("BackgroundSpectrumSource"));
        auto finishBackgroundManually = [&](bool preserveAllRaw = false) {
            QVERIFY(!next->isEnabled() && !tabs->isTabEnabled(7) && fitBackground->isEnabled());
            if (preserveAllRaw) {
                for (int index = 0; index < diagnostic->count(); ++index) {
                    diagnostic->setCurrentIndex(index);
                    QVERIFY(fitBackground->isEnabled());
                    fitBackground->click();
                }
            } else {
                fitBackground->click();
            }
            QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
            QCOMPARE(tabs->currentIndex(), 6);
            QVERIFY(next->isEnabled() && tabs->isTabEnabled(7));
            next->click();
        };

        QVERIFY(!measureCompton->isChecked() && !tabs->isTabEnabled(5));
        next->click();
        QCOMPARE(tabs->currentIndex(), 6);
        QVERIFY(backgroundInput->text().contains(QStringLiteral("第 5 步原始谱")));
        QVERIFY(backgroundSidebar->isVisible() && fitBackground->isVisible());
        QTRY_VERIFY(fitBackground->geometry().right() < next->geometry().left());
        auto windowError = dialog->findChild<QLabel *>("BackgroundWindowError_polynomial");
        auto polynomialWindows = dialog->findChild<QLineEdit *>("BackgroundWindows_polynomial");
        QVERIFY(windowError && polynomialWindows && windowError->isVisible() && !fitPolynomial->isEnabled());
        polynomialWindows->setText("invalid");
        QVERIFY(windowError->isVisible() && !fitPolynomial->isEnabled());
        polynomialWindows->setText("0:10");
        protectedWindows->setText("0:10");
        QVERIFY(windowError->isVisible() && !fitPolynomial->isEnabled());
        protectedWindows->clear();
        QVERIFY(windowError->isHidden() && fitPolynomial->isEnabled());
        QCOMPARE(fitBackground->geometry().center().y(), next->geometry().center().y());
        const int expandedPlotWidth = backgroundPlot->width();
        toggleBackground->click();
        QTRY_VERIFY(!backgroundSidebar->isVisible() && backgroundPlot->width() > expandedPlotWidth);
        QVERIFY(toggleBackground->isVisible() && fitBackground->isVisible());
        toggleBackground->click();
        QTRY_VERIFY(backgroundSidebar->isVisible() && fitBackground->isVisible());
        QVERIFY(!enableHf->isEnabled() && !enableAsym->isEnabled() && !enableCompton->isEnabled());
        enablePolynomial->setChecked(false);
        finishBackgroundManually(true);
        QCOMPARE(tabs->currentIndex(), 7);
        QVERIFY(!fitBackground->isVisible());
        QCOMPARE(nearChoice->currentText(), QStringLiteral("总谱与各模组"));
        QVERIFY(!nearPrevious->isEnabled() && nearNext->isEnabled() && !backgroundResults->isVisible());
        QCOMPARE(corrected->curves().size(), 3);
        QCOMPARE(corrected->curves().first().name, QStringLiteral("Total"));
        QVERIFY(std::abs(corrected->curves().first().y[10] - dialog->result().total[10]) < 1e-8);
        QVERIFY(!smoothingWindow->isEnabled() && !smoothingOrder->isEnabled());
        const auto total = corrected->curves().first();
        smoothSpectrum->setChecked(true);
        QVERIFY(smoothingWindow->isEnabled() && smoothingOrder->isEnabled());
        QCOMPARE(corrected->curves().size(), 6);
        QCOMPARE(corrected->curves().first().y, total.y);
        QCOMPARE(corrected->curves()[3].x, total.x);
        QCOMPARE(corrected->curves()[3].name, QStringLiteral("Total · 平滑"));
        const auto initiallySmoothed = corrected->curves()[3].y;
        smoothingWindow->setValue(10);
        QCOMPARE(smoothingWindow->value(), 11);
        QVERIFY(corrected->curves()[3].y != initiallySmoothed);
        smoothSpectrum->setChecked(false);
        QCOMPARE(corrected->curves().size(), 3);
        nearNext->click();
        QCOMPARE(nearChoice->currentText(), QStringLiteral("各模组谱"));
        QCOMPARE(corrected->curves().size(), 2);
        for (const auto &module : corrected->curves())
            QVERIFY(std::abs(module.y[10] - dialog->result().modules.value(module.name)[10]) < 1e-8);
        nearNext->click();
        QCOMPARE(nearChoice->currentText(), QStringLiteral("全部单晶体谱"));
        QCOMPARE(corrected->curves().size(), 3);
        QCOMPARE(corrected->curves()[0].name, QStringLiteral("VB-A1"));
        QCOMPARE(corrected->curves()[0].y, dialog->result().crystals[0]);
        nearPrevious->click();
        QCOMPARE(nearChoice->currentText(), QStringLiteral("各模组谱"));
        nearChoice->setCurrentIndex(nearChoice->findText(QStringLiteral("VB 模组谱")));
        QCOMPARE(corrected->curves().size(), 1);
        QCOMPARE(corrected->curves().first().y, dialog->result().modules.value("VB"));
        QVERIFY(backgroundResults->isVisible());
        nearChoice->setCurrentIndex(nearChoice->findText(QStringLiteral("全部晶体等权平均")));
        QCOMPARE(corrected->curves().size(), 1);
        QVERIFY(std::abs(corrected->curves().first().y[10] * 3. - dialog->result().total[10]) < 1e-8);

        dialog->selectStep(6);
        scope->setCurrentIndex(1);
        finishBackgroundManually(true);
        QCOMPARE(tabs->currentIndex(), 7);
        QCOMPARE(nearChoice->currentText(), QStringLiteral("总谱与各模组"));
        QCOMPARE(corrected->curves().size(), 3);
        QCOMPARE(nearChoice->findText(QStringLiteral("全部单晶体谱")), -1);

        dialog->selectStep(6);
        scope->setCurrentIndex(2);
        QCOMPARE(backgroundPlot->curves().size(), 1);
        const auto raw = backgroundPlot->curves().first();
        protectedWindows->setText("unused");
        finishBackgroundManually();
        QCOMPARE(tabs->currentIndex(), 7);
        QCOMPARE(nearChoice->count(), 1);
        QVERIFY(!nearPrevious->isEnabled() && !nearNext->isEnabled());
        QCOMPARE(corrected->curves().size(), 1);
        QCOMPARE(corrected->curves().first().name, QStringLiteral("原谱"));
        QCOMPARE(corrected->curves().first().x, raw.x);
        QCOMPARE(corrected->curves().first().y, raw.y);
        auto previous = dialog->findChild<QPushButton *>("PreviousSpectrumStep");
        QVERIFY(previous);
        previous->click();
        QCOMPARE(tabs->currentIndex(), 6);
        previous->click();
        QCOMPARE(tabs->currentIndex(), 4);

        measureCompton->setChecked(true);
        QCOMPARE(tabs->isTabEnabled(5), true);
        scope->setCurrentIndex(0);
        QVERIFY(!tabs->isTabEnabled(6));
        QVERIFY(enableHf->isChecked() && enableAsym->isChecked() && enableCompton->isChecked());
        enableHf->setChecked(false);
        enableAsym->setChecked(false);
        enableCompton->setChecked(false);
        enablePolynomial->setChecked(true);
        protectedWindows->clear();

        next->click();
        QCOMPARE(tabs->currentIndex(), 5);
        QCOMPARE(tabs->tabText(5), QStringLiteral("6 Compton 峰分析"));
        QCOMPARE(acquisition->itemText(0), QStringLiteral("Full Scan"));
        QCOMPARE(acquisition->itemText(1), QStringLiteral("独立测量"));
        QCOMPARE(peakSplit->orientation(), Qt::Horizontal);
        QVERIFY(peakSplit->widget(0)->isAncestorOf(acquisition) && peakSplit->widget(1)->isAncestorOf(peakPlot));
        QVERIFY(!normalizeNear->isVisible() && !normalizeNear->isChecked());
        QVERIFY(!loadWide->isVisible() && !splice->isVisible() && peakPlot->curves().size() == 1);
        QCOMPARE(peakPlot->curves().first().name, QStringLiteral("full_scan"));
        QCOMPARE(peakPlot->curves().first().x, dialog->result().energyTransferEv);
        QCOMPARE(peakCrystal->currentText(), QStringLiteral("总谱"));
        QVERIFY(std::abs(peakPlot->curves().first().y[10] - dialog->result().total[10]) < 1e-8);
        const int vb = peakCrystal->findData("module:VB");
        QVERIFY(vb >= 0);
        peakCrystal->setCurrentIndex(vb);
        QVERIFY(std::abs(peakPlot->curves().first().y[10] - dialog->result().modules.value("VB")[10]) < 1e-8);
        const int crystal = peakCrystal->findData("crystal:VB-A1");
        QVERIFY(crystal >= 0);
        peakCrystal->setCurrentIndex(crystal);
        dialog->findChild<QLineEdit *>("BackgroundWindows_polynomial")->setText("0:1.5,8.5:10");
        QVERIFY(!next->isEnabled() && !tabs->isTabEnabled(6) && fullScan->isEnabled());
        fullScan->click();
        QVERIFY(next->isEnabled());
        next->click();
        QCOMPARE(tabs->currentIndex(), 6);
        QCOMPARE(tabs->tabText(6), QStringLiteral("7 背景分析"));
        QVERIFY(!fitBackground->isEnabled() && fitPolynomial->isEnabled() && corrected->curves().isEmpty());
        QVERIFY(enableHf->isEnabled() && enableAsym->isEnabled() && enableCompton->isEnabled());
        QVERIFY(backgroundInput->text().contains("Full Scan"));
        QCOMPARE(backgroundPlot->curves().size(), 1);
        QCOMPARE(backgroundPlot->curves().first().x, dialog->result().energyTransferEv);
        QCOMPARE(diagnostic->currentIndex(), 0);
        QVERIFY(!previousPreview->isEnabled() && nextPreview->isEnabled());
        const auto firstPreview = backgroundPlot->curves().first().y;
        nextPreview->click();
        QCOMPARE(diagnostic->currentIndex(), 1);
        QVERIFY(previousPreview->isEnabled() && backgroundPlot->curves().first().y != firstPreview);
        previousPreview->click();
        QCOMPARE(backgroundPlot->curves().first().y, firstPreview);
        diagnostic->setCurrentIndex(diagnostic->count() - 1);
        QVERIFY(previousPreview->isEnabled() && !nextPreview->isEnabled());
        diagnostic->setCurrentIndex(0);
        fitPolynomial->click();
        QTRY_VERIFY_WITH_TIMEOUT(fitBackground->isEnabled(), 10000);
        QCOMPARE(backgroundPlot->curves().size(), 2);
        const auto sourceBackground = backgroundPlot->curves().last().y;
        fitStatus->click();
        auto statusDialog = dialog->findChild<QDialog *>("BackgroundFitStatus");
        auto statusTable = dialog->findChild<QTableWidget *>("BackgroundFitStatusTable");
        auto fitDetails = dialog->findChild<QPlainTextEdit *>("BackgroundFitDetails");
        auto destination = dialog->findChild<QListWidget *>("BackgroundTransferTarget");
        auto applyBackground = dialog->findChild<QPushButton *>("ApplySavedBackground");
        QVERIFY(statusDialog && statusDialog->isVisible() && !statusDialog->isModal());
        QVERIFY(statusTable && fitDetails && destination && applyBackground);
        QCOMPARE(statusTable->rowCount(), 6);
        QVERIFY(fitDetails->toPlainText().contains("B(E)"));
        statusDialog->close();
        polynomialWindows->setText("460:510");
        fitStatus->click();
        QVERIFY(fitDetails->toPlainText().contains("B(E)"));
        const auto findTarget = [&](int scope, const QString &label) -> QListWidgetItem * {
            for (int i = 0; i < destination->count(); ++i) {
                auto *item = destination->item(i);
                if (item->data(Qt::UserRole).toList() == QVariantList{scope, label})
                    return item;
            }
            return nullptr;
        };
        auto *crystalTarget = findTarget(0, "VB-A2");
        auto *middle = findTarget(0, "VD-A1");
        auto *moduleTarget = findTarget(1, "VB");
        QVERIFY(crystalTarget && middle && moduleTarget);
        const auto selectTarget = [&](QListWidgetItem *item, Qt::KeyboardModifiers modifiers) {
            destination->scrollToItem(item);
            QTest::mouseClick(destination->viewport(), Qt::LeftButton, modifiers,
                              destination->visualItemRect(item).center());
        };
        selectTarget(crystalTarget, Qt::NoModifier);
        selectTarget(moduleTarget, Qt::ShiftModifier);
        QCOMPARE(destination->selectedItems().size(), 3);
        selectTarget(middle, Qt::ControlModifier);
        QCOMPARE(destination->selectedItems().size(), 2);
        QVERIFY(applyBackground->isEnabled());
        applyBackground->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY(!findTarget(0, "VB-A2") && !findTarget(1, "VB") && findTarget(0, "VD-A1"));
        if (!resultImages.isEmpty())
            QVERIFY(statusDialog->grab().save(resultImages + "/background-status.png"));
        statusDialog->close();
        diagnostic->setCurrentIndex(diagnostic->findData("VB-A2"));
        QCOMPARE(backgroundPlot->curves().size(), 3);
        QCOMPARE(backgroundPlot->curves()[1].y, sourceBackground);
        for (qsizetype i = 0; i < sourceBackground.size(); ++i)
            QCOMPARE(backgroundPlot->curves().last().y[i],
                     backgroundPlot->curves().first().y[i] - sourceBackground[i]);
        QVERIFY(next->isEnabled());
        polynomialWindows->setText("0:1,9:10");
        scope->setCurrentIndex(1);
        QVERIFY(!enableHf->isEnabled() && !enableAsym->isEnabled() && enableCompton->isEnabled());
        diagnostic->setCurrentIndex(diagnostic->findData("VB"));
        QCOMPARE(backgroundPlot->curves().first().y[10], dialog->result().modules.value("VB")[10]);
        QCOMPARE(backgroundPlot->curves().last().y[10], dialog->result().modules.value("VB")[10] - sourceBackground[10]);
        scope->setCurrentIndex(2);
        QCOMPARE(backgroundPlot->curves().first().y[10], dialog->result().total[10]);
        QVERIFY(!previousPreview->isEnabled() && !nextPreview->isEnabled());
        QVERIFY(!enableHf->isEnabled() && !enableAsym->isEnabled() && enableCompton->isEnabled());
        fitPolynomial->click();
        QTRY_VERIFY_WITH_TIMEOUT(fitBackground->isEnabled(), 10000);
        QCOMPARE(backgroundPlot->curves().size(), 2);
        polynomialOrder->setValue(2);
        QVERIFY(!fitBackground->isEnabled() && fitPolynomial->isEnabled() && !next->isEnabled());
        QCOMPARE(backgroundPlot->curves().size(), 1);
        fitPolynomial->click();
        QTRY_VERIFY_WITH_TIMEOUT(fitBackground->isEnabled(), 10000);
        finishBackgroundManually();
        QCOMPARE(tabs->currentIndex(), 7);
        dialog->findChild<QDoubleSpinBox *>("CorrectedEnergyMinimum")->setValue(2);
        dialog->findChild<QDoubleSpinBox *>("CorrectedEnergyMaximum")->setValue(4);
        QCOMPARE(corrected->curves().first().x.first(), 2.);
        QCOMPARE(corrected->curves().first().x.last(), 4.);
        dialog->selectStep(6);
        polynomialOrder->setValue(1);
        scope->setCurrentIndex(0);
        QVERIFY(enableHf->isEnabled() && enableAsym->isEnabled() && !fitBackground->isEnabled());
        QVERIFY(!corrected->curves().isEmpty());
        dialog->selectStep(5);
        ProcessedSpectrum wide;
        wide.intensityUnit = "Intensity / |I0|";
        const auto label = peakCrystal->currentText();
        const auto nearReference = peakPlot->curves().first();
        const auto slope = .5 * (nearReference.y.last() - nearReference.y.first()) /
                           (nearReference.x.last() - nearReference.x.first());
        auto &wideSamples = wide.crystals[label];
        for (int energy = 100; energy <= 300; energy += 20) {
            wide.energyEv.append(energy);
            wideSamples.append(.5 * nearReference.y.first() + slope * (energy - nearReference.x.first()) +
                               50. * std::pow(1. + .41421356237 * std::pow((energy - 200.) / 30., 2.), -2.));
        }
        const auto widePath = temp.filePath("wide.h5");
        SpectrumProcessing::save(widePath, wide);
        acquisition->setCurrentIndex(1);
        QVERIFY(loadWide->isVisible() && splice->isVisible() && !splice->isEnabled() && peakPlot->curves().isEmpty());
        QVERIFY(normalizeNear->isVisible() && normalizeNear->isEnabled());
        dialog->setAvailableFiles({});
        chooseWorkflowFile(loadWide, widePath);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QCOMPARE(peakPlot->curves().size(), 2);
        QCOMPARE(peakPlot->curves()[0].x, wide.energyEv);
        QCOMPARE(peakPlot->curves()[1].x, dialog->result().energyTransferEv);
        QCOMPARE(peakPlot->curves()[1].draw, SpectrumCurve::Draw::Circles);
        QVERIFY(peakCoverage->text().contains(QStringLiteral("两段能区相离")));
        QVERIFY(peakCoverage->text().contains(QStringLiteral("近边谱由 2 次扫描叠加")));
        const auto summedNear = peakPlot->curves()[1].y;
        normalizeNear->click();
        QCOMPARE(peakPlot->curves()[0].y, wideSamples);
        QCOMPARE(peakPlot->curves()[1].x, dialog->result().energyTransferEv);
        for (qsizetype i = 0; i < summedNear.size(); ++i)
            QCOMPARE(peakPlot->curves()[1].y[i], summedNear[i] / 2.);
        QVERIFY(peakCoverage->text().contains(QStringLiteral("近边谱已按 2 次扫描取平均")));
        if (!resultImages.isEmpty())
            QVERIFY(dialog->grab().save(resultImages + "/compton-near-edge-average.png"));
        normalizeNear->click();
        QCOMPARE(peakPlot->curves()[1].y, summedNear);
        limitPeak->setChecked(true);
        peakLo->setValue(120);
        peakHi->setValue(280);
        const auto selectedEnergy = wide.energyEv.mid(1, 9);
        QCOMPARE(peakPlot->curves().size(), 1);
        QCOMPARE(peakPlot->curves().first().x, selectedEnergy);
        QVERIFY(peakCoverage->text().contains(QStringLiteral("9 个点")));
        QVERIFY(splice->isEnabled());
        splice->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QCOMPARE(tabs->currentIndex(), 5);
        QVERIFY(spliceInfo->isVisible() && !splice->isEnabled() && peakPlot->curves().size() == 1);
        limitPeak->setChecked(false);
        QCOMPARE(peakPlot->curves().first().x, wide.energyEv);
        if (!resultImages.isEmpty())
            QVERIFY(dialog->grab().save(resultImages + "/compton-splice.png"));
        normalizeNear->click();
        QVERIFY(!spliceInfo->isVisible() && splice->isEnabled() && !next->isEnabled());
        splice->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QCOMPARE(tabs->currentIndex(), 5);
        QVERIFY(next->isEnabled());
        next->click();
        QTRY_COMPARE_WITH_TIMEOUT(tabs->currentIndex(), 6, 10000);
        QVERIFY(backgroundInput->text().contains(QStringLiteral("第 6 步 Compton 拼接谱")));
        QCOMPARE(backgroundPlot->curves().size(), 1);
        QCOMPARE(backgroundPlot->curves().first().draw, SpectrumCurve::Draw::Circles);
        auto expectedEnergy = dialog->result().energyTransferEv;
        expectedEnergy += wide.energyEv;
        QCOMPARE(backgroundPlot->curves().first().x, expectedEnergy);
        QVector<double> expectedIntensity;
        for (const auto value : summedNear)
            expectedIntensity.append(value / 2.);
        expectedIntensity += wideSamples;
        QCOMPARE(backgroundPlot->curves().first().y, expectedIntensity);
        if (!resultImages.isEmpty())
            QVERIFY(dialog->grab().save(resultImages + "/background-analysis-input.png"));
        enableCompton->setChecked(true);
        comptonWindows->setText("100:300");
        QVERIFY(!fitCompton->isEnabled());
        fitPolynomial->click();
        QTRY_VERIFY_WITH_TIMEOUT(fitCompton->isEnabled(), 10000);
        QCOMPARE(backgroundPlot->curves().size(), 2);
        fitCompton->click();
        QTRY_VERIFY_WITH_TIMEOUT(fitBackground->isEnabled(), 10000);
        QCOMPARE(backgroundPlot->curves().size(), 4);
        QCOMPARE(backgroundPlot->curves()[1].name, QStringLiteral("多项式背景"));
        QCOMPARE(backgroundPlot->curves()[2].name, QStringLiteral("Compton 峰拟合背景"));
        QCOMPARE(backgroundPlot->curves().last().name, QStringLiteral("总背景"));
        const auto peakIndex = expectedEnergy.indexOf(200.);
        QVERIFY(peakIndex >= 0);
        QVERIFY(std::abs(backgroundPlot->curves().first().y[peakIndex] -
                         backgroundPlot->curves().last().y[peakIndex]) < 1e-6);
        comptonWindows->setText("100:299");
        QVERIFY(!fitBackground->isEnabled() && fitCompton->isEnabled());
        QCOMPARE(backgroundPlot->curves().size(), 2);
        fitCompton->click();
        QTRY_VERIFY_WITH_TIMEOUT(fitBackground->isEnabled(), 10000);
        if (!resultImages.isEmpty())
            QVERIFY(dialog->grab().save(resultImages + "/staged-background.png"));
        fitBackground->click();
        QTRY_VERIFY_WITH_TIMEOUT(!corrected->curves().isEmpty(), 10000);
        QCOMPARE(backgroundPlot->curves().size(), 5);
        QCOMPARE(backgroundPlot->curves().last().name, QStringLiteral("扣除后"));
        const auto &fullSubtraction = backgroundPlot->curves().last();
        const auto &croppedSubtraction = corrected->curves().last();
        const auto firstDisplayed = fullSubtraction.x.indexOf(croppedSubtraction.x.first());
        QVERIFY(firstDisplayed >= 0);
        QCOMPARE(fullSubtraction.y.mid(firstDisplayed, croppedSubtraction.y.size()), croppedSubtraction.y);
        QVERIFY(backgroundPlot->usesSignedLogY());
        if (!resultImages.isEmpty())
            QVERIFY(dialog->grab().save(resultImages + "/background-subtracted.png"));
        dialog->selectStep(7);
        backgroundResults->setCurrentIndex(1);
        QCOMPARE(corrected->curves().size(), 5);
        QCOMPARE(corrected->curves()[3].name, QStringLiteral("总背景"));
        QCOMPARE(corrected->curves().last().name, QStringLiteral("扣背底结果"));
        for (qsizetype i = 0; i < corrected->curves().last().y.size(); ++i)
            QVERIFY(std::abs(corrected->curves().last().y[i] -
                             (corrected->curves().first().y[i] - corrected->curves()[3].y[i])) < 1e-9);
        QCOMPARE(tabs->tabText(7), QStringLiteral("8 近边结构结果分析"));
        auto resultColumns = dialog->findChild<QSplitter *>("NearEdgeResultSplitter");
        auto saveNearEdge = dialog->findChild<QPushButton *>("SaveNearEdgeHdf5");
        auto saveNearEdgeText = dialog->findChild<QPushButton *>("SaveNearEdgeText");
        QVERIFY(resultColumns && saveNearEdge && saveNearEdgeText);
        QCOMPARE(resultColumns->orientation(), Qt::Horizontal);
        QVERIFY(resultColumns->widget(0)->isAncestorOf(saveNearEdgeText));
        QVERIFY(resultColumns->widget(1)->isAncestorOf(corrected));
        QVERIFY(saveNearEdge->isEnabled() && saveNearEdgeText->isEnabled());
        const auto unsmoothedResult = corrected->curves().last();
        smoothSpectrum->setChecked(true);
        QCOMPARE(corrected->curves().size(), 6);
        QCOMPARE(corrected->curves().last().name, QStringLiteral("扣背底结果 · 平滑"));
        QCOMPARE(corrected->curves()[4].y, unsmoothedResult.y);
        if (!resultImages.isEmpty())
            QVERIFY(dialog->grab().save(resultImages + "/near-edge-result.png"));
        {
            QTemporaryDir workspace;
            QVERIFY(workspace.isValid());
            QSettings settings;
            const QString key = "workspace/root";
            const auto previous = settings.value(key);
            const auto restore = qScopeGuard([&] {
                if (previous.isValid())
                    settings.setValue(key, previous);
                else
                    settings.remove(key);
                settings.sync();
            });
            WorkspacePaths::setRoot(workspace.path());
            saveNearEdge->click();
            QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
            saveNearEdgeText->click();
            QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
            const QDir exports(workspace.filePath("spectroscopy/results"));
            const auto textFiles = exports.entryList({"*.txt"}, QDir::Files);
            const auto hdfFiles = exports.entryList({"*.h5"}, QDir::Files);
            QCOMPARE(textFiles.size(), 1);
            QCOMPARE(hdfFiles.size(), 1);
            QVERIFY(textFiles.first().contains("_O_K_near_edge_"));
            QVERIFY(hdfFiles.first().contains("_O_K_near_edge_"));
            QFile textResult(exports.filePath(textFiles.first()));
            QVERIFY(textResult.open(QIODevice::ReadOnly));
            const auto header = textResult.readLine();
            QVERIFY(header.contains("VB-A1_background_compton_peak") && header.contains("VB-A1_background_polynomial"));
            const auto firstRow = textResult.readLine().trimmed().split('\t');
            SpectrumHdfLayout savedLayout;
            savedLayout.intensity = "/entry/spectrum/corrected";
            const auto saved = SpectrumProcessing::load(exports.filePath(hdfFiles.first()), savedLayout);
            QCOMPARE(saved.energyEv, unsmoothedResult.x);
            QCOMPARE(firstRow.first().toDouble(), saved.energyEv.first());
            QVERIFY(saved.crystals.contains("VB-A1"));
            QCOMPARE(firstRow.last().toDouble(), saved.crystals.constFind("VB-A1")->first());
            QCOMPARE(saved.crystals.value("VB-A1"), unsmoothedResult.y);
            QCOMPARE(edgeGroups->item(0, 2)->text(), QStringLiteral("已完成"));
            const auto groupedPath = temp.filePath("processed.config.json");
            QVERIFY(dialog->saveConfiguration(groupedPath));
            QFile plan(groupedPath);
            QVERIFY(plan.open(QIODevice::ReadOnly));
            const auto edge = QJsonDocument::fromJson(plan.readAll()).object().value("groups").toArray().first().toObject();
            QCOMPARE(edge.value("status").toString(), QStringLiteral("completed"));
            QCOMPARE(edge.value("wide_file").toString(), widePath);
            const auto outputs = edge.value("last_saved_results").toObject();
            QCOMPARE(outputs.value("near_edge_text").toString(), exports.filePath(textFiles.first()));
            QCOMPARE(outputs.value("near_edge_hdf5").toString(), exports.filePath(hdfFiles.first()));
            SpectroscopyDialog reopened;
            QVERIFY(reopened.importConfiguration(groupedPath));
            QVERIFY(reopened.findChild<QCheckBox *>("CompareSmoothedSpectrum")->isChecked());
            QCOMPARE(reopened.findChild<QSpinBox *>("SpectrumSmoothingWindow")->value(), 11);
            QCOMPARE(reopened.findChild<QTableWidget *>("SpectroscopyEdgeGroups")->item(0, 2)->text(),
                     QStringLiteral("已完成"));
            for (int step : {0, 1, 2}) {
                reopened.runStep(step);
                QTRY_VERIFY_WITH_TIMEOUT(!reopened.isBusy(), 10000);
            }
            QVERIFY(reopened.hasResult());
            reopened.selectStep(5);
            QTRY_VERIFY_WITH_TIMEOUT(!reopened.isBusy(), 10000);
            const auto *restoredWide = reopened.findChild<SpectrumPlot *>("ComptonPeakSpectrum");
            QVERIFY(restoredWide && !restoredWide->curves().isEmpty());
            QCOMPARE(restoredWide->curves().first().x, wide.energyEv);
        }
        if (!qEnvironmentVariable("XRI_SPECTROSCOPY_SCREENSHOTS").isEmpty()) {
            auto directory = qEnvironmentVariable("XRI_SPECTROSCOPY_SCREENSHOTS");
            QVERIFY(QDir().mkpath(directory));
            for (int tab = 0; tab < 8; ++tab) {
                dialog->selectStep(tab);
                QTest::qWait(50);
                QVERIFY(dialog->grab().save(directory + QString("/step%1.png").arg(tab)));
            }
        }
        auto inclusion = dialog->findChild<QTableWidget *>("SpectrumInclusion");
        QVERIFY(inclusion && (inclusion->item(0, 0)->flags() & Qt::ItemIsUserCheckable));
        QVERIFY(!(inclusion->item(2, 0)->flags() & Qt::ItemIsUserCheckable));
        inclusion->item(0, 0)->setCheckState(Qt::Unchecked);
        QVERIFY(!dialog->hasResult() && !save->isEnabled() && dialog->hasScans());
        QCOMPARE(edgeGroups->item(0, 2)->text(), QStringLiteral("未处理"));
        dialog->runStep(2);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
        QVERIFY(dialog->hasResult() && !dialog->result().included[0]);
        dialog->hide();
        window.openSpectroscopy(4);
        QCOMPARE(window.findChild<SpectroscopyDialog *>(), dialog);
        QVERIFY(dialog->hasResult());
        auto corrections = dialog->findChild<QTableWidget *>("RoiCorrections");
        corrections->item(0, 1)->setText("1");
        QVERIFY(!dialog->hasCalibration() && !dialog->hasScans() && !dialog->hasResult());
        QVERIFY(!save->isEnabled() && !extract->isEnabled());
    }
    void rawComptonWideScan() {
        QTemporaryDir temp;
        const auto external = qEnvironmentVariable("XRI_COMPTON_WIDE_SCAN");
        const auto elastic = external.isEmpty() ? SpectrumFixture::create(temp.path(), true)
                                                 : qEnvironmentVariable("XRI_COMPTON_ELASTIC");
        const auto wide = external.isEmpty() ? SpectrumFixture::create(temp.path(), false, true)
                                               : external;
        const auto rois = external.isEmpty() ? temp.filePath("test.roi.json")
                                               : qEnvironmentVariable("XRI_COMPTON_ROI");
        MainWindow window;
        window.show();
        window.openFiles({wide, elastic});
        auto dialog = window.openSpectroscopy();
        QVERIFY(dialog->loadRois(rois));
        QVERIFY(dialog->addEdgeGroup("C", "K"));
        dialog->findChild<QCheckBox *>("MeasureCompton")->setChecked(true);
        dialog->runStep(0);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 30000);
        QVERIFY2(dialog->hasCalibration(), qPrintable(dialog->statusText()));
        const auto nearPath = qEnvironmentVariable("XRI_COMPTON_NEAR_SCAN");
        if (!nearPath.isEmpty()) {
            dialog->addScans({nearPath});
            for (int step : {1, 2}) {
                dialog->runStep(step);
                QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 30000);
            }
            QVERIFY2(dialog->hasResult(), qPrintable(dialog->statusText()));
        }
        dialog->selectStep(5);
        auto acquisition = dialog->findChild<QComboBox *>("ComptonAcquisition");
        auto loadWide = dialog->findChild<QPushButton *>("LoadComptonWideSpectrum");
        auto plot = dialog->findChild<SpectrumPlot *>("ComptonPeakSpectrum");
        auto status = dialog->findChild<QLabel *>("ComptonPeakStatus");
        QVERIFY(acquisition && loadWide && plot && status);
        acquisition->setCurrentIndex(1);

        bool pickedFromBrowser = false;
        const auto canonicalWide = QFileInfo(wide).canonicalFilePath();
        QTimer choose;
        connect(&choose, &QTimer::timeout, &window, [&] {
            auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (!menu)
                return;
            for (auto action : menu->actions()) {
                if (!canonicalWide.isEmpty() && QFileInfo(action->data().toString()).canonicalFilePath() == canonicalWide) {
                    pickedFromBrowser = true;
                    menu->setActiveAction(action);
                    QTest::keyClick(menu, Qt::Key_Return);
                    return;
                }
            }
            menu->close();
        });
        choose.start(30);
        loadWide->click();
        choose.stop();
        QVERIFY(pickedFromBrowser);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 30000);
        QVERIFY2(!plot->curves().isEmpty(), qPrintable(status->text()));
        auto crystal = dialog->findChild<QComboBox *>("ComptonPeakCrystal");
        QVERIFY(crystal && crystal->findData("module:VB") >= 0);
        QCOMPARE(crystal->currentData().toString(), QStringLiteral("total"));
        const int firstCrystal = crystal->findData("crystal:VB-A1");
        QVERIFY(firstCrystal >= 0);
        crystal->setCurrentIndex(firstCrystal);
        auto rawAxis = HdfFile::read({wide, "/entry/instrument/M_DCM_B5Energy", {}, 0, -1}).values;
        if (rawAxis.isEmpty())
            rawAxis = HdfFile::read({wide, "/entry/instrument/M_DCM_B5Energy_readback", {}, 0, -1}).values;
        QVERIFY(!rawAxis.isEmpty());
        if (rawAxis.first() > rawAxis.last())
            std::reverse(rawAxis.begin(), rawAxis.end());
        const auto &curve = plot->curves().first();
        QCOMPARE(curve.name, QStringLiteral("full_scan"));
        QCOMPARE(curve.x.size(), rawAxis.size());
        QCOMPARE(curve.y.size(), rawAxis.size());
        for (qsizetype i = 0; i < rawAxis.size(); ++i)
            QVERIFY(std::abs((curve.x[i] - curve.x.first()) - 1000. * (rawAxis[i] - rawAxis.first())) < 1e-8);
        if (!nearPath.isEmpty()) {
            QCOMPARE(plot->curves().size(), 2);
            QCOMPARE(plot->curves().last().x, dialog->result().energyTransferEv);
            const auto native = curve;
            const auto near = plot->curves().last();
            auto *next = dialog->findChild<QPushButton *>("NextSpectrumStep");
            auto *splice = dialog->findChild<QPushButton *>("SpliceComptonPeak");
            auto *tabs = dialog->findChild<QTabWidget *>("SpectroscopySteps");
            auto *diagnostic = dialog->findChild<QComboBox *>("BackgroundDiagnosticCrystal");
            auto *input = dialog->findChild<SpectrumPlot *>("MomentumBackgroundDiagnostics");
            QVERIFY(next && splice && tabs && diagnostic && input);
            QVERIFY(!next->isEnabled());
            splice->click();
            QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 30000);
            QVERIFY(next->isEnabled());
            next->click();
            QTRY_COMPARE_WITH_TIMEOUT(tabs->currentIndex(), 6, 30000);
            QVERIFY(diagnostic->findText("VB-A1") >= 0);
            diagnostic->setCurrentText("VB-A1");
            QCOMPARE(input->curves().size(), 1);
            const auto &joined = input->curves().first();
            QVector<double> retained;
            for (qsizetype i = 0; i < joined.x.size(); ++i)
                if (std::isfinite(joined.y[i]))
                    retained.append(joined.x[i]);
            auto expected = near.x;
            for (qsizetype i = 0; i < native.x.size(); ++i)
                if (std::isfinite(native.y[i]) &&
                    (native.x[i] < near.x.first() - 1e-7 || native.x[i] > near.x.last() + 1e-7))
                    expected.append(native.x[i]);
            std::sort(expected.begin(), expected.end());
            QCOMPARE(retained, expected);
        }
    }

    void roiLineProfiles() {
        const auto file = QFileInfo(qEnvironmentVariable("XRI_TEST_FILE"))
                              .dir()
                              .filePath("14516_scan_20260917142117_1.nxs");
        if (!QFileInfo::exists(file))
            QSKIP("ROI test file not present");
        RoiDialog dialog(file, QString::fromUtf8("谱学数据处理"), nullptr, false);
        dialog.show();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isLoading(), 20000);
        auto show = dialog.findChild<QCheckBox *>("ShowRoiProfiles");
        auto detector = dialog.findChild<QComboBox *>("RoiProfileDetector");
        auto x = dialog.findChild<QSpinBox *>("RoiProfileX"), y = dialog.findChild<QSpinBox *>("RoiProfileY");
        auto horizontal = dialog.findChild<ScientificPlot *>("RoiHorizontalProfile"),
             vertical = dialog.findChild<ScientificPlot *>("RoiVerticalProfile");
        auto lambda = dialog.findChild<ScientificPlot *>("RoiLambdaPlot"),
             mini = dialog.findChild<ScientificPlot *>("RoiMinipixPlot");
        QVERIFY(show && detector && x && y && horizontal && vertical && lambda && mini);
        QTest::mouseClick(show, Qt::LeftButton);
        QVERIFY(horizontal->isVisible());
        auto checkProfiles = [&](ScientificPlot *source) {
            const auto &image = source->data();
            QCOMPARE(horizontal->data().values.size(), image.width);
            QCOMPARE(vertical->data().values.size(), image.height);
            for (int i = 0; i < image.width; ++i)
                QCOMPARE(horizontal->data().values[i], image.values[y->value() * image.width + i]);
            for (int i = 0; i < image.height; ++i)
                QCOMPARE(vertical->data().values[i], image.values[i * image.width + x->value()]);
            QCOMPARE(source->profilePosition(), QPoint(x->value(), y->value()));
        };
        x->setValue(515);
        y->setValue(515);
        checkProfiles(lambda);
        detector->setCurrentIndex(1);
        QCOMPARE(x->maximum(), 255);
        QCOMPARE(y->maximum(), 255);
        QCOMPARE(lambda->profilePosition(), QPoint(-1, -1));
        checkProfiles(mini);
        QSignalSpy picks(lambda, &ScientificPlot::profilePointPicked),
            rois(lambda, &ScientificPlot::rectangleSelected);
        QTest::mouseClick(lambda, Qt::LeftButton, Qt::ControlModifier, lambda->rect().center());
        QCOMPARE(picks.size(), 1);
        QCOMPARE(rois.size(), 0);
        QCOMPARE(dialog.rois().count(RoiState::Valid), 0);
        QCOMPARE(detector->currentIndex(), 0);
        checkProfiles(lambda);
        // Profiles update during the drag, before mouse release, without creating a crystal ROI.
        QPoint dragEnd = lambda->rect().center() + QPoint(60, 40);
        QTest::mousePress(lambda, Qt::LeftButton, Qt::ControlModifier,
                          lambda->rect().center() + QPoint(20, 20));
        int beforeMove = picks.size();
        QTest::mouseMove(lambda, dragEnd);
        QVERIFY(picks.size() > beforeMove);
        checkProfiles(lambda);
        QTest::mouseRelease(lambda, Qt::LeftButton, Qt::NoModifier, dragEnd);
        const int fixedY = y->value(), oldX = x->value();
        QPoint from = dragEnd - QPoint(0, 30), to = from + QPoint(20, -15);
        QTest::mousePress(lambda, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(lambda, to);
        QCOMPARE(y->value(), fixedY);
        QVERIFY(x->value() != oldX);
        checkProfiles(lambda);
        QTest::mouseRelease(lambda, Qt::LeftButton, Qt::NoModifier, to);
        const int fixedX = x->value();
        from = dragEnd - QPoint(50, 0);
        to = from + QPoint(15, -20);
        QTest::mousePress(lambda, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(lambda, to);
        QCOMPARE(x->value(), fixedX);
        QVERIFY(y->value() != fixedY);
        checkProfiles(lambda);
        QTest::mouseRelease(lambda, Qt::LeftButton, Qt::NoModifier, to);
        QTest::mousePress(lambda, Qt::LeftButton, Qt::ControlModifier, lambda->rect().center());
        QTest::mouseMove(lambda, QPoint(-50, -50));
        QCOMPARE(x->value(), 0);
        QCOMPARE(y->value(), 0);
        checkProfiles(lambda);
        QTest::keyClick(lambda, Qt::Key_Escape);
        QTest::mouseMove(lambda, lambda->rect().center());
        QCOMPARE(x->value(), 0);
        QCOMPARE(y->value(), 0);
        QTest::mouseRelease(lambda, Qt::LeftButton, Qt::NoModifier, lambda->rect().center());
        QCOMPARE(rois.size(), 0);
        QCOMPARE(dialog.rois().count(RoiState::Valid), 0);
        auto mode = dialog.findChild<QComboBox *>("RoiImageMode");
        mode->setCurrentIndex(1);
        QVERIFY(!x->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isLoading(), 10000);
        checkProfiles(lambda);
        auto frame = dialog.findChild<QSpinBox *>("RoiFrame");
        frame->setValue(50);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isLoading(), 10000);
        checkProfiles(lambda);
        auto log = dialog.findChild<QCheckBox *>("RoiProfileLog");
        auto counts = horizontal->data().values;
        QTest::mouseClick(log, Qt::LeftButton);
        QCOMPARE(horizontal->data().values, counts);
        QPoint center = lambda->rect().center();
        QTest::mousePress(lambda, Qt::LeftButton, Qt::NoModifier, center - QPoint(15, 15));
        QTest::mouseMove(lambda, center + QPoint(15, 15));
        QTest::mouseRelease(lambda, Qt::LeftButton, Qt::NoModifier, center + QPoint(15, 15));
        QCOMPARE(dialog.rois().items()[0].state, RoiState::Valid);
        auto table = dialog.findChild<QTableWidget *>("CrystalRoiTable");
        table->setCurrentCell(0, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        auto centerButton = dialog.findChild<QPushButton *>("CenterRoiProfiles");
        QVERIFY(centerButton->isEnabled());
        QTest::mouseClick(centerButton, Qt::LeftButton);
        QCOMPARE(QPoint(x->value(), y->value()), dialog.rois().items()[0].rect.center());
        checkProfiles(lambda);
        QTest::mouseClick(show, Qt::LeftButton);
        QVERIFY(!horizontal->isVisible());
        QVERIFY(horizontal->data().values.isEmpty());
        QCOMPARE(lambda->profilePosition(), QPoint(-1, -1));
        QCOMPARE(dialog.rois().items()[0].state, RoiState::Valid);
    }
    void sharedCrystalRoiSelection() {
        const auto grid = qEnvironmentVariable("XRI_TEST_FILE");
        const auto file = QFileInfo(grid).dir().filePath("14516_scan_20260917142117_1.nxs");
        if (!QFileInfo::exists(file))
            QSKIP("ROI test file not present");
        RoiDialog dialog(file, QString::fromUtf8("谱学数据处理"), nullptr, false);
        dialog.show();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isLoading(), 20000);
        QVERIFY(dialog.imagesReady());
        auto lambda = dialog.findChild<ScientificPlot *>("RoiLambdaPlot");
        auto mini = dialog.findChild<ScientificPlot *>("RoiMinipixPlot");
        QCOMPARE(lambda->data().sum, 54786802.0);
        QCOMPARE(mini->data().sum, 9.0);
        auto table = dialog.findChild<QTableWidget *>("CrystalRoiTable");
        auto invalid = dialog.findChild<QPushButton *>("InvalidateCrystalRoi");
        auto clear = dialog.findChild<QPushButton *>("ClearCrystalRoi");
        auto finish = dialog.findChild<QPushButton *>("FinishCrystalRois");
        QVERIFY(table && invalid && clear && finish);
        QCOMPARE(table->rowCount(), 75);
        QVERIFY(!finish->isEnabled());
        QSignalSpy selected(lambda, &ScientificPlot::rectangleSelected);
        auto drag = [](ScientificPlot *plot) {
            QPoint center = plot->rect().center();
            QTest::mousePress(plot, Qt::LeftButton, Qt::NoModifier, center + QPoint(25, 25));
            QTest::mouseMove(plot, center - QPoint(25, 25));
            QTest::mouseRelease(plot, Qt::LeftButton, Qt::NoModifier, center - QPoint(25, 25));
        };
        drag(lambda);
        QCOMPARE(selected.size(), 1);
        QCOMPARE(dialog.rois().items()[0].state, RoiState::Valid);
        QCOMPARE(dialog.rois().items()[0].rect, selected[0][0].toRect());
        QCOMPARE(table->currentRow(), 1);
        QTest::mouseClick(invalid, Qt::LeftButton);
        QCOMPARE(dialog.rois().items()[1].state, RoiState::Invalid);
        QVERIFY(dialog.rois().items()[1].rect.isEmpty());
        table->setCurrentCell(60, 0);
        drag(lambda);
        QCOMPARE(dialog.rois().items()[60].state, RoiState::Pending);
        drag(mini);
        QCOMPARE(dialog.rois().items()[60].state, RoiState::Valid);
        table->setCurrentCell(60, 0);
        QTest::mouseClick(clear, Qt::LeftButton);
        QCOMPARE(dialog.rois().items()[60].state, RoiState::Pending);
        QTemporaryDir temp;
        auto path = temp.filePath("crystals.roi.json");
        QVERIFY(dialog.saveTo(path));
        table->setCurrentCell(0, 0);
        QTest::mouseClick(clear, Qt::LeftButton);
        QVERIFY(dialog.loadFrom(path));
        QCOMPARE(dialog.rois().items()[0].state, RoiState::Valid);
        QCOMPARE(dialog.rois().items()[1].state, RoiState::Invalid);
        // Ctrl-click disjoint crystals, including an existing valid ROI and both detectors.
        const auto existingRect = dialog.rois().items()[0].rect;
        table->setCurrentCell(0, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        for (int row : {3, 5})
            QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::ControlModifier,
                              table->visualRect(table->model()->index(row, 0)).center());
        table->selectionModel()->select(table->model()->index(60, 0),
                                        QItemSelectionModel::Select | QItemSelectionModel::Rows);
        QCOMPARE(table->selectionModel()->selectedRows().size(), 4);
        QTest::mouseClick(invalid, Qt::LeftButton);
        QCOMPARE(table->selectionModel()->selectedRows().size(), 4);
        for (int row : {0, 3, 5, 60})
            QCOMPARE(dialog.rois().items()[row].state, RoiState::Invalid);
        QCOMPARE(dialog.rois().items()[0].rect, existingRect);
        QCOMPARE(dialog.rois().items()[2].state, RoiState::Pending);
        table->scrollToItem(table->item(6, 0));
        QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier,
                          table->visualRect(table->model()->index(6, 0)).center());
        table->scrollToItem(table->item(9, 0));
        QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::ShiftModifier,
                          table->visualRect(table->model()->index(9, 0)).center());
        QCOMPARE(table->selectionModel()->selectedRows().size(), 4);
        QTest::mouseClick(invalid, Qt::LeftButton);
        for (int row = 6; row <= 9; ++row)
            QCOMPARE(dialog.rois().items()[row].state, RoiState::Invalid);
        QVERIFY(dialog.saveTo(path));
        table->setCurrentCell(3, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        QTest::mouseClick(clear, Qt::LeftButton);
        QVERIFY(dialog.loadFrom(path));
        QCOMPARE(dialog.rois().items()[3].state, RoiState::Invalid);
        table->setFocus();
        QTest::keyClick(table, Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(table->selectionModel()->selectedRows().size(), 75);
        QTest::mouseClick(invalid, Qt::LeftButton);
        QCOMPARE(dialog.rois().count(RoiState::Invalid), 75);
        QCOMPARE(dialog.rois().items()[0].rect, existingRect);
        QVERIFY(finish->isEnabled());
        QCOMPARE(dialog.rois().count(RoiState::Valid) + dialog.rois().count(RoiState::Invalid), 75);
        QTest::mouseClick(finish, Qt::LeftButton);
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
    }
    void realFileInteraction() {
        const QString file = qEnvironmentVariable("XRI_TEST_FILE");
        if (!QFileInfo::exists(file))
            QSKIP("Real NeXus test file is not present");
        MainWindow window;
        window.show();
        window.openFile(file);
        QVERIFY(window.currentData().values.isEmpty());
        window.selectPath("/entry/data/D_LAMBDA");
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().width, 516);
        QVERIFY(window.windowTitle().contains("grid_scan"));
        QCOMPARE(window.currentData().maximum, 0.0);
        auto frame = window.findChild<QSpinBox *>("FrameIndex");
        QVERIFY(frame && frame->isEnabled());
        frame->setValue(1000);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().sum, 5274719.0);
        const auto firstFrame = window.currentData().values;

        // Keep a selected table visible when the frame changes.
        auto tabs = window.findChild<QTabWidget *>();
        QVERIFY(tabs);
        tabs->setCurrentIndex(1);
        window.setSliceIndex(0, 100);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(tabs->currentIndex(), 1);
        QCOMPARE(window.currentData().sum, 2415629.0);
        window.setSliceIndex(0, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().sum, 5274719.0);
        QCOMPARE(window.currentData().values.constData(), firstFrame.constData());

        // Multiple queued changes must resolve to the last selected dataset.
        window.setSliceIndex(0, 7055);
        window.selectPath("/entry/data/D_MINIPIX");
        window.setSliceIndex(0, 100);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().path, QString("/entry/data/D_MINIPIX"));
        QCOMPARE(window.currentData().sum, 19113.0);

        auto plot = window.findChild<ScientificPlot *>("ScientificPlot");
        QVERIFY(plot);
        plot->setLogarithmic(true);
        plot->setPalette(1);
        window.selectPath("/entry/data/D_LAMBDA_image");
        window.setSliceIndex(0, 7055);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QVERIFY(window.currentData().error.isEmpty());
        QVERIFY(window.currentData().text.contains("1 element(s)"));
        QCOMPARE(tabs->currentIndex(), 2);

        const QString scanFile = QFileInfo(file).dir().filePath("14516_scan_20260917142117_1.nxs");
        if (QFileInfo::exists(scanFile)) {
            window.openFile(scanFile);
            window.selectPath("/entry/data/D_LAMBDA");
            QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
            QVERIFY(window.windowTitle().contains(QString::fromUtf8("scan · 一维扫描")));
            QCOMPARE(window.currentData().dims, QVector<quint64>({51, 516, 516}));
            QCOMPARE(frame->maximum(), 50);
            QCOMPARE(frame->value(), 0);
            QCOMPARE(window.currentData().sum, 37754.0);
            frame->setValue(50);
            QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
            QCOMPARE(window.currentData().sum, 65206.0);
            window.selectPath("/entry/instrument/M_DCM_B5Energy_readback");
            QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
            QCOMPARE(window.currentData().width, 51);
            QVERIFY(window.currentData().error.isEmpty());
            window.openFile(file);
            QVERIFY(window.currentData().values.isEmpty());
            window.selectPath("/entry/data/D_LAMBDA");
            QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
            QCOMPARE(frame->maximum(), 7055);
            QCOMPARE(frame->value(), 0);
            QVERIFY(window.windowTitle().contains(QString::fromUtf8("grid_scan · 网格扫描")));
        }
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    UiTheme::configure(app);
    QCoreApplication::setOrganizationName("XRI-Tests");
    QCoreApplication::setApplicationName("XRI-Tests");
    QTemporaryDir settingsDirectory;
    if (!settingsDirectory.isValid())
        qFatal("Cannot create XRI GUI test settings directory.");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory.path());
    GuiTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "GuiTests.moc"
