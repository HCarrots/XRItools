#include "AirFixture.h"
#include "AirBackgroundPanel.h"
#include "AirImageView.h"
#include "AirImageWorkspace.h"
#include "BondFigures.h"
#include "BondWorkspace.h"
#include "ImagingDialog.h"
#include "ImagingFixture.h"
#include "ImagingIO.h"
#include "MainWindow.h"
#include "ProjectArchive.h"
#include "QMergeGuiTests.h"
#include "ScanEnergyGuiTests.h"
#include "SampleBrowser.h"
#include "compare/ProjectWindow.h"
#include "prediction/PredictionPage.h"
#include "qmerge/QMergePage.h"
#include "qmerge/QMergeView.h"
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QMutexLocker>
#include <QPainter>
#include <QRadioButton>
#include "PlotStyle.h"
#include "RoiDetectionDialog.h"
#include "RoiDialog.h"
#include "RoiReferenceTests.h"
#include "ScientificPlot.h"
#include "SpectroscopyDialog.h"
#include "SpectroscopySession.h"
#include "SpectralMaskDialog.h"
#include "SpectrumFixture.h"
#ifdef XRI_ROI_NATIVE
#include "SpotFixture.h"
#include "SpotPairFixture.h"
#include <QGraphicsRectItem>
#endif
#include "SpectrumPlot.h"
#include "SpectrumStyle.h"
#include "SpectrumProcessing.h"
#include "SpectrumProcessingPage.h"
#include "UiLanguage.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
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
#include <QPdfDocument>
#include <QPdfSelection>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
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
#include <cmath>
#include <type_traits>

// Report the changed field without dumping megabytes of numerical arrays.
static QString firstChange(const QJsonValue &saved, const QJsonValue &current, const QString &field = {}) {
    if (saved == current)
        return {};
    if (saved.isObject() && current.isObject()) {
        const auto old = saved.toObject(), now = current.toObject();
        for (const auto &key : old.keys() + now.keys())
            if (old[key] != now[key])
                return firstChange(old[key], now[key], field + "." + key);
    }
    if (saved.isArray() && current.isArray()) {
        const auto old = saved.toArray(), now = current.toArray();
        for (int i = 0; i < std::min(old.size(), now.size()); ++i)
            if (old.at(i) != now.at(i))
                return firstChange(old.at(i), now.at(i), field + QString("[%1]").arg(i));
    }
    return field + " " + saved.toVariant().toString().left(64) + " -> " + current.toVariant().toString().left(64);
}

class GuiTests : public QObject {
    Q_OBJECT

    static QString realElasticScan(const QString &grid) {
        // Beamline archives often separate grid scans from the C K-edge pair.
        return qEnvironmentVariable("XRI_UI_ELASTIC", QFileInfo(grid).dir().filePath("14516_scan_20260917142117_1.nxs"));
    }

    static void hoverPoint(QWidget *widget, const QPoint &position) {
        // Offscreen QCursor::setPos relies on the previously active top-level window.
        // Deliver the no-button motion to this widget even after another test closed its window.
        QMouseEvent move(QEvent::MouseMove, position, widget->mapToGlobal(position),
                         Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(widget, &move);
    }

    static double pearsonTail(double energy) {
        return 500. * std::pow(1. + (std::sqrt(2.) - 1.) * std::pow((energy - 26.) / 24., 2.), -2.);
    }

    static void captureExtractionPage(SpectroscopyDialog &dialog, int page, const QString &name) {
        const auto directory = qEnvironmentVariable("XRI_EXTRACTION_IMAGES");
        if (directory.isEmpty())
            return;
        QVERIFY(QDir().mkpath(directory));
        dialog.resize(1480, 960);
        dialog.show();
        dialog.selectStep(page - 1);
        QTest::qWait(80);
        QCOMPARE(dialog.findChild<QTabWidget *>("SpectroscopySteps")->currentIndex(), page - 1);
        QVERIFY(dialog.grab().save(QDir(directory).filePath(name)));
    }

    // A visible non-native file picker can already have focus in the name
    // editor. Fill that editor explicitly, then accept on the next timer tick
    // so the new directory and its selection have had time to update.
    static void selectDialogFile(QFileDialog *picker, QPointer<QFileDialog> &active, const QString &file,
                                 const QString &directory = {}) {
        if (active != picker) {
            active = picker;
            if (!directory.isEmpty())
                picker->setDirectory(directory);
            picker->selectFile(file);
            if (auto *name = picker->findChild<QLineEdit *>("fileNameEdit"))
                name->setText(file);
            return;
        }
        QMetaObject::invokeMethod(picker, "accept");
    }

    template <typename Control>
    static void chooseWorkflowFile(Control *control, const QString &path) {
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
            } else if (auto *picker = qobject_cast<QFileDialog *>(modal)) {
                const QFileInfo file(path);
                selectDialogFile(picker, activePicker, file.fileName(), file.absolutePath());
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
    void detectorFrameSum() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto create = [&](const QString &name, int n) {
            const auto path = temp.filePath(name + ".nxs");
            const auto f = H5Fcreate(path.toUtf8().constData(), H5F_ACC_EXCL, H5P_DEFAULT, H5P_DEFAULT);
            if (f < 0)
                return QString{};
            QVector<double> lambda, mini;
            for (int t = 0; t < n; ++t) {
                for (int p = 0; p < 12; ++p)
                    lambda.append(60000 + 100 * t + p);
                for (int p = 0; p < 6; ++p)
                    mini.append(1000 + 10 * t + p);
            }
            SpectrumFixture::dataset(f, "/entry/data/D_LAMBDA", {hsize_t(n), 3, 4}, lambda);
            SpectrumFixture::dataset(f, "/entry/data/D_MINIPIX", {hsize_t(n), 2, 3}, mini);
            SpectrumFixture::dataset(f, "/entry/data/D_SiC_Current1", {hsize_t(n)}, QVector<double>(n, 1.));
            H5Fclose(f);
            return path;
        };
        const auto shortFile = create("短扫描", 12);
        const auto file = create("实验 扫描", 37);
        QVERIFY(!file.isEmpty() && !shortFile.isEmpty());
        const auto project = temp.filePath("帧求和.xri");
        const auto verify = [](const DataSlice &data, bool mini, int first, int last, bool transpose) {
            const int width = mini ? 3 : 4, height = mini ? 2 : 3;
            QCOMPARE(data.width, transpose ? height : width);
            QCOMPARE(data.height, transpose ? width : height);
            QCOMPARE(data.summedFrames, quint64(last - first + 1));
            QCOMPARE(data.starts.at(0), quint64(first));
            QCOMPARE(data.finiteCount, quint64(width * height));
            QVERIFY(!data.sampled && data.error.isEmpty());
            double total = 0;
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    double expected = 0;
                    for (int t = first; t <= last; ++t)
                        expected += (mini ? 1000 + 10 * t : 60000 + 100 * t) + y * width + x;
                    QCOMPARE(data.values.at(transpose ? x * height + y : y * width + x), expected);
                    total += expected;
                }
            }
            QCOMPARE(data.sum, total);
            QCOMPARE(data.mean, total / (width * height));
        };
        {
            MainWindow host;
            host.resize(1100, 700);
            host.show();
            host.openFiles({shortFile, file});
            host.selectDefaultDataset();
            host.setSliceIndex(0, 7);
            QTRY_VERIFY(!host.isReading());
            auto *sum = host.findChild<QToolButton *>("BrowserFrameSum");
            auto *single = host.findChild<QToolButton *>("BrowserSingleFrame");
            auto *all = host.findChild<QToolButton *>("BrowserSumAll");
            auto *first = host.findChild<QSpinBox *>("BrowserSumFirst");
            auto *last = host.findChild<QSpinBox *>("BrowserSumLast");
            auto *frame = host.findChild<QSpinBox *>("FrameIndex");
            auto *lock = host.findChild<QCheckBox *>("BrowserLockColorScale");
            auto *table = host.findChild<QTableView *>("BrowserValueTable");
            auto *summary = host.findChild<QLabel *>("BrowserSliceSummary");
            auto *swap = host.findChild<QToolButton *>("SwapBrowserAxes");
            auto *tabs = host.findChild<QTabWidget *>("BrowserModes");
            QVERIFY(sum && single && all && first && last && frame && lock && table && summary && swap && tabs);
            QVERIFY(sum->isVisible() && !sum->isChecked() && single->isChecked());
            const auto original = host.currentData();
            QCOMPARE(original.values.first(), 60700.);
            lock->click();
            QVERIFY(lock->isChecked());
            sum->click();
            QTRY_VERIFY(!host.isReading());
            QVERIFY(!frame->isVisible() && first->isVisible() && last->isVisible() && !lock->isChecked());
            QVERIFY(!all->isEnabled());
            verify(host.currentData(), false, 0, 36, false);
            QVERIFY(summary->text().contains("37") && summary->text().contains("0–36"));
            QCOMPARE(table->model()->index(2, 3).data(Qt::UserRole).toDouble(), host.currentData().values.last());
            first->setValue(3);
            QCOMPARE(table->model()->rowCount(), 0);
            last->setValue(32);
            QTRY_VERIFY(!host.isReading());
            verify(host.currentData(), false, 3, 32, false);
            QVERIFY(all->isEnabled());
            QTest::keyClick(&host, Qt::Key_Right, Qt::AltModifier);
            QCOMPARE(frame->value(), 7);
            swap->click();
            QTRY_VERIFY(!host.isReading());
            verify(host.currentData(), false, 3, 32, true);
            QCOMPARE(table->model()->index(1, 2).data(Qt::UserRole).toDouble(), 30. * (61750. + 9.));
            swap->click();
            QTRY_VERIFY(!host.isReading());
            verify(host.currentData(), false, 3, 32, false);
            host.findChild<QToolButton *>("JumpTo_D_MINIPIX")->click();
            QTRY_VERIFY(!host.isReading());
            verify(host.currentData(), true, 3, 32, false);
            host.selectPath("/entry/data/D_LAMBDA");
            QTRY_VERIFY(!host.isReading());
            verify(host.currentData(), false, 3, 32, false);
            all->click();
            QTRY_VERIFY(!host.isReading());
            verify(host.currentData(), false, 0, 36, false);
            single->click();
            QTRY_VERIFY(!host.isReading());
            QCOMPARE(frame->value(), 7);
            QCOMPARE(host.currentData().values, original.values);
            QCOMPARE(host.currentData().summedFrames, quint64(0));
            // Hold the read worker until cancellation is issued. No real I/O
            // delay or race against a tiny fixture is required for this case.
            {
                QMutexLocker held(&HdfFile::ioMutex());
                host.setFrameSum({2, 29});
                auto *cancel = host.findChild<QPushButton *>("CancelBrowserSum");
                QVERIFY(cancel);
                QTRY_VERIFY(cancel->isVisible());
                QVERIFY(!tabs->isVisible());
                const auto shots = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
                if (!shots.isEmpty())
                    QVERIFY(host.grab().save(shots + "/browser-sum-cancel.png"));
                cancel->click();
            }
            QTRY_VERIFY(!host.isReading());
            QVERIFY(tabs->isVisible() && single->isChecked() && frame->isVisible());
            QCOMPARE(host.currentData().values, original.values);
            host.setFrameSum({5, 5});
            QTRY_VERIFY(!host.isReading());
            verify(host.currentData(), false, 5, 5, false);
            host.setFrameSum();
            QTRY_VERIFY(!host.isReading());
            auto *link = host.findChild<QCheckBox *>("FollowBrowserDataset");
            link->setChecked(true);
            host.findChild<QToolButton *>("PreviousBrowserFile")->click();
            QTRY_VERIFY(!host.isReading());
            verify(host.currentData(), false, 0, 11, false);
            host.findChild<QToolButton *>("NextBrowserFile")->click();
            QTRY_VERIFY(!host.isReading());
            verify(host.currentData(), false, 0, 36, false);
            host.setFrameSum({11, 14});
            QTRY_VERIFY(!host.isReading());
            host.findChild<QToolButton *>("PreviousBrowserFile")->click();
            QTRY_VERIFY(!host.isReading());
            QVERIFY(single->isChecked() && !host.currentData().summedFrames);
            link->setChecked(false);
            host.findChild<QToolButton *>("NextBrowserFile")->click();
            QTRY_VERIFY(!host.isReading());
            verify(host.currentData(), false, 11, 14, false);
            tabs->setCurrentIndex(1);
            QVERIFY2(host.saveProjectAs(project), qPrintable(host.sessionError()));
            QVERIFY(host.close());
        }
        MainWindow reopened;
        reopened.show();
        QVERIFY2(reopened.openSession(project), qPrintable(reopened.sessionError()));
        QTRY_VERIFY(!reopened.isReading());
        verify(reopened.currentData(), false, 11, 14, false);
        QCOMPARE(reopened.findChild<QTabWidget *>("BrowserModes")->currentIndex(), 1);
        auto *sum = reopened.findChild<QToolButton *>("BrowserFrameSum");
        QVERIFY(sum->isChecked());
        reopened.setSliceIndex(0, 7);
        QTRY_VERIFY(!reopened.isReading());
        QVERIFY(!sum->isChecked());
        QCOMPARE(reopened.currentData().values.first(), 60700.);
        reopened.selectPath("/entry/data/D_LAMBDA");
        reopened.setFrameSum({2, 20});
        reopened.findChild<QToolButton *>("JumpTo_D_SiC_Current1")->click();
        QTRY_VERIFY(!reopened.isReading());
        QVERIFY(!sum->isVisible());
        QCOMPARE(reopened.currentData().width, 37);
        QCOMPARE(reopened.currentData().summedFrames, quint64(0));
        QCOMPARE(reopened.currentData().sum, 37.);
    }
    void scanEnergyWarnings() { ScanEnergyGuiTests::workflow(); }
    void browserWorkbenchControls() {
        QTemporaryDir temp;
        const auto elastic = SpectrumFixture::create(temp.path(), true);
        const auto scan = SpectrumFixture::create(temp.path(), false);
        const auto h5 = H5Fopen(scan.toUtf8().constData(), H5F_ACC_RDWR, H5P_DEFAULT);
        QVERIFY(h5 >= 0);
        QVector<double> cube;
        for (int i = 0; i < 120; ++i)
            cube.append(i);
        SpectrumFixture::dataset(h5, "/entry/data/cube", {2, 3, 4, 5}, cube);
        H5Fclose(h5);
        MainWindow window;
        window.resize(1160, 700);
        window.show();
        window.activateWindow();
        auto *welcome = window.findChild<QWidget *>("BrowserWelcome");
        auto *tree = window.findChild<QTreeWidget *>("BrowserFileTree");
        auto *find = window.findChild<QLineEdit *>("BrowserFilter");
        auto *path = window.findChild<QLineEdit *>("BrowserPath");
        auto *stats = window.findChild<QLabel *>("BrowserSliceSummary");
        auto *frame = window.findChild<QSpinBox *>("FrameIndex");
        auto *next = window.findChild<QToolButton *>("NextBrowserFrame");
        auto *previous = window.findChild<QToolButton *>("PreviousBrowserFrame");
        auto *lambda = window.findChild<QToolButton *>("JumpTo_D_LAMBDA");
        auto *mini = window.findChild<QToolButton *>("JumpTo_D_MINIPIX");
        auto *energy = window.findChild<QToolButton *>("JumpTo_M_DCM_B5Energy_readback");
        auto *i0 = window.findChild<QToolButton *>("JumpTo_D_SiC_Current1");
        QVERIFY(welcome && tree && find && path && stats && frame && next && previous && lambda && mini && energy && i0);
        QVERIFY(welcome->isVisible() && !lambda->isEnabled());
        window.openFiles({elastic, scan});
        QVERIFY(!welcome->isVisible() && lambda->isEnabled());
        QVERIFY(tree->currentItem() && !tree->currentItem()->isExpanded());
        // Last request wins even when two jumps share the same pending branch.
        mini->click();
        lambda->click();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().path, QString("/entry/data/D_LAMBDA"));
        QVERIFY(lambda->isChecked() && !previous->isEnabled() && next->isEnabled());
        auto *plot = window.findChild<ScientificPlot *>("ScientificPlot");
        QVERIFY(plot && plot->isVisible());
        auto *lock = window.findChild<QCheckBox *>("BrowserLockColorScale");
        auto *curve = window.findChild<QComboBox *>("BrowserCurveStyle");
        QVERIFY(lock && lock->isVisible() && !lock->isChecked() && curve && !curve->isVisible());
        const auto center = plot->rect().center();
        const auto fullView = plot->viewBounds();
        QTest::mousePress(plot, Qt::LeftButton, Qt::NoModifier, center - QPoint(55, 55));
        QTest::mouseMove(plot, center + QPoint(55, 55));
        QTest::mouseRelease(plot, Qt::LeftButton, Qt::NoModifier, center + QPoint(55, 55));
        const auto zoomed = plot->viewBounds();
        QVERIFY(zoomed.width() < fullView.width() && zoomed.height() < fullView.height());
        QTest::mousePress(plot, Qt::LeftButton, Qt::ShiftModifier, center);
        QTest::mouseMove(plot, center + QPoint(22, 18));
        QVERIFY(plot->viewBounds().left() < zoomed.left());
        QTest::keyClick(plot, Qt::Key_Escape);
        QTest::mouseRelease(plot, Qt::LeftButton, Qt::ShiftModifier, center + QPoint(22, 18));
        QCOMPARE(plot->viewBounds(), zoomed);
        QTest::mouseDClick(plot, Qt::LeftButton, Qt::NoModifier, center);
        QTest::mouseRelease(plot, Qt::LeftButton, Qt::NoModifier, center);
        QCOMPARE(plot->viewBounds(), fullView);
        next->click();
        QVERIFY(!window.findChild<QToolButton *>("BrowserStatistics")->isEnabled());
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(frame->value(), 1);
        QVERIFY(stats->text().contains(QString::number(window.currentData().sum, 'g', 8)));
        auto *link = window.findChild<QCheckBox *>("FollowBrowserDataset");
        auto *modes = window.findChild<QTabWidget *>("BrowserModes");
        QVERIFY(link && link->isEnabled() && !link->isChecked() && modes);
        link->click();
        modes->setCurrentIndex(1);
        QTest::keyClick(&window, Qt::Key_Up, Qt::AltModifier);
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(window.currentFile(), QFileInfo(elastic).canonicalFilePath());
        QCOMPARE(window.currentData().path, QString("/entry/data/D_LAMBDA"));
        QCOMPARE(window.currentData().starts.value(0), quint64(1));
        QCOMPARE(modes->currentIndex(), 1);
        QTest::keyClick(&window, Qt::Key_Down, Qt::AltModifier);
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(window.currentFile(), QFileInfo(scan).canonicalFilePath());
        QCOMPARE(frame->value(), 1);
        link->click();
        modes->setCurrentIndex(0);
        mini->click();
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(frame->value(), 1);
        QCOMPARE(window.currentData().starts.value(0), quint64(1));
        QCOMPARE(window.currentData().width, 6);
        previous->click();
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(frame->value(), 0);
        energy->click();
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(window.currentData().path, QString("/entry/instrument/M_DCM_B5Energy_readback"));
        QCOMPARE(window.currentData().width, 81);
        QVERIFY(!lock->isVisible() && curve->isVisible() && !plot->drawsPoints());
        curve->setCurrentIndex(2);
        QVERIFY(plot->drawsPoints());
        auto *coordinates = window.findChild<QLabel *>("BrowserCursorReadout");
        auto *values = window.findChild<QTableView *>("BrowserValueTable");
        QVERIFY(coordinates && values);
        for (const int offset : {-39, -12, 5, 26, 73}) {
            const auto location = plot->rect().center() + QPoint(offset, 0);
            hoverPoint(plot, location);
            QVERIFY(!coordinates->text().isEmpty());
            const auto readout = coordinates->text();
            QTest::mouseClick(plot, Qt::LeftButton, Qt::ControlModifier, location);
            QCOMPARE(modes->currentIndex(), 1);
            const int row = values->currentIndex().row();
            QVERIFY(row >= 0);
            QVERIFY(readout.startsWith(QString("x = %1   ").arg(row)));
            QVERIFY(readout.endsWith(QString::number(window.currentData().values.at(row), 'g', 12)));
            QVERIFY(coordinates->text().isEmpty());
            modes->setCurrentIndex(0);
        }
        curve->setCurrentIndex(0);
        i0->click();
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(path->text(), QString("/entry/data/D_SiC_Current1"));
        path->setFocus();
        path->setText("/entry/no/such/path");
        QTest::keyClick(path, Qt::Key_Return);
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(path->text(), window.currentData().path);
        QVERIFY(window.statusBar()->currentMessage().contains("/entry/no/such/path"));
        path->setText("entry/data/cube");
        QTest::keyClick(path, Qt::Key_Return);
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(window.currentData().path, QString("/entry/data/cube"));
        auto *dim = window.findChild<QComboBox *>("BrowserFixedDimension");
        QVERIFY(dim && dim->isVisible());
        QCOMPARE(dim->count(), 2);
        QCOMPARE(frame->maximum(), 1);
        QVERIFY(lock->isEnabled() && lock->isVisible());
        lock->click();
        const auto scale = plot->colorRange();
        QCOMPARE(scale.first, 0.);
        QCOMPARE(scale.second, 19.);
        frame->setValue(1);
        QTest::keyClick(dim, Qt::Key_Down);
        QCOMPARE(dim->currentData().toInt(), 1);
        QCOMPARE(frame->maximum(), 2);
        frame->setValue(2);
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(window.currentData().values.first(), 100.);
        QCOMPARE(window.currentData().values.last(), 119.);
        QCOMPARE(plot->colorRange(), scale);
        QCOMPARE(window.currentData().minimum, 100.);
        lock->click();
        QCOMPARE(plot->colorRange().first, 100.);
        lock->click();
        QTest::keyClick(&window, Qt::Key_Up, Qt::AltModifier);
        QTRY_VERIFY(!window.isReading());
        QVERIFY(!lock->isChecked());
        QTest::keyClick(&window, Qt::Key_Down, Qt::AltModifier);
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(dim->currentData().toInt(), 1);
        QCOMPARE(frame->value(), 2);
        QCOMPARE(window.currentData().values.first(), 100.);
        auto *swap = window.findChild<QToolButton *>("SwapBrowserAxes");
        QVERIFY(swap && swap->isEnabled());
        swap->click();
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(window.currentData().width, 4);
        QCOMPARE(window.currentData().height, 5);
        QCOMPARE(window.currentData().values.value(1), 105.);
        auto *table = window.findChild<QTableView *>("BrowserValueTable");
        QVERIFY(table);
        QTest::mouseClick(plot, Qt::LeftButton, Qt::ControlModifier, plot->rect().center());
        QCOMPARE(modes->currentIndex(), 1);
        QVERIFY(table->currentIndex().isValid());
        const auto marker = table->model()->index(3, 2);
        const auto cellCenter = table->visualRect(marker).center();
        QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, cellCenter);
        QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, cellCenter);
        QTest::mouseRelease(table->viewport(), Qt::LeftButton, Qt::NoModifier, cellCenter);
        QCOMPARE(modes->currentIndex(), 0);
        QCOMPARE(plot->highlightedSample(), QPoint(2, 3));
        plot->resetView();
        QCOMPARE(plot->highlightedSample(), QPoint(-1, -1));
        modes->setCurrentIndex(1);
        table->selectionModel()->select(QItemSelection(table->model()->index(0, 0), table->model()->index(1, 1)),
                                        QItemSelectionModel::ClearAndSelect);
        QCOMPARE(WorkflowUi::selectedCells(table, false, Qt::UserRole), QString("100\t105\n101\t106"));
        QCOMPARE(WorkflowUi::selectedCells(table, true, Qt::UserRole), QString("\t0\t1\n0\t100\t105\n1\t101\t106"));
        modes->setCurrentIndex(0);
        link->click();
        window.findChild<QToolButton *>("PreviousBrowserFile")->click();
        QTRY_VERIFY(!window.isReading());
        QVERIFY(window.currentData().values.isEmpty());
        QVERIFY(window.statusBar()->currentMessage().contains("/entry/data/cube"));
        window.findChild<QToolButton *>("NextBrowserFile")->click();
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(window.currentData().values.first(), 100.);
        QCOMPARE(window.currentData().width, 4);
        link->click();
        window.findChild<QToolButton *>("PreviousBrowserFile")->click();
        QCOMPARE(window.currentFile(), QFileInfo(elastic).canonicalFilePath());
        window.findChild<QToolButton *>("NextBrowserFile")->click();
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(window.currentData().values.first(), 100.);
        QCOMPARE(window.currentData().width, 4);
        auto *toggle = window.findChild<QAction *>("ToggleBrowserExplorer");
        QVERIFY(toggle);
        toggle->trigger();
        QVERIFY(!tree->isVisible());
        QTest::keyClick(&window, Qt::Key_F, Qt::ControlModifier);
        QTRY_VERIFY(tree->isVisible() && find->hasFocus());
        find->setText("cube");
        QVERIFY(!tree->currentItem()->isHidden());
        find->clear();
        energy->click();
        window.closeAllFiles();
        QTRY_VERIFY(!window.isReading());
        QVERIFY(welcome->isVisible() && !frame->isVisible() && stats->text().isEmpty());
        QVERIFY(!link->isEnabled() && !link->isChecked());
        const auto setpointOnly = temp.filePath("setpoint-only.h5");
        const auto hdf = H5Fcreate(setpointOnly.toUtf8().constData(), H5F_ACC_EXCL, H5P_DEFAULT, H5P_DEFAULT);
        QVERIFY(hdf >= 0);
        SpectrumFixture::dataset(hdf, "/entry/instrument/M_DCM_B5Energy_setpoint", {3}, {9.65, 9.7, 9.75});
        H5Fclose(hdf);
        window.openFile(setpointOnly);
        energy->click();
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(window.currentData().path, QString("/entry/instrument/M_DCM_B5Energy_setpoint"));
        QCOMPARE(window.currentData().values.first(), 9.65);
        window.closeAllFiles();
        window.findChild<QAction *>("WorkbenchShortcuts")->trigger();
        auto *guide = window.findChild<QDialog *>("InteractionGuide");
        QVERIFY(guide && guide->isVisible());
        guide->close();
    }

    void avoidAccidentalParameterChanges() {
        QWidget panel;
        QVBoxLayout layout(&panel);
        QLineEdit input;
        QDoubleSpinBox spin;
        spin.setValue(7.);
        QComboBox combo;
        combo.addItems({"One", "Two", "Three"});
        combo.setCurrentIndex(1);
        layout.addWidget(&input);
        layout.addWidget(&spin);
        layout.addWidget(&combo);
        panel.show();
        panel.activateWindow();
        input.setFocus();
        QTRY_VERIFY(input.hasFocus());
        const auto wheelUp = [](QWidget *target) {
            const auto center = target->rect().center();
            QWheelEvent event(center, target->mapToGlobal(center), {}, QPoint(0, 120), Qt::NoButton,
                              Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(target, &event);
        };
        wheelUp(&spin);
        wheelUp(&combo);
        QCOMPARE(spin.value(), 7.);
        QCOMPARE(combo.currentIndex(), 1);
        spin.setFocus();
        QTRY_VERIFY(spin.hasFocus());
        wheelUp(&spin);
        QCOMPARE(spin.value(), 8.);
    }

    void spectrumPlotNavigationAndPicking() {
        QWidget panel;
        QVBoxLayout layout(&panel);
        QLineEdit field;
        field.setObjectName("TestRange");
        field.setText("0:10");
        SpectrumPlot plot(nullptr, SpectrumPlot::Style::Spectroscopy);
        plot.setFixedSize(708, 380);
        layout.addWidget(&field);
        layout.addWidget(&plot);
        plot.bindEnergyWindow(&field, "eV");
        auto *pick = field.findChild<QAction *>("Pick_TestRange");
        QVERIFY(pick && !pick->isEnabled());
        const QVector<SpectrumCurve> spectrum{{"signal", {60., 40., 30., 20., 10., 0.}, {2., 4., 1., 3., 6., 5.}, {}}};
        plot.setCurves(spectrum, "A", "Energy (eV)");
        panel.show();
        QTest::qWait(20);
        QVERIFY(pick->isEnabled());
        const auto bounds = plot.viewBounds();
        const auto drag = [&plot](QPoint a, QPoint b, Qt::KeyboardModifiers mods = Qt::NoModifier) {
            QTest::mousePress(&plot, Qt::LeftButton, mods, a);
            QTest::mouseMove(&plot, b);
            QTest::mouseRelease(&plot, Qt::LeftButton, mods, b);
        };
        auto *crosshair = field.findChild<QToolButton *>();
        QVERIFY(crosshair && crosshair->isVisible());
        QTest::mouseClick(crosshair, Qt::LeftButton);
        QVERIFY(pick->isChecked());
        QTest::keyClick(&plot, Qt::Key_Escape);
        QVERIFY(!pick->isChecked());
        QCOMPARE(field.text(), QString("0:10"));
        pick->trigger();
        drag({498, 125}, {277, 180});
        QCOMPARE(field.text(), QString("20:40"));
        QCOMPARE(plot.viewBounds(), bounds);
        pick->trigger();
        drag({85, 155}, {192, 155}, Qt::ControlModifier);
        QCOMPARE(field.text(), QString("20:40,0:10"));
        field.undo();
        QCOMPARE(field.text(), QString("20:40"));
        drag({200, 172}, {400, 172});
        const auto zoom = plot.viewBounds();
        QVERIFY(zoom.width() < bounds.width());
        QCOMPARE(zoom.height(), bounds.height());
        plot.setXLocked(true);
        plot.setCurves(spectrum, "B", "Energy (eV)");
        QCOMPARE(plot.viewBounds(), zoom);
        drag({250, 125}, {290, 139}, Qt::ShiftModifier);
        QVERIFY(plot.viewBounds().left() < zoom.left());
        QTest::mouseDClick(&plot, Qt::LeftButton, Qt::NoModifier, {240, 140});
        QTest::mouseRelease(&plot, Qt::LeftButton, Qt::NoModifier, {240, 140});
        QCOMPARE(plot.viewBounds(), bounds);
        pick->trigger();
        plot.setCurves({}, {});
        QVERIFY(!pick->isChecked() && !pick->isEnabled());
        QCOMPARE(field.text(), QString("20:40"));
    }

    void spectrumSplitNavigation() {
        using Draw = SpectrumCurve::Draw;
        using Role = SpectrumCurve::Role;
        QWidget panel;
        QVBoxLayout layout(&panel);
        QLineEdit field;
        field.setObjectName("SplitTestRange");
        SpectrumPlot plot(nullptr, SpectrumPlot::Style::Spectroscopy);
        plot.setFixedSize(706, 520);
        layout.addWidget(&field);
        layout.addWidget(&plot);
        plot.bindEnergyWindow(&field, "eV");
        const QVector<double> x{6, 5, 4, 3, 2, 1, 0};
        const QVector<SpectrumCurve> curves{
            {"Input", x, {200., 250., 350., 400., 300., 320., 350.}, {}, false, Draw::Samples, Role::Input},
            {"Background", x, {199., 245., 350., 400., 303., 320., 350.}, {}, true, Draw::Line, Role::Background},
            {"Corrected", x, {1., 5., 0., 0., -3., 0., 0.}, {}, false, Draw::Samples, Role::Corrected},
            {"Smoothed", x, {1., 3., 0., 0., -1., 0., 0.}, {}, true, Draw::Line, Role::Smoothed}};
        plot.setCurves(curves, "VD-A1", "Energy transfer (eV)");
        panel.show();
        QTest::qWait(20);
        auto *split = plot.findChild<QToolButton *>("SpectrumSplit");
        auto *pick = field.findChild<QAction *>("Pick_SplitTestRange");
        QVERIFY(pick && split && split->isVisible() && plot.hasDetailPanel());
        const auto main = plot.viewBounds(), detail = plot.detailBounds();
        QVERIFY(main.top() > 100. && detail.top() < -3. && detail.bottom() > 5. && detail.height() < 11.);
        QCOMPARE(main.left(), detail.left());
        QCOMPARE(main.right(), detail.right());
        const auto drag = [&plot](QPoint first, QPoint last, Qt::KeyboardModifiers mods = Qt::NoModifier) {
            QTest::mousePress(&plot, Qt::LeftButton, mods, first);
            QTest::mouseMove(&plot, last);
            QTest::mouseRelease(&plot, Qt::LeftButton, mods, last);
        };
        // A pick in the lower panel uses the acquisition's descending X grid.
        pick->trigger();
        drag({578, 390}, {178, 420});
        QCOMPARE(field.text(), QString("1:5"));
        QVERIFY(!pick->isChecked());
        QCOMPARE(plot.viewBounds(), main);
        QCOMPARE(plot.detailBounds(), detail);

        QSignalSpy cursor(&plot, &SpectrumPlot::cursorChanged);
        hoverPoint(&plot, {378, 409});
        QVERIFY(!cursor.isEmpty());
        QVERIFY2(cursor.last()[0].toString().contains("Corrected"), qPrintable(cursor.last()[0].toString()));
        QVERIFY(cursor.last()[0].toString().contains("x = 3"));
        QVERIFY(cursor.last()[0].toString().contains("y = 0"));
        drag({178, 355}, {578, 435});
        QCOMPARE(plot.viewBounds().height(), main.height());
        QVERIFY(plot.detailBounds().height() < detail.height());
        QCOMPARE(plot.detailBounds().left(), plot.viewBounds().left());
        QCOMPARE(plot.detailBounds().right(), plot.viewBounds().right());
        const auto zoom = plot.detailBounds();
        auto *background = plot.findChild<QToolButton *>("SpectrumLegend_1");
        QVERIFY(background && background->isVisible());
        background->click();
        QCOMPARE(plot.detailBounds(), zoom);
        background->click();
        QCOMPARE(plot.detailBounds(), zoom);
        QTest::mousePress(&plot, Qt::LeftButton, Qt::ShiftModifier, {368, 388});
        QTest::mouseMove(&plot, {428, 405});
        QVERIFY(plot.detailBounds().left() < zoom.left());
        QTest::keyClick(&plot, Qt::Key_Escape);
        QTest::mouseRelease(&plot, Qt::LeftButton, Qt::ShiftModifier, {428, 405});
        QCOMPARE(plot.detailBounds(), zoom);
        const auto sharedX = plot.viewBounds();
        split->click();
        QVERIFY(!plot.hasDetailPanel());
        QCOMPARE(plot.viewBounds().width(), sharedX.width());
        QVERIFY(plot.viewBounds().top() < -3 && plot.viewBounds().bottom() > 400);
        split->click();
        plot.resetView();
        QCOMPARE(plot.viewBounds(), main);
        QCOMPARE(plot.detailBounds(), detail);
        drag({178, 90}, {578, 212});
        QVERIFY(plot.viewBounds().height() < main.height());
        QCOMPARE(plot.detailBounds().height(), detail.height());
        QCOMPARE(plot.detailBounds().width(), plot.viewBounds().width());
        plot.resetView();
        plot.setFixedHeight(260);
        QTRY_VERIFY(!plot.hasDetailPanel() && !split->isVisible());
        QVERIFY(plot.viewBounds().top() < -3);
        plot.setFixedHeight(520);
        QTRY_VERIFY(plot.hasDetailPanel());
        for (int i = 0; i < curves.size(); ++i) {
            QCOMPARE(plot.curves()[i].x, curves[i].x);
            QCOMPARE(plot.curves()[i].y, curves[i].y);
        }
        auto missing = curves;
        missing[2].y.fill(NAN);
        plot.setCurves(missing, "Missing");
        QVERIFY(!plot.hasDetailPanel());
        QVERIFY(!split->isVisible());
    }

    void spectrumLegendAndFocus() {
        SpectrumPlot plot(nullptr, SpectrumPlot::Style::Spectroscopy);
        plot.resize(532, 380);
        QVector<SpectrumCurve> curves;
        for (int i = 0; i < 75; ++i)
            curves.append({QString("Series %1").arg(i + 1), {0, 1, 2}, {i * 20., i * 20. + 1., i * 20. + 2.}, {}});
        plot.setCurves(curves, "75 traces");
        plot.show();
        QTest::qWait(10);
        const auto full = plot.viewBounds();
        auto *next = plot.findChild<QToolButton *>("SpectrumLegendNext");
        auto *prev = plot.findChild<QToolButton *>("SpectrumLegendPrevious");
        auto *all = plot.findChild<QToolButton *>("SpectrumShowAll");
        QVERIFY(next && prev && all && !all->isVisible());
        QVERIFY(next->isVisible() && next->isEnabled() && !prev->isEnabled());
        int visits = 0;
        QSet<QString> seen;
        do {
            for (auto *entry : plot.findChildren<QToolButton *>(QRegularExpression("^SpectrumLegend_[0-9]+$"))) {
                if (entry->isVisible()) {
                    QVERIFY(plot.rect().contains(entry->geometry()));
                    QVERIFY(!entry->geometry().intersects(next->geometry()));
                    QVERIFY(!entry->geometry().intersects(prev->geometry()));
                    seen.insert(entry->accessibleName());
                }
            }
            QCOMPARE(plot.viewBounds(), full);
            if (!next->isEnabled())
                break;
            next->click();
        } while (++visits < 75);
        QCOMPARE(seen.size(), curves.size());
        auto *last = plot.findChild<QToolButton *>("SpectrumLegend_74");
        QVERIFY(last && last->isVisible());
        QTest::mouseClick(last, Qt::LeftButton);
        QVERIFY(last->isChecked() && all->isVisible());
        QVERIFY(plot.viewBounds().height() < 3. && plot.viewBounds().top() > 1400.);
        QCOMPARE(plot.curves().size(), curves.size());
        QTest::keyClick(&plot, Qt::Key_Escape);
        QCOMPARE(plot.viewBounds(), full);
        QVERIFY(!last->isChecked() && !all->isVisible());
        last->click();
        prev->click();
        QVERIFY(all->isVisible());
        all->click();
        QCOMPARE(plot.viewBounds(), full);
        plot.setCurves(curves.mid(0, 1), "New");
        QVERIFY(!next->isVisible() && !prev->isVisible() && !last->isVisible());
        auto modules = curves.mid(0, 6);
        const QStringList names{"Total", "HB", "HL", "VB", "VD", "VU"};
        for (int i = 0; i < names.size(); ++i)
            modules[i].name = names[i];
        plot.resize(316, 320);
        plot.setCurves(modules, "Modules");
        QVERIFY(!next->isVisible());
        QVector<QRect> keys;
        for (int i = 0; i < names.size(); ++i) {
            const auto *entry = plot.findChild<QToolButton *>("SpectrumLegend_" + QString::number(i));
            QVERIFY(entry && entry->isVisible());
            QCOMPARE(entry->text(), names[i]);
            for (const auto &key : keys)
                QVERIFY(!key.intersects(entry->geometry()));
            keys.append(entry->geometry());
        }
        QVERIFY(keys.first().top() < keys.last().top());
        plot.setCurves({}, {});
        QVERIFY(!plot.hasData() && !plot.findChild<QToolButton *>("SpectrumLegend_0")->isVisible());
    }

    void spectrumStyleFidelity() {
        using namespace SpectrumStyle;
        using Draw = SpectrumCurve::Draw;
        using Role = SpectrumCurve::Role;
        const auto luminance = [](QColor c) {
            const auto linear = [](double x) { return x < .04045 ? x / 12.92 : std::pow((x + .055) / 1.055, 2.4); };
            return .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) + .0722 * linear(c.blueF());
        };
        for (int i = 0; i < 8; ++i)
            QVERIFY(1.05 / (.05 + luminance(palette(i))) >= 3.);
        const Scale fine(-.1, .1, .025);
        QCOMPARE(fine.label(.025), QString("0.025"));
        QCOMPARE(fine.label(-.075), QString("-0.075"));
        const Scale small(-.00030, .00095, .00025);
        QCOMPARE(small.power, -4);
        QCOMPARE(small.label(.00025), QString("2.5"));
        QCOMPARE(small.label(.00050), QString("5.0"));
        QCOMPARE(small.multiplier(), QString("×10⁻⁴"));
        const Scale high(1.5e6, 2.0e6, 2.5e4);
        QCOMPARE(high.label(1.525e6), QString("1.525"));
        QCOMPARE(high.multiplier(), QString("×10⁶"));

        SpectrumPlot plot(nullptr, SpectrumPlot::Style::Spectroscopy);
        plot.resize(706, 399);
        plot.show();
        QTest::qWait(10);
        // A gap, a single finite observation, and a second gap on the midline.
        const QVector<double> x{0., 1., 2., 3., 4., 5., 6.};
        SpectrumCurve input{"Scan", x, {1., 2., NAN, 2., NAN, 2., 3.}, {}, false, Draw::Samples, Role::Input};
        const auto countBlue = [&](const QImage &screen, int center) {
            const auto dpr = screen.devicePixelRatio();
            int count = 0;
            for (int ix = qRound((center - 6) * dpr); ix <= qRound((center + 6) * dpr); ++ix)
                for (int iy = qRound(195 * dpr); iy <= qRound(215 * dpr); ++iy) {
                    const auto c = screen.pixelColor(ix, iy);
                    count += c.blue() - c.red() > 65;
                }
            return count;
        };
        plot.setCurves({input}, "Scan");
        const auto gaps = plot.grab().toImage();
        QVERIFY(countBlue(gaps, 378) > 0);
        QCOMPARE(countBlue(gaps, 278), 0);
        QCOMPARE(countBlue(gaps, 478), 0);
        input.y.fill(2.);
        input.draw = Draw::Circles;
        plot.setCurves({input}, "Splice");
        const auto separate = plot.grab().toImage();
        QVERIFY(countBlue(separate, 378) > 0);
        QCOMPARE(countBlue(separate, 328), 0);
        input.draw = Draw::Samples;
        plot.setCurves({input}, "Continuous");
        QVERIFY(countBlue(plot.grab().toImage(), 328) > 0);
    }

    void spectrumFigureExport() {
        using Draw = SpectrumCurve::Draw;
        using Role = SpectrumCurve::Role;
        SpectrumPlot plot(nullptr, SpectrumPlot::Style::Spectroscopy);
        QVERIFY(plot.figureImage().isNull());
        plot.resize(706, 520);
        QVector<double> x, raw, base, signal;
        // Synthetic line shape with a much larger background and a signed excursion.
        for (int i = 0; i <= 300; ++i) {
            const auto e = 270. + i * .15;
            x.append(e);
            base.append(820. * std::exp(-(e - 270.) / 62.));
            signal.append(6. * std::exp(-std::pow((e - 285.) / 1.8, 2)) -
                          2. * std::exp(-std::pow((e - 292.) / 2.1, 2)) + .22 * std::sin(i * 1.73));
            raw.append(base.back() + signal.back());
        }
        const auto smooth = SpectrumProcessing::savitzkyGolay(x, signal, 11, 2, {});
        const QVector<SpectrumCurve> curves{
            {"Input", x, raw, {}, false, Draw::Samples, Role::Input},
            {"Background", x, base, {}, true, Draw::Line, Role::Fit},
            {"Corrected", x, signal, {}, false, Draw::Samples, Role::Corrected},
            {"Smoothed", x, smooth, {}, true, Draw::Line, Role::Smoothed}};
        plot.setCurves(curves, "VD-A1", "Energy transfer (eV)", "Intensity / |I0|");
        plot.show();
        QTest::qWait(10);
        QVERIFY(plot.hasDetailPanel());
        const auto full = plot.viewBounds();
        const auto png = plot.figureImage();
        QCOMPARE(png.width(), 2126);
        QVERIFY(png.height() > 1200 && png.height() < 2200);
        QCOMPARE(png.dotsPerMeterX(), qRound(300 / .0254));
        QCOMPARE(png.dotsPerMeterY(), png.dotsPerMeterX());
        hoverPoint(&plot, {300, 180});
        // Cursor guides and the hovered legend entry never leak into the file.
        QCOMPARE(png, plot.figureImage());
        auto *key = plot.findChild<QToolButton *>("SpectrumLegend_1");
        QVERIFY(key);
        QEnterEvent enter({4, 4}, {4, 4}, key->mapToGlobal(QPointF(4, 4)));
        QApplication::sendEvent(key, &enter);
        QCOMPARE(png, plot.figureImage());

        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        const auto pdf = temporary.filePath("spectrum.pdf");
        QFile file(pdf);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(plot.writeFigurePdf(file));
        file.close();
        QPdfDocument document;
        QCOMPARE(document.load(pdf), QPdfDocument::Error::None);
        QCOMPARE(document.pageCount(), 1);
        const auto page = document.pagePointSize(0);
        QVERIFY(std::abs(page.width() * 25.4 / 72. - 180.) < 1.);
        QVERIFY(std::abs(page.height() / page.width() - double(png.height()) / png.width()) < .005);
        const auto text = document.getAllText(0).text();
        for (const auto &label : {"VD-A1", "Input", "Background", "Corrected", "Smoothed"})
            QVERIFY2(text.contains(label), qPrintable(text));
        const auto image = document.render(0, {png.width(), png.height()});
        QVERIFY(!image.isNull());
        const auto ink = [](const QImage &img, bool lower) {
            int count = 0;
            for (int y = lower ? img.height() * 2 / 3 : img.height() / 5;
                 y < (lower ? img.height() * 9 / 10 : img.height() / 2); ++y)
                for (int x = img.width() / 7; x < 19 * img.width() / 20; ++x) {
                    const auto c = img.pixelColor(x, y);
                    count += c.blue() - c.red() > 65 || c.green() - c.red() > 70 || c.red() - c.blue() > 75;
                }
            return count;
        };
        for (const auto lower : {false, true}) {
            QVERIFY(ink(image, lower) > 900);
            QVERIFY(ink(png, lower) > 900);
        }
        const auto directory = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
        if (!directory.isEmpty()) {
            QVERIFY(QDir().mkpath(directory));
            QVERIFY(png.save(directory + "/figure.png"));
            QVERIFY(image.save(directory + "/figure-pdf.png"));
            QVERIFY(plot.grab().save(directory + "/figure-ui.png"));
            QFile preview(directory + "/figure.pdf");
            QVERIFY(preview.open(QIODevice::WriteOnly));
            QVERIFY(plot.writeFigurePdf(preview));
        }
        key->click();
        QVERIFY(plot.figureImage() != png);
        key->click();
        QCOMPARE(plot.viewBounds(), full);
        QCOMPARE(plot.figureImage(), png);
    }

    void spectrumMenuActions() {
        using Draw = SpectrumCurve::Draw;
        using Role = SpectrumCurve::Role;
        SpectrumPlot plot(nullptr, SpectrumPlot::Style::Spectroscopy);
        plot.resize(706, 480);
        QVector<double> x, y;
        for (int i = 0; i <= 240; ++i) {
            x.append(i);
            y.append(i < 10 ? 2000. : 100. + std::sin(.15 * i));
        }
        plot.setCurves({{"HB-A2", x, y, {}, false, Draw::Samples, Role::Input}}, "HB-A2");
        plot.show();
        QTest::qWait(10);
        const auto invoke = [&](QString name, QString fileName = {}) {
            bool found = false;
            QTimer::singleShot(0, &plot, [&] {
                auto *menu = plot.findChild<QMenu *>();
                if (!menu)
                    return;
                auto *action = menu->findChild<QAction *>(name);
                menu->close();
                if (!action)
                    return;
                found = true;
                if (fileName.isEmpty())
                    action->trigger();
                else
                    chooseWorkflowFile(action, fileName);
            });
            const QPoint pos(350, 200);
            QContextMenuEvent context(QContextMenuEvent::Mouse, pos, plot.mapToGlobal(pos));
            QApplication::sendEvent(&plot, &context);
            return found;
        };
        const auto automatic = plot.figureImage();
        QVERIFY(invoke("SpectrumMarkersAll"));
        QVERIFY(plot.figureImage() != automatic);
        QVERIFY(invoke("SpectrumMarkersAuto"));
        QCOMPARE(plot.figureImage(), automatic);
        const auto before = plot.viewBounds();
        QTest::mousePress(&plot, Qt::LeftButton, {}, {200, 200});
        QTest::mouseRelease(&plot, Qt::LeftButton, {}, {600, 200});
        const auto zoom = plot.viewBounds();
        QCOMPARE(zoom.height(), before.height());
        QVERIFY(invoke("SpectrumFitY"));
        QVERIFY(plot.viewBounds().height() < 3.);
        QCOMPARE(plot.viewBounds().left(), zoom.left());
        QCOMPARE(plot.viewBounds().width(), zoom.width());
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        const auto png = temporary.filePath("spectrum test.png");
        const auto pdf = temporary.filePath("谱图.pdf");
        QVERIFY(invoke("SpectrumSavePng", png));
        const auto image = QImage(png);
        QVERIFY(!image.isNull());
        QCOMPARE(image.size(), plot.figureImage().size());
        QCOMPARE(image.dotsPerMeterY(), qRound(300 / .0254));
        QVERIFY(invoke("SpectrumSavePdf", pdf));
        QPdfDocument document;
        QCOMPARE(document.load(pdf), QPdfDocument::Error::None);
        const auto pdfText = document.getAllText(0).text();
        const auto directory = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
        if (!directory.isEmpty()) {
            QVERIFY(QDir().mkpath(directory));
            QVERIFY(document.render(0, {1100, 700}).save(directory + "/menu-pdf.png"));
            QVERIFY(image.save(directory + "/menu-png.png"));
        }
        QVERIFY2(QString(pdfText).remove(QRegularExpression("\\s")).contains("HB-A2"), qPrintable(pdfText));
        if (QGuiApplication::platformName() == "offscreen") {
            QVERIFY(invoke("SpectrumCopyFigure"));
            QCOMPARE(QGuiApplication::clipboard()->image().size(), image.size());
        }
        plot.resetView();
        QCOMPARE(plot.figureImage(), automatic);
        QCOMPARE(plot.curves().first().x, x);
        QCOMPARE(plot.curves().first().y, y);
    }

    void clickRoiWithoutEditing() {
        ScientificPlot plot;
        plot.resize(680, 520);
        DataSlice image;
        image.width = image.height = 100;
        image.xAxis = 1;
        image.yAxis = 0;
        image.values.fill(1., 10000);
        image.minimum = image.maximum = 1.;
        image.finiteCount = image.values.size();
        plot.setData(image);
        plot.setRoiOverlays({{"VB-A1", "D_LAMBDA", QRect(35, 35, 40, 40), RoiState::Valid, {}}}, {});
        plot.setNavigationEnabled(true);
        plot.show();
        QVERIFY(QTest::qWaitForWindowExposed(&plot));
        QSignalSpy selected(&plot, &ScientificPlot::roiClicked);
        QSignalSpy edits(&plot, &ScientificPlot::rectangleSelected);
        QSignalSpy cursor(&plot, &ScientificPlot::cursorChanged);
        hoverPoint(&plot, plot.rect().center() + QPoint(4, 2));
        QVERIFY(!cursor.isEmpty() && cursor.last().first().toString().startsWith("VB-A1"));
        QCOMPARE(selected.size(), 0);
        QTest::mouseClick(&plot, Qt::LeftButton, Qt::NoModifier, plot.rect().center());
        QCOMPARE(selected.size(), 1);
        QCOMPARE(selected.first().first().toString(), QString("VB-A1"));
        plot.setNavigationEnabled(false);
        plot.setRoiSelectionEnabled(true);
        QTest::mouseClick(&plot, Qt::LeftButton, Qt::NoModifier, plot.rect().center());
        QCOMPARE(selected.size(), 2);
        QCOMPARE(edits.size(), 0);
        bool zoomAvailable = false, pngAvailable = false;
        QTimer::singleShot(0, &plot, [&] {
            auto *menu = plot.findChild<QMenu *>();
            if (!menu)
                return;
            auto *zoom = menu->findChild<QAction *>("PlotBoxZoomMode");
            auto *save = menu->findChild<QAction *>("SavePlotImage");
            pngAvailable = save && save->isEnabled();
            zoomAvailable = zoom && zoom->isCheckable() && !zoom->isChecked();
            menu->close();
            if (zoomAvailable)
                zoom->trigger();
        });
        const auto center = plot.rect().center();
        QContextMenuEvent context(QContextMenuEvent::Mouse, center, plot.mapToGlobal(center));
        QApplication::sendEvent(&plot, &context);
        QVERIFY(zoomAvailable && pngAvailable);
        const auto before = plot.viewBounds();
        QTest::mousePress(&plot, Qt::LeftButton, Qt::NoModifier, center - QPoint(50, 60));
        QTest::mouseMove(&plot, center + QPoint(50, 60));
        QTest::mouseRelease(&plot, Qt::LeftButton, Qt::NoModifier, center + QPoint(50, 60));
        QVERIFY(plot.viewBounds().width() < before.width());
        QCOMPARE(edits.size(), 0);
        plot.resetView();
        QCOMPARE(plot.viewBounds(), before);
    }

    void spectroscopyBrowserRoundTrip() {
        QTemporaryDir dir;
        const auto elastic = SpectrumFixture::create(dir.path(), true);
        const auto scan = SpectrumFixture::create(dir.path(), false);
        MainWindow window;
        window.resize(1100, 700);
        window.show();
        window.openFiles({elastic, scan});
        auto *tree = window.findChild<QTreeWidget *>("BrowserFileTree");
        QVERIFY(tree && tree->currentItem());
        window.findChild<QToolButton *>("JumpTo_D_LAMBDA")->click();
        QTRY_VERIFY(!window.isReading());
        window.setSliceIndex(0, 4);
        QTRY_VERIFY(!window.isReading());
        const auto node = window.currentData().path;
        const auto point = tree->visualItemRect(tree->currentItem()).center();
        QVERIFY(tree->viewport()->rect().contains(point));
        QContextMenuEvent context(QContextMenuEvent::Mouse, point, tree->viewport()->mapToGlobal(point));
        QApplication::sendEvent(tree->viewport(), &context);
        auto *menu = tree->findChild<QMenu *>("BrowserNodeMenu");
        QVERIFY(menu && menu->isVisible());
        QVERIFY(menu->findChild<QAction *>("CopyBrowserNodePath") && menu->findChild<QAction *>("CopyBrowserFilePath"));
        auto *locate = menu->findChild<QAction *>("LocateScanInSpectroscopy");
        QVERIFY(locate && locate->isEnabled());
        locate->trigger();
        menu->close();
        auto *dialog = window.findChild<SpectroscopyDialog *>("SpectroscopyWorkbench");
        QVERIFY(dialog && dialog->isVisible());
        auto *pool = dialog->findChild<QListWidget *>("ImportedScans");
        auto *reference = dialog->findChild<QLineEdit *>("ElasticFile");
        auto *scans = dialog->findChild<QListWidget *>("XrsFiles");
        auto *back = window.findChild<QToolButton *>("BackToBrowser");
        QVERIFY(pool && reference && scans && back && back->isVisible());
        QCOMPARE(pool->selectedItems().size(), 1);
        QCOMPARE(pool->currentItem()->data(Qt::UserRole).toString(), QFileInfo(scan).canonicalFilePath());
        QVERIFY(reference->text().isEmpty());
        QCOMPARE(scans->count(), 0);
        pool->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
        dialog->findChild<QPushButton *>("UseImportedElastic")->click();
        QVERIFY(dialog->addEdgeGroup("C", "K"));
        dialog->addScans({scan});
        dialog->findChild<QLineEdit *>("FilterImportedScans")->setText("missing");
        back->click();
        QVERIFY(!dialog->isVisible() && window.isVisible());
        QCOMPARE(window.currentData().path, node);
        QCOMPARE(window.currentData().starts.value(0), quint64(4));
        QCOMPARE(window.openSpectroscopy(-1, scan), dialog);
        QCOMPARE(pool->selectedItems().size(), 1);
        QVERIFY(!pool->currentItem()->isHidden());
        QCOMPARE(pool->currentRow(), 1);
        QCOMPARE(scans->count(), 1);
        QCOMPARE(scans->item(0)->checkState(), Qt::Checked);
        QCOMPARE(reference->text(), QFileInfo(elastic).canonicalFilePath());
        const auto *comparison = window.openDataComparison();
        QVERIFY(comparison->isVisible());
        QCOMPARE(window.openSpectroscopy(), dialog);
        QCOMPARE(scans->count(), 1);
        QCOMPARE(scans->item(0)->checkState(), Qt::Checked);
        QCOMPARE(reference->text(), QFileInfo(elastic).canonicalFilePath());
        back->click();
        QVERIFY(!comparison->isVisible());
        QCOMPARE(window.currentData().path, node);
        QCOMPARE(window.currentData().starts.value(0), quint64(4));
    }
    void spectroscopyWorkbenchControls() {
        QTemporaryDir dir;
        const auto elastic = SpectrumFixture::create(dir.path(), true);
        const auto scan = SpectrumFixture::create(dir.path(), false);
        const auto other = SpectrumFixture::create(dir.path(), false, true);
        SpectroscopyDialog dialog;
        dialog.resize(1100, 700);
        dialog.show();
        QSignalSpy imports(&dialog, &SpectroscopyDialog::importScansRequested);
        dialog.findChild<QPushButton *>("ImportSpectrumScans")->click();
        QCOMPARE(imports.size(), 1);
        dialog.setAvailableFiles({elastic, scan, other, dir.filePath("80_grid_scan_20261106000000_1.nxs")});
        auto *pool = dialog.findChild<QListWidget *>("ImportedScans");
        auto *reference = dialog.findChild<QPushButton *>("UseImportedElastic");
        auto *add = dialog.findChild<QPushButton *>("AddImportedScans");
        auto *scans = dialog.findChild<QListWidget *>("XrsFiles");
        auto *all = dialog.findChild<QToolButton *>("CheckAllSpectrumScans");
        auto *none = dialog.findChild<QToolButton *>("UncheckAllSpectrumScans");
        auto *groups = dialog.findChild<QComboBox *>("ActiveSpectrumGroup");
        auto *pages = dialog.findChild<QTabWidget *>("SpectroscopySteps");
        QVERIFY(pool && reference && add && scans && all && none && groups && pages);
        QCOMPARE(pool->count(), 3);
        pool->setCurrentRow(0);
        QVERIFY(reference->isEnabled() && add->isEnabled());
        reference->click();
        QCOMPARE(dialog.findChild<QLineEdit *>("ElasticFile")->text(), elastic);
        QVERIFY(dialog.loadRois(dir.filePath("test.roi.json")));
        QVERIFY(dialog.addEdgeGroup("C", "K"));
        pool->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
        pool->item(2)->setSelected(true);
        QVERIFY(!reference->isEnabled() && add->isEnabled());
        add->click();
        QVERIFY(!add->isEnabled());
        QVERIFY(!pool->item(1)->icon().isNull());
        add->click();
        QCOMPARE(scans->count(), 2);
        QVERIFY(!all->isEnabled() && none->isEnabled());
        none->click();
        QVERIFY(all->isEnabled() && !none->isEnabled());
        all->click();
        QCOMPARE(scans->item(1)->checkState(), Qt::Checked);
        auto *search = dialog.findChild<QLineEdit *>("FilterImportedScans");
        dialog.activateWindow();
        search->setFocus();
        QTRY_VERIFY(search->hasFocus());
        search->setText("3_scan");
        QVERIFY(pool->item(1)->isHidden() && !pool->item(1)->isSelected());
        QSignalSpy nextClicks(dialog.findChild<QPushButton *>("NextSpectrumStep"), &QPushButton::clicked);
        QTest::keyClick(search, Qt::Key_Return);
        QCOMPARE(nextClicks.count(), 0);
        QCOMPARE(pages->currentIndex(), 0);
        QVERIFY(!dialog.isBusy());
        QTest::keyClick(search, Qt::Key_Escape);
        QVERIFY(dialog.isVisible() && search->text().isEmpty());
        QTest::keyClick(search, Qt::Key_Return, Qt::ControlModifier);
        QCOMPARE(nextClicks.count(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 10000);
        QCOMPARE(pages->currentIndex(), 1);
        for (int job : {0, 1, 2}) {
            dialog.runStep(job);
            QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 10000);
        }
        QVERIFY2(dialog.hasResult(), qPrintable(dialog.statusText()));
        const auto saved = dialog.result().total;
        dialog.selectStep(2);
        auto *quality = dialog.findChild<QComboBox *>("ElasticQualityFilter");
        auto *fits = dialog.findChild<QTableWidget *>("ElasticFits");
        auto *summary = dialog.findChild<QLabel *>("SelectedFitSummary");
        QVERIFY(quality && quality->isEnabled() && fits && summary);
        quality->setCurrentIndex(2);
        QVERIFY(fits->isRowHidden(0));
        QVERIFY(!fits->isRowHidden(74));
        QVERIFY(fits->currentRow() > 0);
        quality->setCurrentIndex(1);
        QVERIFY(!fits->isRowHidden(0));
        QVERIFY(fits->isRowHidden(74));
        fits->setCurrentCell(1, 0);
        QVERIFY(summary->text().contains("FWHM"));
        quality->setCurrentIndex(0);
        dialog.selectStep(3);
        QCOMPARE(dialog.findChild<QComboBox *>("XrsCrystal")->currentIndex(), 1);
        auto *sync = dialog.findChild<QToolButton *>("LinkIncidentEnergy");
        auto *i0 = dialog.findChild<SpectrumPlot *>("I0Spectrum");
        auto *xrs = dialog.findChild<SpectrumPlot *>("XrsSpectrum");
        QVERIFY(i0 && xrs && sync && sync->isChecked());
        QCoreApplication::processEvents();
        const auto scanExtent = xrs->viewBounds();
        const auto mid = i0->rect().center();
        QTest::mousePress(i0, Qt::LeftButton, Qt::NoModifier, mid - QPoint(45, 25));
        QTest::mouseRelease(i0, Qt::LeftButton, Qt::NoModifier, mid + QPoint(45, 25));
        QVERIFY(i0->viewBounds().width() < scanExtent.width());
        QCOMPARE(i0->viewBounds().left(), xrs->viewBounds().left());
        QCOMPARE(i0->viewBounds().right(), xrs->viewBounds().right());
        QCOMPARE(xrs->viewBounds().height(), scanExtent.height());
        sync->click();
        xrs->resetView();
        QVERIFY(i0->viewBounds().width() < xrs->viewBounds().width());
        sync->click();
        i0->resetView();
        QCOMPARE(xrs->viewBounds(), scanExtent);
        QCOMPARE(dialog.result().total, saved);
        dialog.selectStep(4);
        auto *table = dialog.findChild<QTableWidget *>("SpectrumInclusion");
        auto *view = dialog.findChild<QPushButton *>("PreviewSelectedCrystals");
        auto *raw = dialog.findChild<SpectrumPlot *>("CombinedSpectrum");
        QVERIFY(table && view && raw);
        table->selectRow(0);
        table->selectionModel()->select(table->model()->index(1, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
        table->selectionModel()->select(table->model()->index(2, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
        view->click();
        QCOMPARE(raw->curves().size(), 2);
        QCOMPARE(raw->curves().first().y, dialog.result().crystals[0]);
        QCOMPARE(raw->curves().last().y, dialog.result().crystals[1]);
        QCOMPARE(dialog.result().total, saved);
        QVERIFY(dialog.hasResult() && dialog.findChild<QPushButton *>("SaveSpectrum")->isEnabled());
        auto *showTable = dialog.findChild<QToolButton *>("ToggleSpectrumTable");
        showTable->click();
        QVERIFY(!table->isVisible() && raw->isVisible());
        auto *endOverlay = dialog.findChild<QPushButton *>("StopCrystalOverlay");
        QVERIFY(endOverlay && endOverlay->isVisible());
        endOverlay->click();
        QVERIFY(!view->isChecked());
        QCOMPARE(dialog.result().total, saved);
        showTable->click();
        QVERIFY(table->isVisible());
        QVERIFY(raw->curves().size() > 2);
        view->click();
        QCOMPARE(raw->curves().size(), 2);
        view->click();
        QVERIFY(raw->curves().size() > 2);
        QVERIFY(dialog.addEdgeGroup("O", "K"));
        QCOMPARE(groups->count(), 2);
        QCOMPARE(groups->currentText(), QString("O_K"));
        QTest::keyClick(groups, Qt::Key_Up);
        QCOMPARE(pages->currentIndex(), 4);
        QCOMPARE(dialog.result().total, saved);
        QCOMPARE(groups->currentText(), QString("C_K"));
        QCOMPARE(scans->count(), 2);
    }

    void workbenchPreviews() {
        const auto folder = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
        if (folder.isEmpty())
            QSKIP("Workbench screenshots not requested");
        const auto elastic = qEnvironmentVariable("XRI_UI_ELASTIC");
        const auto scan = qEnvironmentVariable("XRI_UI_SCAN");
        const auto roi = qEnvironmentVariable("XRI_UI_ROI");
        const auto grid = qEnvironmentVariable("XRI_TEST_FILE");
        QVERIFY(QFileInfo::exists(elastic) && QFileInfo::exists(scan) && QFileInfo::exists(grid));
        QVERIFY(QDir().mkpath(folder));
        QTranslator english;
        if (qEnvironmentVariable("XRI_UI_LANGUAGE") == "en")
            UiLanguage::configure(*qApp, "en", english);
        const int width = std::max(920, qEnvironmentVariableIntValue("XRI_UI_WIDTH"));
        const int height = std::max(580, qEnvironmentVariableIntValue("XRI_UI_HEIGHT"));
        auto capture = [&](QWidget &widget, const QString &name) {
            widget.resize(width, height);
            QTest::qWait(75);
            qInfo() << name << widget.size() << "min hint" << widget.minimumSizeHint();
            QVERIFY(widget.grab().save(QDir(folder).filePath(name + ".png")));
        };
        MainWindow window;
        window.show();
        capture(window, "welcome");
        auto *bar = window.findChild<QToolBar *>("BrowserToolbar");
        QVERIFY(bar && bar->isVisible());
        for (const auto name : {"ImportHdfFiles", "SpectroscopyStep0", "ImagingStep0", "OpenBondWorkspace",
                                "OpenDataComparison", "ToggleBrowserExplorer"}) {
            auto *command = window.findChild<QAction *>(name);
            auto *button = command ? bar->widgetForAction(command) : nullptr;
            QVERIFY2(button && button->isVisible() && button->geometry().right() < bar->width(), name);
        }
        window.findChild<QAction *>("WorkbenchShortcuts")->trigger();
        auto *guide = window.findChild<QDialog *>("InteractionGuide");
        QVERIFY(guide);
        QTest::qWait(40);
        QVERIFY(guide->grab().save(QDir(folder).filePath("guide.png")));
        guide->close();
        window.openFiles({elastic, scan, grid});
        auto *lambda = window.findChild<QToolButton *>("JumpTo_D_LAMBDA");
        lambda->click();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        window.setSliceIndex(0, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().sum, 5274719.);
        capture(window, "detector");
        auto *tree = window.findChild<QTreeWidget *>("BrowserFileTree");
        QVERIFY(tree && tree->currentItem());
        QCOMPARE(tree->currentItem()->text(0), QString("D_LAMBDA"));
        QVERIFY(tree->viewport()->rect().contains(tree->visualItemRect(tree->currentItem()).center()));
        auto *plotView = window.findChild<ScientificPlot *>("ScientificPlot");
        QTest::mouseClick(plotView, Qt::LeftButton, Qt::ControlModifier, plotView->rect().center());
        QCOMPARE(window.findChild<QTabWidget *>("BrowserModes")->currentIndex(), 1);
        capture(window, "table");
        window.findChild<QTabWidget *>("BrowserModes")->setCurrentIndex(0);
        auto *previous = window.findChild<QToolButton *>("PreviousBrowserFile");
        auto *link = window.findChild<QCheckBox *>("FollowBrowserDataset");
        link->click();
        previous->click();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().path, QString("/entry/data/D_LAMBDA"));
        QCOMPARE(window.currentData().starts.value(0), quint64(134));
        link->click();
        auto *energy = window.findChild<QToolButton *>("JumpTo_M_DCM_B5Energy_readback");
        energy->click();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().width, 135);
        QCOMPARE(window.currentData().path, QString("/entry/instrument/M_DCM_B5Energy_readback"));
        capture(window, "energy");
        link->click();
        window.findChild<QToolButton *>("NextBrowserFile")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QVERIFY(window.currentData().values.isEmpty());
        QVERIFY(window.statusBar()->currentMessage().contains("_readback"));
        link->click();
        energy->click();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().path, QString("/entry/instrument/M_DCM_B5Energy"));
        QVERIFY(energy->isChecked());
        const auto measured = window.currentData().values.first();
        capture(window, "energy-original");
        window.findChild<QAction *>("Choose_M_DCM_B5Energy_setpoint")->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().path, QString("/entry/instrument/M_DCM_B5Energy_setpoint"));
        QVERIFY(std::abs(measured - window.currentData().values.first()) > 1e-6);
        QVERIFY(energy->isChecked());
        QVERIFY(plotView->drawsPoints());
        capture(window, "energy-setpoint");
        QVERIFY(tree->currentItem());
        QCOMPARE(tree->currentItem()->text(0), QString("M_DCM_B5Energy_setpoint"));
        QVERIFY(tree->viewport()->rect().contains(tree->visualItemRect(tree->currentItem()).center()));
        auto *curve = window.findChild<QComboBox *>("BrowserCurveStyle");
        curve->setCurrentIndex(1);
        QVERIFY(!plotView->drawsPoints());
        curve->setCurrentIndex(0);
        previous->click();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().path, QString("/entry/instrument/M_DCM_B5Energy_readback"));
        window.findChild<QAction *>("Choose_M_DCM_B5Energy_setpoint")->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().path, QString("/entry/instrument/M_DCM_B5Energy_setpoint"));
        window.findChild<QToolButton *>("JumpTo_D_SiC_Current1")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        capture(window, "monitor");
        previous->click();
        auto *spectrum = window.openSpectroscopy();
        QVERIFY(spectrum->addEdgeGroup("C", "K"));
        spectrum->addScans({scan});
        if (!roi.isEmpty())
            QVERIFY2(spectrum->loadRois(roi), qPrintable(spectrum->statusText()));
        capture(window, "inputs");
        auto *add = spectrum->findChild<QPushButton *>("AddSpectroscopyEdgeGroup");
        add->click();
        auto *editorPanel = spectrum->currentDetail();
        QVERIFY(editorPanel && editorPanel->isVisible() && !editorPanel->isWindow());
        editorPanel->findChild<QComboBox *>("NewEdgeGroupElement")->setCurrentText("Ni");
        editorPanel->findChild<QComboBox *>("NewEdgeGroupShell")->setCurrentText("L3");
        capture(window, "measurement");
        window.findChild<QToolButton *>("ReturnToAnalysis")->click();
        QVERIFY(!spectrum->currentDetail() && add->isEnabled());
        auto *next = spectrum->findChild<QPushButton *>("NextSpectrumStep");
        auto *tabs = spectrum->findChild<QTabWidget *>("SpectroscopySteps");
        for (int i = 1; i <= 4; ++i) {
            if (roi.isEmpty())
                spectrum->selectStep(i);
            else {
                next->click();
                QTRY_VERIFY_WITH_TIMEOUT(!spectrum->isBusy(), 60000);
                QVERIFY2(tabs->currentIndex() == i, qPrintable(spectrum->statusText()));
            }
            if (i == 3 && !roi.isEmpty()) {
                auto *monitor = spectrum->findChild<SpectrumPlot *>("I0Spectrum");
                hoverPoint(monitor, QPoint(82 + (monitor->width() - 108) * 120 / 134, monitor->height() / 2));
                QVERIFY(!spectrum->findChild<QLabel *>("SpectrumCursorReadout")->text().isEmpty());
            }
            capture(window, QString("stage%1").arg(i + 1));
        }
        if (!roi.isEmpty()) {
            QVERIFY(spectrum->hasResult());
            auto *table = spectrum->findChild<QTableWidget *>("SpectrumInclusion");
            int n = 0;
            table->clearSelection();
            for (int i = 0; i < table->rowCount() && n < 3; ++i) {
                if (!spectrum->result().included.value(i))
                    continue;
                table->selectionModel()->select(table->model()->index(i, 0),
                     QItemSelectionModel::Select | QItemSelectionModel::Rows);
                ++n;
            }
            spectrum->findChild<QPushButton *>("PreviewSelectedCrystals")->click();
            auto *plot = spectrum->findChild<SpectrumPlot *>("CombinedSpectrum");
            QCOMPARE(plot->curves().size(), n);
            capture(window, "overlay");
            QVERIFY(plot->figureImage().save(QDir(folder).filePath("overlay-figure.png")));
            QFile overlayPdf(QDir(folder).filePath("overlay-figure.pdf"));
            QVERIFY(overlayPdf.open(QIODevice::WriteOnly));
            QVERIFY(plot->writeFigurePdf(overlayPdf));
            overlayPdf.close();
            spectrum->findChild<QToolButton *>("ToggleSpectrumTable")->click();
            spectrum->findChild<QToolButton *>("ToggleSpectrumParameters")->click();
            capture(window, "overlay-wide");
            next->click();
            QTRY_VERIFY_WITH_TIMEOUT(!spectrum->isBusy(), 60000);
            QCOMPARE(tabs->currentIndex(), 6);
            auto *field = spectrum->findChild<QLineEdit *>("BackgroundWindows_polynomial");
            const QString original = field->text();
            auto *pick = field->findChild<QAction *>("Pick_BackgroundWindows_polynomial");
            QVERIFY(pick && pick->isEnabled());
            pick->trigger();
            QVERIFY(pick->isChecked());
            auto *chart = spectrum->findChild<SpectrumPlot *>("MomentumBackgroundDiagnostics");
            const auto start = QPoint(90, chart->height() / 2);
            const auto end = start + QPoint((chart->width() - 115) / 5, 12);
            QTest::mousePress(chart, Qt::LeftButton, Qt::NoModifier, start);
            QTest::mouseMove(chart, end);
            capture(window, "energy-window");
            QTest::mouseRelease(chart, Qt::LeftButton, Qt::NoModifier, end);
            QVERIFY(!pick->isChecked() && field->text() != original);
            QVERIFY(spectrum->hasResult() && !tabs->isTabEnabled(7));
            field->undo();
            QCOMPARE(field->text(), original);
            // Exercise the same local linear pre-edge window as the graphite
            // regression. This is a rendering check on an unsaved test session.
            if (QFileInfo(scan).fileName().startsWith("14517_") &&
                spectrum->result().energyTransferEv.size() == 171) {
                auto *scope = spectrum->findChild<QComboBox *>("BackgroundScope");
                auto *fit = spectrum->findChild<QPushButton *>("FitBackground_polynomial");
                auto *run = spectrum->findChild<QPushButton *>("RunMomentumBackground");
                auto *result = spectrum->findChild<SpectrumPlot *>("CorrectedCrystalSpectrum");
                QVERIFY(scope && fit && run && result);
                scope->setCurrentIndex(2);
                field->setText("277:282");
                QVERIFY(fit->isEnabled());
                fit->click();
                QTRY_VERIFY_WITH_TIMEOUT(run->isEnabled() && !spectrum->isBusy(), 15000);
                run->click();
                QTRY_VERIFY_WITH_TIMEOUT(!result->curves().isEmpty() && !spectrum->isBusy(), 15000);
                spectrum->selectStep(7);
                spectrum->findChild<QPushButton *>("FullNearEdgeRange")->click();
                spectrum->findChild<QComboBox *>("BackgroundResultView")->setCurrentIndex(1);
                spectrum->findChild<QCheckBox *>("CompareSmoothedSpectrum")->setChecked(true);
                capture(window, "graphite-near-edge");
                const auto &curves = result->curves();
                QCOMPARE(curves.size(), 4);
                QCOMPARE(curves[0].role, SpectrumCurve::Role::Input);
                QCOMPARE(curves[1].role, SpectrumCurve::Role::Component);
                QCOMPARE(curves[2].role, SpectrumCurve::Role::Corrected);
                QCOMPARE(curves[3].role, SpectrumCurve::Role::Smoothed);
                for (int i = 0; i < curves[2].y.size(); ++i)
                    QVERIFY(std::abs(curves[0].y[i] - curves[1].y[i] - curves[2].y[i]) < 1e-8);
                QVERIFY(result->figureImage().save(QDir(folder).filePath("graphite-figure.png")));
                QFile output(QDir(folder).filePath("graphite-figure.pdf"));
                QVERIFY(output.open(QIODevice::WriteOnly));
                QVERIFY(result->writeFigurePdf(output));
                if (result->hasDetailPanel()) {
                    auto *toggle = result->findChild<QToolButton *>("SpectrumSplit");
                    const auto corrected = curves[2].y;
                    toggle->click();
                    capture(window, "graphite-overlay");
                    QVERIFY(!result->hasDetailPanel());
                    QCOMPARE(result->curves()[2].y, corrected);
                    toggle->click();
                    QVERIFY(result->hasDetailPanel());
                }
            }
        }
        window.openImaging();
        capture(window, "imaging");
        window.openBondImaging();
        capture(window, "ixs");
        window.openSpectroscopy(0);
        spectrum->findChild<QPushButton *>("EditSpectrumRoi")->click();
        auto *editor = window.findChild<RoiDialog *>("CrystalRoiDialog");
        QVERIFY(editor && editor->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(!editor->isLoading(), 30000);
        QVERIFY(editor->imagesReady());
        capture(window, "roi");
        auto *navigation = window.findChild<QToolBar *>("WorkspaceNavigation");
        auto *back = window.findChild<QToolButton *>("ReturnToAnalysis");
        auto *caption = window.findChild<QLabel *>("WorkspaceCaption");
        QVERIFY(navigation && navigation->isVisible() && back && back->isVisible());
        QVERIFY(caption && caption->width() >= 65);
        QVERIFY(back->mapTo(navigation, back->rect().topRight()).x() < navigation->width());
        for (auto name : {"DetectSpotRois", "SelectCrystalRois", "SpectroscopyStep0", "ImagingStep0",
                          "OpenBondWorkspace", "OpenDataComparison", "OpenSpectrumPrediction", "OpenAirBackground",
                          "OpenQMerge"}) {
            auto *button = navigation->widgetForAction(window.findChild<QAction *>(name));
            QVERIFY2(button && button->isVisible() && button->geometry().right() < navigation->width(), name);
        }
        editor->findChild<QCheckBox *>("ShowRoiProfiles")->setChecked(true);
        capture(window, "roi-profiles");
        auto *only = editor->findChild<QCheckBox *>("RoiActiveDetectorOnly");
        auto *roiTable = editor->findChild<QTableWidget *>("CrystalRoiTable");
        QVERIFY(only && roiTable);
        only->click();
        roiTable->selectRow(60);
        QVERIFY(!editor->findChild<ScientificPlot *>("RoiLambdaPlot")->isVisible());
        QVERIFY(editor->findChild<ScientificPlot *>("RoiMinipixPlot")->isVisible());
        roiTable->selectRow(46);
        QVERIFY(editor->findChild<ScientificPlot *>("RoiLambdaPlot")->isVisible());
        QVERIFY(!editor->findChild<ScientificPlot *>("RoiMinipixPlot")->isVisible());
        editor->findChild<QPushButton *>("CenterRoiProfiles")->click();
        capture(window, "roi-active");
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
    void sampleSessions() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto oldRoot = WorkspacePaths::root();
        const auto reset = qScopeGuard([&] { WorkspacePaths::setRoot(oldRoot); });
        WorkspacePaths::setRoot({});
        const auto elastic = SpectrumFixture::create(temp.path(), true);
        const auto scan = SpectrumFixture::create(temp.path(), false);
        const auto second = SpectrumFixture::create(temp.path(), false, true);
        const auto single = temp.filePath("A.xri");
        const auto manifest = temp.filePath("test.xri");
        const auto copy = temp.filePath("B.xri");
        const auto shots = qEnvironmentVariable("XRI_COMPARISON_SHOTS");
        MainWindow window;
        window.resize(1280, 780);
        window.show();
        auto *selector = window.findChild<QComboBox *>("ActiveSample");
        QVERIFY(selector && !selector->isVisible());
        QVERIFY(window.addSample("石墨"));
        QCOMPARE(selector->count(), 1);
        QCOMPARE(window.currentSampleName(), QStringLiteral("石墨"));
        window.openFile(elastic);
        window.selectPath("/entry/data/D_LAMBDA");
        window.setSliceIndex(0, 4);
        QTRY_VERIFY(!window.isReading());
        auto *spec = window.openSpectroscopy();
        QVERIFY(spec->loadRois(temp.filePath("test.roi.json")));
        QCOMPARE(spec->findChild<QLineEdit *>("SpectroscopySampleName")->text(), QStringLiteral("石墨"));
        spec->addScans({scan});
        QCOMPARE(spec->sampleState().value("measurements").toArray().size(), 1);
        QCOMPARE(spec->findChild<QListWidget *>("XrsFiles")->count(), 1);
        QVERIFY(spec->findChild<QToolButton *>("SpectrumSampleMenu")->isVisible());
        chooseWorkflowFile(spec->findChild<QPushButton *>("SaveSpectrumConfig"), single);
        QCOMPARE(window.currentSessionPath(), single);
        QVERIFY(SavePaths::outputRoot().startsWith(temp.filePath("A.data/samples/")));
        const auto original = SampleStore::Book::open(single);
        QCOMPARE(original.samples.first().name, QStringLiteral("石墨"));
        QVERIFY(original.isProject());
        QCOMPARE(original.projectName, QStringLiteral("A"));
        for (int step : {0, 1, 2}) {
            spec->runStep(step);
            QTRY_VERIFY_WITH_TIMEOUT(!spec->isBusy(), 10000);
        }
        QVERIFY2(spec->hasResult(), qPrintable(spec->statusText()));
        spec->selectStep(4);
        auto *send = spec->findChild<QPushButton *>("SaveSpectrumAndCompare");
        QVERIFY(send && send->isEnabled() && send->isVisible());
        send->click();
        auto *editor = window.findChild<compare::ProjectWindow *>();
        QVERIFY(editor && editor->isVisible() && !spec->isVisible());
        QTRY_VERIFY(!editor->isBusy());
        auto *apply = editor->findChild<QPushButton *>("ApplyImport");
        QVERIFY(apply && apply->isVisible() && apply->isEnabled());
        apply->click();
        auto *canvas = editor->findChild<compare::RootCanvas *>("PlotCanvas");
        QTRY_VERIFY(canvas && !canvas->curves().isEmpty());
        const auto plotted = canvas->curves().size();
        QVERIFY(canvas->curves().first().style.displayName.contains("石墨"));
        window.findChild<QToolButton *>("BackToBrowser")->click();
        QVERIFY(window.saveProjectAs(single));
        const auto savedA = SampleStore::Book::open(single);
        QCOMPARE(savedA.samples.first().id, original.samples.first().id);
        QVERIFY(!savedA.comparison.isEmpty());
        QVERIFY(window.addSample("金刚石"));
        QVERIFY(!window.addSample(" 金刚石 "));
        QVERIFY(!window.addSample(" "));
        QCOMPARE(selector->count(), 2);
        QCOMPARE(window.openedFiles(), QStringList{QFileInfo(elastic).canonicalFilePath()});
        QVERIFY(!selector->isVisible());
        window.openFile(second);
        auto *spec2 = window.openSpectroscopy();
        QVERIFY(spec2 != spec);
        QCOMPARE(spec2->findChild<QListWidget *>("ImportedScans")->count(), 2);
        QVERIFY(spec2->findChild<QLineEdit *>("ElasticFile")->text().isEmpty());
        QCOMPARE(spec2->findChild<QListWidget *>("XrsFiles")->count(), 0);
        spec2->addScans({second});
        QVERIFY(spec2->addEdgeGroup("C", "K"));
        QCOMPARE(spec2->sampleState().value("measurements").toArray().size(), 2);
        if (!shots.isEmpty()) {
            QVERIFY(QDir().mkpath(shots));
            spec2->resize(1280, 780);
            QTest::qWait(50);
            QVERIFY(spec2->grab().save(QDir(shots).filePath("sample-setup.png")));
        }
        QVERIFY(window.selectSample(0));
        QCOMPARE(window.openSpectroscopy(), spec);
        QVERIFY(spec->hasResult());
        QCOMPARE(spec->findChild<QListWidget *>("ImportedScans")->count(), 2);
        QCOMPARE(window.currentFile(), QFileInfo(second).canonicalFilePath());
        window.activateFile(elastic);
        QTRY_VERIFY(!window.isReading());
        QCOMPARE(window.currentFile(), QFileInfo(elastic).canonicalFilePath());
        QCOMPARE(window.findChild<QSpinBox *>("FrameIndex")->value(), 4);
        QVERIFY(window.selectSample(1));
        QCOMPARE(window.openSpectroscopy(), spec2);
        QCOMPARE(window.currentFile(), QFileInfo(elastic).canonicalFilePath());
        QCOMPARE(window.findChild<QSpinBox *>("FrameIndex")->value(), 4);
        QCOMPARE(spec2->sampleState().value("measurements").toArray().size(), 2);
        spec2->findChild<QPushButton *>("SaveSpectrumConfig")->click();
        QCOMPARE(window.currentSessionPath(), single);
        QCOMPARE(SampleStore::Book::open(single).samples.size(), 2);
        const auto savedBoth = SampleStore::Book::open(single).revision;
        chooseWorkflowFile(window.findChild<QAction *>("SaveProjectAs"), manifest);
        QCOMPARE(window.currentSessionPath(), manifest);
        QCOMPARE(WorkspacePaths::root(), temp.filePath("test.data"));
        const auto book = SampleStore::Book::open(manifest);
        QVERIFY(book.isWorkspace() && book.active == 1 && book.samples.size() == 2);
        QCOMPARE(book.samples.first().id, savedA.samples.first().id);
        QCOMPARE(SampleStore::Book::open(single).revision, savedBoth);
        QCOMPARE(SavePaths::outputRoot(), book.samples.last().outputFolder());
        QVERIFY(!book.comparison.isEmpty());
        QVERIFY(window.saveProjectAs(copy));
        QCOMPARE(window.currentSessionPath(), copy);
        QVERIFY(!SampleStore::Book::open(copy).comparison.isEmpty());
        QCOMPARE(SampleStore::Book::open(copy).samples.size(), 2);
        QCOMPARE(SampleStore::Book::open(copy).samples.first().id, book.samples.first().id);
        spec2->hide();
        QVERIFY(window.openSession(manifest));
        QCOMPARE(window.currentSampleName(), QStringLiteral("金刚石"));
        QCOMPARE(window.openedFiles(), (QStringList{QFileInfo(elastic).canonicalFilePath(), QFileInfo(second).canonicalFilePath()}));
        QCOMPARE(window.currentFile(), QFileInfo(elastic).canonicalFilePath());
        auto *secondRestored = window.openSpectroscopy();
        QCOMPARE(secondRestored->sampleState().value("measurements").toArray().size(), 2);
        auto *restored = window.findChild<compare::ProjectWindow *>();
        QVERIFY(restored);
        QTRY_VERIFY(!restored->isBusy());
        QCOMPARE(restored->findChild<compare::RootCanvas *>("PlotCanvas")->curves().size(), plotted);
        QVERIFY(window.selectSample(0));
        auto *firstRestored = window.openSpectroscopy();
        QCOMPARE(firstRestored->findChild<QListWidget *>("XrsFiles")->count(), 1);
        QCOMPARE(firstRestored->findChild<QLineEdit *>("SpectroscopySampleName")->text(),
                 QStringLiteral("石墨"));
        QVERIFY(firstRestored->hasCalibration() && firstRestored->hasScans() && firstRestored->hasResult());
        QVERIFY(book.samples.first().path.isEmpty());
        QVERIFY(book.samples.last().path.isEmpty());
        QVERIFY(!book.log.isEmpty());
        QVERIFY(QFileInfo::exists(QDir(book.root).filePath("project.log")));
        QVERIFY(QDir(book.root).entryList({"*.sample.json"}, QDir::Files).isEmpty());
        QVERIFY(QFile::rename(manifest, manifest + ".bak"));
        QVERIFY(!window.openSession(manifest));
        QCOMPARE(window.currentSampleName(), QStringLiteral("石墨"));
        QCOMPARE(window.openSpectroscopy(), firstRestored);
        QVERIFY(!window.saveProjectAs(manifest));
        QVERIFY(!window.sessionError().isEmpty());
        QVERIFY(QFile::rename(manifest + ".bak", manifest));
        QVERIFY2(window.saveProjectAs(manifest), qPrintable(window.sessionError()));
        QVERIFY(window.close());
        WorkspacePaths::setRoot({});
        // Old sample documents can only be imported. Ctrl+S never updates them.
        SampleStore::Book legacy;
        const auto old = temp.filePath("legacy.sample.json");
        legacy.samples.append(SampleStore::Sample::create("旧样品"));
        legacy.samples.first().state["browser"] = QJsonObject{
            {"activeFile", scan}, {"files", QJsonArray{QJsonObject{{"path", second}}, QJsonObject{{"path", scan}}}}};
        legacy.saveSingle(old);
        const auto before = SampleStore::Book::open(old).samples.first().revision;
        MainWindow imported;
        imported.show();
        QVERIFY(imported.openSession(single));
        QTRY_VERIFY(!imported.isReading());
        auto *loaded = imported.findChild<compare::ProjectWindow *>();
        QVERIFY(loaded);
        QTRY_VERIFY(!loaded->isBusy());
        chooseWorkflowFile(imported.findChild<QAction *>("AddExistingSample"), old);
        QCOMPARE(imported.currentSampleName(), QStringLiteral("旧样品"));
        QCOMPARE(imported.findChild<QComboBox *>("ActiveSample")->count(), 3);
        QTRY_VERIFY(!imported.isReading());
        QCOMPARE(imported.openedFiles(), (QStringList{elastic, second, scan}));
        QCOMPARE(imported.currentFile(), elastic);
        QCOMPARE(imported.findChild<QSpinBox *>("FrameIndex")->value(), 4);
        QVERIFY2(imported.saveProjectAs(temp.filePath("another.xri")), qPrintable(imported.sessionError()));
        const auto combined = SampleStore::Book::open(temp.filePath("another.xri"));
        QCOMPARE(combined.workspace.value("browser").toObject().value("files").toArray().size(), 3);
        QVERIFY(!combined.samples.last().state.contains("browser"));
        QCOMPARE(SampleStore::Book::open(old).samples.first().revision, before);
        QCOMPARE(SampleStore::Book::open(single).revision, savedBoth);
        QVERIFY(imported.close());
    }
    void projectBrowserAcrossSamples() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto before = WorkspacePaths::root();
        const auto reset = qScopeGuard([&] { WorkspacePaths::setRoot(before); });
        WorkspacePaths::setRoot({});
        const auto elastic = SpectrumFixture::create(temp.path(), true);
        const auto first = SpectrumFixture::create(temp.path(), false);
        const auto second = SpectrumFixture::create(temp.path(), false, true);
        const QStringList all{elastic, first, second};
        const auto project = temp.filePath("BN.xri");
        MainWindow w;
        w.show();
        w.openFiles(all);
        QVERIFY(w.addSample("BN粉末"));
        QCOMPARE(w.findChild<QComboBox *>("ActiveSample")->count(), 1);
        auto *powder = w.openSpectroscopy();
        powder->addScans({first});
        w.findChild<QToolButton *>("BackToBrowser")->click();
        w.activateFile(first);
        w.selectPath("/entry/data/D_LAMBDA");
        w.setSliceIndex(0, 17);
        QTRY_VERIFY(!w.isReading());
        w.openSpectroscopy();
        QVERIFY(w.addSample("BN单晶"));
        auto *single = w.openSpectroscopy();
        QVERIFY(single != powder);
        QCOMPARE(single->findChild<QListWidget *>("ImportedScans")->count(), 3);
        QCOMPARE(single->findChild<QListWidget *>("XrsFiles")->count(), 0);
        QCOMPARE(w.openedFiles(), all);
        QCOMPARE(w.currentFile(), first);
        QCOMPARE(w.findChild<QSpinBox *>("FrameIndex")->value(), 17);
        QVERIFY2(w.saveProjectAs(project), qPrintable(w.sessionError()));
        const auto stored = SampleStore::Book::open(project);
        QCOMPARE(stored.workspace["browser"].toObject()["files"].toArray().size(), 3);
        QVERIFY(!stored.samples.front().state.contains("browser") && !stored.samples.back().state.contains("browser"));
        MainWindow reopened;
        reopened.show();
        QVERIFY2(reopened.openSession(project), qPrintable(reopened.sessionError()));
        QTRY_VERIFY(!reopened.isReading());
        QCOMPARE(reopened.currentSampleName(), QStringLiteral("BN单晶"));
        QCOMPARE(reopened.openedFiles(), all);
        QCOMPARE(reopened.currentFile(), first);
        QCOMPARE(reopened.currentData().path, QStringLiteral("/entry/data/D_LAMBDA"));
        QCOMPARE(reopened.findChild<QSpinBox *>("FrameIndex")->value(), 17);
        bool shared = false;
        QTimer::singleShot(30, &reopened, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto *tree = dialog->findChild<QTreeWidget *>("ProjectTree");
            for (int i = 0; tree && i < tree->topLevelItemCount(); ++i) {
                auto *item = tree->topLevelItem(i);
                if (item->text(0) != "数据浏览")
                    continue;
                shared = item->childCount() == 0 && item->text(1) == QStringLiteral("本项目已导入 3 个扫描文件");
                tree->setCurrentItem(item);
                dialog->accept();
                return;
            }
            dialog->reject();
        });
        reopened.findChild<QAction *>("ProjectContents")->trigger();
        QVERIFY(shared && reopened.findChild<QTreeWidget *>("BrowserFileTree")->isVisible());
        QVERIFY(!reopened.findChild<QComboBox *>("ActiveSample")->isVisible());
        QCOMPARE(reopened.currentSampleName(), QStringLiteral("BN单晶"));
        reopened.closeCurrentFile();
        QVERIFY(reopened.selectSample(0));
        QCOMPARE(reopened.openedFiles(), (QStringList{elastic, second}));
        auto *existing = reopened.openSpectroscopy();
        QCOMPARE(existing->findChild<QListWidget *>("ImportedScans")->count(), 2);
        QCOMPARE(existing->findChild<QListWidget *>("XrsFiles")->count(), 1);
        QVERIFY(reopened.saveProjectAs(project));
        QFile manifest(project);
        QVERIFY(manifest.open(QIODevice::ReadOnly));
        const auto saved = QJsonDocument::fromJson(manifest.readAll()).object();
        QVERIFY(saved.value("comparison").toObject().isEmpty());
        manifest.close();
        MainWindow again;
        QVERIFY2(again.openSession(project), qPrintable(again.sessionError()));
        QCOMPARE(again.openedFiles(), (QStringList{elastic, second}));
        QVERIFY(again.selectSample(1));
        QCOMPARE(again.openedFiles(), (QStringList{elastic, second}));
        QCOMPARE(again.openSpectroscopy()->findChild<QListWidget *>("XrsFiles")->count(), 0);
        const auto blank = temp.filePath("Other.xri");
        MainWindow blankProject;
        QVERIFY(blankProject.saveProjectAs(blank));
        QVERIFY(again.saveProjectAs(project));
        QVERIFY2(again.openSession(blank), qPrintable(again.sessionError()));
        QVERIFY(again.openedFiles().isEmpty() && again.currentFile().isEmpty());
    }

    void projectEntry() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto path = temp.filePath("C K 实验.xri");
        MainWindow window;
        window.resize(1280, 780);
        window.show();
        auto *start = window.findChild<QPushButton *>("WelcomeNewProject");
        auto *open = window.findChild<QPushButton *>("WelcomeRestoreWorkspace");
        auto *contents = window.findChild<QPushButton *>("WelcomeProjectContents");
        QVERIFY(start && open && contents && start->isVisible() && open->isVisible() && !contents->isVisible());
        const auto shots = qEnvironmentVariable("XRI_COMPARISON_SHOTS");
        if (!shots.isEmpty()) {
            QVERIFY(QDir().mkpath(shots));
            QTest::qWait(50);
            QVERIFY(window.grab().save(QDir(shots).filePath("project-home.png")));
        }
        chooseWorkflowFile(start, path);
        QTRY_COMPARE(window.currentSessionPath(), path);
        QVERIFY(contents->isVisible() && !start->isVisible());
        QVERIFY(window.addSample("石墨"));
        QVERIFY(window.addSample("金刚石"));
        window.findChild<QAction *>("SaveSession")->trigger();
        const auto stored = SampleStore::Book::open(path);
        QCOMPARE(stored.samples.size(), 2);
        QCOMPARE(stored.samples.last().name, QStringLiteral("金刚石"));
        QCOMPARE(stored.active, 1);
        QVERIFY(QFileInfo(QDir(stored.root).filePath("project.log")).isFile());
        if (!shots.isEmpty()) {
            QTest::qWait(50);
            QVERIFY(window.grab().save(QDir(shots).filePath("project-active.png")));
        }
        QVERIFY(window.close());
        MainWindow next;
        next.show();
        chooseWorkflowFile(next.findChild<QPushButton *>("WelcomeRestoreWorkspace"), path);
        QCOMPARE(next.currentSessionPath(), path);
        QCOMPARE(next.currentSampleName(), QStringLiteral("金刚石"));
        QVERIFY(next.close());
    }

    void spectroscopyModuleSamples() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto path = temp.filePath("样品与测量.xri");
        const auto shots = qEnvironmentVariable("XRI_MODULE_SHOTS");
        MainWindow window;
        window.resize(1240, 800);
        window.show();
        auto *home = window.findChild<QPushButton *>("WelcomeSpectroscopyStep0");
        auto *modules = window.findChild<QStackedWidget *>("ProcessingWorkspaces");
        auto *otherSamples = window.findChild<QComboBox *>("ActiveSample");
        QVERIFY(home && home->isVisible() && modules && otherSamples && !otherSamples->isVisible());
        home->click();
        auto *graphite = qobject_cast<SpectroscopyDialog *>(modules->currentWidget());
        QVERIFY(graphite && !otherSamples->isVisible());
        auto *samples = graphite->findChild<QComboBox *>("SpectrumSampleChoice");
        auto *groups = graphite->findChild<QComboBox *>("ActiveSpectrumGroup");
        auto *add = graphite->findChild<QToolButton *>("AddSpectrumSample");
        QVERIFY(samples && groups && add && samples->isVisible() && add->isVisible());
        QTimer::singleShot(0, [] {
            if (auto *input = qobject_cast<QInputDialog *>(QApplication::activeModalWidget())) {
                input->setTextValue(QStringLiteral("石墨"));
                input->accept();
            }
        });
        add->click();
        QCOMPARE(window.currentSampleName(), QStringLiteral("石墨"));
        QCOMPARE(samples->count(), 1);
        QCOMPARE(samples->currentText(), QStringLiteral("石墨"));
        QCOMPARE(groups->count(), 0);
        auto *create = graphite->findChild<QPushButton *>("AddSpectroscopyEdgeGroup");
        create->click();
        auto *edit = graphite->currentDetail();
        QVERIFY(edit && !samples->isEnabled());
        QCOMPARE(edit->findChild<QComboBox *>("NewScanGroupType")->currentText(), QStringLiteral("XRS"));
        edit->findChild<QComboBox *>("NewEdgeGroupElement")->setCurrentText("C");
        edit->findChild<QComboBox *>("NewEdgeGroupShell")->setCurrentText("K");
        edit->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        QVERIFY(samples->isEnabled());
        QCOMPARE(groups->currentText(), QStringLiteral("XRS · C_K"));
        const auto carbon = graphite->sampleState()["active_measurement_id"].toString();
        QVERIFY(!carbon.isEmpty());
        QVERIFY(graphite->addEdgeGroup("O", "K"));
        create->click();
        edit = graphite->currentDetail();
        QVERIFY(edit);
        edit->findChild<QComboBox *>("NewScanGroupType")->setCurrentText(QStringLiteral("声子"));
        edit->findChild<QLineEdit *>("NewScanGroupName")->setText("LA");
        edit->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        QCOMPARE(groups->currentText(), QStringLiteral("声子 · LA"));
        QVERIFY(window.addSample("金刚石"));
        auto *diamond = qobject_cast<SpectroscopyDialog *>(modules->currentWidget());
        QVERIFY(diamond && diamond != graphite);
        auto *choose = diamond->findChild<QComboBox *>("SpectrumSampleChoice");
        QVERIFY(choose && choose->count() == 2 && choose->currentIndex() == 1);
        QCOMPARE(diamond->findChild<QComboBox *>("ActiveSpectrumGroup")->count(), 0);
        SpectroscopyDialog preset;
        preset.findChild<QLineEdit *>("SpectroscopySampleName")->setText(QStringLiteral("石墨"));
        QVERIFY(preset.addEdgeGroup("C", "K"));
        const auto presetPath = temp.filePath("graphite.config.json");
        QVERIFY(preset.saveConfiguration(presetPath));
        QVERIFY(diamond->importConfiguration(presetPath));
        QCOMPARE(diamond->findChild<QLineEdit *>("SpectroscopySampleName")->text(), QStringLiteral("金刚石"));
        QCOMPARE(choose->currentText(), QStringLiteral("金刚石"));
        QCOMPARE(diamond->findChild<QComboBox *>("ActiveSpectrumGroup")->currentText(), QStringLiteral("XRS · C_K"));
        QTest::keyClick(choose, Qt::Key_Up);
        QCOMPARE(modules->currentWidget(), graphite);
        QCOMPARE(samples->currentText(), QStringLiteral("石墨"));
        QCOMPARE(groups->currentText(), QStringLiteral("声子 · LA"));
        graphite->selectMeasurement(carbon);
        if (!shots.isEmpty()) {
            QTest::qWait(50);
            QVERIFY(window.grab().save(QDir(shots).filePath("spectroscopy.png")));
        }
        auto *imageAction = window.findChild<QAction *>("ImagingStep0");
        auto *specAction = window.findChild<QAction *>("SpectroscopyStep0");
        imageAction->trigger();
        QVERIFY(otherSamples->isVisible());
        QTest::keyClick(otherSamples, Qt::Key_Down);
        QCOMPARE(window.currentSampleName(), QStringLiteral("金刚石"));
        specAction->trigger();
        QCOMPARE(modules->currentWidget(), graphite);
        QCOMPARE(samples->currentText(), QStringLiteral("石墨"));
        QCOMPARE(groups->currentText(), QStringLiteral("XRS · C_K"));
        imageAction->trigger();
        QCOMPARE(window.currentSampleName(), QStringLiteral("金刚石"));
        QVERIFY2(window.saveProjectAs(path), qPrintable(window.sessionError()));
        const auto saved = SampleStore::Book::open(path);
        const auto remembered = saved.workspace["module_samples"].toObject();
        QCOMPARE(remembered["spectroscopy"].toString(), saved.samples.first().id);
        QCOMPARE(remembered["imaging"].toString(), saved.samples.last().id);
        QVERIFY2(window.openSession(path), qPrintable(window.sessionError()));
        QCOMPARE(window.currentSampleName(), QStringLiteral("金刚石"));
        specAction->trigger();
        QCOMPARE(window.currentSampleName(), QStringLiteral("石墨"));
        auto *restored = qobject_cast<SpectroscopyDialog *>(modules->currentWidget());
        QVERIFY(restored);
        QCOMPARE(restored->sampleState()["active_measurement_id"].toString(), carbon);
        const auto navigate = [&](const QStringList &labels) {
            bool found = false;
            QTimer::singleShot(30, &window, [&] {
                auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                auto *tree = dialog->findChild<QTreeWidget *>("ProjectTree");
                auto *parent = tree ? tree->invisibleRootItem() : nullptr;
                for (const auto &label : labels) {
                    QTreeWidgetItem *next = nullptr;
                    for (int i = 0; parent && i < parent->childCount(); ++i)
                        if (parent->child(i)->text(0) == label)
                            next = parent->child(i);
                    parent = next;
                }
                if (!parent) {
                    dialog->reject();
                    return;
                }
                tree->setCurrentItem(parent);
                found = true;
                if (!shots.isEmpty() && labels.last() == "C_K" && labels.contains("石墨")) {
                    dialog->resize(780, 710);
                    tree->scrollToTop();
                    QCoreApplication::processEvents();
                    found = dialog->grab().save(QDir(shots).filePath("overview.png"));
                }
                QTest::keyClick(tree, Qt::Key_Return);
                if (dialog->isVisible())
                    dialog->reject();
            });
            window.findChild<QAction *>("ProjectContents")->trigger();
            return found;
        };
        QVERIFY(navigate({"谱学", "石墨", "声子"}));
        QCOMPARE(restored->findChild<QComboBox *>("ActiveSpectrumGroup")->currentText(), QStringLiteral("声子 · LA"));
        QVERIFY(navigate({"谱学", "金刚石", "XRS", "C_K"}));
        QCOMPARE(window.currentSampleName(), QStringLiteral("金刚石"));
        QVERIFY(navigate({"谱学", "石墨", "XRS", "C_K"}));
        QCOMPARE(window.currentSampleName(), QStringLiteral("石墨"));
        QCOMPARE(restored->sampleState()["active_measurement_id"].toString(), carbon);
        QVERIFY(navigate({"成像"}));
        QCOMPARE(window.currentSampleName(), QStringLiteral("金刚石"));
        QVERIFY(navigate({"谱学", "石墨", "逐晶体谱本底"}));
        QVERIFY(qobject_cast<AirBackgroundPanel *>(modules->currentWidget()));
        QCOMPARE(window.currentSampleName(), QStringLiteral("石墨"));
    }

    void projectArchivePaths() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        SampleStore::Book book;
        book.samples.append(SampleStore::Sample::create("样品 A"));
        book.startProject("Original");
        book.saveProject(temp.filePath("Original.xri"));
        QDir inputs(QDir(book.root).filePath("Data"));
        QVERIFY(inputs.mkpath("."));
        const auto source = inputs.filePath("输入 1.nxs"), blank = inputs.filePath("空白.nxs");
        FileCommit::writeBytes(source, "scan");
        FileCommit::writeBytes(blank, "blank");

        ProjectArchive images;
        images.imaging.emplace();
        images.imaging->sample.file = source;
        images.imaging->calibration.file = blank;
        images.imaging->report = {{"references", QJsonArray{source, blank, "xri-file:42", "/entry/data/I0"}},
                                  {"fit_hf_shells", QJsonArray{"C:K", "O:K", "B:1s"}}};
        SpectroscopySession spectra;
        spectra.calibration.scan.file = source;
        spectra.calibration.scan.airSettings.blankFile = blank;
        spectra.wide.sources = {source + " | " + blank, QStringLiteral("当前原始谱")};
        const auto scanState = spectra.encode();
        const auto imageState = images.encode();
        QCOMPARE(scanState["archive_files"].toArray().size(), 2);
        QCOMPARE(imageState["archive_files"].toArray().size(), 2);
        QCOMPARE(spectra.calibration.scan.file, source);
        auto &state = book.samples[0].state;
        state["imaging"] = QJsonObject{{"analysis", imageState}};
        state["spectrum_test"] = scanState;
        state["plan_test"] = QJsonObject{{"schema", ConfigDoc::schema(ConfigDoc::Type::RoiPlan)}, {"source", source}};
        const auto path = temp.filePath("项目 副本.xri");
        book.saveProject(path);
        const auto moved = SampleStore::Book::open(path);
        const auto copy = moved.samples.first().state;
        const auto newSource = QDir(moved.root).filePath("Data/输入 1.nxs");
        const auto newBlank = QDir(moved.root).filePath("Data/空白.nxs");
        QVERIFY(QFileInfo::exists(newSource) && QFileInfo::exists(newBlank));
        QCOMPARE(copy["plan_test"].toObject()["source"].toString(), newSource);
        const auto imageCopy = copy["imaging"].toObject()["analysis"].toObject();
        QCOMPARE(imageCopy["sha256"], imageState["sha256"]);
        const auto restored = ProjectArchive::decode(imageCopy);
        QCOMPARE(restored.imaging->sample.file, newSource);
        QCOMPARE(restored.imaging->calibration.file, newBlank);
        const QJsonArray references{newSource, newBlank, "xri-file:42", "/entry/data/I0"};
        QCOMPARE(restored.imaging->report["references"].toArray(), references);
        QCOMPARE(restored.imaging->report.value("fit_hf_shells"), images.imaging->report.value("fit_hf_shells"));
        auto scanCopy = copy["spectrum_test"].toObject();
        QCOMPARE(scanCopy["sha256"], scanState["sha256"]);
        auto reopened = SpectroscopySession::decode(scanCopy);
        QCOMPARE(reopened.calibration.scan.file, newSource);
        QCOMPARE(reopened.calibration.scan.airSettings.blankFile, newBlank);
        QCOMPARE(reopened.wide.sources[0], newSource + " | " + newBlank);
        QCOMPARE(reopened.wide.sources[1], QStringLiteral("当前原始谱"));
        QCOMPARE(reopened.encode(), scanCopy);
        scanCopy["archive_files"] = QJsonArray{};
        bool rejected = false;
        try {
            SpectroscopySession::decode(scanCopy);
        } catch (const std::exception &) {
            rejected = true;
        }
        QVERIFY(rejected);
    }

    void projectSpectraRecovery() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto path = temp.filePath("recovery.xri");
        const auto elastic = SpectrumFixture::create(temp.path(), true);
        const auto scan = SpectrumFixture::create(temp.path(), false);
        QVector<double> raw, axis, corrected;
        QString first;
        const auto shots = qEnvironmentVariable("XRI_COMPARISON_SHOTS");
        if (!shots.isEmpty())
            QVERIFY(QDir().mkpath(shots));
        {
            MainWindow window;
            window.show();
            QVERIFY(window.addSample("石墨"));
            window.openFile(elastic);
            QTRY_VERIFY(!window.isReading());
            auto *dialog = window.openSpectroscopy();
            QVERIFY(dialog->loadRois(temp.filePath("test.roi.json")));
            QVERIFY(dialog->addEdgeGroup("C", "K"));
            dialog->addScans({scan});
            for (int step : {0, 1, 2}) {
                dialog->runStep(step);
                QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
            }
            QVERIFY2(dialog->hasResult(), qPrintable(dialog->statusText()));
            raw = dialog->result().total;
            axis = dialog->result().energyTransferEv;
            auto *rawChoice = dialog->findChild<QComboBox *>("RawResultSpectrum");
            rawChoice->setCurrentText(QStringLiteral("总谱"));
            QCOMPARE(rawChoice->currentText(), QStringLiteral("总谱"));
            dialog->selectStep(6);
            auto *page = dialog->findChild<SpectrumProcessingPage *>();
            QVERIFY(page->prepareAnalysisInput(false));
            dialog->findChild<QCheckBox *>("EnableBackground_polynomial")->setChecked(true);
            dialog->findChild<QLineEdit *>("BackgroundWindows_polynomial")->setText("0:1.5,8.5:10");
            dialog->findChild<QSpinBox *>("BackgroundPolynomialOrder")->setValue(1);
            auto *fit = dialog->findChild<QPushButton *>("FitBackground_polynomial");
            QVERIFY2(fit->isEnabled(), qPrintable(dialog->statusText()));
            fit->click();
            QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
            auto *batch = page->backgroundRunButton();
            QVERIFY2(batch->isEnabled(), qPrintable(dialog->statusText()));
            batch->click();
            QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
            dialog->selectStep(7);
            auto *plot = dialog->findChild<SpectrumPlot *>("CorrectedCrystalSpectrum");
            QVERIFY2(!plot->curves().isEmpty(), qPrintable(dialog->statusText()));
            corrected = plot->curves().front().y;
            QVERIFY(!corrected.isEmpty() && corrected != raw);
            first = dialog->sampleState()["active_measurement_id"].toString();
            QVERIFY(dialog->addEdgeGroup("O", "K"));
            QVERIFY(!dialog->hasResult());
            dialog->selectMeasurement(first);
            QVERIFY2(dialog->hasResult(), qPrintable(dialog->statusText()));
            QCOMPARE(dialog->result().total, raw);
            QCOMPARE(dialog->findChild<QTabWidget *>("SpectroscopySteps")->currentIndex(), 7);
            QVERIFY(!plot->curves().isEmpty());
            QCOMPARE(plot->curves().front().y, corrected);
            dialog->activateWindow();
            QTRY_VERIFY(dialog->isActiveWindow());
            QVERIFY2(window.saveProjectAs(path), qPrintable(window.sessionError()));
            const auto project = SampleStore::Book::open(path);
            QVERIFY(project.isProject() && project.log.size() > 1);
            QCOMPARE(project.workspace["active_module"].toString(), QStringLiteral("spectroscopy"));
            const auto records = project.samples[0].state["spectroscopy"].toObject()["measurements"].toArray();
            QCOMPARE(records.size(), 2);
            QVERIFY(records[0].toObject()["has_raw"].toBool());
            QVERIFY(records[0].toObject()["has_corrected"].toBool());
            QVERIFY(records[0].toObject()["last_saved_results"].toObject().isEmpty());
            const auto stored = SpectroscopySession::decode(records[0].toObject()["session"].toObject());
            QCOMPARE(stored.calibration.scan.file, elastic);
            QCOMPARE(stored.scans.first().file, scan);
            // Before the total-only entry was added, index 1 meant all modules, not total.
            auto oldSpec = project.samples[0].state["spectroscopy"].toObject();
            auto oldRecord = records[0].toObject();
            auto oldSession = oldRecord["session"].toObject();
            oldSession.remove("raw_view_key");
            oldSession["raw_view"] = 1;
            oldRecord["session"] = oldSession;
            oldSpec["measurements"] = QJsonArray{oldRecord};
            SpectroscopyDialog legacy;
            legacy.restoreSampleState("石墨", oldSpec);
            auto *legacyView = legacy.findChild<QComboBox *>("RawResultSpectrum");
            QCOMPARE(legacyView->currentText(), QStringLiteral("各模组谱"));
            QCOMPARE(legacy.findChild<SpectrumPlot *>("CombinedSpectrum")->curves().size(), stored.result.modules.size());
            legacyView->setCurrentIndex(legacyView->findData("VB"));
            const auto withModule = legacy.sampleState();
            legacy.restoreSampleState("石墨", withModule);
            QCOMPARE(legacyView->currentData().toString(), QStringLiteral("VB"));
            QCOMPARE(legacy.findChild<SpectrumPlot *>("CombinedSpectrum")->curves().first().y, stored.result.modules["VB"]);
            const auto files = records[0].toObject()["session"].toObject()["archive_files"].toArray();
            QVERIFY(!files.contains(QStringLiteral("C:K")));
            QVERIFY(!records[1].toObject()["has_raw"].toBool());
            QVERIFY(!QFileInfo::exists(QDir(project.samples[0].outputFolder()).filePath("spectroscopy/results")));
            QVERIFY(window.close());
        }
        // No manually exported data and no source scans are available on reopen.
        QVERIFY(QFile::rename(scan, scan + ".offline"));
        QVERIFY(QFile::rename(elastic, elastic + ".offline"));
        MainWindow restored;
        restored.show();
        QTimer dismiss;
        connect(&dismiss, &QTimer::timeout, this, [] {
            if (auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                message->accept();
        });
        dismiss.start(20);
        QVERIFY2(restored.openSession(path), qPrintable(restored.sessionError()));
        dismiss.stop();
        auto *dialog = restored.findChild<SpectroscopyDialog *>();
        QVERIFY(dialog && dialog->isVisible() && dialog->hasResult() && dialog->hasCalibration() && dialog->hasScans());
        QCOMPARE(dialog->result().total, raw);
        QCOMPARE(dialog->result().energyTransferEv, axis);
        QCOMPARE(dialog->findChild<QComboBox *>("RawResultSpectrum")->currentText(), QStringLiteral("总谱"));
        const auto rawCurves = dialog->findChild<SpectrumPlot *>("CombinedSpectrum")->curves();
        QCOMPARE(rawCurves.size(), 1);
        QCOMPARE(rawCurves.front().x, axis);
        QCOMPARE(rawCurves.front().y, raw);
        QCOMPARE(dialog->findChild<QTabWidget *>("SpectroscopySteps")->currentIndex(), 7);
        QCOMPARE(dialog->findChild<QLineEdit *>("BackgroundWindows_polynomial")->text(), QStringLiteral("0:1.5,8.5:10"));
        QCOMPARE(firstChange(SampleStore::Book::open(path).samples.first().state["spectroscopy"], dialog->sampleState()),
                 QString{});
        auto *plot = dialog->findChild<SpectrumPlot *>("CorrectedCrystalSpectrum");
        QVERIFY(!plot->curves().isEmpty());
        QCOMPARE(plot->curves().front().y, corrected);
        if (!shots.isEmpty())
            QVERIFY(dialog->grab().save(QDir(shots).filePath("restored-spectra.png")));
        dialog->hide();
        const auto overview = [&](const char *action, const QString &name) {
            bool verified = false;
            QTimer::singleShot(60, &restored, [&] {
                auto *panel = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!panel)
                    return;
                auto *tree = panel->findChild<QTreeWidget *>("ProjectTree");
                auto *history = panel->findChild<QPlainTextEdit *>("ProjectHistory");
                const auto *spectra = tree ? tree->topLevelItem(0) : nullptr;
                const auto *sample = spectra ? spectra->child(0) : nullptr;
                const auto *xrs = sample ? sample->child(0) : nullptr;
                // A measurement has an ID. The separate per-crystal background command does not.
                const auto isMeasurement = [](const QTreeWidgetItem *row) {
                    return row && row->data(0, Qt::UserRole + 1).toString() == "spectroscopy" &&
                           !row->data(0, Qt::UserRole + 2).toString().isEmpty();
                };
                verified = tree && history && tree->topLevelItemCount() == 8 &&
                           tree->topLevelItem(7)->data(0, Qt::UserRole + 1).toString() == "prediction" &&
                           spectra && spectra->text(0) == "谱学" && sample && sample->text(0) == "石墨" &&
                           sample->childCount() == 2 && xrs && xrs->text(0) == "XRS" &&
                           xrs->childCount() == 2 && isMeasurement(xrs->child(0)) && isMeasurement(xrs->child(1)) &&
                           sample->child(1)->data(0, Qt::UserRole + 1).toString() == "air_background" &&
                           sample->child(1)->data(0, Qt::UserRole + 2).toString().isEmpty() &&
                           tree->topLevelItem(4)->data(0, Qt::UserRole + 1).toString() == "air_image" &&
                           history->toPlainText().contains("石墨");
                if (!shots.isEmpty())
                    verified &= panel->grab().save(QDir(shots).filePath(name));
                panel->reject();
            });
            restored.findChild<QAction *>(action)->trigger();
            return verified;
        };
        QVERIFY(overview("ProjectContents", "project.png"));
        QVERIFY(overview("ProjectLog", "log.png"));
        auto *comparison = restored.openDataComparison();
        auto *browser = comparison->findChild<SampleBrowser *>();
        QTRY_VERIFY_WITH_TIMEOUT(!browser->scanning(), 15000);
        auto *rows = browser->findChild<QTreeWidget *>("SampleSpectra");
        QCOMPARE(rows->topLevelItemCount(), 2);
        for (int row = 0; row < 2; ++row) {
            auto *item = rows->topLevelItem(row);
            QVERIFY(item->text(0).contains("石墨"));
            item->setCheckState(0, Qt::Checked);
        }
        QTRY_VERIFY(!browser->loading());
        if (!shots.isEmpty())
            QVERIFY(restored.grab().save(QDir(shots).filePath("project-spectra.png")));
        const auto models = temp.filePath("calculation");
        QVERIFY(QDir().mkpath(models));
        FileCommit::writeBytes(QDir(models).filePath("C.dat"), "# Energy(eV) Intensity\n0 1\n2 3\n4 1\n");
        browser->setDirectory(models);
        QTRY_VERIFY(!browser->scanning());
        QCOMPARE(rows->topLevelItemCount(), 3);
        int checked = 0;
        for (int i = 0; i < rows->topLevelItemCount(); ++i) {
            auto *row = rows->topLevelItem(i);
            if (row->checkState(0) == Qt::Checked) {
                QVERIFY(row->text(3).contains(QStringLiteral("项目内")));
                ++checked;
            }
        }
        QCOMPARE(checked, 2);
        QTRY_VERIFY(!browser->loading());
        QTRY_VERIFY(!browser->findChild<SpectrumPlot *>("SampleSpectrumPreview")->curves().isEmpty());
        if (!shots.isEmpty())
            QVERIFY(restored.grab().save(QDir(shots).filePath("project-and-calculation.png")));
        browser->findChild<QPushButton *>("CompareFromSamples")->click();
        QTRY_VERIFY(!comparison->isBusy());
        auto *apply = comparison->findChild<QPushButton *>("ApplyImport");
        QVERIFY(apply && apply->isEnabled());
        apply->click();
        auto *canvas = comparison->findChild<compare::RootCanvas *>("PlotCanvas");
        QTRY_COMPARE(canvas->curves().size(), 2);
        QVERIFY(canvas->curves().front().raw == raw || canvas->curves().back().raw == raw);
        QVERIFY(canvas->curves().front().raw == corrected || canvas->curves().back().raw == corrected);
        QVERIFY2(restored.saveProjectAs(path), qPrintable(restored.sessionError()));
        auto state = SampleStore::Book::open(path).comparison;
        QVERIFY(!QJsonDocument(state).toJson().contains(SavePaths::spectrumPreviewDirectory().toUtf8()));
        compare::CompareProject reopened;
        QString error;
        QVERIFY2(compare::CompareProject::fromState(state, reopened, error), qPrintable(error));
        QCOMPARE(reopened.groups.size(), 1);
        QCOMPARE(reopened.groups.front().series.size(), 2);
        for (const auto &series : reopened.groups.front().series) {
            QVERIFY(series.source && series.source->inProject());
            QVERIFY(series.available && reopened.sourceCache.contains(series.dataKey()));
            QVERIFY(series.displayName.startsWith("石墨"));
            QCOMPARE(series.source->path, series.sourcePath);
        }
        state.remove("source_cache");
        QVERIFY(!compare::CompareProject::fromState(state, reopened, error));
        QFile saved(path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        auto bytes = saved.readAll();
        const auto data = bytes.indexOf("\"data\":\"");
        QVERIFY(data >= 0);
        bytes[data + 10] = bytes.at(data + 10) == 'a' ? 'b' : 'a';
        const auto bad = temp.filePath("broken.xri");
        FileCommit::writeBytes(bad, bytes);
        QVERIFY(!restored.openSession(bad));
        QCOMPARE(restored.currentSessionPath(), path);
        QCOMPARE(canvas->curves().size(), 2);
        QVERIFY(restored.close());
    }

    void projectComparisonSignals() {
        QTemporaryDir temp;
        const auto file = temp.filePath("Carbon.xri");
        const auto measurement = temp.filePath("实验谱示例.tsv");
        const auto calculation = temp.filePath("计算谱示例.dat");
        QByteArray observed("Energy Transfer (eV)\tIntensity\n"), predicted("# relative energy and signal\n# Energy(eV) Intensity\n");
        const auto peak = [](double x, double center, double width) {
            return std::exp(-.5 * std::pow((x - center) / width, 2));
        };
        for (int i = 0; i <= 240; ++i) {
            const auto x = .1 * i;
            const auto y = .025 + .68 * peak(x, 5.4, .46) + .92 * peak(x, 10., .95) +
                           .38 * peak(x, 14.6, 1.45) + .24 * peak(x, 19., 1.3);
            const auto signal = y + .027 * std::sin(i * 3.4) + .035 * std::sin(i * 2.23) + .02 * std::cos(i * .68);
            observed += QByteArray::number(x + 280.) + '\t' + QByteArray::number(signal, 'g', 15) + '\n';
            predicted += QByteArray::number(x) + "   " + QByteArray::number(y, 'e', 12).replace('e', 'D') + '\n';
        }
        FileCommit::writeBytes(measurement, observed);
        FileCommit::writeBytes(calculation, predicted);
        QVector<double> raw, smooth;
        std::optional<compare::RootCanvas::View> locked;
        const auto shots = qEnvironmentVariable("XRI_COMPARISON_SHOTS");
        if (!shots.isEmpty())
            QVERIFY(QDir().mkpath(shots));
        {
            MainWindow host;
            host.resize(1360, 840);
            host.show();
            QVERIFY(host.addSample("模拟碳谱"));
            QVERIFY(host.saveProjectAs(file));
            auto *editor = host.openDataComparison(temp.path());
            auto *browser = editor->findChild<SampleBrowser *>();
            QTRY_VERIFY(!browser->scanning());
            auto *list = browser->findChild<QTreeWidget *>("SampleSpectra");
            QCOMPARE(list->topLevelItemCount(), 2);
            for (int i = 0; i < 2; ++i)
                list->topLevelItem(i)->setCheckState(0, Qt::Checked);
            list->setCurrentItem(list->topLevelItem(1));
            QTRY_VERIFY(!browser->loading());
            QTRY_VERIFY(!browser->findChild<SpectrumPlot *>("SampleSpectrumPreview")->curves().isEmpty());
            if (!shots.isEmpty())
                QVERIFY(host.grab().save(QDir(shots).filePath("mixed-browser.png")));
            browser->findChild<QPushButton *>("CompareFromSamples")->click();
            QTRY_VERIFY(!editor->isBusy());
            auto *apply = editor->findChild<QPushButton *>("ApplyImport");
            QVERIFY(apply && apply->isEnabled());
            apply->click();
            auto *canvas = editor->findChild<compare::RootCanvas *>("PlotCanvas");
            QTRY_COMPARE(canvas->curves().size(), 2);
            const int model = canvas->curves()[0].style.sourcePath.endsWith(".dat") ? 0 : 1;
            const int measured = 1 - model;
            auto *bar = editor->findChild<QListWidget *>("SeriesBar");
            auto *window = editor->findChild<QComboBox *>("SeriesSmoothing");
            auto *order = editor->findChild<QComboBox *>("SeriesSmoothingOrder");
            auto *shift = editor->findChild<QDoubleSpinBox *>("SeriesEnergyShift");
            QVERIFY(bar && window && order && shift);
            const auto select = [bar](int index) {
                QTest::mouseClick(bar->viewport(), Qt::LeftButton, Qt::NoModifier,
                                  bar->visualItemRect(bar->item(index)).center());
            };
            QTest::qWait(40);
            select(model);
            QVERIFY(shift->isVisible());
            shift->setValue(280.);
            QTRY_COMPARE(canvas->curves()[model].energy.first(), 280.);
            select(measured);
            QCOMPARE(window->currentData().toInt(), 0);
            raw = canvas->curves()[measured].raw;
            window->setCurrentIndex(window->findData(9));
            QTRY_VERIFY(!canvas->curves()[measured].smoothed.isEmpty());
            smooth = canvas->curves()[measured].smoothed;
            QCOMPARE(canvas->curves()[measured].raw, raw);
            QVERIFY(canvas->curves()[model].smoothed.isEmpty());
            QVERIFY(smooth != raw);
            QCOMPARE(order->currentData().toInt(), 2);
            QCOMPARE(canvas->curves()[measured].style.energyShiftEv, 0.);
            for (const auto &curve : canvas->curves())
                QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
            QTest::keyClick(bar, Qt::Key_Z, Qt::ControlModifier);
            QTRY_VERIFY(canvas->curves()[measured].smoothed.isEmpty());
            window->setCurrentIndex(window->findData(9));
            QTRY_COMPARE(canvas->curves()[measured].smoothed, smooth);
            auto *points = editor->findChild<QCheckBox *>("SeriesOriginalPoints");
            QVERIFY(points && points->isVisible() && points->isChecked());
            QCOMPARE(canvas->curves()[measured].originalPoints.size(), raw.size());
            points->click();
            QTRY_VERIFY(canvas->curves()[measured].originalPoints.isEmpty());
            points->click();
            QTRY_COMPARE(canvas->curves()[measured].originalPoints.size(), raw.size());
            // Simulate restoring the former minimum inspector width. Neither
            // the SG order nor the energy shift should require horizontal scrolling.
            auto *inspector = editor->findChild<QScrollArea *>("Inspector");
            auto *splitter = editor->findChild<QSplitter *>("CompareSplitter");
            QVERIFY(inspector && splitter);
            host.resize(1080, 720);
            splitter->setSizes({180, 760, 170});
            QTRY_VERIFY(inspector->isVisible() && order->isVisible());
            QTRY_COMPARE(inspector->horizontalScrollBar()->maximum(), 0);
            for (auto *field : {static_cast<QWidget *>(order), static_cast<QWidget *>(shift)}) {
                const auto origin = field->mapTo(inspector->viewport(), QPoint{});
                QVERIFY(origin.x() >= 0 && origin.x() + field->width() <= inspector->viewport()->width());
            }
            host.resize(1360, 840);
            host.findChild<QAction *>("SaveSession")->trigger();
            QVERIFY(!editor->hasPendingChanges());
            if (!shots.isEmpty()) {
                QTest::qWait(50);
                QVERIFY(host.grab().save(QDir(shots).filePath("smoothing.png")));
                const QDir demo(QDir(shots).filePath("example"));
                QVERIFY(QDir().mkpath(demo.filePath("Carbon.data")));
                QVERIFY(QFile::copy(file, demo.filePath("Carbon.xri")));
                for (const auto &path : {calculation, measurement})
                    QVERIFY(QFile::copy(path, demo.filePath(QFileInfo(path).fileName())));
                QVERIFY(QFile::copy(temp.filePath("Carbon.data/project.log"), demo.filePath("Carbon.data/project.log")));
            }
            auto *automatic = editor->findChild<QCheckBox *>("AutoScale");
            QVERIFY(automatic && automatic->isChecked());
            automatic->click();
            locked = canvas->view();
            QVERIFY(locked);
            QVERIFY2(host.saveProjectAs(file), qPrintable(host.sessionError()));
            QVERIFY(host.close());
        }
        QVERIFY(QFile::rename(calculation, calculation + ".offline"));
        QVERIFY(QFile::rename(measurement, measurement + ".offline"));
        MainWindow restored;
        restored.show();
        QVERIFY2(restored.openSession(file), qPrintable(restored.sessionError()));
        auto *canvas = restored.findChild<compare::RootCanvas *>("PlotCanvas");
        QVERIFY(canvas);
        QTRY_COMPARE(canvas->curves().size(), 2);
        auto *filter = restored.findChild<QComboBox *>("SeriesSmoothing");
        QVERIFY(filter && filter->isVisible());
        QCOMPARE(filter->currentData().toInt(), 9);
        QVERIFY(canvas->view());
        QCOMPARE(canvas->view()->x.low, locked->x.low);
        QCOMPARE(canvas->view()->x.high, locked->x.high);
        QCOMPARE(canvas->view()->y.low, locked->y.low);
        QCOMPARE(canvas->view()->y.high, locked->y.high);
        for (const auto &curve : canvas->curves()) {
            QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
            if (curve.style.sourcePath.endsWith(".dat")) {
                QCOMPARE(curve.style.energyShiftEv, 280.);
                QVERIFY(curve.smoothed.isEmpty());
            } else {
                QCOMPARE(curve.style.smoothingWindow, 9);
                QCOMPARE(curve.raw, raw);
                QCOMPARE(curve.smoothed, smooth);
            }
        }
        QVERIFY(restored.close());
    }

    void sampleDirectoryBrowser() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto oldRoot = WorkspacePaths::root();
        const auto previous = StateStore::lastDirectory(StateStore::Directory::Comparison);
        const auto reset = qScopeGuard([&] {
            WorkspacePaths::setRoot(oldRoot);
            StateStore::setLastDirectory(StateStore::Directory::Comparison, previous);
        });
        const QDir root(temp.path());
        const auto write = [&](const QString &name, const QByteArray &contents) {
            const auto path = root.filePath(name);
            QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
            FileCommit::writeBytes(path, contents);
        };
        write("old/graphite_C_K_raw/spectrum_data.txt",
              "Energy(eV)\tIntensity\n270\t3\n280\t7\n290\t5\n300\t6\n310\t3\n");
        write(
            "old/graphite_C_K_raw/spectrum_info.json",
            R"({"sample_name":"Graphite","edge_group":"C_K","scans":[{"file":"14517_scan_20260917142632_1.nxs"}]})");
        write("samples/Diamond/spectroscopy/results/run1/spectrum_data.txt",
              "Energy(eV)\tIntensity\n270\t2\n280\t4\n290\t9\n300\t8\n310\t2\n");
        write("samples/Diamond/spectroscopy/results/run1/spectrum_all_data.txt",
              "Energy(eV)\tHB-A1\tHB-A2\n270\t1\t1\n280\t2\t2\n290\t5\t4\n300\t3\t5\n310\t1\t1\n");
        write("Ni_s1_Si_L23_near_edge_20261204_151039_221_4abe9c7956434ca1bdf8beac2957d9ce.txt",
              "Energy(eV)\tHB_input\tHB_corrected\n90\t3\t1\n95\t4\t2\n100\t5\t3\n105\t9\t7\n");
        write("other/standard.csv", "Energy (eV),Intensity\n270,2\n280,4\n290,8\n300,2\n");
        write("other/report.tsv", "index\tcount\n1\t11\n");
        write("broken.sample.json", "{");
        const auto sampleFile = root.filePath("samples/Diamond.sample.json");
        SampleStore::Book book;
        book.samples.append(SampleStore::Sample::create("金刚石"));
        book.saveSingle(sampleFile);
        const auto revision = book.samples.first().revision;
        WorkspacePaths::setRoot(root.absolutePath());
        MainWindow window;
        window.resize(1280, 780);
        window.show();
        auto *page = window.openDataComparison();
        auto *browser = page->findChild<SampleBrowser *>();
        QVERIFY(browser && browser->isVisible() && page->browsingSamples());
        auto *samples = browser->findChild<QListWidget *>("ComparisonSamples");
        auto *results = browser->findChild<QTreeWidget *>("SampleSpectra");
        auto *search = browser->findChild<QLineEdit *>("FilterSampleSpectra");
        auto *preview = browser->findChild<SpectrumPlot *>("SampleSpectrumPreview");
        auto *channels = browser->findChild<QComboBox *>("PreviewSpectrumChannel");
        auto *choose = browser->findChild<QPushButton *>("CompareFromSamples");
        auto *type = browser->findChild<QComboBox *>("SpectrumTypeFilter");
        QVERIFY(samples && results && search && preview && channels && choose && type);
        QTRY_VERIFY(!browser->scanning());
        QCOMPARE(browser->directory(), root.canonicalPath());
        QCOMPARE(samples->count(), 5);
        QCOMPARE(results->topLevelItemCount(), 5);
        QVERIFY(!choose->isEnabled());
        QVERIFY(
            browser->findChild<QLabel *>("SampleCatalogStatus")->toolTip().contains("broken.sample.json"));
        auto *diamond = samples->findItems("金刚石", Qt::MatchStartsWith).value(0);
        auto *graphite = samples->findItems("Graphite", Qt::MatchStartsWith).value(0);
        auto *ni = samples->findItems("Ni_s1", Qt::MatchStartsWith).value(0);
        QVERIFY(diamond && graphite && ni);
        auto *stackA = results->findItems("Graphite", Qt::MatchExactly).value(0);
        QVERIFY(stackA);
        QCOMPARE(stackA->text(3), "14517_1");
        samples->setCurrentItem(graphite);
        QVERIFY(!stackA->isHidden());
        stackA->setCheckState(0, Qt::Checked);
        QVERIFY(choose->isEnabled());
        QTRY_VERIFY(preview->isVisible() && preview->hasData());
        QCOMPARE(preview->curves().first().y[1], 7.);
        samples->setCurrentItem(ni);
        QVERIFY(stackA->isHidden());
        QTRY_COMPARE(channels->count(), 2);
        QCOMPARE(channels->currentText(), "HB_corrected");
        QCOMPARE(preview->curves().first().y[0], 1.);
        channels->setCurrentIndex(0);
        QCOMPARE(preview->curves().first().y[0], 3.);
        samples->setCurrentItem(diamond);
        type->setCurrentIndex(1);
        search->setText("金刚石");
        auto *stackB = results->currentItem();
        QVERIFY(stackB && !stackB->isHidden());
        QCOMPARE(stackB->text(0), QStringLiteral("金刚石"));
        QCOMPARE(stackB->text(2), QStringLiteral("总谱"));
        stackB->setCheckState(0, Qt::Checked);
        samples->setCurrentRow(0);
        search->clear();
        browser->refresh();
        QTRY_VERIFY(!browser->scanning());
        QTRY_VERIFY(preview->isVisible() && preview->hasData());
        QVERIFY(browser->findChild<QLabel *>("SampleSpectraSelection")->text().startsWith("已勾选 2"));
        choose->click();
        QTRY_VERIFY(!page->isBusy());
        QVERIFY(!browser->isVisible());
        auto *apply = page->findChild<QPushButton *>("ApplyImport");
        auto *table = page->findChild<QTableWidget *>("ImportTable");
        QVERIFY(apply && table && apply->isEnabled());
        QCOMPARE(table->rowCount(), 2);
        QCOMPARE(table->horizontalHeaderItem(6)->text(), QStringLiteral("目标能区"));
        QCOMPARE(page->findChild<QAction *>("ExportDataAction")->text(), QStringLiteral("当前能区数据…"));
        QVERIFY(table->item(0, 0)->text() != table->item(1, 0)->text());
        apply->click();
        auto *canvas = page->findChild<compare::RootCanvas *>("PlotCanvas");
        QTRY_COMPARE(canvas->curves().size(), 2);
        page->findChild<QToolButton *>("CompareSampleResults")->click();
        QTRY_VERIFY(browser->isVisible() && !browser->scanning());
        auto *back = browser->findChild<QPushButton *>("ReturnToComparison");
        QVERIFY(back && back->isVisible());
        back->click();
        QVERIFY(!browser->isVisible() && canvas->isVisible());
        QCOMPARE(canvas->curves().size(), 2);
        page->findChild<QToolButton *>("CompareSampleResults")->click();
        browser->setDirectory(root.filePath("old"));
        browser->setDirectory(root.filePath("other"));
        QTRY_VERIFY(!browser->scanning());
        QCOMPARE(results->topLevelItemCount(), 1);
        QCOMPARE(results->topLevelItem(0)->text(0), "standard");
        QVERIFY(WorkspacePaths::root().isEmpty());
        write("other/ref.tsv", "# loss_eV\tIntensity\n260\t5\n280\t4\n310\t2\n");
        browser->findChild<QPushButton *>("CompareRefresh")->click();
        QTRY_VERIFY(!browser->scanning());
        QCOMPARE(results->topLevelItemCount(), 2);
        QCOMPARE(SampleStore::Book::open(sampleFile).samples.first().revision, revision);
        QVERIFY(window.saveProjectAs(root.filePath("test.xri")));
        QVERIFY(window.close());
        // The selected folder belongs to this workspace. A later global choice
        // must not take precedence when restoring the sample browser.
        StateStore::setLastDirectory(StateStore::Directory::Comparison, root.filePath("old"));
        MainWindow again;
        again.show();
        QVERIFY(again.openSession(root.filePath("test.xri")));
        auto *restored = again.findChild<SampleBrowser *>();
        QVERIFY(restored && restored->isVisible());
        QTRY_VERIFY(!restored->scanning());
        QCOMPARE(restored->directory(), root.filePath("other"));
        QCOMPARE(restored->findChild<QTreeWidget *>("SampleSpectra")->topLevelItemCount(), 2);
        auto *resume = restored->findChild<QPushButton *>("ReturnToComparison");
        QVERIFY(resume && resume->isVisible());
        resume->click();
        QTRY_COMPARE(again.findChild<compare::RootCanvas *>("PlotCanvas")->curves().size(), 2);
        QVERIFY(again.close());
    }

    void sampleDirectoryChanges() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QDir folder(temp.path());
        const auto write = [&](const QString &run) {
            const auto path = folder.filePath(run);
            QVERIFY(QDir().mkpath(path));
            FileCommit::writeBytes(
                path + "/spectrum_info.json",
                R"({"sample_name":"Diamond","edge_group":"C_K","scans":[{"file":"14524_1.nxs"}]})");
            FileCommit::writeBytes(path + "/spectrum_data.txt",
                                   "Energy(eV)\tIntensity\n270\t3\n280\t4\n290\t6\n");
        };
        write("first/stack");
        write("second/stack");
        SampleBrowser browser;
        browser.resize(1160, 665);
        browser.show();
        browser.setContext(folder.absolutePath(), {}, false);
        auto *list = browser.findChild<QTreeWidget *>("SampleSpectra");
        auto *search = browser.findChild<QLineEdit *>("FilterSampleSpectra");
        auto *only = browser.findChild<QPushButton *>("OnlyCheckedSamples");
        auto *clear = browser.findChild<QPushButton *>("ClearSampleSpectra");
        QVERIFY(list && search && only && clear);
        QTRY_VERIFY(!browser.scanning());
        QCOMPARE(list->topLevelItemCount(), 2);
        QVERIFY(list->topLevelItem(0)->text(3) != list->topLevelItem(1)->text(3));
        browser.findChild<QPushButton *>("CheckVisibleSpectra")->click();
        QVERIFY(only->isEnabled());
        search->setText("second/stack");
        QVERIFY(list->topLevelItem(0)->isHidden() != list->topLevelItem(1)->isHidden());
        only->click();
        QVERIFY(!list->topLevelItem(0)->isHidden() && !list->topLevelItem(1)->isHidden());
        QHash<QString, QString> labels;
        connect(&browser, &SampleBrowser::openRequested, this,
                [&](const QStringList &, const QHash<QString, QString> &selection) { labels = selection; });
        browser.findChild<QPushButton *>("CompareFromSamples")->click();
        QCOMPARE(labels.size(), 2);
        QVERIFY(labels.values().first() != labels.values().last());
        // A new run should appear without leaving the browser. Keep earlier check marks.
        write("third/stack");
        QTRY_COMPARE_WITH_TIMEOUT(list->topLevelItemCount(), 3, 7000);
        int count = 0;
        for (int i = 0; i < list->topLevelItemCount(); ++i)
            count += !list->topLevelItem(i)->isHidden();
        QCOMPARE(count, 2);
        clear->click();
        QVERIFY(!only->isEnabled() && !only->isChecked() && search->isEnabled());
        QCOMPARE(search->text(), "second/stack");
        search->clear();
        for (int i = 0; i < list->topLevelItemCount(); ++i)
            QVERIFY(!list->topLevelItem(i)->isHidden());
    }

    void sampleOfflineScan() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto before = WorkspacePaths::root();
        const auto reset = qScopeGuard([&] { WorkspacePaths::setRoot(before); });
        WorkspacePaths::setRoot({});
        const auto offline = temp.filePath("offline.nxs");
        const auto file = temp.filePath("carbon.xri");
        const QJsonObject view{{"dataset", "/entry/data/D_LAMBDA"}, {"xAxis", 1}, {"yAxis", 2}};
        const QJsonObject entry{{"path", offline}, {"view", view}};
        const QJsonObject saved{{"files", QJsonArray{entry}}, {"activeFile", offline}};
        SampleStore::Book book;
        book.samples.append(SampleStore::Sample::create("Carbon"));
        book.samples[0].state["browser"] = saved;
        book.saveProject(file);
        MainWindow main;
        main.show();
        QTimer closeAlert;
        bool offlineNotice = false;
        connect(&closeAlert, &QTimer::timeout, this, [&] {
            if (auto *msg = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                offlineNotice = msg->text().contains("offline.nxs");
                msg->accept();
            }
        });
        closeAlert.start(20);
        QVERIFY(main.openSession(file));
        closeAlert.stop();
        QVERIFY(offlineNotice);
        QVERIFY(main.openedFiles().isEmpty());
        QVERIFY(main.saveProjectAs(file));
        QCOMPARE(SampleStore::Book::open(file).workspace.value("browser").toObject(), saved);
        QVERIFY(main.close());
    }

    void sampleHdfBrowser() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto before = WorkspacePaths::root();
        const auto reset = qScopeGuard([&] { WorkspacePaths::setRoot(before); });
        WorkspacePaths::setRoot(temp.path());
        const auto file = temp.filePath("edge_only.h5");
        const auto raw = temp.filePath("raw.hdf5");
        const auto workspace = temp.filePath("test.xri");
        ProcessedSpectrum spectrum;
        spectrum.energyEv = {270., 280., 290., 300., 310.};
        spectrum.intensityUnit = "counts";
        spectrum.crystals["HB"] = {2., 4., 12., 8., 5.};
        spectrum.processing = {{"sample_name", "Carbon"}, {"edge_group", "C_K"}};
        CrystalBackground fit;
        fit.background = {1., 1., 2., 3., 2.};
        fit.corrected = {1., 3., 10., 5., 3.};
        SpectrumProcessing::save(file, spectrum, {{"HB", fit}},
                                 {{"pearson_pre_edge", {{"HB", fit.background}}}});
        spectrum.crystals = {{"VD-A1", {2., 4., 12., 8., 5.}}};
        SpectrumProcessing::save(raw, spectrum);
        {
            ImagingH5 detector(temp.filePath("detector.h5"), true);
            detector.write("/entry/data", {5}, spectrum.energyEv.constData());
        }
        const auto rawRows = compare::inspectImports({raw}, {}, &SampleCatalog::readHdf);
        QCOMPARE(rawRows.size(), 1);
        QCOMPARE(rawRows.first().product, compare::Product::Crystal);
        QCOMPARE(rawRows.first().column, "VD-A1");
        QCOMPARE(rawRows.first().spectrum.values.first(), spectrum.crystals.value("VD-A1"));
        const auto rows = compare::inspectImports({file}, {}, &SampleCatalog::readHdf);
        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows.first().product, compare::Product::NearEdge);
        QCOMPARE(rows.first().column, "HB_corrected");
        QCOMPARE(rows.first().source.sample, "Carbon");
        QCOMPARE(rows.first().source.edge, "C_K");
        QCOMPARE(rows.first().spectrum.step, 10.);
        QCOMPARE(rows.first().spectrum.values.at(2), fit.background);
        QCOMPARE(rows.first().spectrum.channels.last(), "HB_background_pearson_pre_edge");
        QCOMPARE(rows.first().spectrum.values.last(), fit.background);
        {
            MainWindow window;
            window.show();
            auto *page = window.openDataComparison();
            auto *browser = page->findChild<SampleBrowser *>();
            QTRY_VERIFY(!browser->scanning());
            auto *results = browser->findChild<QTreeWidget *>("SampleSpectra");
            auto *channels = browser->findChild<QComboBox *>("PreviewSpectrumChannel");
            auto *plot = browser->findChild<SpectrumPlot *>("SampleSpectrumPreview");
            QVERIFY(results && channels && plot);
            QCOMPARE(results->topLevelItemCount(), 2);
            auto *edge = results->topLevelItem(0);
            QCOMPARE(edge->text(0), "Carbon");
            QCOMPARE(edge->text(1), "C_K");
            QCOMPARE(edge->text(2), QStringLiteral("近边谱"));
            results->setCurrentItem(edge);
            QTRY_COMPARE(channels->count(), 4);
            QCOMPARE(channels->currentText(), "HB_corrected");
            QTRY_VERIFY(plot->hasData());
            QCOMPARE(plot->curves().first().y, fit.corrected);
            channels->setCurrentText("HB_background_total");
            QCOMPARE(plot->curves().first().y, fit.background);
            edge->setCheckState(0, Qt::Checked);
            browser->findChild<QPushButton *>("CompareFromSamples")->click();
            QTRY_VERIFY(!page->isBusy());
            auto *apply = page->findChild<QPushButton *>("ApplyImport");
            QVERIFY(apply && apply->isEnabled());
            apply->click();
            auto *canvas = page->findChild<compare::RootCanvas *>("PlotCanvas");
            QTRY_COMPARE(canvas->curves().size(), 1);
            QCOMPARE(canvas->curves().first().style.channel, "HB_corrected");
            QCOMPARE(canvas->curves().first().raw, fit.corrected);
            QVERIFY(window.saveProjectAs(workspace));
            QVERIFY(window.close());
        }
        QVERIFY(QFile::rename(file, temp.filePath("moved.h5")));
        MainWindow reopened;
        reopened.show();
        QVERIFY(reopened.openSession(workspace));
        auto *canvas = reopened.findChild<compare::RootCanvas *>("PlotCanvas");
        QVERIFY(canvas);
        QTRY_COMPARE(canvas->curves().size(), 1);
        QCOMPARE(canvas->curves().first().raw, fit.corrected);
        QVERIFY(reopened.close());
    }

    void sampleRoiIsolation() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto before = WorkspacePaths::root();
        const auto reset = qScopeGuard([&] { WorkspacePaths::setRoot(before); });
        WorkspacePaths::setRoot({});
        const auto elastic = SpectrumFixture::create(temp.path(), true);
        MainWindow host;
        host.show();
        QVERIFY(host.addSample("A"));
        auto *a = host.openRoi(elastic, temp.filePath("test.roi.json"));
        QTRY_VERIFY(a->imagesReady());
        const auto draft = a->currentSchemePath();
        QVERIFY(QFileInfo(draft).isFile());
        QCOMPARE(a->rois().items()[0].state, RoiState::Valid);
        host.findChild<QToolButton *>("BackToBrowser")->click();
        host.openFile(elastic);
        auto *first = host.openSpectroscopy();
        QCOMPARE(first->findChild<QLineEdit *>("SpectrumRoiScheme")->text(), draft);
        QVERIFY(host.addSample("B"));
        host.findChild<QToolButton *>("BackToBrowser")->click();
        auto *b = host.openRoi(elastic);
        QTRY_VERIFY(b->imagesReady());
        QVERIFY(b->currentSchemePath() != draft);
        QCOMPARE(b->rois().items()[0].state, RoiState::Pending);
        QVERIFY(host.selectSample(0));
        QVERIFY(host.saveProjectAs(temp.filePath("test.xri")));
        QVERIFY(a->currentSchemePath().startsWith(SavePaths::outputRoot() + "/roi-drafts/"));
        QVERIFY(QFileInfo(a->currentSchemePath()).isFile());
        QCOMPARE(a->rois().items()[0].state, RoiState::Valid);
        QVERIFY(host.selectSample(1));
        QVERIFY(b->currentSchemePath().startsWith(SavePaths::outputRoot() + "/roi-drafts/"));
        QCOMPARE(b->rois().items()[0].state, RoiState::Pending);
        QVERIFY(host.saveProjectAs(temp.filePath("test.xri")));
        QVERIFY(host.close());
    }

    void realSampleDirectory() {
        const auto directory = qEnvironmentVariable("XRI_SAMPLE_RESULTS");
        if (directory.isEmpty())
            QSKIP("Set XRI_SAMPLE_RESULTS to an XRI spectrum library to inspect actual exports.");
        const auto oldRoot = WorkspacePaths::root();
        const auto reset = qScopeGuard([&] { WorkspacePaths::setRoot(oldRoot); });
        const auto shots = qEnvironmentVariable("XRI_COMPARISON_SHOTS");
        if (!shots.isEmpty())
            QVERIFY(QDir().mkpath(shots));
        WorkspacePaths::setRoot(directory);
        MainWindow host;
        host.resize(1360, 800);
        host.show();
        auto *page = host.openDataComparison();
        auto *browser = page->findChild<SampleBrowser *>();
        QVERIFY(browser);
        QTRY_VERIFY_WITH_TIMEOUT(!browser->scanning(), 30000);
        auto *list = browser->findChild<QTreeWidget *>("SampleSpectra");
        auto *plot = browser->findChild<SpectrumPlot *>("SampleSpectrumPreview");
        auto *samples = browser->findChild<QListWidget *>("ComparisonSamples");
        QVERIFY(list && plot && samples);
        qInfo() << "Indexed" << samples->count() - 1 << "samples," << list->topLevelItemCount() << "files";
        QVERIFY(list->topLevelItemCount() >= 6);
        bool haveGraphite = false, haveDiamond = false;
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            auto *item = list->topLevelItem(i);
            if (item->text(2) != "总谱")
                continue;
            if ((!haveGraphite && item->text(0) == "graphite") ||
                (!haveDiamond && item->text(0) == "Diamond")) {
                item->setCheckState(0, Qt::Checked);
                haveGraphite |= item->text(0) == "graphite";
                haveDiamond |= item->text(0) == "Diamond";
                list->setCurrentItem(item);
            }
        }
        QVERIFY(haveGraphite && haveDiamond);
        QTRY_VERIFY_WITH_TIMEOUT(plot->isVisible() && plot->hasData(), 10000);
        if (!shots.isEmpty()) {
            QVERIFY(host.grab().save(QDir(shots).filePath("directory.png")));
            host.resize(920, 580);
            QTest::qWait(50);
            QVERIFY(host.grab().save(QDir(shots).filePath("directory-small.png")));
            host.resize(1360, 800);
        }
        browser->findChild<QPushButton *>("CompareFromSamples")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!page->isBusy(), 20000);
        auto *apply = page->findChild<QPushButton *>("ApplyImport");
        QVERIFY(apply && apply->isEnabled());
        if (!shots.isEmpty())
            QVERIFY(host.grab().save(QDir(shots).filePath("review.png")));
        apply->click();
        auto *canvas = page->findChild<compare::RootCanvas *>("PlotCanvas");
        QTRY_COMPARE(canvas->curves().size(), 2);
        for (const auto &curve : canvas->curves())
            QVERIFY2(curve.error.isEmpty() && !curve.plotted.isEmpty(), qPrintable(curve.error));
        if (!shots.isEmpty()) {
            QTest::qWait(100);
            QVERIFY(host.grab().save(QDir(shots).filePath("overlay.png")));
        }
    }

    void multiAngleQMerge() { QMergeGuiTests::workflow(); }

    void predictionWorkspace() {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        const auto project = folder.filePath("预测与比较.xri");
        const auto shots = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
        QTranslator translator;
        if (qEnvironmentVariable("XRI_UI_LANGUAGE") == "en")
            UiLanguage::configure(*qApp, "en", translator);
        MainWindow host;
        const int width = qEnvironmentVariableIntValue("XRI_UI_WIDTH");
        const int height = qEnvironmentVariableIntValue("XRI_UI_HEIGHT");
        host.resize(width ? width : 1120, height ? height : 690);
        host.show();
        auto capture = [&](const QString &name) {
            QTest::qWait(55);
            if (!shots.isEmpty())
                QVERIFY(host.grab().save(QDir(shots).filePath(name + ".png")));
        };
        auto *action = host.findChild<QAction *>("OpenSpectrumPrediction");
        auto *pages = host.findChild<QStackedWidget *>("ProcessingWorkspaces");
        auto *save = host.findChild<QAction *>("SaveSession");
        QVERIFY(action && pages && save && !action->icon().isNull());
        QVERIFY(!host.findChild<prediction::PredictionPage *>());
        auto *tools = host.findChild<QToolBar *>("BrowserToolbar");
        QVERIFY(tools->widgetForAction(action)->isVisible());
        action->trigger();
        auto *page = host.findChild<prediction::PredictionPage *>("SpectrumPredictionWorkspace");
        QVERIFY(page && !page->isWindow() && page->window() == &host && page->isVisible());
        QCOMPARE(pages->currentWidget(), page);
        QCOMPARE(save->shortcut(), QKeySequence(QKeySequence::Save));
        QTRY_VERIFY(!page->isBusy());
        QVERIFY(page->hasResult());
        auto *plot = page->findChild<SpectrumPlot *>("PredictionPlot");
        auto *add = page->findChild<QPushButton *>("AddPredictionToComparison");
        auto *run = page->findChild<QToolButton *>("PredictSpectrum");
        auto *exportButton = page->findChild<QToolButton *>("ExportSpectrum");
        auto *mode = page->findChild<QComboBox *>("PredictionPlotMode");
        auto *component = page->findChild<QComboBox *>("PredictionComponent");
        auto *shell = page->findChild<QComboBox *>("DabaxShell");
        auto *angle = page->findChild<QDoubleSpinBox *>("DabaxAngle");
        auto *name = page->findChild<QLineEdit *>("PredictionSpectrumName");
        QVERIFY(plot && add && run && exportButton && mode && component && shell && angle && name);
        QVERIFY(!add->visibleRegion().isEmpty() && !run->visibleRegion().isEmpty());
        QVERIFY(!exportButton->visibleRegion().isEmpty());
        QCOMPARE(plot->curves().size(), 3);
        const auto original = plot->curves();
        QCOMPARE(original[0].x.size(), 1401);
        QVERIFY(original[0].y != original[1].y);
        capture("prediction-dabax");
        host.findChild<QAction *>("WorkbenchShortcuts")->trigger();
        auto *guide = host.findChild<QDialog *>("InteractionGuide");
        QVERIFY(guide && guide->isVisible());
        QCOMPARE(guide->findChild<QTabWidget *>("GuidePages")->currentIndex(), int(WorkflowUi::GuidePage::Prediction));
        guide->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        auto *legend = plot->findChild<QToolButton *>("SpectrumLegend_1");
        QVERIFY(legend && legend->isVisible());
        legend->click();
        QCOMPARE(component->currentIndex(), 2);
        const auto out = folder.filePath("芯电子.tsv");
        chooseWorkflowFile(exportButton, out);
        const auto exported = compare::SpectrumFile::read(out);
        QVERIFY2(exported.error.isEmpty(), qPrintable(exported.error));
        QCOMPARE(exported.values.first(), original[1].y);
        QTest::keyClick(plot, Qt::Key_Escape);
        QCOMPARE(component->currentIndex(), 0);
        name->setText("Carbon · 35°");
        add->click();
        auto *editor = host.findChild<compare::ProjectWindow *>("DataComparisonWorkspace");
        QVERIFY(editor && editor->isVisible() && !editor->browsingSamples());
        QVERIFY(!page->isVisible() && !editor->isWindow() && !editor->findChild<QPushButton *>("ApplyImport"));
        auto *canvas = editor->findChild<compare::RootCanvas *>("PlotCanvas");
        auto *bar = editor->findChild<QListWidget *>("SeriesBar");
        QVERIFY(canvas && canvas->isVisible() && bar);
        QCOMPARE(canvas->curves().size(), 1);
        QCOMPARE(canvas->curves()[0].raw, original[0].y);
        QCOMPARE(canvas->curves()[0].energy, original[0].x);
        QCOMPARE(canvas->curves()[0].style.displayName, QStringLiteral("Carbon · 35°"));
        QVERIFY(canvas->curves()[0].style.source && canvas->curves()[0].style.source->inProject());
        QVERIFY(canvas->curves()[0].style.source->description.contains("barn"));
        QVERIFY(canvas->curves()[0].error.isEmpty());
        QVERIFY(editor->hasPendingChanges());
        action->trigger();
        QCOMPARE(pages->currentWidget(), page);
        QCOMPARE(host.findChildren<prediction::PredictionPage *>().size(), 1);
        name->clear();
        angle->setValue(60.);
        QVERIFY(!page->hasResult() && !add->isEnabled() && !exportButton->isEnabled());
        host.activateWindow();
        angle->setFocus();
        QTRY_VERIFY(angle->hasFocus());
        QTest::keyClick(angle, Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY2(page->hasResult(), qPrintable(page->findChild<QLabel *>("PredictionStatus")->text()));
        QVERIFY(plot->curves().first().y != original[0].y);
        mode->setCurrentIndex(2);
        QCOMPARE(shell->count(), 3);
        QVERIFY(shell->isVisible());
        QCOMPARE(plot->curves().size(), 1);
        const auto shellData = plot->curves().first().y;
        capture("prediction-shell");
        shell->setCurrentIndex(1);
        QVERIFY(plot->curves().first().y != shellData);
        shell->setCurrentIndex(0);
        mode->setCurrentIndex(0);
        const auto second = plot->curves().first().y;
        add->click();
        QCOMPARE(canvas->curves().size(), 2);
        QCOMPARE(canvas->curves()[1].raw, second);
        QCOMPARE(canvas->curves()[0].raw, original[0].y);
        QCOMPARE(bar->selectedItems().size(), 1);
        QCOMPARE(bar->row(bar->selectedItems().first()), 1);
        capture("prediction-comparison");
        QTest::keyClick(bar, Qt::Key_Z, Qt::ControlModifier);
        QTRY_COMPARE(canvas->curves().size(), 1);
        QTest::keyClick(bar, Qt::Key_Y, Qt::ControlModifier);
        QTRY_COMPARE(canvas->curves().size(), 2);
        action->trigger();
        mode->setCurrentIndex(2);
        add->click();
        QCOMPARE(canvas->curves().size(), 3);
        QCOMPARE(canvas->curves()[2].raw, shellData);
        QVERIFY(canvas->curves()[2].style.source->description.contains("eV⁻¹"));
        action->trigger();
        QVERIFY(host.addSample("Second scan"));
        QCOMPARE(pages->currentWidget(), page);
        QCOMPARE(mode->currentIndex(), 2);
        QVERIFY2(host.saveProjectAs(project), qPrintable(host.sessionError()));
        const auto book = SampleStore::Book::open(project);
        QCOMPARE(book.workspace["active_module"].toString(), QStringLiteral("prediction"));
        QCOMPARE(book.workspace["prediction"].toObject()["DabaxAngle"].toDouble(), 60.);
        QCOMPARE(book.samples.size(), 2);
        QVERIFY(!book.samples.first().state.contains("prediction"));
        QVERIFY(host.close());

        MainWindow reopened;
        reopened.show();
        QVERIFY2(reopened.openSession(project), qPrintable(reopened.sessionError()));
        auto *restored = reopened.findChild<prediction::PredictionPage *>();
        QVERIFY(restored && restored->isVisible());
        QTRY_VERIFY(!restored->isBusy());
        QCOMPARE(restored->findChild<QComboBox *>("PredictionPlotMode")->currentIndex(), 2);
        QCOMPARE(restored->findChild<SpectrumPlot *>("PredictionPlot")->curves().first().y, shellData);
        auto *again = reopened.openDataComparison()->findChild<compare::RootCanvas *>("PlotCanvas");
        QCOMPARE(again->curves().size(), 3);
        QCOMPARE(again->curves()[0].raw, original.first().y);
        QCOMPARE(again->curves()[1].raw, second);
        QCOMPARE(again->curves()[2].raw, shellData);
        QVERIFY(reopened.close());
    }

    void predictionFileAndOfflineProject() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("截面 A.csv");
        QFile input(path);
        QVERIFY(input.open(QIODevice::WriteOnly));
        const QByteArray table("Energy_eV,CrossSection\n280,0.5\n281,2.5\n283,1\n");
        QCOMPARE(input.write(table), table.size());
        input.close();
        const auto project = dir.filePath("实验条件.xri");
        QTranslator translator;
        if (qEnvironmentVariable("XRI_UI_LANGUAGE") == "en")
            UiLanguage::configure(*qApp, "en", translator);
        MainWindow host;
        host.resize(1130, 740);
        host.show();
        auto *page = host.openPrediction();
        QTRY_VERIFY(!page->isBusy());
        auto *run = page->findChild<QToolButton *>("PredictSpectrum");
        auto *add = page->findChild<QPushButton *>("AddPredictionToComparison");
        auto *status = page->findChild<QLabel *>("PredictionStatus");
        auto *plot = page->findChild<SpectrumPlot *>("PredictionPlot");
        auto *mode = page->findChild<QComboBox *>("PredictionPlotMode");
        auto *composition = page->findChild<QLineEdit *>("DabaxComposition");
        composition->setText("Xx:1");
        run->click();
        QTRY_VERIFY(!page->isBusy());
        QVERIFY(!page->hasResult() && !add->isEnabled() && !plot->hasData());
        QVERIFY(status->text().contains("Xx"));
        chooseWorkflowFile(page->findChild<QToolButton *>("OpenCrossSection"), path);
        QCOMPARE(page->findChild<QComboBox *>("CrossSectionSource")->currentIndex(), 0);
        QVERIFY(page->findChild<QCheckBox *>("PredictCountRate")->isChecked());
        QCOMPARE(plot->curves().first().y, QVector<double>({.5, 2.5, 1.}));
        run->click();
        QVERIFY(!page->hasResult() && !add->isEnabled());
        page->findChild<QComboBox *>("CrossSectionUnit")->setCurrentIndex(1);
        const QStringList ids{"IncidentFlux", "SolidAngle", "EnergyBandwidth", "NumberDensity",
                              "Thickness", "SampleFactor", "Reflectivity", "DetectorEfficiency"};
        const QStringList inputs{"1e12", "1e-3", "0.5", "2e22", "0.02", "0.5", "0.25", "0.8"};
        for (int i = 0; i < ids.size(); ++i)
            page->findChild<QLineEdit *>(ids[i])->setText(inputs[i]);
        run->click();
        QTRY_VERIFY(page->hasResult());
        QCOMPARE(mode->currentIndex(), 1);
        const auto y = plot->curves().first().y;
        QCOMPARE(y.size(), 3);
        QVERIFY(std::abs(y[1] - 50000.) < 1.e-9);
        const auto shots = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
        if (!shots.isEmpty()) {
            QTest::qWait(50);
            QVERIFY(host.grab().save(QDir(shots).filePath("prediction-file.png")));
        }
        add->click();
        auto *editor = host.findChild<compare::ProjectWindow *>();
        QVERIFY(editor && editor->isVisible());
        auto *data = editor->findChild<compare::RootCanvas *>("PlotCanvas");
        QCOMPARE(data->curves().first().raw, y);
        QCOMPARE(data->curves().first().energy, QVector<double>({280., 281., 283.}));
        QVERIFY(data->curves().first().style.source->description.contains("counts/s"));
        host.openPrediction();
        auto *field = page->findChild<QLineEdit *>("EnergyBandwidth");
        field->setText("0");
        QVERIFY(!add->isEnabled());
        run->click();
        QVERIFY(!page->hasResult());
        field->setText("1");
        run->click();
        QTRY_VERIFY(page->hasResult());
        const auto revised = plot->curves().first().y;
        QCOMPARE(revised[1], 2. * y[1]);
        QVERIFY2(host.saveProjectAs(project), qPrintable(host.sessionError()));
        QVERIFY(host.close());
        QVERIFY(input.open(QIODevice::ReadOnly));
        QCOMPARE(input.readAll(), table);
        input.close();
        QVERIFY(input.rename(path + ".offline"));
        MainWindow restored;
        restored.show();
        QVERIFY2(restored.openSession(project), qPrintable(restored.sessionError()));
        auto *back = restored.findChild<prediction::PredictionPage *>();
        QVERIFY(back && back->isVisible());
        QTRY_VERIFY(back->hasResult());
        QCOMPARE(back->findChild<SpectrumPlot *>("PredictionPlot")->curves().first().y, revised);
        auto *saved = restored.openDataComparison();
        const auto *canvas = saved->findChild<compare::RootCanvas *>("PlotCanvas");
        QCOMPARE(canvas->curves().first().raw, y);
        restored.openPrediction()->findChild<QPushButton *>("AddPredictionToComparison")->click();
        QCOMPARE(canvas->curves().size(), 2);
        QCOMPARE(canvas->curves().last().raw, revised);
        QCOMPARE(canvas->curves().first().raw, y);
        const auto old = saved->comparisonState();
        QVERIFY(!saved->addProjectSpectrum("bad", {1., 1.}, {2., 3.}, {}, false).isEmpty());
        QVERIFY(!saved->addProjectSpectrum("bad", {1., 2.}, {NAN, 3.}, {}, false).isEmpty());
        QCOMPARE(saved->comparisonState(), old);
        QVERIFY(saved->addProjectSpectrum("separate", {100., 101.}, {0., 0.}, "test", true).isEmpty());
        QCOMPARE(canvas->curves().size(), 1);
        QVERIFY(canvas->curves().first().error.isEmpty());
        QCOMPARE(saved->comparisonState()["groups"].toArray().size(), 2);
        QVERIFY2(restored.saveProjectAs(project), qPrintable(restored.sessionError()));
        QVERIFY(restored.close());
        MainWindow copy;
        copy.show();
        QVERIFY2(copy.openSession(project), qPrintable(copy.sessionError()));
        const auto *reopened = copy.findChild<compare::ProjectWindow *>();
        QVERIFY(reopened && reopened->isVisible());
        QCOMPARE(reopened->comparisonState()["groups"].toArray().size(), 2);
        QVERIFY(copy.close());
    }

    void predictionExistingComparison() {
        QTemporaryDir work;
        QVERIFY(work.isValid());
        const auto example = qEnvironmentVariable("XRI_PREDICTION_EXAMPLE");
        QTranslator translator;
        if (qEnvironmentVariable("XRI_UI_LANGUAGE") == "en")
            UiLanguage::configure(*qApp, "en", translator);
        MainWindow host;
        host.resize(1360, 800);
        host.show();
        if (!example.isEmpty()) {
            QVERIFY2(host.openSession(example), qPrintable(host.sessionError()));
        } else {
            // The installed two-sample example is optional for source-only builds.
            auto *start = host.openDataComparison();
            QVERIFY(start->addProjectSpectrum("C K", {280., 285., 292., 304.}, {1., 2., 3., 1.}, {}, true).isEmpty());
        }
        auto *editor = host.findChild<compare::ProjectWindow *>();
        QVERIFY(editor && editor->isVisible());
        QTRY_VERIFY(!editor->isBusy());
        auto *plot = editor->findChild<compare::RootCanvas *>("PlotCanvas");
        const auto previous = plot->curves();
        QVERIFY(!previous.isEmpty());
        auto *page = host.openPrediction();
        QTRY_VERIFY(page->hasResult());
        auto *add = page->findChild<QPushButton *>("AddPredictionToComparison");
        auto *predicted = page->findChild<SpectrumPlot *>("PredictionPlot");
        const auto total = predicted->curves().first();
        add->click();
        QCOMPARE(plot->curves().size(), previous.size() + 1);
        for (qsizetype i = 0; i < previous.size(); ++i) {
            QCOMPARE(plot->curves()[i].style.id, previous[i].style.id);
            QCOMPARE(plot->curves()[i].raw, previous[i].raw);
            QCOMPARE(plot->curves()[i].smoothed, previous[i].smoothed);
            QCOMPARE(plot->curves()[i].plotted, previous[i].plotted);
        }
        QCOMPARE(plot->curves().last().raw, total.y);
        QCOMPARE(plot->curves().last().energy, total.x);
        QCOMPARE(plot->curves().last().style.smoothingWindow, 0);
        QVERIFY2(plot->curves().last().error.isEmpty(), qPrintable(plot->curves().last().error));
        compare::CompareProject loaded;
        QString error;
        QVERIFY2(compare::CompareProject::fromState(editor->comparisonState(), loaded, error), qPrintable(error));
        QCOMPARE(loaded.groups.size(), 1);
        const auto &current = loaded.groups.first();
        QVERIFY(current.plot.xRange);
        QCOMPARE(current.plot.xRange->low, 280.);
        QCOMPARE(current.plot.xRange->high, 304.);
        const auto shots = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
        if (!shots.isEmpty()) {
            QTest::qWait(65);
            QVERIFY(host.grab().save(QDir(shots).filePath("prediction-mixed.png")));
        }
        auto *bar = editor->findChild<QListWidget *>("SeriesBar");
        QTest::keyClick(bar, Qt::Key_Z, Qt::ControlModifier);
        QTRY_COMPARE(plot->curves().size(), previous.size());
        compare::CompareProject reverted;
        QVERIFY(compare::CompareProject::fromState(editor->comparisonState(), reverted, error));
        QVERIFY(!reverted.groups.first().plot.xRange);
        QTest::keyClick(bar, Qt::Key_Y, Qt::ControlModifier);
        QTRY_COMPARE(plot->curves().size(), previous.size() + 1);
        editor->findChild<QToolButton *>("ResetView")->click();
        compare::CompareProject full;
        QVERIFY(compare::CompareProject::fromState(editor->comparisonState(), full, error));
        QVERIFY(!full.groups.first().plot.xRange);
        QCOMPARE(plot->curves().last().raw, total.y);
        const auto saved = work.filePath("mixed.xri");
        QVERIFY2(host.saveProjectAs(saved), qPrintable(host.sessionError()));
        QVERIFY(host.close());
        MainWindow again;
        again.show();
        QVERIFY2(again.openSession(saved), qPrintable(again.sessionError()));
        auto *restored = again.findChild<compare::RootCanvas *>("PlotCanvas");
        QVERIFY(restored && restored->isVisible());
        QCOMPARE(restored->curves().size(), previous.size() + 1);
        QCOMPARE(restored->curves().last().raw, total.y);
        auto *spectrum = again.openPrediction();
        QTRY_VERIFY(spectrum->hasResult());
        QCOMPARE(spectrum->findChild<SpectrumPlot *>("PredictionPlot")->curves().first().y, total.y);
        QVERIFY(again.close());
    }

    void comparisonWorkspace() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto output = qEnvironmentVariable("XRI_COMPARISON_SHOTS");
        if (!output.isEmpty())
            QVERIFY(QDir().mkpath(output));
        MainWindow window;
        window.resize(1240, 780);
        window.show();
        auto *menu = window.findChild<QMenu *>("ToolsMenu");
        auto *action = window.findChild<QAction *>("OpenDataComparison");
        auto *pages = window.findChild<QStackedWidget *>("ProcessingWorkspaces");
        auto *back = window.findChild<QToolButton *>("BackToBrowser");
        auto *open = window.findChild<QAction *>("ImportHdfFiles");
        auto *save = window.findChild<QAction *>("SaveSession");
        auto *spectrum = window.findChild<QAction *>("SpectroscopyStep0");
        auto *close = window.findChild<QAction *>("CloseBrowserFile");
        QVERIFY(menu && action && pages && back && open && save && spectrum && close);
        QCOMPARE(menu->title(), QStringLiteral("工具(&T)"));
        QCOMPARE(action->text(), QStringLiteral("数据比较"));
        auto *predictionAction = window.findChild<QAction *>("OpenSpectrumPrediction");
        QVERIFY(predictionAction);
        QCOMPARE(predictionAction->text(), QStringLiteral("谱预测"));
        auto *air = window.findChild<QAction *>("OpenAirBackground");
        QVERIFY(air && !air->icon().isNull());
        QCOMPARE(air->text(), QStringLiteral("去空气散射"));
        auto *qMerge = window.findChild<QAction *>("OpenQMerge");
        QVERIFY(qMerge && !qMerge->icon().isNull());
        QCOMPARE(qMerge->text(), QStringLiteral("多角度 q 合并"));
        QCOMPARE(menu->actions(), (QList<QAction *>{action, predictionAction, air, qMerge}));
        const auto top = window.menuBar()->actions();
        const auto index = top.indexOf(menu->menuAction());
        QVERIFY(index > 0 && index + 1 < top.size());
        QCOMPARE(top[index - 1]->menu()->objectName(), QStringLiteral("AnalysisMenu"));
        QCOMPARE(top[index + 1]->menu()->objectName(), QStringLiteral("LanguageMenu"));
        QVERIFY(action->isEnabled() && window.currentFile().isEmpty());
        QVERIFY(!window.findChild<compare::ProjectWindow *>());
        auto *browser = pages->currentWidget();
        const QSize minimum = window.minimumSize();
        const auto requireBrowserKeys = [&] {
            QCOMPARE(open->shortcut(), QKeySequence("Ctrl+I"));
            QCOMPARE(window.findChild<QAction *>("RestoreWorkspace")->shortcut(), QKeySequence(QKeySequence::Open));
            QCOMPARE(save->shortcut(), QKeySequence(QKeySequence::Save));
            QCOMPARE(spectrum->shortcut(), QKeySequence("Ctrl+Shift+S"));
            QCOMPARE(close->shortcut(), QKeySequence(QKeySequence::Close));
        };
        requireBrowserKeys();
        QTest::qWait(30);
        const auto geometry = window.menuBar()->actionGeometry(menu->menuAction());
        QTest::mouseClick(window.menuBar(), Qt::LeftButton, Qt::NoModifier, geometry.center());
        QTRY_VERIFY(menu->isVisible());
        menu->setActiveAction(action);
        if (!output.isEmpty()) {
            QTest::qWait(40);
            auto shot = window.grab();
            QPainter painter(&shot);
            painter.drawPixmap(window.mapFromGlobal(menu->mapToGlobal(QPoint{})), menu->grab());
            painter.end();
            QVERIFY(shot.save(QDir(output).filePath("menu.png")));
        }
        QTest::keyClick(menu, Qt::Key_Return);
        auto *editor = window.findChild<compare::ProjectWindow *>("DataComparisonWorkspace");
        QVERIFY(editor && editor->isVisible() && !editor->isWindow());
        QCOMPARE(editor->window(), &window);
        QCOMPARE(pages->currentWidget(), editor);
        QVERIFY(window.windowTitle().contains(QStringLiteral("数据比较")));
        QVERIFY(back->isVisible() && !browser->isVisible());
        QVERIFY(!window.findChild<QAction *>("SelectCrystalRois")->isEnabled());
        QVERIFY(!window.statusBar()->isVisible() && editor->statusBar()->isVisible());
        QCOMPARE(window.findChildren<QMenu *>("LanguageMenu").size(), 1);
        QVERIFY(open->shortcut().isEmpty());
        QCOMPARE(save->shortcut(), QKeySequence(QKeySequence::Save));
        QCOMPARE(spectrum->shortcut(), QKeySequence("Ctrl+Shift+S"));
        QVERIFY(!editor->findChild<QToolButton *>("ProjectMenu"));
        QVERIFY(!editor->findChild<QPushButton *>("NewProject"));
        QVERIFY(!editor->findChild<QPushButton *>("OpenProject"));
        QVERIFY(!editor->findChild<QPushButton *>("RecentProjects"));
        QVERIFY(close->shortcut().isEmpty());
        QCOMPARE(back->shortcut(), QKeySequence("Ctrl+W"));
        for (const char *name : {"CompareImportFiles", "CompareImportFolder", "CompareFromSamples", "CompareImportLegacy"}) {
            auto *button = editor->findChild<QPushButton *>(name);
            QVERIFY2(button && button->isVisible() && !button->icon().isNull(), name);
        }
        if (!output.isEmpty())
            QVERIFY(window.grab().save(QDir(output).filePath("welcome.png")));
        QTest::keyClick(editor, Qt::Key_F1);
        auto *guide = window.findChild<QDialog *>("InteractionGuide");
        QVERIFY(guide && guide->isVisible());
        auto *guidePages = guide->findChild<QTabWidget *>("GuidePages");
        QVERIFY(guidePages);
        QCOMPARE(guidePages->currentIndex(), int(WorkflowUi::GuidePage::Comparison));
        guide->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        back->click();
        QCOMPARE(pages->currentWidget(), browser);
        QVERIFY(window.statusBar()->isVisible() && !back->isVisible());
        requireBrowserKeys();
        const auto scan = SpectrumFixture::create(dir.path(), true);
        window.openFile(scan);
        window.selectPath("/entry/data/D_LAMBDA");
        QTRY_VERIFY(!window.isReading());
        window.setSliceIndex(0, 7);
        QTRY_VERIFY(!window.isReading());
        const auto data = window.currentData();
        QVERIFY(!data.values.isEmpty());
        action->trigger();
        QCOMPARE(window.openDataComparison(), editor);
        QCOMPARE(window.findChildren<compare::ProjectWindow *>().size(), 1);
        const auto projectPath = dir.filePath("碳 K.compare.json");
        auto project = compare::CompareProject::create("Carbon K");
        auto &group = project.groups.front();
        group.autoWindow = true;
        for (int i = 0; i < 2; ++i) {
            QFile trace(dir.filePath(QStringLiteral("input %1.tsv").arg(i)));
            QVERIFY(trace.open(QIODevice::WriteOnly));
            QVERIFY(trace.write("Energy(eV)\tIntensity\n270\t2\n280\t3\n290\t" + QByteArray::number(6 + 3*i) +
                                "\n310\t4\n340\t2\n") > 0);
            trace.close();
            compare::SpectrumSeries series;
            series.id = compare::newId();
            series.sourcePath = trace.fileName();
            series.channel = "Intensity";
            series.displayName = QString("Trace %1").arg(i + 1);
            group.series.append(series);
        }
        QString error;
        QVERIFY2(project.save(projectPath, error), qPrintable(error));
        QFile legacy(projectPath);
        QVERIFY(legacy.open(QIODevice::ReadOnly));
        const auto original = legacy.readAll();
        legacy.close();
        chooseWorkflowFile(editor->findChild<QPushButton *>("CompareImportLegacy"), projectPath);
        QVERIFY(editor->projectPath().isEmpty() && editor->hasPendingChanges());
        auto *canvas = editor->findChild<compare::RootCanvas *>("PlotCanvas");
        auto *modes = editor->findChild<QComboBox *>("ViewModeSelector");
        QVERIFY(canvas && modes);
        QTRY_VERIFY(!editor->isBusy());
        QTRY_COMPARE(canvas->curves().size(), 2);
        for (const auto &curve : canvas->curves())
            QVERIFY2(curve.normalized.area > 0., qPrintable(curve.error));
        QCOMPARE(modes->count(), 5);
        for (auto *name : {"ExportImageAction", "ExportDataAction", "ExportGroupsAction", "ExportOverviewAction"})
            QVERIFY(editor->findChild<QAction *>(name));
        for (auto *name : {"NormalizeArea", "NormalizePeak", "NormalizeEdgeJump", "NormalizeNone"})
            QVERIFY(editor->findChild<QRadioButton *>(name));
        const auto canceledPickerTitle = [canvas](Qt::Key key) {
            const bool previous = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
            QString title;
            QTimer cancel;
            connect(&cancel, &QTimer::timeout, canvas, [&] {
                if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                    title = dialog->windowTitle();
                    dialog->reject();
                }
            });
            cancel.start(20);
            QTest::keyClick(canvas, key, Qt::ControlModifier);
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, previous);
            return title;
        };
        window.activateWindow();
        QTRY_VERIFY(window.isActiveWindow());
        QCOMPARE(canceledPickerTitle(Qt::Key_I), QStringLiteral("添加谱"));
        window.activateWindow();
        QTRY_VERIFY(window.isActiveWindow());
        QCOMPARE(canceledPickerTitle(Qt::Key_S), QStringLiteral("保存项目"));
        QVERIFY(editor->projectPath().isEmpty());
        const auto destination = dir.filePath("碳.xri");
        chooseWorkflowFile(save, destination);
        QCOMPARE(window.currentSessionPath(), destination);
        QVERIFY(!editor->hasPendingChanges());
        QVERIFY(!editor->findChild<QLineEdit *>("ProjectName"));
        const auto tsvPath = dir.filePath("比较结果.tsv");
        chooseWorkflowFile(editor->findChild<QAction *>("ExportDataAction"), tsvPath);
        QTRY_VERIFY(!editor->isBusy());
        QFile tsv(tsvPath);
        QVERIFY(tsv.open(QIODevice::ReadOnly));
        QVERIFY(tsv.readAll().contains("xri.compare.spectra"));
        auto *splitter = editor->findChild<QSplitter *>("CompareSplitter");
        QVERIFY(splitter);
        splitter->setSizes({282, 550, 300});
        modes->setCurrentIndex(1);
        window.activateWindow();
        QTRY_VERIFY(window.isActiveWindow());
        const auto sizes = splitter->sizes();
        QTest::keyClick(modes, Qt::Key_W, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(pages->currentWidget(), browser, 2000);
        QCOMPARE(window.currentFile(), QFileInfo(scan).canonicalFilePath());
        QCOMPARE(window.currentData().path, data.path);
        QCOMPARE(window.currentData().starts, data.starts);
        QCOMPARE(window.currentData().values, data.values);
        requireBrowserKeys();
        action->trigger();
        QCOMPARE(pages->currentWidget(), editor);
        QCOMPARE(modes->currentIndex(), 1);
        QCOMPARE(canvas->curves().size(), 2);
        QVERIFY(editor->projectPath().isEmpty());
        QCOMPARE(splitter->sizes(), sizes);
        window.resize(920, 580);
        QTest::qWait(30);
        QCOMPARE(window.minimumSize(), minimum);
        for (auto *name : {"CompareViewMenu", "AddSpectra", "ExportMenu"}) {
            auto *control = editor->findChild<QToolButton *>(name);
            QVERIFY(control && !control->visibleRegion().isEmpty());
        }
        if (!output.isEmpty())
            QVERIFY(window.grab().save(QDir(output).filePath("compact.png")));
        window.activateWindow();
        QTRY_VERIFY(window.isActiveWindow());
        QVERIFY(editor->hasPendingChanges());
        QTest::keyClick(canvas, Qt::Key_S, Qt::ControlModifier);
        QTRY_VERIFY(!editor->hasPendingChanges());
        QVERIFY(window.close());
        QVERIFY(legacy.open(QIODevice::ReadOnly));
        QCOMPARE(legacy.readAll(), original);
        legacy.close();
        const auto sample = SampleStore::Book::open(destination);
        QVERIFY(sample.isProject() && sample.comparing);
        QVERIFY(!sample.comparison.contains("schema") && !sample.comparison.contains("name"));
        compare::CompareProject saved;
        QVERIFY2(compare::CompareProject::fromState(sample.comparison, saved, error), qPrintable(error));
        QCOMPARE(saved.groups.first().comparison.mode, compare::ComparisonMode::Waterfall);
        MainWindow reloaded;
        reloaded.show();
        QVERIFY2(reloaded.openSession(destination), qPrintable(reloaded.sessionError()));
        auto *restored = reloaded.findChild<compare::ProjectWindow *>();
        QVERIFY(restored && restored->isVisible() && restored->projectPath().isEmpty());
        QTRY_VERIFY(!restored->isBusy() && !reloaded.isReading());
        QCOMPARE(restored->findChild<QComboBox *>("ViewModeSelector")->currentIndex(), 1);
        QCOMPARE(restored->findChild<compare::RootCanvas *>("PlotCanvas")->curves().size(), 2);
        QCOMPARE(reloaded.currentData().starts, data.starts);
        QVERIFY(reloaded.close());

        const auto existing = qEnvironmentVariable("XRI_COMPARISON_PROJECT");
        if (!existing.isEmpty() && !output.isEmpty()) {
            MainWindow host;
            host.show();
            auto *comparison = host.openDataComparison();
            QVERIFY(comparison->openProject(existing));
            QTRY_VERIFY(!comparison->isBusy());
            auto *plot = comparison->findChild<compare::RootCanvas *>("PlotCanvas");
            QVERIFY(plot && !plot->curves().isEmpty());
            for (const auto &curve : plot->curves())
                QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
            const auto target = QDir(output).filePath("comparison.tsv");
            QVERIFY(!QFileInfo::exists(target));
            chooseWorkflowFile(comparison->findChild<QAction *>("ExportDataAction"), target);
            QTRY_VERIFY(!comparison->isBusy());
            QVERIFY(QFileInfo(target).size() > 0);
            QVERIFY(host.saveProjectAs(dir.filePath("real.xri")));
            QVERIFY(host.close());
        }
    }

    void comparisonImportAndShutdown() {
        QTemporaryDir dir;
        QTemporaryDir folder(dir.filePath("draft-XXXXXX"));
        const auto path = folder.filePath("test.compare.json");
        QString error;
        QVERIFY2(compare::CompareProject::create("Temporary").save(path, error), qPrintable(error));
        QFile trace(dir.filePath("one.tsv"));
        QVERIFY(trace.open(QIODevice::WriteOnly));
        QVERIFY(trace.write("Energy(eV)\tIntensity\n240\t1\n270\t2\n280\t4\n290\t3\n310\t2\n340\t1\n") > 0);
        trace.close();
        MainWindow window;
        window.show();
        const auto drop = [](QWidget *target, const QString &file) {
            QMimeData mime;
            mime.setUrls({QUrl::fromLocalFile(file)});
            QDragEnterEvent enter(QPoint(8, 8), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(target, &enter);
            QDropEvent finish(QPointF(8, 8), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(target, &finish);
            return enter.isAccepted() && finish.isAccepted();
        };
        QVERIFY(drop(&window, path));
        auto *editor = window.findChild<compare::ProjectWindow *>();
        QVERIFY(editor && editor->projectPath().isEmpty() && editor->hasComparison());
        auto *name = editor->findChild<QLineEdit *>("GroupName");
        auto *canvas = editor->findChild<compare::RootCanvas *>("PlotCanvas");
        QVERIFY(name && canvas);
        QVERIFY(drop(name, trace.fileName()));
        // The host must defer closing while the asynchronous file scan is pending.
        QVERIFY(editor->isBusy());
        QVERIFY(!window.close());
        QTRY_VERIFY(!editor->isBusy());
        auto *apply = editor->findChild<QPushButton *>("ApplyImport");
        QVERIFY(apply && apply->isEnabled() && apply->isVisible());
        auto *back = window.findChild<QToolButton *>("BackToBrowser");
        back->click();
        QVERIFY(!apply->isVisible());
        window.openDataComparison();
        QVERIFY(apply->isVisible());
        apply->click();
        QTRY_COMPARE(canvas->curves().size(), 1);
        QVERIFY(!editor->findChild<QAction *>("ProjectSaveAs"));
        const auto away = folder.path() + "-away";
        QVERIFY(QDir().rename(folder.path(), away));
        auto *peak = editor->findChild<QRadioButton *>("NormalizePeak");
        QVERIFY(peak);
        peak->click();
        QVERIFY(peak->isChecked());
        QCOMPARE(canvas->curves().first().effective.settings.mode, compare::NormalizationMode::Peak);
        back->click();
        QVERIFY(!editor->isVisible());
        auto closeWith = [&](QMessageBox::StandardButton button) {
            QTimer::singleShot(0, &window, [button] {
                if (auto *prompt = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                    prompt->button(button)->click();
            });
            return window.close();
        };
        QVERIFY(!closeWith(QMessageBox::Cancel));
        QVERIFY(window.isVisible() && !editor->isVisible() && editor->hasPendingChanges());
        const auto target = dir.filePath("saved.xri");
        QVERIFY2(window.saveProjectAs(target), qPrintable(window.sessionError()));
        QVERIFY(!QFileInfo::exists(path));
        QVERIFY(QDir().rename(away, folder.path()));
        auto *again = window.openDataComparison();
        QCOMPARE(again, editor);
        name->setText("New title");
        QMetaObject::invokeMethod(name, "editingFinished");
        QVERIFY(editor->hasPendingChanges());
        QVERIFY(closeWith(QMessageBox::Save));
        compare::CompareProject legacy, saved;
        QVERIFY2(compare::CompareProject::load(path, legacy, error), qPrintable(error));
        QVERIFY(legacy.groups.first().series.isEmpty());
        const auto sample = SampleStore::Book::open(target);
        QVERIFY2(compare::CompareProject::fromState(sample.comparison, saved, error), qPrintable(error));
        // The import wizard may assign a new spectrum to its own energy group.
        const auto active = std::find_if(saved.groups.cbegin(), saved.groups.cend(),
                                         [&](const auto &group) { return group.id == saved.activeGroup; });
        QVERIFY(active != saved.groups.cend());
        QCOMPARE(active->normalization.mode, compare::NormalizationMode::Peak);
        QCOMPARE(active->series.size(), 1);
    }

    void comparisonLanguageRestart() {
        QTemporaryDir dir;
        QString error;
        const auto path = dir.filePath("保存项目.compare.json");
        QVERIFY2(compare::CompareProject::create("Reload").save(path, error), qPrintable(error));
        QStringList restart;
        MainWindow window(nullptr, [&](const QStringList &args) {
            restart = args;
            return true;
        }, "zh_CN");
        window.show();
        const auto file = QFileInfo(SpectrumFixture::create(dir.path(), true)).canonicalFilePath();
        window.openFile(file);
        window.selectPath("/entry/data/D_LAMBDA");
        QTRY_VERIFY(!window.isReading());
        window.setSliceIndex(0, 4);
        QTRY_VERIFY(!window.isReading());
        auto *editor = window.openDataComparison();
        chooseWorkflowFile(editor->findChild<QPushButton *>("CompareImportFiles"), path);
        QVERIFY(editor->projectPath().isEmpty());
        const auto session = dir.filePath("重启.xri");
        QVERIFY2(window.saveProjectAs(session), qPrintable(window.sessionError()));
        const auto before = window.findChildren<QAction *>("Language_en");
        QCOMPARE(before.size(), 1);
        before.first()->trigger();
        QCOMPARE(restart, (QStringList{"--language", "en", "--compare", "--xri-session", session}));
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
            QCOMPARE(english.findChild<QMenu *>("ToolsMenu")->title(), QStringLiteral("&Tools"));
            QCOMPARE(english.findChild<QAction *>("OpenDataComparison")->text(), QStringLiteral("Data Comparison"));
            QCOMPARE(english.findChild<QAction *>("OpenSpectrumPrediction")->text(), QStringLiteral("Spectrum Prediction"));
            QCOMPARE(english.findChild<QAction *>("OpenQMerge")->text(), QStringLiteral("Multi-angle q Merge"));
            QCOMPARE(english.findChild<QAction *>("OpenAirBackground")->text(), QStringLiteral("Remove Air Scattering"));
            QCOMPARE(english.findChild<QAction *>("SelectCrystalRois")->text(), QStringLiteral("Manual ROI"));
            QCOMPARE(english.findChild<QAction *>("DetectSpotRois")->text(), QStringLiteral("Detect ROIs"));
            QVERIFY(english.findChild<QAction *>("Language_en")->isChecked());
            auto *air = english.openAirBackground();
            auto *navigation = english.findChild<QToolBar *>("WorkspaceNavigation");
            auto *button = qobject_cast<QToolButton *>(
                navigation->widgetForAction(english.findChild<QAction *>("OpenAirBackground")));
            QVERIFY(air && button && air->isVisible());
            const QSize originalSize = english.size();
            for (int width : {920, 950, 990, 1080, 1154, 1280, 1440}) {
                english.resize(width, 700);
                QCoreApplication::processEvents();
                QVERIFY2(button->isVisible() && !button->visibleRegion().isEmpty() &&
                         button->geometry().right() < navigation->width(), qPrintable(QString::number(width)));
                QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
            }
            english.resize(originalSize);
            auto *spectroscopy = english.openSpectroscopy()->findChild<QTabWidget *>("SpectroscopySteps");
            auto *imaging = english.openImaging()->findChild<QTabWidget *>("ImagingSteps");
            auto *bond = english.openBondImaging()->findChild<QTabWidget *>("BondSteps");
            QVERIFY(spectroscopy && imaging && bond);
            for (auto tabs : {spectroscopy, imaging, bond}) {
                const auto tools = tabs->cornerWidget()->findChildren<QPushButton *>();
                QVERIFY(tools.size() >= 2);
                QCOMPARE(tools[0]->text(), QStringLiteral("Load existing configuration…"));
                auto *save = tabs->cornerWidget()->findChild<QPushButton *>(
                    tabs == spectroscopy ? "SaveSpectrumConfig" : "SaveAnalysisSample");
                QVERIFY(save);
                QCOMPARE(save->text(), QStringLiteral("Save project"));
                if (tabs != spectroscopy)
                    QVERIFY(std::any_of(tools.cbegin(), tools.cend(), [](QPushButton *item) {
                        return item->text() == "Export configuration…";
                    }));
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
#ifdef XRI_ROI_NATIVE
    void completeSpotPair() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        QTranslator translator;
        if (qEnvironmentVariable("XRI_UI_LANGUAGE") == "en")
            UiLanguage::configure(*qApp, "en", translator);
        const auto demo = qEnvironmentVariable("XRI_ROI_PAIR_DEMO");
        const auto shots = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
        const QDir root(demo.isEmpty() ? temp.filePath("study") : demo);
        QVERIFY(QDir().mkpath(root.absolutePath()));
        const auto project = root.filePath("Crystal75.xri");
        const auto folder = root.filePath("Crystal75.data/Data");
        const auto show = [](MainWindow &host) {
            const int width = qEnvironmentVariableIntValue("XRI_UI_WIDTH");
            const int height = qEnvironmentVariableIntValue("XRI_UI_HEIGHT");
            host.resize(width ? width : 1280, height ? height : 760);
            host.show();
        };
        const auto capture = [&](MainWindow &host, const QString &name) {
            if (!shots.isEmpty()) {
                QTest::qWait(80);
                QVERIFY(host.grab().save(QDir(shots).filePath("roi-pair-" + name + ".png")));
            }
        };
        const auto clickSpot = [](RoiDetectionDialog *page, int index) {
            auto *table = page->findChild<QTableWidget *>("SpotRoiCrystalMatches");
            auto *view = page->findChild<QGraphicsView *>("SpotRoiMaskView");
            QVERIFY(table && view && view->isVisible());
            QCOMPARE(table->currentRow(), index < 60 ? index : index - 60);
            const QPointF center = QPointF(SpotPairFixture::center(index)) + QPointF(.5, .5);
            const auto point = view->mapFromScene(center);
            QVERIFY(view->viewport()->rect().contains(point));
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, point);
            QCOMPARE(page->findChild<QProgressBar *>("SpotRoiProgress")->value(), index + 1);
        };
        {
            MainWindow host;
            show(host);
            QVERIFY(!QFileInfo::exists(project));
            QVERIFY2(host.saveProjectAs(project), qPrintable(host.sessionError()));
            QVERIFY(QDir().mkpath(folder));
            const auto elastic = SpotPairFixture::create(folder, true);
            const auto scan = SpotPairFixture::create(folder, false);
            host.openFile(scan);
            QTRY_VERIFY(!host.isReading());
            host.openFile(elastic);
            QTRY_VERIFY(!host.isReading());
            host.selectPath("/entry/data/D_LAMBDA");
            QTRY_VERIFY(!host.isReading());
            host.setSliceIndex(0, 20);
            QTRY_VERIFY(!host.isReading());
            auto *spec = host.openSpectroscopy(0);
            QVERIFY(spec);
            spec->findChild<QLineEdit *>("SpectroscopySampleName")->setText("模拟 · 75 晶体");
            spec->addScans({scan});
            host.findChild<QAction *>("DetectSpotRois")->trigger();
            auto *page = host.findChild<RoiDetectionDialog *>();
            QVERIFY(page && page->isVisible());
            QCOMPARE(page->source(), QFileInfo(elastic).canonicalFilePath());
            auto *both = page->findChild<QPushButton *>("RunBothSpotRoiDetectors");
            QVERIFY(both && both->isEnabled());
            both->click();
            QTRY_VERIFY_WITH_TIMEOUT(!page->isBusy(), 60000);
            auto *detector = page->findChild<QComboBox *>("SpotRoiDetector");
            detector->setCurrentText("D_LAMBDA");
            QCOMPARE(page->findChild<QTableWidget *>("SpotRoiResults")->rowCount(), 60);
            capture(host, "detection");
            page->findChild<QPushButton *>("MatchCurrentSpotRois")->click();
            for (int d = 0; d < 2; ++d) {
                detector->setCurrentText(SpotRoiPlan::name(d));
                QTest::qWait(60);
                for (int i = d == 0 ? 0 : 60; i < (d == 0 ? 60 : 74); ++i) {
                    clickSpot(page, i);
                    if (QTest::currentTestFailed())
                        return;
                }
            }
            QVERIFY(!page->findChild<QPushButton *>("SaveMatchedSpotRois")->isEnabled());
            QVERIFY2(host.saveProjectAs(project), qPrintable(host.sessionError()));
            QVERIFY(host.close());
        }
        // Leave a portable, unfinished demonstration for manual testing when requested.
        if (!demo.isEmpty())
            return;

        const QDir moved(temp.filePath("移动的项目 75"));
        QVERIFY(QDir().rename(root.absolutePath(), moved.absolutePath()));
        MainWindow host;
        show(host);
        QVERIFY2(host.openSession(moved.filePath("Crystal75.xri")), qPrintable(host.sessionError()));
        QTRY_VERIFY(!host.isReading());
        auto *page = host.findChild<RoiDetectionDialog *>();
        QVERIFY(page && page->reviewing() && page->isVisible());
        auto *save = page->findChild<QPushButton *>("SaveMatchedSpotRois");
        QVERIFY(save && !save->isEnabled());
        QCOMPARE(page->findChild<QProgressBar *>("SpotRoiProgress")->value(), 74);
        QVERIFY(page->findChild<QLabel *>("SpotRoiReadiness")->text().contains("VD-E3"));
        QCOMPARE(page->findChild<QComboBox *>("SpotRoiDetector")->currentText(), QString("D_MINIPIX"));
        QTest::qWait(60);
        capture(host, "pending");
        clickSpot(page, 74);
        QVERIFY(save->isEnabled());
        capture(host, "ready");
        save->click();
        auto *use = page->findChild<QPushButton *>("UseMatchedSpotRois");
        QVERIFY(use && use->isVisible() && use->isEnabled());
        auto *spec = host.findChild<SpectroscopyDialog *>();
        QVERIFY(spec);
        const QDir schemes(QDir(SavePaths::outputRoot()).filePath("ROI/config"));
        const auto files = schemes.entryList({"*.json"}, QDir::Files);
        QCOMPARE(files.size(), 1);
        const auto path = schemes.filePath(files.first());
        QCOMPARE(spec->findChild<QLineEdit *>("SpectrumRoiScheme")->text(), path);
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        CrystalRois plan;
        QString error;
        QVERIFY2(plan.restore(file.readAll(), {{516, 516}, {256, 256}}, &error), qPrintable(error));
        QCOMPARE(plan.count(RoiState::Valid), 75);
        for (int i = 0; i < 75; ++i)
            QVERIFY(plan.items()[i].mask.contains(SpotPairFixture::center(i)));
        use->click();
        QVERIFY(spec->isVisible());
        for (int step : {-1, 0, 1, 2}) {
            spec->runStep(step);
            QTRY_VERIFY_WITH_TIMEOUT(!spec->isBusy(), 30000);
        }
        QVERIFY2(spec->hasResult(), qPrintable(spec->statusText()));
        for (int i = 0; i < 75; ++i)
            QVERIFY(spec->result().included[i]);
        capture(host, "spectrum");
    }
    void nativeLearnedRoi() {
        const auto scan = qEnvironmentVariable("XRI_AIR_ML_SCAN");
        const auto grid = qEnvironmentVariable("XRI_AIR_ML_GRID");
        if (scan.isEmpty() || grid.isEmpty())
            QSKIP("Optional 2120 and 2121 scans not provided");
        RoiDetectionDialog page(scan);
        page.resize(1280, 790);
        page.show();
        auto *detector = page.findChild<QComboBox *>("SpotRoiDetector");
        detector->setCurrentText("D_MINIPIX");
        auto *input = page.findChild<QComboBox *>("SpotRoiInput");
        QVERIFY(input && input->currentIndex() == 0);
        QPushButton picker;
        connect(&picker, &QPushButton::clicked, input, [input] { emit input->activated(2); });
        chooseWorkflowFile(&picker, grid);
        QCOMPARE(input->currentIndex(), 3);
        detector->setCurrentText("D_LAMBDA");
        QCOMPARE(input->currentIndex(), 0);
        detector->setCurrentText("D_MINIPIX");
        QCOMPARE(input->currentIndex(), 3);
        page.findChild<QPushButton *>("RunSpotRoiDetection")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!page.isBusy(), 45000);
        const auto state = page.sampleState();
        QVERIFY2(!state.isEmpty(), qPrintable(page.findChild<QLabel *>("SpotRoiStatus")->text()));
        auto report = state.first().toObject()["reports"].toArray().first().toObject();
        QCOMPARE(report["air_correction"].toObject()["grid_matched_frames"].toInt(), 26);
        QCOMPARE(report["score_threshold"].toDouble(), .55);
        report["source"] = scan;
        QString error;
        SpotRoiPlan plan(scan, RoiReferenceTests::sizes);
        QCOMPARE(plan.acceptReport(report, error), 1);
        CrystalRois reference;
        QVERIFY2(RoiReference::load(RoiReference::builtinPath(), RoiReferenceTests::sizes, reference, error),
                 qPrintable(error));
        QVector<int> rows;
        for (int row = 60; row < 75; ++row)
            rows.append(row);
        const auto suggestions =
            RoiReference::suggest(1, {256, 256}, plan.rois(), reference, rows,
                                  RoiReference::detectedSpots(plan.detection(1)), {18, true, true, false});
        QCOMPARE(suggestions.size(), 15);
        for (const auto &s : suggestions) {
            QVERIFY2(s.available(), qPrintable(s.issue));
            QVERIFY(plan.assign(1, s.row - 60, s.spot.index, error));
        }
        QCOMPARE(plan.progress().confirmed[1], 15);
        RoiReferenceTests::capture(page, "air-ml-roi");
        RoiDetectionDialog restored(scan);
        restored.restoreSampleState(state);
        QCOMPARE(restored.findChild<QComboBox *>("SpotRoiInput")->currentIndex(), 3);
    }

    void nativeSpotRoi() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto source = qEnvironmentVariable("XRI_ROI_ML_TEST_FILE");
        const auto sample = SpectrumFixture::create(dir.path(), true);
        MainWindow host;
        host.resize(1360, 800);
        host.show();
        host.openFile(source.isEmpty() ? SpotFixture::scan(dir.path()) : source);
        QTRY_VERIFY(!host.isReading());
        host.findChild<QAction *>("DetectSpotRois")->trigger();
        auto *automatic = host.findChild<RoiDetectionDialog *>();
        QVERIFY(automatic && automatic->isVisible() && automatic->window() == &host && !automatic->isWindow());
        auto &dialog = *automatic;
        const auto initialScan = dialog.source();
        const auto backend = dialog.findChild<QLabel *>("SpotRoiBackend");
        const auto detector = dialog.findChild<QComboBox *>("SpotRoiDetector");
        const auto mode = dialog.findChild<QComboBox *>("SpotRoiFrameMode");
        const auto frame = dialog.findChild<QSpinBox *>("SpotRoiFrame");
        const auto model = dialog.findChild<QLineEdit *>("SpotRoiNativeModel");
        const auto settings = dialog.findChild<QToolButton *>("SpotRoiSettings");
        const auto run = dialog.findChild<QPushButton *>("RunSpotRoiDetection");
        const auto cancel = dialog.findChild<QPushButton *>("CancelSpotRoiDetection");
        const auto save = dialog.findChild<QPushButton *>("SaveMatchedSpotRois");
        const auto both = dialog.findChild<QPushButton *>("RunBothSpotRoiDetectors");
        const auto match = dialog.findChild<QPushButton *>("MatchCurrentSpotRois");
        const auto table = dialog.findChild<QTableWidget *>("SpotRoiResults");
        const auto status = dialog.findChild<QLabel *>("SpotRoiStatus");
        QVERIFY(backend && detector && mode && frame && model && settings);
        QVERIFY(run && cancel && save && both && match && table && status);
        QVERIFY(!dialog.findChild<QPushButton *>("ExportSpotRoiDetection"));
        QVERIFY(backend->text().contains("C++") && !settings->isChecked());
        QVERIFY(QFileInfo(model->text()).isFile());
        QCOMPARE(dialog.findChild<QDoubleSpinBox *>("SpotRoiScore")->value(), .55);
        QCOMPARE(dialog.findChild<QDoubleSpinBox *>("SpotRoiMaskThreshold")->value(), .50);
        settings->click();
        QVERIFY(settings->isChecked() && model->isVisible());
        const auto saved = model->text();
        model->setText(dir.filePath("missing.safetensors"));
        run->click();
        QVERIFY(run->isEnabled() && !save->isEnabled() && status->text().contains(".safetensors"));
        model->setText(saved);
        settings->setChecked(false);
        run->click();
        QVERIFY(!run->isEnabled() && cancel->isEnabled() && !detector->isEnabled());
        cancel->click();
        QTRY_VERIFY_WITH_TIMEOUT(run->isEnabled(), 15000);
        QVERIFY(!save->isEnabled() && !match->isEnabled() && !cancel->isEnabled());
        QCOMPARE(both->isEnabled(), detector->count() == 2);
        (both->isEnabled() ? both : run)->click();
        QTRY_VERIFY_WITH_TIMEOUT(run->isEnabled(), 60000);
        QVERIFY2(!save->isEnabled() && status->text().contains("D_LAMBDA"), qPrintable(status->text()));
        if (detector->count() == 2) {
            QCOMPARE(dialog.sampleState().at(0).toObject()["reports"].toArray().size(), 2);
            const auto count = table->rowCount();
            detector->setCurrentText("D_MINIPIX");
            QVERIFY(status->text().contains("D_MINIPIX"));
            detector->setCurrentText("D_LAMBDA");
            QCOMPARE(table->rowCount(), count);
        }
        if (source.isEmpty())
            QCOMPARE(detector->count(), 1);
        if (!source.isEmpty() || table->rowCount() > 0) {
            QVERIFY(table->rowCount() > 0 && match->isEnabled());
            auto view = dialog.findChild<QGraphicsView *>("SpotRoiPreview");
            auto full = dialog.findChild<QPushButton *>("SpotRoiFitAll");
            auto crop = dialog.findChild<QPushButton *>("SpotRoiFitSpots");
            QVERIFY(view && view->isVisible() && full && crop && crop->isEnabled());
            full->click();
            const auto scale = view->transform().m11();
            crop->click();
            QVERIFY(view->transform().m11() >= scale);
            QGraphicsRectItem *highlight = nullptr;
            QGraphicsItem *label = nullptr;
            for (auto *item : view->scene()->items()) {
                if (item->data(0).isValid() && item->data(0).toInt() == 0)
                    label = item;
                if (item->type() == QGraphicsRectItem::Type)
                    highlight = static_cast<QGraphicsRectItem *>(item);
            }
            QVERIFY(label && highlight && !highlight->isVisible());
            const auto pos = label->deviceTransform(view->viewportTransform()).map(label->boundingRect().center());
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, pos.toPoint());
            QCOMPARE(table->currentRow(), 0);
            QVERIFY(highlight->isVisible());
            if (source.isEmpty()) {
                table->clearSelection();
                QVERIFY(!highlight->isVisible());
                QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                                  view->mapFromScene(QPointF(10.5, 8.5)));
                QVERIFY(highlight->isVisible());
            }
            if (table->rowCount() > 1) {
                const auto first = highlight->rect();
                table->selectRow(1);
                QVERIFY(first != highlight->rect());
            }
            const auto screenshot = qEnvironmentVariable("XRI_ROI_NATIVE_SCREENSHOT");
            if (!screenshot.isEmpty())
                QVERIFY(host.grab().save(screenshot));
            match->click();
            auto back = dialog.findChild<QPushButton *>("ReturnToSpotRoiResults");
            QVERIFY(back && back->isVisible());
            back->click();
            QVERIFY(table->isVisible() && match->isEnabled() && !save->isEnabled());
        }
        host.openFile(sample);
        QTRY_VERIFY(!host.isReading());
        QVERIFY(!save->isEnabled() && !match->isEnabled() && table->rowCount() == 0);
        detector->setCurrentText("D_MINIPIX");
        mode->setCurrentIndex(1);
        frame->setValue(32);
        QVERIFY(frame->isEnabled());
        run->click();
        QTRY_VERIFY_WITH_TIMEOUT(run->isEnabled(), 60000);
        QVERIFY2(!save->isEnabled() && status->text().contains("D_MINIPIX") && status->text().contains("32"),
                 qPrintable(status->text()));
        // A zero-spot report still needs review. Rectangle fallback stays in
        // the same 75-crystal draft, including after restoring the preview.
        QCOMPARE(table->rowCount(), 0);
        QVERIFY(match->isEnabled());
        match->click();
        QTest::qWait(50);
        auto *canvas = dialog.findChild<QGraphicsView *>("SpotRoiMaskView");
        auto *draw = dialog.findChild<QPushButton *>("DrawMissingSpotRoi");
        auto *rows = dialog.findChild<QTableWidget *>("SpotRoiCrystalMatches");
        QVERIFY(canvas && draw && draw->isEnabled() && rows);
        QCOMPARE(rows->rowCount(), 15);
        draw->click();
        const auto start = canvas->mapFromScene(QPointF(2.5, 2.5));
        const auto end = canvas->mapFromScene(QPointF(1.5, 1.5));
        QTest::mousePress(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(canvas->viewport(), end);
        QTest::mouseRelease(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, end);
        QVERIFY(!draw->isChecked() && !save->isEnabled());
        QCOMPARE(dialog.findChild<QProgressBar *>("SpotRoiProgress")->value(), 1);
        const auto drafts = dialog.sampleState();
        RoiDetectionDialog restored(sample);
        restored.restoreSampleState(drafts);
        QVERIFY(restored.reviewing());
        QVERIFY(restored.findChild<QPushButton *>("DrawMissingSpotRoi")->isEnabled());
        QVERIFY(!restored.findChild<QPushButton *>("SaveMatchedSpotRois")->isEnabled());
        for (const auto &value : drafts) {
            const auto entry = value.toObject();
            if (entry["scan_path"].toString() != QFileInfo(sample).canonicalFilePath())
                continue;
            SpotRoiPlan resumed(sample, {{8, 8}, {6, 6}});
            QString error;
            QVERIFY2(resumed.restoreDraft(entry, error), qPrintable(error));
            QCOMPARE(resumed.rois().items()[60].rect, QRect(1, 1, 2, 2));
            QCOMPARE(resumed.progress().pending, 74);
        }
        dialog.returnToDetection();
        dialog.setBrowserSource(initialScan);
        QCOMPARE(dialog.findChild<QProgressBar *>("SpotRoiProgress")->value(), 0);
        dialog.setBrowserSource(sample);
        QCOMPARE(dialog.findChild<QProgressBar *>("SpotRoiProgress")->value(), 1);
    }
#endif

    void roiReferenceGeometry() { RoiReferenceTests::geometry(); }
    void roiReferenceMatching() { RoiReferenceTests::matching(); }
    void roiReferenceManual() { RoiReferenceTests::manual(); }
    void roiReferenceAutomatic() { RoiReferenceTests::automatic(); }

    void spotPlanGuards() {
        QTemporaryDir temp;
        const auto file = SpectrumFixture::create(temp.path(), true);
        const QVector<QSize> sizes{{8, 8}, {6, 6}};
        auto report = [&](int d, int offset) {
            QJsonArray spots;
            const int width = sizes[d].width();
            for (int i = 0; i < SpotRoiPlan::count(d); ++i) {
                const int pos = i + offset;
                spots.append(QJsonObject{{"id", i + 1}, {"centroid_xy", QJsonArray{pos % width, pos / width}},
                                         {"mask_runs", QJsonArray{QJsonValue(QJsonArray{pos, 1})}}});
            }
            return QJsonObject{{"schema", "xri.roi.maskrcnn.result.v1"}, {"source", file},
                               {"detector", SpotRoiPlan::name(d)}, {"shape_yx", QJsonArray{width, width}},
                               {"spots", spots}};
        };
        QString error;
        SpotRoiPlan plan(file, sizes);
        QVERIFY(plan.analysisPlan(error).isEmpty());
        QCOMPARE(plan.acceptReport(report(0, 0), error), 0);
        QCOMPARE(plan.acceptReport(report(1, 0), error), 1);
        // A full list of candidate spots is not a confirmed mapping.
        QCOMPARE(plan.progress().pending, 75);
        for (int i = 0; i < 60; ++i)
            QVERIFY(plan.assign(0, i, i, error));
        QVERIFY(!plan.assign(0, 1, 0, error));
        QCOMPARE(plan.progress().pending, 15);
        QVERIFY(plan.analysisPlan(error).isEmpty());
        for (int i = 0; i < 14; ++i)
            QVERIFY(plan.assign(1, i, i, error));
        QCOMPARE(plan.progress().pending, 1);
        QVERIFY(plan.analysisPlan(error).isEmpty());
        QVERIFY(plan.assign(1, 14, 14, error));
        QVERIFY(plan.progress().ready());
        const auto bytes = plan.analysisPlan(error);
        CrystalRois rois;
        QVERIFY2(rois.restore(bytes, sizes, &error), qPrintable(error));
        QCOMPARE(rois.count(RoiState::Valid), 75);
        QCOMPARE(rois.items()[0].mask, rois.items()[60].mask);
        QCOMPARE(rois.items()[74].mask, QVector<QPoint>({QPoint(2, 2)}));
        // Rerunning the detector must not remap a crystal to a recycled spot ID.
        QCOMPARE(plan.acceptReport(report(0, 1), error), 0);
        QCOMPARE(plan.analysisPlan(error), bytes);
        QCOMPARE(plan.matches(0)[0], -1);
        QCOMPARE(plan.matches(0)[1], 0);
        auto unrelated = report(0, 0);
        unrelated["source"] = temp.filePath("other.nxs");
        QCOMPARE(plan.acceptReport(unrelated, error), -1);
        auto malformed = report(1, 0);
        malformed["shape_yx"] = QJsonArray{8, 8};
        QCOMPARE(plan.acceptReport(malformed, error), -1);
        QCOMPARE(plan.analysisPlan(error), bytes);
        SpotRoiPlan resumed(file, sizes);
        QVERIFY(resumed.restoreDraft(plan.draft(), error));
        QCOMPARE(resumed.analysisPlan(error), bytes);
        resumed.clear(74);
        QVERIFY(resumed.analysisPlan(error).isEmpty());
        resumed.invalidate(74);
        QVERIFY(resumed.progress().ready());
        for (int i = 0; i < 75; ++i)
            resumed.invalidate(i);
        QVERIFY(resumed.analysisPlan(error).isEmpty());
        SpotRoiPlan missing(file, {{8, 8}, {0, 0}});
        QCOMPARE(missing.acceptReport(report(0, 0), error), 0);
        QVERIFY(missing.assign(0, 0, 0, error));
        for (int i = 1; i < 75; ++i)
            missing.invalidate(i);
        QVERIFY(missing.analysisPlan(error).isEmpty());

        CrystalRois left, right;
        for (int i = 0; i < 75; ++i)
            (i < 60 ? left : right).invalidate(i);
        QVERIFY(left.assignMask(0, {{1, 1}, {2, 2}}, sizes[0]));
        QVERIFY(left.assignMask(1, {{2, 1}, {1, 2}}, sizes[0]));
        QVERIFY(right.assignMask(60, {{1, 1}, {2, 2}}, sizes[1]));
        const auto a = left.serialize(file, {{8, 8}, {0, 0}});
        const auto b = right.serialize(file, {{0, 0}, {6, 6}});
        SpotRoiPlan combined(file, sizes);
        QVERIFY(combined.merge({b, a}, error));
        const auto merged = combined.analysisPlan(error);
        QVERIFY2(!merged.isEmpty(), qPrintable(error));
        QVERIFY(rois.restore(merged, sizes, &error));
        QCOMPARE(rois.items()[60].mask, right.items()[60].mask);
        QCOMPARE(rois.items()[0].mask, left.items()[0].mask);
        QCOMPARE(rois.count(RoiState::Pending), 0);
        QVERIFY(right.assign(60, {0, 0, 2, 2}, sizes[1]));
        QVERIFY(!combined.merge({right.serialize(file, sizes)}, error));
        QVERIFY(error.contains("VD-A1"));
        QCOMPARE(combined.analysisPlan(error), merged);
        SpotRoiPlan conflict(file, sizes);
        QVERIFY(right.assignMask(61, {{1, 1}}, sizes[1]));
        QVERIFY(conflict.merge({a, right.serialize(file, sizes)}, error));
        QCOMPARE(conflict.progress().conflict, 61);
        QVERIFY(conflict.analysisPlan(error).isEmpty());
        QVERIFY(error.contains("VD-A1") && error.contains("VD-A2"));
        conflict.invalidate(61);
        QVERIFY(conflict.progress().ready());
        SpotRoiPlan rejected(file, sizes);
        QVERIFY(!rejected.merge({a, b, QByteArray("not JSON")}, error));
        QVERIFY(rejected.empty());
    }
    void sharedSpotRoiWorkflow() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        QTranslator translator;
        if (qEnvironmentVariable("XRI_UI_LANGUAGE") == "en")
            UiLanguage::configure(*qApp, "en", translator);
        const auto source = SpectrumFixture::create(temp.path(), true);
        const auto scan = SpectrumFixture::create(temp.path(), false);
        const auto project = temp.filePath("ROI 工程.xri");
        const auto shots = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
        const auto report = [&](int d) {
            const int w = d == 0 ? 8 : 6;
            const QJsonObject spot{{"id", 1}, {"centroid_xy", QJsonArray{1., 1.}},
                                   {"mask_runs", QJsonArray{QJsonArray{w + 1, 2}, QJsonArray{2 * w + 1, 1}}}};
            const QJsonObject record{{"schema", "xri.roi.maskrcnn.result.v1"}, {"source", source},
                                     {"detector", SpotRoiPlan::name(d)}, {"shape_yx", QJsonArray{w, w}},
                                     {"spots", QJsonArray{spot}}};
            const auto path = temp.filePath(SpotRoiPlan::name(d) + ".json");
            FileCommit::writeBytes(path, QJsonDocument(record).toJson());
            return path;
        };
        const auto lambda = report(0), mini = report(1);
        const auto findButton = [](QWidget *page, const char *name) { return page->findChild<QPushButton *>(name); };
        const auto setWindow = [](MainWindow &window) {
            const int width = qEnvironmentVariableIntValue("XRI_UI_WIDTH");
            const int height = qEnvironmentVariableIntValue("XRI_UI_HEIGHT");
            window.resize(width ? width : 1200, height ? height : 740);
            window.show();
        };
        const auto capture = [&](MainWindow &window, const QString &name) {
            if (shots.isEmpty())
                return;
            QTest::qWait(70);
            QVERIFY(window.grab().save(QDir(shots).filePath(name + ".png")));
        };
        {
            MainWindow window;
            setWindow(window);
            window.openFile(source);
            QTRY_VERIFY(!window.isReading());
            window.findChild<QAction *>("DetectSpotRois")->trigger();
            auto *page = window.findChild<RoiDetectionDialog *>();
            QVERIFY(page && page->isVisible());
            const auto progress = page->findChild<QProgressBar *>("SpotRoiProgress");
            const auto load = findButton(page, "MatchSavedSpotRois");
            const auto save = findButton(page, "SaveMatchedSpotRois");
            QVERIFY(progress && load && save);
            auto matchFirst = [&](const QString &file, int count) {
                chooseWorkflowFile(load, file);
                QVERIFY(page->reviewing());
                auto *table = page->findChild<QTableWidget *>("SpotRoiCrystalMatches");
                auto *view = page->findChild<QGraphicsView *>("SpotRoiMaskView");
                QVERIFY(table && view && table->isVisible());
                QCOMPARE(table->rowCount(), count);
                QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier,
                                  view->mapFromScene(QPointF(1.5, 1.5)));
                QTRY_COMPARE(table->item(0, 2)->text(), QString("1"));
                findButton(page, "SelectPendingSpotRois")->click();
                QCOMPARE(table->selectionModel()->selectedRows().size(), count - 1);
                findButton(page, "InvalidateSpotRois")->click();
            };
            matchFirst(lambda, 60);
            QCOMPARE(progress->value(), 60);
            QVERIFY(!save->isEnabled());
            findButton(page, "ReturnToSpotRoiResults")->click();
            QVERIFY(!page->reviewing());
            findButton(page, "MatchCurrentSpotRois")->click();
            QCOMPARE(page->findChild<QTableWidget *>("SpotRoiCrystalMatches")->item(0, 2)->text(), QString("1"));
            findButton(page, "OtherSpotRoiDetector")->click();
            QCOMPARE(page->findChild<QTableWidget *>("SpotRoiCrystalMatches")->rowCount(), 15);
            matchFirst(mini, 15);
            QCOMPARE(progress->value(), 75);
            QVERIFY(save->isEnabled());
            auto *table = page->findChild<QTableWidget *>("SpotRoiCrystalMatches");
            table->selectRow(14);
            findButton(page, "ClearSpotRois")->click();
            QCOMPARE(progress->value(), 74);
            QVERIFY(!save->isEnabled());
            QVERIFY2(window.saveProjectAs(project), qPrintable(window.sessionError()));
            const auto root = QDir(SavePaths::outputRoot());
            QVERIFY(!root.path().isEmpty());
            // Exercise the write guard independently of the disabled button.
            QVERIFY(QMetaObject::invokeMethod(save, "clicked"));
            QCOMPARE(QDir(root.filePath("ROI/config")).entryList({"*.json"}, QDir::Files).size(), 0);
            capture(window, "roi-pending");
            const auto sample = SampleStore::Book::open(project).samples.first();
            const auto entries = sample.state["automatic_roi"].toArray();
            QCOMPARE(entries.size(), 1);
            QCOMPARE(entries.at(0).toObject()["reports"].toArray().size(), 2);
            QVERIFY(window.close());
        }
        QVERIFY(QFile::rename(lambda, lambda + ".offline"));
        QVERIFY(QFile::rename(mini, mini + ".offline"));

        MainWindow reopened;
        setWindow(reopened);
        QVERIFY2(reopened.openSession(project), qPrintable(reopened.sessionError()));
        QTRY_VERIFY(!reopened.isReading());
        auto *page = reopened.findChild<RoiDetectionDialog *>();
        QVERIFY(page && page->reviewing() && page->isVisible());
        auto *progress = page->findChild<QProgressBar *>("SpotRoiProgress");
        auto *save = findButton(page, "SaveMatchedSpotRois");
        QVERIFY(progress && save && !save->isEnabled());
        QCOMPARE(progress->value(), 74);
        auto *detector = page->findChild<QComboBox *>("SpotRoiDetector");
        QCOMPARE(detector->currentText(), QStringLiteral("D_MINIPIX"));
        detector->setCurrentText("D_LAMBDA");
        QCOMPARE(page->findChild<QTableWidget *>("SpotRoiCrystalMatches")->item(0, 2)->text(), QString("1"));
        detector->setCurrentText("D_MINIPIX");
        auto *table = page->findChild<QTableWidget *>("SpotRoiCrystalMatches");
        QCOMPARE(table->item(0, 2)->text(), QString("1"));
        QCOMPARE(table->currentRow(), 14);
        QCOMPARE(table->item(0, 3)->text(), QString("3"));
        findButton(page, "InvalidateSpotRois")->click();
        QCOMPARE(progress->value(), 75);
        QVERIFY(save->isEnabled());
        capture(reopened, "roi-ready");
        save->click();
        QVERIFY(!page->reviewing());
        auto *use = findButton(page, "UseMatchedSpotRois");
        QVERIFY(use && use->isVisible() && use->isEnabled());
        const auto root = QDir(SavePaths::outputRoot());
        QDir schemes(root.filePath("ROI/config"));
        const auto files = schemes.entryList({"*.json"}, QDir::Files);
        QCOMPARE(files.size(), 1);
        QVERIFY(files.first().endsWith(".roi.json"));
        QCOMPARE(QDir(root.filePath("ROI/results")).entryList({"*.json"}, QDir::Files).size(), 0);
        const auto output = schemes.filePath(files.first());
        QFile saved(output);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        const auto bytes = saved.readAll();
        saved.close();
        QCOMPARE(QJsonDocument::fromJson(bytes).object()["schema"].toString(), QString("xri-crystal-roi"));
        CrystalRois plan;
        QString error;
        QVERIFY2(plan.restore(bytes, {{8, 8}, {6, 6}}, &error), qPrintable(error));
        QCOMPARE(plan.count(RoiState::Valid), 2);
        QCOMPARE(plan.count(RoiState::Invalid), 73);
        QCOMPARE(plan.count(RoiState::Pending), 0);
        const QVector<QPoint> pixels{{1, 1}, {2, 1}, {1, 2}};
        QCOMPARE(plan.items()[0].mask, pixels);
        QCOMPARE(plan.items()[60].mask, pixels);
        SpectrumSettings settings;
        settings.elasticFile = source;
        const auto masks = Spectroscopy::prepareMasks(settings, plan, std::atomic_bool{false});
        QCOMPARE(masks.pixels[0], QVector<int>({9, 10, 17}));
        QCOMPARE(masks.pixels[60], QVector<int>({7, 8, 13}));
        const QVector<QSize> sizes{{8, 8}, {6, 6}};
        auto changed = plan;
        changed.invalidate(0);
        FileCommit::writeBytes(output, changed.serialize(source, sizes));
        QVERIFY(page->savedScheme(source).isEmpty());
        FileCommit::writeBytes(output, plan.serialize("old-directory/elastic.nxs", sizes));
        QCOMPARE(page->savedScheme(source), output);
        use->click();
        auto *spec = reopened.findChild<SpectroscopyDialog *>();
        QVERIFY(spec && spec->isVisible());
        QCOMPARE(spec->findChild<QLineEdit *>("SpectrumRoiScheme")->text(), output);
        QVERIFY(!spec->loadRois(lambda + ".offline"));
        QVERIFY(spec->statusText().contains("ROI"));
        QCOMPARE(spec->findChild<QLineEdit *>("SpectrumRoiScheme")->text(), output);
        spec->addScans({scan});
        for (int step : {-1, 0, 1, 2}) {
            spec->runStep(step);
            QTRY_VERIFY_WITH_TIMEOUT(!spec->isBusy(), 15000);
        }
        QVERIFY2(spec->hasResult(), qPrintable(spec->statusText()));
        QVERIFY(spec->result().included[0] && spec->result().included[60]);
        capture(reopened, "roi-spectroscopy");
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
        MainWindow host;
        host.show();
        host.openFile(source);
        QTRY_VERIFY(!host.isReading());
        host.findChild<QAction *>("DetectSpotRois")->trigger();
        auto *automatic = host.findChild<RoiDetectionDialog *>();
        QVERIFY(automatic && !automatic->isWindow() && automatic->isVisible());
        auto &dialog = *automatic;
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
        QVERIFY(dialog.reviewing());
        auto *back = host.findChild<QToolButton *>("ReturnToAnalysis");
        QVERIFY(back && back->isVisible());
        auto *table = dialog.findChild<QTableWidget *>("SpotRoiCrystalMatches");
        auto *save = dialog.findChild<QPushButton *>("SaveMatchedSpotRois");
        auto *load = dialog.findChild<QPushButton *>("LoadSpotRoiBaseline");
        auto *view = dialog.findChild<QGraphicsView *>("SpotRoiMaskView");
        auto *candidates = dialog.findChild<QComboBox *>("OverlappingSpotCandidates");
        QVERIFY(table && save && load && view && candidates);
        QVERIFY(table->isVisible() && !QApplication::activeModalWidget());
        QVERIFY(table->item(0, 2)->text().isEmpty() && !save->isEnabled());
        QVERIFY(pickFile(load, temp.filePath("test.roi.json")));
        QVERIFY(save->isEnabled() && table->item(1, 2)->text().isEmpty()); // All 75 already confirmed.
        host.activateWindow();
        QTRY_VERIFY(host.isActiveWindow() && view->viewport()->isVisible());
        table->setCurrentCell(0, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        QCOMPARE(table->selectionModel()->selectedRows().size(), 1);
        const auto target = view->mapFromScene(6.5, 5.5);
        QVERIFY(view->viewport()->rect().contains(target));
        QVERIFY(QRectF(6, 5, 1, 1).contains(view->mapToScene(target)));
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, target);
        QTRY_VERIFY(candidates->isVisible());
        QCOMPARE(candidates->count(), 2);
        const int candidateIndex = candidates->findText(QStringLiteral("光斑 3"));
        QVERIFY(candidateIndex >= 0);
        candidates->setCurrentIndex(candidateIndex);
        QVERIFY(QMetaObject::invokeMethod(candidates, "activated", Q_ARG(int, candidateIndex)));
        QVERIFY(!candidates->isVisible());
        QVERIFY(!save->isEnabled()); // This spot still overlaps the loaded rectangle in row 1.
        table->setCurrentCell(1, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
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
        QVERIFY(!dialog.reviewing() && !back->isVisible());
        QVERIFY(pickFile(action, detection.fileName()));
        QVERIFY(dialog.reviewing() && back->isVisible());
        const auto another = SpectrumFixture::create(temp.path(), false);
        host.openFile(another);
        QTRY_VERIFY(!host.isReading());
        auto *caption = host.findChild<QLabel *>("WorkspaceCaption");
        QCOMPARE(caption->text(), QFileInfo(source).fileName());
        host.activateWindow();
        QTRY_VERIFY(host.isActiveWindow());
        QTest::keyClick(&dialog, Qt::Key_W, Qt::ControlModifier);
        QTRY_VERIFY(!dialog.reviewing() && action->isVisible());
        QCOMPARE(caption->text(), QFileInfo(another).fileName());
        QCOMPARE(host.openedFiles().size(), 2);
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
            newGroup->click();
            auto *picker = spectrum.currentDetail();
            if (!picker || picker->isWindow() || QApplication::activeModalWidget())
                return false;
            auto *atom = picker->findChild<QComboBox *>("NewEdgeGroupElement");
            auto *shell = picker->findChild<QComboBox *>("NewEdgeGroupShell");
            auto *name = picker->findChild<QLabel *>("NewEdgeGroupName");
            auto *buttons = picker->findChild<QDialogButtonBox *>();
            if (!atom || !shell || !name || !buttons || !picker->isVisible() || !groups->isVisible() ||
                groups->isEnabled() || nextStep->isEnabled())
                return false;
            auto *create = buttons->button(QDialogButtonBox::Ok);
            const bool initiallyDisabled = !create->isEnabled();
            atom->setCurrentText(symbol);
            const bool requiresShell = !create->isEnabled();
            shell->setCurrentText(edge);
            const auto expected = symbol + '_' + edge;
            bool ok = initiallyDisabled && requiresShell &&
                      (duplicate ? !create->isEnabled() && name->text().startsWith(expected)
                                 : create->isEnabled() && name->text() == expected);
            if (ok && !duplicate) {
                const auto images = qEnvironmentVariable("XRI_SPECTROSCOPY_SCREENSHOTS");
                if (!images.isEmpty() && expected == "Ni_L3")
                    ok = spectrum.grab().save(images + "/new-edge-group.png");
                create->click();
            } else {
                picker->reject();
            }
            return ok && !spectrum.currentDetail() && groups->isEnabled();
        };
        spectrum.runStep(0);
        QVERIFY(!spectrum.isBusy() && !spectrum.hasCalibration());
        QVERIFY(chooseGroup("O", "K"));
        QCOMPARE(groups->item(0, 0)->text(), QStringLiteral("O_K"));
        QCOMPARE(hfShells->text(), QStringLiteral("O:K"));
        QVERIFY(chooseGroup("O", "K", true));
        QCOMPARE(groups->rowCount(), 1);
        auto *rename = spectrum.findChild<QPushButton *>("RenameSpectroscopyMeasurement");
        QVERIFY(rename && rename->isEnabled());
        for (const auto &title : {QStringLiteral("oxygen"), QStringLiteral("O_K")}) {
            rename->click();
            auto *panel = spectrum.currentDetail();
            QVERIFY(panel && !panel->isWindow() && !QApplication::activeModalWidget());
            auto *name = panel->findChild<QLineEdit *>("RenameMeasurementText");
            auto *confirm = panel->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
            name->setText("  ");
            QVERIFY(!confirm->isEnabled());
            name->setText(title);
            confirm->click();
            QCOMPARE(groups->item(0, 0)->text(), title);
        }
        QVERIFY(nextStep->isEnabled());
        QVERIFY(!measureCompton->isChecked() && !tabs->isTabEnabled(5));
        QVERIFY(!measureCompton->isVisible());
        advancedToggle->click();
        QVERIFY(measureCompton->isVisible());
        QVERIFY(!composition->isEnabled() && !hfTable->isEnabled() && !chooseHfShells->isEnabled());
        measureCompton->click();
        QVERIFY(tabs->isTabEnabled(5) && composition->isEnabled() && hfTable->isEnabled());
        QVERIFY(chooseHfShells->isEnabled() && !enableHf->isChecked());
        enableHf->setChecked(true);
        QVERIFY(enableHf->isChecked());
        enableHf->setChecked(false);
        composition->setText("C:1, O:2");
        bool usedBundledTable = false;
        chooseHfShells->click();
        {
            auto *picker = spectrum.currentDetail();
            QVERIFY(picker && !picker->isWindow() && !QApplication::activeModalWidget());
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
        }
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
            if (!selection.isEmpty()) {
                auto *picker = spectrum.currentDetail();
                if (!picker || picker->isWindow() || picker->objectName() != "SpectrumBrowserScanPicker")
                    return false;
                auto *list = picker->findChild<QListWidget *>("BrowserSpectrumScans");
                auto *add = picker->findChild<QPushButton *>("AddSelectedBrowserScans");
                if (!list || !add || list->count() != 3 || add->isEnabled())
                    return false;
                for (int i = 0; i < list->count(); ++i)
                    list->item(i)->setSelected(selection.contains(list->item(i)->data(Qt::UserRole).toString()));
                pickerAccepted = list->selectedItems().size() == selection.size() && add->isEnabled();
                if (pickerAccepted)
                    add->click();
                else
                    picker->reject();
            }
            return actionChosen && pickerAccepted && !spectrum.currentDetail();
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
        chooseHfShells->click();
        {
            auto *picker = spectrum.currentDetail();
            QVERIFY(picker && !picker->isWindow() && !QApplication::activeModalWidget());
            if (auto choices = picker->findChild<QListWidget *>("SpectroscopyHfShellChoices")) {
                for (int i = 0; i < choices->count(); ++i) {
                    const auto item = choices->item(i);
                    if (item->checkState() == Qt::Checked)
                        linkedNickel = item->data(Qt::UserRole).toString() == "Ni:3" && item->text().contains("L23");
                }
            }
            picker->accept();
        }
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
        QCOMPARE(panel->title(), QStringLiteral("样品与测量"));

        const auto newGroup = [&](const QString &kind, const QString &name) {
            createGroup->click();
            auto *dialog = spectrum.currentDetail();
            if (!dialog || dialog->isWindow() || QApplication::activeModalWidget())
                return false;
            auto *type = dialog->findChild<QComboBox *>("NewScanGroupType");
            auto *element = dialog->findChild<QComboBox *>("NewEdgeGroupElement");
            auto *title = dialog->findChild<QLineEdit *>("NewScanGroupName");
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            if (!type || !element || !title || !buttons || type->findText(kind) < 0)
                return false;
            type->setCurrentText(kind);
            title->setText(name);
            auto *confirm = buttons->button(QDialogButtonBox::Ok);
            if (element->isVisible() || !title->isVisible() || !confirm->isEnabled())
                return false;
            confirm->click();
            return !spectrum.currentDetail();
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
        auto select = window.findChild<QAction *>("SaveSession");
        const auto session = temp.filePath(QStringLiteral("中文工作区.xri"));
        QVERIFY(select);
        const QDir workspace(temp.filePath(QStringLiteral("中文工作区.data")));
        chooseWorkflowFile(select, session);
        QCOMPARE(WorkspacePaths::root(), workspace.canonicalPath());
        const QDir sampleRoot(SavePaths::outputRoot());
        QVERIFY(sampleRoot.path().startsWith(workspace.filePath(QStringLiteral("samples/样品_1_"))));
        QCOMPARE(imaging->findChild<QLabel *>("ImagingWorkspaceOutput")->text(),
                 QDir::toNativeSeparators(sampleRoot.filePath("imaging/results")));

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
        QCOMPARE(QDir(sampleRoot.filePath("ROI/config")).entryList({"*.roi.json"}, QDir::Files).size(), 2);
        const auto name = WorkspacePaths::newPath(WorkspacePaths::Workflow::Roi, WorkspacePaths::Kind::Result,
                                                    QStringLiteral("中文/样品 A 42.nxs"), "spots.json");
        QVERIFY(QDir(sampleRoot.filePath("ROI/results")).exists());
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
        QCOMPARE(window.currentSessionPath(), session);
        const auto saved = SampleStore::Book::open(session);
        QCOMPARE(saved.samples.size(), 1);
        QCOMPARE(saved.samples.first().name, QStringLiteral("中文样品 A"));
        const auto spec = saved.samples.first().state.value("spectroscopy").toObject();
        QCOMPARE(spec.value("measurements").toArray().size(), 1);
        QVERIFY(!spec.contains("groups"));
        QVERIFY(!QDir(sampleRoot.filePath("spectroscopy/config")).exists());
        for (int step : {0, 1, 2}) {
            spectrum->runStep(step);
            QTRY_VERIFY_WITH_TIMEOUT(!spectrum->isBusy(), 10000);
        }
        QVERIFY2(spectrum->hasResult(), qPrintable(spectrum->statusText()));
        spectrum->findChild<QPushButton *>("SaveSpectrum")->click();
        const QDir spectra(sampleRoot.filePath("spectroscopy/results"));
        const auto spectraRuns = spectra.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        QCOMPARE(spectraRuns.size(), 1);
        QVERIFY(spectraRuns.first().startsWith(QStringLiteral("中文样品_A_O_K_raw_")));
        QVERIFY(QFileInfo(spectra.filePath(spectraRuns.first() + "/spectrum_data.txt")).isFile());

        window.openImaging(0);
        auto *saveImaging = imaging->findChild<QPushButton *>("SaveImagingConfig");
        saveImaging->click();
        saveImaging->click();
        const QDir imagingConfigs(sampleRoot.filePath("imaging/config"));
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
        QCOMPARE(QFileInfo(imaging->result().directory).absolutePath(), sampleRoot.filePath("imaging/results"));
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
        QCOMPARE(QDir(sampleRoot.filePath("ixs/config")).entryList({"*.config.json"}, QDir::Files).size(), 1);
        for (const auto *button : {"CheckBondInputs", "ContinueBondGeometry", "BinBondCrystals",
                                   "SaveBondVolume"}) {
            auto control = ixs->findChild<QPushButton *>(button);
            QVERIFY(control && control->isVisible() && control->isEnabled());
            control->click();
            QTRY_VERIFY_WITH_TIMEOUT(!ixs->isBusy(), 10000);
        }
        const QDir volumes(sampleRoot.filePath("ixs/results"));
        const auto files = volumes.entryList({"*.h5"}, QDir::Files);
        QCOMPARE(files.size(), 1);
        QCOMPARE(BondImaging::loadV2(volumes.filePath(files.first())).axes[0].size(), 2);
        QCOMPARE(ixs->findChild<QLineEdit *>("BondOutput")->text(), volumes.filePath(files.first()));
        imaging->selectStep(3);
        imaging->findChild<QComboBox *>("ImagingPlane")->setCurrentIndex(1);
        imaging->findChild<QCheckBox *>("ImagingLogScale")->setChecked(true);
        auto *slice = imaging->findChild<QSpinBox *>("ImagingSlice");
        slice->setValue(slice->maximum());
        auto *choice = ixs->findChild<QComboBox *>("BondCrystalChoice");
        choice->setCurrentIndex(1);
        auto *x = ixs->findChild<QSpinBox *>("BondVoxelX");
        x->setValue(x->maximum());
        ixs->findChild<QComboBox *>("BondContrastMode")->setCurrentIndex(1);
        ixs->selectStage(BondWorkspace::Results);
        auto *level = ixs->findChild<QDoubleSpinBox *>("BondSurfaceLevel");
        level->setValue(400.);
        ixs->findChild<QPushButton *>("BuildBondSurface")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!ixs->isBusy(), 10000);
        const auto *mesh = ixs->findChild<BondFigures *>("BondIsosurface");
        QVERIFY(mesh && mesh->hasMesh());
        ixs->activateWindow();
        QCoreApplication::processEvents();
        ixs->findChild<QPushButton *>("SaveAnalysisSample")->click();
        const auto again = SampleStore::Book::open(session);
        const auto state = again.samples.first().state;
        QVERIFY(state.contains("imaging") && state.contains("ixs"));
        QCOMPARE(state.value("spectroscopy").toObject().value("measurements").toArray().first().toObject()
                     .value("last_saved_results").toObject().value("raw").toString(), spectra.filePath(spectraRuns.first()));
        QCOMPARE(again.samples.first().id, saved.samples.first().id);
        QCOMPARE(again.samples.first().outputFolder(), saved.samples.first().outputFolder());
        QVERIFY(!state["ixs"].toObject()["project_view"].toObject()["analysis"].toObject().isEmpty());
        MainWindow recovered;
        recovered.show();
        QVERIFY2(recovered.openSession(session), qPrintable(recovered.sessionError()));
        auto *bond = recovered.openBondImaging();
        QTRY_VERIFY_WITH_TIMEOUT(!bond->isBusy(), 10000);
        QVERIFY2(bond->hasResult(), qPrintable(bond->statusText()));
        QCOMPARE(bond->findChild<QTabWidget *>("BondSteps")->currentIndex(), int(BondWorkspace::Results));
        QCOMPARE(bond->findChild<QComboBox *>("BondContrastMode")->currentIndex(), 1);
        QCOMPARE(bond->findChild<QDoubleSpinBox *>("BondSurfaceLevel")->value(), level->value());
        auto *recoveredMesh = bond->findChild<BondFigures *>("BondIsosurface");
        QVERIFY(recoveredMesh && recoveredMesh->hasMesh());
        QCOMPARE(recoveredMesh->surfaces().front().size(), mesh->surfaces().front().size());
        QCOMPARE(recoveredMesh->rotationFrames(QSize(160, 160))(0.), mesh->rotationFrames(QSize(160, 160))(0.));
        QCOMPARE(bond->findChild<QComboBox *>("BondCrystalChoice")->currentData(), choice->currentData());
        QCOMPARE(bond->findChild<QSpinBox *>("BondVoxelX")->value(), x->value());
        auto *geometry = bond->findChild<QTableWidget *>("BondSpatialCrystals");
        QVERIFY(geometry->rowCount() > 0);
        QCOMPARE(geometry->rowCount(), ixs->findChild<QTableWidget *>("BondSpatialCrystals")->rowCount());
        auto *image = recovered.openImaging();
        QVERIFY2(image->hasResult(), qPrintable(image->statusText()));
        QCOMPARE(image->result().directory, imaging->result().directory);
        QCOMPARE(image->findChild<QTabWidget *>("ImagingSteps")->currentIndex(), 3);
        QCOMPARE(image->findChild<QComboBox *>("ImagingPlane")->currentIndex(), 1);
        QVERIFY(image->findChild<QCheckBox *>("ImagingLogScale")->isChecked());
        QCOMPARE(image->findChild<QSpinBox *>("ImagingSlice")->value(), slice->value());
        QCOMPARE(firstChange(state["ixs"], bond->projectState()), QString{});
        QCOMPARE(firstChange(state["imaging"], image->projectState()), QString{});
        const auto shots = qEnvironmentVariable("XRI_COMPARISON_SHOTS");
        if (!shots.isEmpty()) {
            QVERIFY(QDir().mkpath(shots));
            QVERIFY(image->grab().save(QDir(shots).filePath("restored-imaging.png")));
            QVERIFY(bond->grab().save(QDir(shots).filePath("restored-ixs.png")));
        }
    }

    void projectIxsPending() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto path = temp.filePath("衬度.xri");
        QString volume;
        {
            MainWindow host;
            host.show();
            QVERIFY(host.addSample("Sample A"));
            auto config = ImagingFixture::create(temp.filePath("data"), false, false, false, true);
            config["direct"] = QJsonObject{{"geometry_source", "reference"}, {"analyzer_kev", 1.},
                                           {"validate_against_reference", false}};
            auto *bond = host.openBondImaging();
            bond->applyConfiguration(config);
            for (const auto *name : {"CheckBondInputs", "ContinueBondGeometry", "BinBondCrystals"}) {
                auto *button = bond->findChild<QPushButton *>(name);
                QVERIFY(button && button->isEnabled());
                button->click();
                QTRY_VERIFY_WITH_TIMEOUT(!bond->isBusy(), 10000);
            }
            QVERIFY2(bond->hasResult(), qPrintable(bond->statusText()));
            QVERIFY(bond->findChild<QPushButton *>("SaveBondVolume")->isVisible());
            QVERIFY(host.addSample("Sample B"));
            QVERIFY2(host.saveProjectAs(path), qPrintable(host.sessionError()));
            const auto project = SampleStore::Book::open(path);
            QCOMPARE(project.active, 1);
            const auto &entry = project.samples.first();
            volume = entry.state["ixs"].toObject()["last_saved_results"].toObject()["volume"].toString();
            QVERIFY(QFileInfo(volume).isFile());
            QVERIFY(volume.startsWith(entry.outputFolder() + "/ixs/results/"));
            QCOMPARE(BondImaging::loadV2(volume).axes[0].size(), 2);
            QVERIFY(host.selectSample(0));
            QVERIFY2(host.saveProjectAs(path), qPrintable(host.sessionError()));
            QCOMPARE(QFileInfo(volume).dir().entryList({"*.h5"}, QDir::Files).size(), 1);
        }
        {
            MainWindow host;
            host.show();
            QVERIFY2(host.openSession(path), qPrintable(host.sessionError()));
            auto *viewer = host.openBondImaging();
            QTRY_VERIFY_WITH_TIMEOUT(!viewer->isBusy(), 10000);
            QVERIFY2(viewer->hasResult(), qPrintable(viewer->statusText()));
            QVERIFY(!viewer->findChild<QPushButton *>("SaveBondVolume")->isVisible());
        }
        QVERIFY(QFile::rename(volume, volume + ".offline"));
        MainWindow offline;
        offline.show();
        QVERIFY2(offline.openSession(path), qPrintable(offline.sessionError()));
        auto *viewer = offline.openBondImaging();
        QVERIFY(!viewer->hasResult());
        QVERIFY(viewer->findChild<QTableWidget *>("BondSpatialCrystals")->rowCount() > 0);
        QVERIFY2(offline.saveProjectAs(path), qPrintable(offline.sessionError()));
        const auto ixs = SampleStore::Book::open(path).samples.first().state["ixs"].toObject();
        QCOMPARE(ixs["last_saved_results"].toObject()["volume"].toString(), volume);
        QVERIFY(ixs["project_view"].toObject()["show_volume"].toBool());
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
        QVERIFY(binSplit->widget(0)->isAncestorOf(spacing));
        QCOMPARE(source->count(), 3);
        QCOMPARE(source->currentData().toString(), QStringLiteral("analytic"));
        QVERIFY(foil->isVisible() && foil->text().isEmpty());
        auto *tabs = work->findChild<QTabWidget *>("BondSteps");
        auto *tableFile = work->findChild<QLineEdit *>("BondQGeometry");
        auto *elastic = work->findChild<QLineEdit *>("BondElasticScan");
        auto *fallback = work->findChild<QLineEdit *>("BondDefaultAnalyzer");
        auto *foilExposure = work->findChild<QLineEdit *>("acquisition.calibration_exposure_s");
        auto *referenceUse = work->findChild<QComboBox *>("BondReferenceUse");
        auto *referenceStatus = work->findChild<QLabel *>("BondReferenceStatus");
        auto *summary = work->findChild<QLabel *>("BondGeometrySummary");
        auto *energySource = work->findChild<QLabel *>("BondEnergySource");
        auto *moduleTable = work->findChild<QTableWidget *>("BondModuleAngles");
        QVERIFY(tabs && tableFile && elastic && fallback && foilExposure && referenceUse && referenceStatus &&
                summary && energySource && moduleTable);
        QCOMPARE(referenceUse->count(), 3);
        QCOMPARE(moduleTable->rowCount(), 5);
        QCOMPARE(tabs->currentIndex(), int(BondWorkspace::Inputs));
        for (auto *editor : QList<QWidget *>{source, foil, tableFile, elastic, fallback, referenceUse, moduleTable})
            QVERIFY(tabs->widget(BondWorkspace::Inputs)->isAncestorOf(editor) && editor->isVisible());
        QVERIFY(magnification->isVisible() && !foilExposure->isVisible());
        source->setCurrentIndex(source->findData("table"));
        QVERIFY(!magnification->isVisible() && tableFile->isVisible() && foil->isVisible());
        QVERIFY(!foilExposure->isVisible());
        source->setCurrentIndex(source->findData("reference"));
        QVERIFY(foil->isVisible() && foilExposure->isVisible() && tableFile->isVisible());
        QVERIFY(!magnification->isVisible());
        source->setCurrentIndex(source->findData("analytic"));
        QVERIFY(magnification->isVisible() && !foilExposure->isVisible());
        QVERIFY(work->importConfiguration(plan));
        QCOMPARE(tableFile->text(), geometry.fileName());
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
        QVERIFY(!work->findChild<QPushButton *>("CalibrateBondGeometry"));
        for (const auto *name : {"CheckBondInputs", "ContinueBondGeometry", "BinBondCrystals"})
            QVERIFY(actions->indexOf(work->findChild<QPushButton *>(name)) >= 0);
        QCOMPARE(tabs->count(), 5);
        auto click = [&](const char *name) {
            auto *button = work->findChild<QPushButton *>(name);
            return button && button->isEnabled() ? (button->click(), true) : false;
        };
        QVERIFY(click("CheckBondInputs"));
        QTRY_VERIFY_WITH_TIMEOUT(!work->isBusy(), 10000);
        QCOMPARE(tabs->currentIndex(), int(BondWorkspace::Calibrate));
        QVERIFY(!source->isVisible() && choices->isVisible());
        QCOMPARE(choices->columnCount(), 13);
        QVERIFY(choices->isColumnHidden(7));
        QCOMPARE(choices->rowCount(), 2);
        QVERIFY(choices->item(0, 1)->text().toDouble() > 103.);
        QCOMPARE(choices->item(1, 1)->text().toDouble(), 81.);
        QCOMPARE(choices->item(1, 2)->text().toDouble(), 1.25);
        QCOMPARE(choices->item(1, 8)->text(), QStringLiteral("参数表"));
        QCOMPARE(choices->item(1, 10)->text(), QStringLiteral("未拟合"));
        QVERIFY(summary->text().contains(QStringLiteral("相对")));
        QVERIFY(energySource->text().contains(QStringLiteral("能量零点")));
        QVERIFY(referenceStatus->text().startsWith(QStringLiteral("校验")));
        QVERIFY(!work->findChild<QLineEdit *>("BondDefaultQ"));
        choices->item(1, 6)->setCheckState(Qt::Unchecked);
        auto *estimate = work->findChild<QLabel *>("BondBinMemory");
        QVERIFY(estimate && !estimate->text().isEmpty());
        choices->item(1, 6)->setCheckState(Qt::Checked);
        QVERIFY(normalize->isVisible() && !normalize->isChecked());
        normalize->setChecked(true);
        QVERIFY(click("ContinueBondGeometry"));
        QCOMPARE(tabs->currentIndex(), int(BondWorkspace::Bin));
        QCOMPARE(channels->rowCount(), 2);
        QVERIFY(channels->item(0, 1)->text().isEmpty() && channels->item(0, 2)->text().toDouble() > 0.);
        spacing->setText("0.0625");
        QVERIFY(QMetaObject::invokeMethod(spacing, "editingFinished", Qt::DirectConnection));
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
        auto *shade = work->findChild<QCheckBox *>("BondDiamondFill");
        auto *shadeInfo = work->findChild<QLabel *>("BondDiamondInfo");
        QVERIFY(shade && shadeInfo && shade->isVisible() && !shade->isChecked());
        shade->setChecked(true);
        QVERIFY(!shadeInfo->text().isEmpty());
        QVERIFY(!work->findChild<BondFigures *>("BondEnergyPosition")->hasWaterfallFill());
        shade->setChecked(false);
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

    void bondElasticCalibrationReview() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        auto config = ImagingFixture::create(temp.filePath("scan"), false, false, false, false, false,
                                             true, 2, {1., 2.}, true);
        config["direct"] = QJsonObject{{"geometry_source", "reference"}, {"monitor_normalized", true},
                                       {"validate_against_reference", false}};
        const auto file = temp.filePath("elastic.nxs");
        constexpr int frames = 81, height = 47, width = 38;
        QVector<double> energies, monitor, detector(frames * height * width, 0.);
        for (int frame = 0; frame < frames; ++frame) {
            const double energy = 9.7 - frame * .0001;
            const double flux = 2. + frame * .05;
            energies.append(energy);
            monitor.append(-flux);
            // The first ROI contains a Lorentzian peak. The second ROI stays flat.
            detector[frame * height * width] =
                flux * (3. + 100. / (1. + std::pow((energy - 9.694) * 1000. / .35, 2.)));
        }
        {
            ImagingH5 elastic(file, true);
            elastic.write("/entry/instrument/M_DCM_B5Energy_readback", {frames}, energies.constData());
            elastic.write("/entry/data/D_SiC_Current1", {frames}, monitor.constData());
            elastic.write("/entry/data/D_LAMBDA", {frames, height, width}, detector.constData());
        }
        BondWorkspace work(QString{});
        work.applyConfiguration(config);
        work.show();
        auto *tabs = work.findChild<QTabWidget *>("BondSteps");
        auto *check = work.findChild<QPushButton *>("CheckBondInputs");
        auto *hint = work.findChild<QLabel *>("BondStepHint");
        auto *scan = work.findChild<QLineEdit *>("BondElasticScan");
        auto *fallback = work.findChild<QLineEdit *>("BondDefaultAnalyzer");
        QVERIFY(tabs && check && hint && scan && fallback);
        QVERIFY(!check->isEnabled() && hint->text().contains(QStringLiteral("能量零点")));
        scan->setText(file);
        QVERIFY(check->isEnabled());
        check->click();
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QCOMPARE(tabs->currentIndex(), int(BondWorkspace::Calibrate));
        auto *table = work.findChild<QTableWidget *>("BondSpatialCrystals");
        auto *plots = work.findChild<QTabWidget *>("BondCalibrationPlots");
        auto *peak = work.findChild<SpectrumPlot *>("BondElasticPeakPlot");
        auto *fit = work.findChild<QLabel *>("BondElasticFitInfo");
        auto *sampleI0 = work.findChild<SpectrumPlot *>("BondSampleI0Plot");
        auto *elasticI0 = work.findChild<SpectrumPlot *>("BondElasticI0Plot");
        auto *summary = work.findChild<QLabel *>("BondMonitorSummary");
        auto *next = work.findChild<QPushButton *>("ContinueBondGeometry");
        auto *bin = work.findChild<QPushButton *>("BinBondCrystals");
        QVERIFY(table && plots && peak && fit && sampleI0 && elasticI0 && summary && next && bin);
        QCOMPARE(table->rowCount(), 2);
        plots->setCurrentIndex(1);
        QVERIFY(sampleI0->isVisible() && elasticI0->isVisible());
        QVERIFY(summary->text().contains("I0_ref"));
        QVERIFY(!sampleI0->curves().isEmpty() && !elasticI0->curves().isEmpty());
        QCOMPARE(sampleI0->curves().first().y, (QVector<double>{2., 4., 2., 4., 2., 4., 2., 4.}));
        const auto &flux = elasticI0->curves().first().y;
        QCOMPARE(flux.size(), frames);
        QCOMPARE(flux.first(), 2.);
        QCOMPARE(flux.last(), 6.);
        plots->setCurrentIndex(0);
        QVERIFY(peak->isVisible());
        table->setCurrentCell(0, 0);
        QVERIFY(std::abs(table->item(0, 2)->text().toDouble() - 9.694) < 1e-7);
        QCOMPARE(table->item(0, 8)->text(), QStringLiteral("弹性峰"));
        QVERIFY(std::abs(table->item(0, 9)->text().toDouble() - 9.694) < 1e-7);
        QCOMPARE(table->item(0, 10)->text(), QStringLiteral("通过"));
        QVERIFY(std::abs(table->item(0, 11)->text().toDouble() - .7) < 1e-5);
        QVERIFY(table->item(0, 12)->text().toDouble() > .999);
        QVERIFY(peak->curves().size() >= 2);
        QCOMPARE(peak->curves().first().x, energies);
        QVERIFY(std::abs(peak->curves().first().y.value(60) - 103.) < 1e-7);
        table->setCurrentCell(1, 0);
        QCOMPARE(table->item(1, 8)->text(), QStringLiteral("缺失"));
        QCOMPARE(table->item(1, 10)->text(), QStringLiteral("未通过"));
        QVERIFY2(fit->text().contains(QStringLiteral("全零")), qPrintable(fit->text()));
        auto *missing = table->item(1, 6);
        QVERIFY(missing && missing->checkState() == Qt::Unchecked);
        QVERIFY(!missing->flags().testFlag(Qt::ItemIsUserCheckable) ||
                !missing->flags().testFlag(Qt::ItemIsEnabled));
        table->item(0, 6)->setCheckState(Qt::Unchecked);
        QVERIFY(!next->isEnabled() && !bin->isEnabled());
        table->item(0, 6)->setCheckState(Qt::Checked);
        QVERIFY(next->isEnabled());
        next->click();
        QVERIFY(bin->isEnabled());
        bin->click();
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QVERIFY2(work.hasResult(), qPrintable(work.statusText()));
        auto *selector = work.findChild<QComboBox *>("BondCrystalChoice");
        QVERIFY(selector && selector->findData("1_test") >= 0 && selector->findData("2_second") < 0);

        work.selectStage(BondWorkspace::Inputs);
        fallback->setText("9.69");
        check->click();
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QCOMPARE(tabs->currentIndex(), int(BondWorkspace::Calibrate));
        QCOMPARE(table->item(0, 8)->text(), QStringLiteral("弹性峰"));
        QCOMPARE(table->item(1, 8)->text(), QStringLiteral("备用值"));
        QCOMPARE(table->item(1, 2)->text().toDouble(), 9.69);
        QCOMPARE(table->item(1, 10)->text(), QStringLiteral("未通过"));
        QCOMPARE(table->item(1, 6)->checkState(), Qt::Checked);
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

    void bondWaterfallFill() {
        BondFigures figure;
        figure.resize(740, 520);
        const auto rendered = [&](const QVector<bool> &mask, double adjacent) {
            figure.setSpectralSection(BondFigures::SpectralStyle::Waterfall, {0., 1., 2., 3., 4.}, {1.},
                                      {{0., adjacent, 1., adjacent, 0.}}, "eV", "I", "YZ", std::nullopt, mask);
            return figure.grab().toImage();
        };
        const auto unfilled = rendered({}, 1.);
        const auto filled = rendered({true}, 1.);
        QVERIFY(figure.hasWaterfallFill());
        int gray = 0;
        for (int y = 0; y < filled.height(); ++y)
            for (int x = 0; x < filled.width(); ++x) {
                const auto c = filled.pixelColor(x, y);
                if (c.red() == c.green() && c.green() == c.blue() && c.red() < 240 &&
                    unfilled.pixelColor(x, y).red() > 248)
                    ++gray;
            }
        QVERIFY(gray > 1000);
        QCOMPARE(rendered({false}, 1.), unfilled);
        QVERIFY(!figure.hasWaterfallFill());
        const auto gap = rendered({true}, NAN);
        QCOMPARE(gap, rendered({}, NAN)); // Isolated points never span a gap.
    }

    void bondCarbonModel() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        DirectVolume volume;
        volume.axes = {{}, {0., 1., 2., 3., 4., 5., 6.}, {0., 1.}, {0., 1.}};
        volume.diagnostics = {{"x_bin_mm", 1.}, {"I0_ref", 1.}, {"geometry_source", "analytic"},
                              {"x_coordinate", "relative"}, {"monitor_normalized", false},
                              {"resolution_fwhm_mm_median", .2}, {"resolution_fwhm_mm_max", .2},
                              {"units", "Hz/analyser/voxel"}};
        CrystalGeometry crystal;
        crystal.key = crystal.label = "HL-C1";
        crystal.analyzerKev = 9.;
        crystal.rowSlope = crystal.mmPerPixel = 1.;
        crystal.fwhmMm = .2;
        crystal.pixels = {{0, 0}};
        volume.crystals.append(crystal);
        auto &rate = volume.rate.emplaceBack();
        for (double loss = 284.; loss <= 307.; loss += .5) {
            volume.axes[0].append(9. + loss / 1000.);
            for (int x = 0; x < 7; ++x) {
                float value = 1000.f;
                if (loss >= 301. && loss <= 303. && x == 3)
                    value = 850.f;
                if (loss >= 284.5 && loss <= 286.)
                    value = x == 3 ? 700.f : 900.f;
                rate += QVector<float>{value, 1000.f, 1000.f, 1000.f};
            }
        }
        volume.channelCovered.fill(true, volume.axes[0].size());
        volume.dwell.fill(1., volume.axes[0].size() * 4);
        volume.dose = volume.dwell;
        const auto path = temp.filePath("carbon.h5");
        BondImaging::saveV2(path, volume, std::atomic_bool{false});
        BondWorkspace work(QString{});
        work.openVolume(path, true);
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        auto *mesh = work.findChild<BondFigures *>("BondIsosurface");
        auto *blue = work.findChild<QCheckBox *>("BondCarbonShowPi");
        auto *build = work.findChild<QPushButton *>("BuildBondSurface");
        auto *from = work.findChild<QDoubleSpinBox *>("BondModelXFrom");
        auto *to = work.findChild<QDoubleSpinBox *>("BondModelXTo");
        auto *dip = work.findChild<QDoubleSpinBox *>("BondCarbonDipLevel");
        auto *focus = work.findChild<QPushButton *>("BondFocusCarbonDip");
        QVERIFY(mesh && blue && build && from && to && dip && focus);
        QVERIFY2(mesh->hasMesh(), qPrintable(work.statusText()));
        QCOMPARE(from->value(), 2.);
        QCOMPARE(to->value(), 4.);
        dip->setValue(20.);
        QVERIFY(!mesh->hasMesh());
        build->click();
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QVERIFY(mesh->hasMesh()); // Only the independent 285/292 surface remains.
        blue->setChecked(false);
        QVERIFY(!mesh->hasMesh());
        from->setValue(0.);
        dip->setValue(8.);
        focus->click();
        QCOMPARE(from->value(), 2.);
        build->click();
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        QVERIFY(mesh->hasMesh());
        work.openVolume(path, false, "0,0,1,5");
        QTRY_VERIFY_WITH_TIMEOUT(!work.isBusy(), 10000);
        auto *plot = work.findChild<BondFigures *>("BondEnergyPosition");
        auto *gray = work.findChild<QCheckBox *>("BondDiamondFill");
        auto *threshold = work.findChild<QDoubleSpinBox *>("BondWaterfallDipLevel");
        auto *start = work.findChild<QDoubleSpinBox *>("BondWaterfallFrom");
        auto *z = work.findChild<QSpinBox *>("BondVoxelZ");
        auto *maxWidth = work.findChild<QDoubleSpinBox *>("BondCarbonFwhm");
        QVERIFY(plot && gray && threshold && start && z && maxWidth);
        QVERIFY(gray->isChecked() && plot->hasWaterfallFill());
        QVERIFY(plot->accessibleDescription().contains("X = 3 mm"));
        threshold->setValue(20.);
        QCOMPARE(dip->value(), 20.);
        QVERIFY(!plot->hasWaterfallFill());
        dip->setValue(8.);
        QVERIFY(plot->hasWaterfallFill());
        z->setValue(1);
        QVERIFY(!plot->hasWaterfallFill());
        z->setValue(0);
        start->setValue(4.);
        QVERIFY(!plot->hasWaterfallFill());
        start->setValue(3.);
        QVERIFY(plot->hasWaterfallFill());
        maxWidth->setValue(.1);
        QVERIFY(!plot->hasWaterfallFill());
        maxWidth->setValue(.35);
        QVERIFY(plot->hasWaterfallFill());
        gray->setChecked(false);
        QVERIFY(!plot->hasWaterfallFill());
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
            BondWorkspace restored(QString{});
            restored.restoreProjectState(work.projectState());
            QTRY_VERIFY_WITH_TIMEOUT(!restored.isBusy(), 10000);
            QCOMPARE(restored.findChild<QComboBox *>("BondCrystalChoice")->currentData().toString(), group);
            QCOMPARE(restored.findChild<QComboBox *>("BondViewSource")->currentIndex(), 1);
            QCOMPARE(restored.findChild<QLineEdit *>("BondBackground")->text(), background->text());
            const auto plots = restored.findChild<SpectrumPlot *>("BondVoxelSpectrum")->curves();
            QVERIFY(!plots.isEmpty());
            QCOMPARE(plots.last().x, curve.x);
            QCOMPARE(plots.last().y, curve.y);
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
        QCOMPARE(selector->currentData().toString(), QStringLiteral("all"));
        QCOMPARE(source->currentIndex(), 1);
        auto *contrast = work.findChild<QComboBox *>("BondContrastMode");
        auto *plots = work.findChild<QTabWidget *>("BondResultPlots");
        auto *map = work.findChild<QLabel *>("BondMapInfo");
        auto *point = work.findChild<QDoubleSpinBox *>("BondSingleEnergy");
        auto *ea = work.findChild<QDoubleSpinBox *>("BondEa");
        auto *eb = work.findChild<QDoubleSpinBox *>("BondEb");
        auto *lo = work.findChild<QDoubleSpinBox *>("BondIntegralLo");
        auto *hi = work.findChild<QDoubleSpinBox *>("BondIntegralHi");
        QVERIFY(contrast && plots && map && point && ea && eb && lo && hi);
        const auto concentrationEnabled = [contrast] {
            return contrast->model()->index(3, 0).flags().testFlag(Qt::ItemIsEnabled);
        };
        QVERIFY(!plots->isTabEnabled(2) && !concentrationEnabled());
        for (auto *spin : {point, ea, eb, lo, hi})
            QCOMPARE(spin->suffix(), QStringLiteral(" eV"));
        point->setValue(282.);
        QVERIFY(map->text().contains(selector->currentText()) && map->text().contains("1/eV"));
        QVERIFY2(map->text().contains(QStringLiteral("范围 1.5 至 1.5")), qPrintable(map->text()));
        contrast->setCurrentIndex(2);
        lo->setValue(282.);
        hi->setValue(283.);
        QVERIFY2(map->text().contains(QStringLiteral("范围 1 至 1")), qPrintable(map->text()));
        source->setCurrentIndex(0);
        // Aligned raw intensities at 282 and 283 eV are 14 and 11 across the three crystals.
        QVERIFY2(map->text().contains(QStringLiteral("范围 12.5 至 12.5")), qPrintable(map->text()));
        contrast->setCurrentIndex(1);
        ea->setValue(282.);
        eb->setValue(283.);
        QVERIFY2(map->text().contains(QStringLiteral("范围 -3 至 -3")), qPrintable(map->text()));
        contrast->setCurrentIndex(0);
        selector->setCurrentIndex(selector->findData("VU"));
        point->setValue(282.);
        QVERIFY(map->text().contains(selector->currentText()));
        QVERIFY2(map->text().contains(QStringLiteral("范围 12.5 至 12.5")), qPrintable(map->text()));
        selector->setCurrentIndex(0);
        QVERIFY(plots->isTabEnabled(2) && concentrationEnabled());
        auto *loss = work.findChild<QCheckBox *>("BondShowEnergyTransfer");
        QVERIFY(loss);
        loss->setChecked(true);
        contrast->setCurrentIndex(2);
        lo->setValue(281.5);
        hi->setValue(286.);
        selector->setCurrentIndex(selector->findData("all"));
        // One endpoint is outside the common range. Reset both ends together.
        QCOMPARE(lo->value(), lo->minimum());
        QCOMPARE(hi->value(), hi->maximum());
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

        work.show();
        work.selectStage(BondWorkspace::Results);
        auto *reference = work.findChild<QDoubleSpinBox *>("BondAnalyzerReference");
        auto *mode = work.findChild<QComboBox *>("BondContrastMode");
        auto *map = work.findChild<QLabel *>("BondMapInfo");
        auto *point = work.findChild<QDoubleSpinBox *>("BondSingleEnergy");
        auto *ea = work.findChild<QDoubleSpinBox *>("BondEa");
        auto *eb = work.findChild<QDoubleSpinBox *>("BondEb");
        auto *lo = work.findChild<QDoubleSpinBox *>("BondIntegralLo");
        auto *hi = work.findChild<QDoubleSpinBox *>("BondIntegralHi");
        QVERIFY(reference && mode && map && point && ea && eb && lo && hi);
        QVERIFY(loss->isVisible() && reference->isVisible() && point->isVisible());
        point->setValue(9.2815);
        loss->setChecked(true);
        QCOMPARE(point->value(), 281.5);
        QVERIFY(map->text().contains("1/keV"));
        source->setCurrentIndex(0);
        QVERIFY2(map->text().contains(QStringLiteral("范围 5.5 至 5.5")), qPrintable(map->text()));
        mode->setCurrentIndex(1);
        QVERIFY(ea->isVisible() && eb->isVisible() && !point->isVisible());
        ea->setValue(281.5);
        eb->setValue(282.5);
        QVERIFY2(map->text().contains(QStringLiteral("范围 2 至 2")), qPrintable(map->text()));
        mode->setCurrentIndex(2);
        QVERIFY(lo->isVisible() && hi->isVisible() && !ea->isVisible());
        lo->setValue(281.5);
        hi->setValue(282.5);
        QVERIFY2(map->text().contains(QStringLiteral("范围 7.25 至 7.25")), qPrintable(map->text()));
        for (auto *spin : {point, ea, eb, lo, hi})
            QCOMPARE(spin->suffix(), QStringLiteral(" eV"));
        loss->setChecked(false);
        for (auto *spin : {point, ea, eb, lo, hi}) {
            QCOMPARE(spin->suffix(), QStringLiteral(" keV"));
            QCOMPARE(spin->value(), (spin == eb || spin == hi) ? 9.2825 : 9.2815);
        }
        QVERIFY2(map->text().contains(QStringLiteral("范围 0.00725 至 0.00725")), qPrintable(map->text()));
        loss->setChecked(true);
        source->setCurrentIndex(1);
        lo->setValue(282.);
        hi->setValue(283.);
        QVERIFY2(map->text().contains(QStringLiteral("范围 1 至 1")), qPrintable(map->text()));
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
        QVERIFY(spectrum && !spectrum->isWindow() && spectrum->isVisible() && !spectrum->isModal());
        QCOMPARE(spectrum->window(), &window);
        QCOMPARE(stack->currentWidget(), spectrum);
        auto *navigation = window.findChild<QToolBar *>("WorkspaceNavigation");
        QVERIFY(navigation && navigation->isVisible() && !browser->isVisible());
        spectrum->selectStep(2);
        QVERIFY(backToBrowser->isVisible() && !spectrum->findChild<QPushButton *>("CloseWorkflow"));
        backToBrowser->click();
        QCOMPARE(stack->currentWidget(), browser);
        QVERIFY(!spectrum->isVisible());
        QCOMPARE(window.openSpectroscopy(), spectrum);
        QCOMPARE(spectrum->findChild<QTabWidget *>("SpectroscopySteps")->currentIndex(), 2);
        spectrum->selectStep(0);

        const auto editRoi = [&](QWidget *owner, QPushButton *button) {
            QVERIFY(button && button->isEnabled());
            button->click();
            QCOMPARE(stack->currentWidget(), editor);
            QCOMPARE(editor->rois().items()[0].rect, saved);
            QVERIFY(editor->isVisible() && !editor->isWindow() && !owner->isVisible());
            QVERIFY(!QApplication::activeModalWidget());
            QCOMPARE(editor->window(), &window);
            auto *back = window.findChild<QToolButton *>("ReturnToAnalysis");
            QVERIFY2(back && back->isVisible(), qPrintable(QString("Window %1, navigation %2, required %3, return %4")
                .arg(window.width()).arg(navigation->width()).arg(navigation->sizeHint().width())
                .arg(back ? back->text() : QString{})));
            QCOMPARE(back->shortcut(), QKeySequence("Ctrl+W"));
            editor->findChild<QPushButton *>("ReturnFromRoi")->click();
            QCOMPARE(stack->currentWidget(), owner);
            QVERIFY(owner->isVisible());
            QVERIFY(!editor->isVisible() && !back->isVisible());
        };
        editRoi(spectrum, spectrum->findChild<QPushButton *>("EditSpectrumRoi"));
        imageAction->trigger();
        auto *image = window.findChild<ImagingDialog *>();
        QVERIFY(image && !image->isWindow() && image->isVisible() && !image->isModal());
        QCOMPARE(image->window(), &window);
        QVERIFY(!spectrum->isVisible());
        image->findChild<QLineEdit *>("input.sample_nxs")->setText(file);
        editRoi(image, image->findChild<QPushButton *>("SelectImagingInputRoi"));
        auto roi = image->findChild<QLineEdit *>("input.roi_table");
        QVERIFY(QFileInfo::exists(roi->text()));
        QVERIFY(!image->findChild<QPushButton *>("RunImaging")->isVisible());
        bondAction->trigger();
        auto *bond = window.findChild<BondWorkspace *>();
        QVERIFY(bond && !bond->isWindow() && bond->isVisible());
        QCOMPARE(bond->window(), &window);
        QVERIFY(!image->isVisible());
        auto bondSample = bond->findChild<QLineEdit *>("input.sample_nxs");
        auto bondRoi = bond->findChild<QLineEdit *>("input.roi_table");
        auto selectRoi = bond->findChild<QPushButton *>("SelectImagingInputRoi");
        QVERIFY(bondSample && bondRoi && selectRoi);
        bondSample->setText(file);
        editRoi(bond, selectRoi);
        QCOMPARE(bondRoi->text(), roi->text());
        QCOMPARE(stack->currentWidget(), bond);
        window.activateWindow();
        QTRY_VERIFY(window.isActiveWindow());
        QTest::keyClick(bond, Qt::Key_W, Qt::ControlModifier);
        QTRY_COMPARE(stack->currentWidget(), browser);
        QVERIFY(!backToBrowser->isVisible());
        QCOMPARE(window.currentFile(), QFileInfo(file).canonicalFilePath());
        bool prompted = false;
        QTimer::singleShot(0, &window, [&] {
            if (auto *prompt = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                prompted = prompt->standardButtons().testFlag(QMessageBox::Save);
                prompt->button(QMessageBox::Discard)->click();
            }
        });
        QVERIFY(window.close());
        QVERIFY(prompted);
        QVERIFY(!spectrum->isVisible() && !image->isVisible() && !bond->isVisible());
    }
    void embeddedProjectRoundTrip() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto original = WorkspacePaths::root();
        const auto restore = qScopeGuard([&] { WorkspacePaths::setRoot(original); });
        WorkspacePaths::setRoot({});
        const auto reference = SpectrumFixture::create(temp.path(), true);
        const auto scan = SpectrumFixture::create(temp.path(), false);
        const auto scheme = temp.filePath("test.roi.json");
        const auto project = temp.filePath("内嵌页面.xri");
        const auto checkProjectBar = [](MainWindow &host, bool showSample) {
            auto *menu = host.menuBar();
            auto *bar = menu->cornerWidget();
            QVERIFY(bar && bar->isVisible());
            QTRY_COMPARE(bar->width(), bar->sizeHint().width());
            int right = -1;
            for (const auto *name : {"ActiveProject", "ActiveSample", "CreateSample", "SaveActiveSample"}) {
                auto *control = bar->findChild<QWidget *>(name);
                QVERIFY2(control, name);
                const bool sample = control->objectName() == "ActiveSample" || control->objectName() == "CreateSample";
                QCOMPARE(control->isVisible(), !sample || showSample);
                if (!control->isVisible())
                    continue;
                const QRect bounds(control->mapTo(menu, QPoint()), control->size());
                QVERIFY2(menu->rect().contains(bounds) && bounds.left() > right, name);
                QVERIFY2(control->visibleRegion().boundingRect() == control->rect(), name);
                right = bounds.right();
            }
        };
        QByteArray edited;
        {
            MainWindow window;
            window.resize(1080, 700);
            window.show();
            window.activateWindow();
            QTRY_VERIFY(window.isActiveWindow());
            window.openFile(scan);
            window.selectPath("/entry/data/D_LAMBDA");
            window.setSliceIndex(0, 5);
            QTRY_VERIFY(!window.isReading());
            const auto pixels = window.currentData().values;
            const auto minimum = window.minimumSize();
            auto *stack = window.findChild<QStackedWidget *>("ProcessingWorkspaces");
            QVERIFY(stack);
            auto *browser = stack->currentWidget();
            auto *spec = window.openSpectroscopy();
            auto *tabs = spec->findChild<QTabWidget *>("SpectroscopySteps");
            auto *elastic = spec->findChild<QLineEdit *>("ElasticFile");
            auto *input = spec->findChild<QLineEdit *>("SpectrumRoiScheme");
            elastic->setText(reference);
            QVERIFY(spec->loadRois(scheme));
            QVERIFY(spec->addEdgeGroup("C", "K"));
            spec->addScans({scan});
            QCOMPARE(window.currentFile(), QFileInfo(scan).canonicalFilePath());
            QVERIFY(window.saveProjectAs(project));
            checkProjectBar(window, false);
            QTest::keyClick(spec, Qt::Key_F1);
            auto *guide = window.findChild<QDialog *>("InteractionGuide");
            QVERIFY(guide && guide->isVisible());
            QCOMPARE(guide->findChild<QTabWidget *>("GuidePages")->currentIndex(), int(WorkflowUi::GuidePage::Spectroscopy));
            guide->close();
            window.activateWindow();
            QTRY_VERIFY(window.isActiveWindow());

            const auto clickModule = [&](const char *name) {
                auto *bar = window.findChild<QToolBar *>("WorkspaceNavigation");
                auto *action = window.findChild<QAction *>(name);
                auto *button = bar->widgetForAction(action);
                QVERIFY2(button && button->isVisible() && button->isEnabled(), name);
                QTest::mouseClick(button, Qt::LeftButton);
                QCOMPARE(button->property("xriTone").toString(), QStringLiteral("active"));
                QVERIFY(!QApplication::activeModalWidget());
                QCOMPARE(stack->currentWidget()->window(), &window);
                QCOMPARE(window.minimumSize(), minimum);
            };
            auto *add = spec->findChild<QPushButton *>("AddSpectroscopyEdgeGroup");
            add->click();
            auto *form = spec->currentDetail();
            QVERIFY(form && !form->isWindow() && form->isVisible());
            auto *atom = form->findChild<QComboBox *>("NewEdgeGroupElement");
            atom->setCurrentText("Ni");
            clickModule("ImagingStep0");
            QVERIFY(!form->isVisible());
            clickModule("SpectroscopyStep0");
            QCOMPARE(spec->currentDetail(), form);
            QCOMPARE(atom->currentText(), QString("Ni"));
            QTest::keyClick(atom, Qt::Key_W, Qt::ControlModifier);
            QTRY_VERIFY(!spec->currentDetail());
            QCOMPARE(spec->findChild<QTableWidget *>("SpectroscopyEdgeGroups")->rowCount(), 1);
            QVERIFY(add->isEnabled());
            clickModule("DetectSpotRois");
            checkProjectBar(window, true);
            auto *automatic = qobject_cast<RoiDetectionDialog *>(stack->currentWidget());
            QVERIFY(automatic && !automatic->isWindow());
            QVERIFY(automatic->findChild<QLabel *>("SpotRoiStatus")->text().contains(QFileInfo(reference).fileName()));
            QCOMPARE(window.findChild<QLabel *>("WorkspaceCaption")->text(), QFileInfo(reference).fileName());
            clickModule("SelectCrystalRois");
            auto *fromAutomatic = qobject_cast<RoiDialog *>(stack->currentWidget());
            QVERIFY(fromAutomatic && fromAutomatic->rois().items().at(0).state == RoiState::Valid);
            clickModule("DetectSpotRois");
            QCOMPARE(stack->currentWidget(), automatic);
            QTest::keyClick(automatic, Qt::Key_W, Qt::ControlModifier);
            QTRY_COMPARE(stack->currentWidget(), spec);

            spec->selectStep(1);
            QCOMPARE(tabs->currentIndex(), 1);
            clickModule("SelectCrystalRois");
            auto *editor = qobject_cast<RoiDialog *>(stack->currentWidget());
            QVERIFY(editor && !editor->isWindow());
            QCOMPARE(editor, fromAutomatic);
            QTRY_VERIFY(editor->imagesReady());
            QCOMPARE(editor->rois().items().at(0).state, RoiState::Valid);
            QTest::keyClick(editor, Qt::Key_W, Qt::ControlModifier);
            QTRY_COMPARE(stack->currentWidget(), spec);
            QCOMPARE(input->text(), QFileInfo(scheme).absoluteFilePath());
            QCOMPARE(tabs->currentIndex(), 1);
            QCOMPARE(window.currentFile(), QFileInfo(scan).canonicalFilePath());

            clickModule("ImagingStep0");
            auto *image = qobject_cast<ImagingDialog *>(stack->currentWidget());
            QVERIFY(image && !image->isWindow());
            image->selectStep(1);
            clickModule("OpenBondWorkspace");
            auto *bond = qobject_cast<BondWorkspace *>(stack->currentWidget());
            QVERIFY(bond && !bond->isWindow());
            auto *options = bond->findChild<QPushButton *>("BondComptonParameters");
            QVERIFY(options);
            options->click();
            auto *details = bond->currentDetail();
            QVERIFY(details && details->isVisible() && !details->isWindow() && !QApplication::activeModalWidget());
            auto *formula = details->findChild<QLineEdit *>("BondHFComposition");
            formula->setText("C:1");
            window.findChild<QToolButton *>("ReturnToAnalysis")->click();
            QVERIFY(!bond->currentDetail());
            options->click();
            QCOMPARE(bond->currentDetail(), details);
            QCOMPARE(formula->text(), QString("C:1"));
            bond->returnToSteps();
            clickModule("OpenDataComparison");
            QVERIFY(qobject_cast<compare::ProjectWindow *>(stack->currentWidget()));
            clickModule("ImagingStep0");
            QCOMPARE(stack->currentWidget(), image);
            QCOMPARE(image->findChild<QTabWidget *>("ImagingSteps")->currentIndex(), 1);
            clickModule("SpectroscopyStep0");
            QCOMPARE(stack->currentWidget(), spec);
            QCOMPARE(tabs->currentIndex(), 1);
            QCOMPARE(window.currentData().values, pixels);
            QCOMPARE(window.openedFiles().size(), 1);
            QVERIFY(!browser->isVisible());
            spec->selectStep(0);
            spec->findChild<QPushButton *>("EditSpectrumRoi")->click();
            QCOMPARE(stack->currentWidget(), editor);
            checkProjectBar(window, true);
            editor->findChild<QTableWidget *>("CrystalRoiTable")->selectRow(0);
            editor->findChild<QPushButton *>("InvalidateCrystalRoi")->click();
            QCOMPARE(editor->rois().items().at(0).state, RoiState::Invalid);
            edited = editor->sampleState();
            QTest::keyClick(editor, Qt::Key_S, Qt::ControlModifier);
            QTRY_COMPARE(SampleStore::Book::open(project).workspace["active_module"].toString(), QString("roi"));
            const auto book = SampleStore::Book::open(project);
            QCOMPARE(book.workspace["roi_origin"].toString(), QString("spectroscopy"));
            QCOMPARE(QFileInfo(book.workspace["active_roi"].toString()).canonicalFilePath(),
                     QFileInfo(reference).canonicalFilePath());
            QCOMPARE(book.samples.first().state["roi"].toArray().count(), 1);
            QCOMPARE(stack->currentWidget(), editor);
            QVERIFY(window.close());
        }
        MainWindow again;
        again.show();
        QVERIFY2(again.openSession(project), qPrintable(again.sessionError()));
        auto *stack = again.findChild<QStackedWidget *>("ProcessingWorkspaces");
        auto *editor = qobject_cast<RoiDialog *>(stack->currentWidget());
        QVERIFY(editor && !editor->isWindow());
        QTRY_VERIFY(editor->imagesReady());
        checkProjectBar(again, true);
        QCOMPARE(editor->sampleState(), edited);
        QCOMPARE(editor->rois().items().at(0).state, RoiState::Invalid);
        auto *back = again.findChild<QToolButton *>("ReturnToAnalysis");
        QVERIFY(back && back->isVisible());
        back->click();
        auto *spec = qobject_cast<SpectroscopyDialog *>(stack->currentWidget());
        QVERIFY(spec && !spec->isWindow() && spec->isVisible());
        checkProjectBar(again, false);
        QCOMPARE(spec->findChild<QLineEdit *>("ElasticFile")->text(), reference);
        QCOMPARE(spec->findChild<QListWidget *>("XrsFiles")->count(), 1);
        again.findChild<QToolButton *>("BackToBrowser")->click();
        QTRY_VERIFY(!again.isReading());
        QCOMPARE(again.currentFile(), QFileInfo(scan).canonicalFilePath());
        QCOMPARE(again.currentData().starts.value(0), quint64(5));
        QVERIFY(!QApplication::activeModalWidget());
    }

    void defaultFoilIsShared() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        QSettings settings;
        const QString key = "workspace/root";
        const auto previous = settings.value(key);
        const auto restore = qScopeGuard([&] { settings.setValue(key, previous); });
        WorkspacePaths::setRoot(temp.path());
        MainWindow window;
        QVERIFY(window.saveProjectAs(temp.filePath("foil.xri")));
        const QDir workspace(WorkspacePaths::root());
        QVERIFY(workspace.mkpath("Data/kapton"));
        QFile foil(workspace.filePath("Data/kapton/target_kapton_55.nxs"));
        QVERIFY(foil.open(QIODevice::WriteOnly));
        foil.close();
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
        QPointer<QFileDialog> activePicker;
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
                    selectDialogFile(picker, activePicker, QFileInfo(source).fileName());
                else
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
        auto scan = realElasticScan(grid);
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
            capture(QString("spectrum%1").arg(i), window);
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
            capture(QString("imaging%1").arg(i), window);
        }
        window.openBondImaging();
        capture("ixs-contrast", window);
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
        QCOMPARE(labels, QStringList({QString::fromUtf8("项目"), QString::fromUtf8("文件"), "ROI", QString::fromUtf8("分析"),
                                      QString::fromUtf8("工具"), QString::fromUtf8("语言"),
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

        QCOMPARE(stack->currentWidget(), browser);
        auto *spectrum = window.openSpectroscopy();
        QCOMPARE(stack->currentWidget(), spectrum);
        QVERIFY(!tree->isVisible() && spectrum->isVisible());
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
        auto scan = realElasticScan(grid);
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
        const QString manifest = "sample.xri";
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
            auto *save = window.findChild<QAction *>("SaveSession");
            QVERIFY(save);
            chooseWorkflowFile(save, source.filePath(manifest));
            QVERIFY(QFileInfo::exists(source.filePath(manifest)));
        }
        QVERIFY(!QDir(source.filePath("samples")).exists());
        QVERIFY(moved.mkpath("sample.data"));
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
        QPointer<QFileDialog> activePicker;
        connect(&respond, &QTimer::timeout, &reopened, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            if (deadline.hasExpired(7000)) {
                dialog->reject();
            } else if (auto *picker = qobject_cast<QFileDialog *>(dialog)) {
                selectDialogFile(picker, activePicker, reportedInvalid ? manifest : unrelated, moved.path());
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
        QCOMPARE(WorkspacePaths::root(), moved.filePath("sample.data"));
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
    void embeddedProgress() {
        MainWindow window;
        auto *spec = window.openSpectroscopy();
        window.activateWindow();
        QTRY_VERIFY(window.isActiveWindow());
        auto *stack = window.findChild<QStackedWidget *>("ProcessingWorkspaces");
        auto *focus = spec->findChild<QLineEdit *>("ElasticFile");
        focus->setFocus();
        QTRY_VERIFY(focus->hasFocus());
        WorkflowUi::InlineProgress task(spec, "Import", 3, "Cancel");
        bool seen = false;
        connect(task.cancel, &QPushButton::clicked, &task, [&] {
            seen = true;
            task.finish();
        });
        QTimer::singleShot(0, &task, [&] {
            QVERIFY(!task.isWindow() && task.window() == &window && task.isVisible());
            QVERIFY(!QApplication::activeModalWidget());
            window.resize(1000, 640);
            QCOMPARE(task.geometry(), window.rect());
            const auto folder = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
            if (!folder.isEmpty())
                QVERIFY(window.grab().save(QDir(folder).filePath("progress.png")));
            QTest::keyClick(&task, Qt::Key_W, Qt::ControlModifier);
            QVERIFY(!window.findChild<QToolButton *>("BackToBrowser")->isDown());
            QTest::keyClick(&task, Qt::Key_Escape);
        });
        QTimer::singleShot(2000, &task, &WorkflowUi::InlineProgress::finish);
        task.run();
        QVERIFY(seen && !task.isVisible() && window.acceptDrops());
        QVERIFY(focus->hasFocus());
        QCOMPARE(stack->currentWidget(), spec);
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
        // Small local files can finish before the first timer tick. Observe the actual
        // show event and all subsequent progress signals, including the very first one.
        struct ImportProgressObserver final : QObject {
            int initial = -1, maximum = -1;
            bool shown = false, embedded = false;
            QVector<int> steps;
            bool eventFilter(QObject *object, QEvent *event) override {
                if (event->type() != QEvent::Show || shown)
                    return false;
                auto *bar = qobject_cast<QProgressBar *>(object);
                if (!bar || bar->objectName() != "DataImportProgress")
                    return false;
                shown = bar->isVisible();
                embedded = qobject_cast<MainWindow *>(bar->window()) && !QApplication::activeModalWidget();
                initial = bar->value();
                maximum = bar->maximum();
                connect(bar, &QProgressBar::valueChanged, this, [this](int value) { steps.append(value); });
                return false;
            }
        } progress;
        qApp->installEventFilter(&progress);
        int found = 0, afterShift = 0, afterCtrl = 0;
        QString nestedDirectory;
        connect(&respond, &QTimer::timeout, &window, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            if (deadline.hasExpired(5000)) {
                dialog->reject();
                return;
            }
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
        QVERIFY(progress.shown && progress.embedded);
        QCOMPARE(progress.initial, 0);
        QCOMPARE(progress.maximum, afterCtrl);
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
        depthReport->click();
        auto *review = dialog->currentDetail();
        QVERIFY(review && review->objectName() == "DepthReview");
        QVERIFY(review->isVisible() && !review->isWindow() && !QApplication::activeModalWidget());
        QCOMPARE(review->window(), &window);
        window.openSpectroscopy();
        QVERIFY(!review->isVisible());
        QCOMPARE(window.openImaging(), dialog);
        QCOMPARE(dialog->currentDetail(), review);
        window.findChild<QToolButton *>("ReturnToAnalysis")->click();
        QVERIFY(!dialog->currentDetail() && depthReport->isEnabled());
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
        {
            ImagingDialog recovered(QString{});
            recovered.restoreProjectState(dialog->projectState());
            auto *copy = recovered.findChild<BondFigures *>("ImagingModel");
            QVERIFY(copy && copy->hasMesh());
            QVERIFY(!recovered.findChild<QCheckBox *>("ImagingModelShowAxes")->isChecked());
            QCOMPARE(copy->surfaces().front().size(), model->surfaces().front().size());
            QCOMPARE(copy->rotationFrames(QSize(160, 160))(0.), fullExport);
        }
        meshAxes->setChecked(true);
        QVERIFY(depth->isVisible() && saveGif->isEnabled());

        const auto gifBase = temp.filePath(QStringLiteral("模型旋转"));
        auto *period = dialog->findChild<QDoubleSpinBox *>("ImagingRotationPeriod");
        QVERIFY(period && period->isVisible());
        QCOMPARE(period->value(), 6.);
        period->setValue(2.5);
        chooseWorkflowFile(saveGif, gifBase);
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
        period->setValue(6.);
        chooseWorkflowFile(saveGif, canceledGif);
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
        view->click();
        auto *report = dialog.currentDetail();
        QVERIFY(report && !report->isWindow() && report->isVisible() && !QApplication::activeModalWidget());
        auto table = report->findChild<QTableWidget *>();
        auto plot = report->findChild<ScientificPlot *>();
        QVERIFY(table && table->rowCount() == 8 && plot && !plot->data().values.isEmpty());
        report->findChild<QComboBox *>()->setCurrentIndex(1);
        emit table->cellClicked(2, 0);
        QCOMPARE(report->findChildren<QComboBox *>().at(1)->currentIndex(), 4);
        report->accept();
        QVERIFY(!dialog.currentDetail());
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
            show->click();
            {
                auto *report = dialog.currentDetail();
                QVERIFY(report && !report->isWindow() && !QApplication::activeModalWidget());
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
            }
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
        auto file = realElasticScan(qEnvironmentVariable("XRI_TEST_FILE"));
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
            QElapsedTimer elapsed;
            elapsed.start();
            const auto saved = dialog.sampleState();
            const auto packing = elapsed.restart();
            SpectroscopyDialog restored;
            restored.restoreSampleState("Carbon", saved);
            qInfo() << "Real scan session pack/restore (ms)" << packing << elapsed.elapsed()
                    << "bytes" << QJsonDocument(saved).toJson(QJsonDocument::Compact).size();
            QVERIFY(restored.hasCalibration() && restored.hasScans());
            QCOMPARE(restored.findChild<QComboBox *>("ExtractedXrsScan")->currentIndex(), scan->currentIndex());
            const auto recovered = restored.findChild<SpectrumPlot *>("I0Spectrum")->curves();
            QCOMPARE(recovered.size(), 3);
            QCOMPARE(recovered[2].x, plot->curves()[2].x);
            QCOMPARE(recovered[1].y, plot->curves()[1].y);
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
        int revisedCount = 0;
        open->click();
        {
            auto *dialog = qobject_cast<SpectralMaskDialog *>(workbench.currentDetail());
            QVERIFY(dialog && !dialog->isWindow() && dialog->isVisible() && !QApplication::activeModalWidget());
            QCOMPARE(dialog->window(), &window);
            QVERIFY(!pages->isVisible());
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
            window.openImaging();
            QVERIFY(!dialog->isVisible());
            QCOMPARE(window.openSpectroscopy(), &workbench);
            QCOMPARE(workbench.currentDetail(), dialog);
            QVERIFY(dialog->isVisible() && !dialog->isWindow());
            QCOMPARE(threshold->value(), .15);
            QCOMPARE(dialog->selection().pixels, draft.pixels);
            window.activateWindow();
            QTRY_VERIFY(window.isActiveWindow());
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
                QVERIFY(window.grab().save(directory + "/crystal-navigation.png"));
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
        }
        QVERIFY(!workbench.currentDetail() && pages->isVisible());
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
        open->click();
        {
            auto *dialog = qobject_cast<SpectralMaskDialog *>(workbench.currentDetail());
            QVERIFY(dialog && dialog->isVisible());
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
            window.findChild<QToolButton *>("ReturnToAnalysis")->click();
        }
        QVERIFY(!workbench.currentDetail() && workbench.hasCalibration());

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
    void airImageWorkflow() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        // Only raw detector stacks. No monitor, energies, elastic scan or ROI list.
        const auto create = [&](const QString &name, double level) {
            const auto path = tmp.filePath(name + ".nxs");
            const hid_t f = H5Fcreate(path.toUtf8().constData(), H5F_ACC_EXCL, H5P_DEFAULT, H5P_DEFAULT);
            if (f < 0)
                return QString{};
            QVector<double> raw;
            for (int k = 0; k < 8; ++k)
                for (int y = 0; y < 80; ++y)
                    for (int x = 0; x < 120; ++x) {
                        const int dx = x - 44, dy = y - 29;
                        raw.append(level + k + .05 * x + .1 * y + 42. * std::exp(-(dx * dx + dy * dy) / 8.));
                    }
            SpectrumFixture::dataset(f, "/entry/data/D_MINIPIX", {8, 80, 120}, raw);
            SpectrumFixture::dataset(f, "/entry/data/D_LAMBDA", {8, 40, 60}, QVector<double>(8 * 40 * 60, 5.));
            H5Fclose(f);
            return QFileInfo(path).canonicalFilePath();
        };
        const auto a = create("001", 20.), b = create("002", 50.);
        QVERIFY(!a.isEmpty() && !b.isEmpty());
        const auto project = tmp.filePath("Detector.xri");
        const auto digest = [](const QString &file) {
            QFile in(file);
            return in.open(QIODevice::ReadOnly) ? QCryptographicHash::hash(in.readAll(), QCryptographicHash::Sha256)
                                                : QByteArray{};
        };
        const auto before = digest(a);
        QVERIFY(!before.isEmpty());
        {
            MainWindow host;
            host.resize(920, 650);
            host.show();
            auto *action = host.findChild<QAction *>("OpenAirBackground");
            QVERIFY(action && action->isEnabled());
            action->trigger();
            auto *tool = host.findChild<AirImageWorkspace *>();
            QVERIFY(tool && tool->isVisible() && !tool->isWindow() && tool->window() == &host);
            QVERIFY(!host.findChild<SpectroscopyDialog *>());
            QVERIFY(!host.findChild<AirBackgroundPanel *>());
            auto *browse = tool->findChild<QPushButton *>("AirImageBrowse");
            auto *save = tool->findChild<QPushButton *>("AirImageExport");
            QVERIFY(browse && browse->isEnabled() && save && !save->isEnabled());
            chooseWorkflowFile(browse, a);
            QTRY_VERIFY_WITH_TIMEOUT(!tool->isBusy() && tool->frame(), 10000);
            QVERIFY(tool->isVisible() && save->isEnabled());
            QCOMPARE(tool->source(), a);
            QCOMPARE(host.openedFiles().size(), 1);
            QCOMPARE(tool->frame()->detector(), "MINIPIX");
            QCOMPARE(tool->frame()->raw.summedFrames, 8ULL);
            QCOMPARE(tool->frame()->field.spots.size(), size_t(1));
            QCOMPARE(tool->frame()->field.width, 120);
            QCOMPARE(tool->frame()->field.height, 80);
            auto *canvas = tool->findChild<AirImageView *>();
            QVERIFY(canvas && canvas->isVisible());
            canvas->grab();
            hoverPoint(canvas, canvas->rect().center());
            QVERIFY(tool->findChild<QLabel *>("AirImageFooter")->text().contains(QStringLiteral("净计数")));
            auto *mode = tool->findChild<QComboBox *>("AirImageMode");
            auto *mark = tool->findChild<QCheckBox *>("AirImageMarkers");
            for (int j = 0; j <= AirImageView::Mask; ++j) {
                mode->setCurrentIndex(j);
                QVERIFY(!canvas->grab().isNull());
            }
            mark->setChecked(true);
            mode->setCurrentIndex(AirImageView::Signed);
            tool->findChild<QCheckBox *>("AirImageAllFrames")->setChecked(false);
            auto *first = tool->findChild<QSpinBox *>("AirImageFirst");
            auto *last = tool->findChild<QSpinBox *>("AirImageLast");
            first->setValue(4);
            last->setValue(2);
            QVERIFY(!tool->frame() && !save->isEnabled());
            tool->calculate();
            QVERIFY(!tool->isBusy() && !tool->frame());
            first->setValue(1);
            auto *radius = tool->findChild<QSpinBox *>("AirImageRadius");
            radius->setValue(18);
            tool->calculate();
            QVERIFY(tool->isBusy() && !save->isEnabled());
            tool->cancel();
            QTRY_VERIFY_WITH_TIMEOUT(!tool->isBusy(), 10000);
            QVERIFY(!tool->frame() && !save->isEnabled());
            tool->calculate();
            QTRY_VERIFY_WITH_TIMEOUT(!tool->isBusy() && tool->frame(), 10000);
            const auto data = tool->frame();
            QCOMPARE(data->first(), 1);
            QCOMPARE(data->last(), 2);
            QCOMPARE(data->raw.summedFrames, 2ULL);
            QCOMPARE(data->raw.values.first(), 43.);
            const auto out = tmp.filePath("result");
            data->save(out, AirImageView::report({data}));
            QVERIFY(!QImage(out + "/comparison.png").isNull());
            QVERIFY(QFileInfo::exists(out + "/candidates.csv"));
            QVERIFY(QFileInfo::exists(out + "/parameters.json"));
            QVERIFY(QFileInfo::exists(out + "/run.json"));
            {
                ImagingH5 h5(out + "/air_image.h5");
                QVector<quint64> shape;
                const auto raw = h5.read("/raw_sum", &shape), bg = h5.read("/estimated_background"),
                           net = h5.read("/net_counts"), display = h5.read("/smoothed_preview");
                QCOMPARE(shape, QVector<quint64>({80, 120}));
                QCOMPARE(raw, data->raw.values);
                QCOMPARE(net.size(), raw.size());
                QVERIFY(h5.contains("/excluded_from_fit") && h5.contains("/invalid_pixels"));
                QVERIFY(net != display);
                QVERIFY(*std::min_element(net.begin(), net.end()) < 0.);
                for (int i = 0; i < net.size(); ++i)
                    QCOMPARE(net[i], raw[i] - bg[i]);
            }
            host.findChild<QAction *>("WorkbenchShortcuts")->trigger();
            auto *guide = host.findChild<QDialog *>("InteractionGuide");
            QVERIFY(guide);
            QCOMPARE(guide->findChild<QTabWidget *>("GuidePages")->currentIndex(),
                     int(WorkflowUi::GuidePage::AirScattering));
            guide->close();
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QVERIFY(host.addSample("Second"));
            auto *second = qobject_cast<AirImageWorkspace *>(
                host.findChild<QStackedWidget *>("ProcessingWorkspaces")->currentWidget());
            QVERIFY(second && second != tool && second->source().isEmpty());
            QCOMPARE(second->findChild<QComboBox *>("AirImageSource")->count(), 1);
            chooseWorkflowFile(second->findChild<QPushButton *>("AirImageBrowse"), b);
            QTRY_VERIFY_WITH_TIMEOUT(!second->isBusy() && second->frame(), 10000);
            QCOMPARE(second->frame()->first(), 0);
            QCOMPARE(second->frame()->raw.summedFrames, 8ULL);
            QCOMPARE(second->frame()->parameters.radius, 24);
            QVERIFY(host.selectSample(0));
            QVERIFY(tool->isVisible() && tool->frame() == data);
            QVERIFY2(host.saveProjectAs(project), qPrintable(host.sessionError()));
            QVERIFY(!host.findChild<SpectroscopyDialog *>());
        }
        const auto book = SampleStore::Book::open(project);
        QCOMPARE(book.workspace["active_module"].toString(), "air_image");
        QVERIFY(book.logText().contains("MINIPIX"));
        QCOMPARE(book.samples.size(), 2);
        for (const auto &sample : book.samples) {
            QVERIFY(!sample.state.contains("spectroscopy"));
            QVERIFY(sample.state.contains("air_image"));
        }
        MainWindow reopened;
        reopened.show();
        QVERIFY2(reopened.openSession(project), qPrintable(reopened.sessionError()));
        auto *tool = reopened.findChild<AirImageWorkspace *>();
        QVERIFY(tool && tool->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(!tool->isBusy() && tool->frame(), 10000);
        QCOMPARE(tool->source(), a);
        QCOMPARE(tool->frame()->first(), 1);
        QCOMPARE(tool->frame()->last(), 2);
        QCOMPARE(tool->frame()->parameters.radius, 18);
        QCOMPARE(tool->state()["view"].toInt(), int(AirImageView::Signed));
        QVERIFY(tool->state()["markers"].toBool());
        QVERIFY(!reopened.findChild<SpectroscopyDialog *>());
        QVERIFY(reopened.selectSample(1));
        auto *other = qobject_cast<AirImageWorkspace *>(
            reopened.findChild<QStackedWidget *>("ProcessingWorkspaces")->currentWidget());
        QVERIFY(other && other != tool);
        QTRY_VERIFY_WITH_TIMEOUT(!other->isBusy() && other->frame(), 10000);
        QCOMPARE(other->source(), b);
        QCOMPARE(other->frame()->parameters.radius, 24);
        QCOMPARE(digest(a), before);
    }

    void airImageBrowserRange() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const auto path = SpectrumFixture::create(tmp.path(), false, false, false);
        MainWindow host;
        host.show();
        host.openFiles({path});
        host.selectPath("/entry/data/D_LAMBDA");
        host.setFrameSum({3, 19});
        auto *tool = host.openAirBackground();
        QTRY_VERIFY_WITH_TIMEOUT(!tool->isBusy() && tool->frame() && !host.isReading(), 10000);
        QCOMPARE(tool->frame()->detector(), "LAMBDA");
        QCOMPARE(tool->frame()->first(), 3);
        QCOMPARE(tool->frame()->last(), 19);
        QCOMPARE(tool->frame()->raw.values, host.currentData().values);
        tool->findChild<QComboBox *>("AirImageDetector")->setCurrentText("MINIPIX");
        QTRY_VERIFY_WITH_TIMEOUT(!tool->isBusy() && tool->frame(), 10000);
        QCOMPARE(tool->frame()->detector(), "MINIPIX");
        QCOMPARE(tool->frame()->raw.summedFrames, 17ULL);
        QVERIFY(!host.findChild<SpectroscopyDialog *>());
        const auto missing = tmp.filePath("gone.nxs");
        tool->setSources({missing}, missing);
        QVERIFY(!tool->isBusy() && !tool->frame());
        QVERIFY(!tool->findChild<QPushButton *>("AirImageExport")->isEnabled());
        QVERIFY(tool->findChild<QLabel *>("AirImageMessage")->text().contains("gone.nxs"));
    }

    void airImageFrameMethods() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const auto file = tmp.filePath("raw.nxs");
        constexpr int w = 72, h = 48;
        {
            ImagingH5 f(file, true);
            QVector<double> frames(4 * w * h);
            for (int i = 0; i < w * h; ++i) {
                frames[i] = 100.;
                frames[w * h + i] = (i % 2) * 2.;
                frames[2 * w * h + i] = 2. - frames[w * h + i];
                frames[3 * w * h + i] = 200.;
            }
            f.write("/entry/data/D_MINIPIX", {4, h, w}, frames.constData());
        }
        AirImageWorkspace tool;
        tool.resize(960, 630);
        tool.show();
        tool.setSources({file}, file, "MINIPIX", FrameRange{1, 2});
        QTRY_VERIFY_WITH_TIMEOUT(!tool.isBusy() && tool.frame(), 10000);
        auto *method = tool.findChild<QComboBox *>("AirImageMethod");
        QVERIFY(method && method->count() == 4);
        const auto legacy = tool.state();
        method->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(!tool.isBusy() && tool.frame(), 10000);
        const auto direct = tool.frame();
        QVERIFY(direct->unchanged());
        QCOMPARE(direct->flatFrames(), 2);
        QCOMPARE(direct->field.frames.at(0).index, std::uint64_t(1));
        QCOMPARE(direct->field.frames.at(1).index, std::uint64_t(2));
        QCOMPARE(direct->raw.sum, double(2 * w * h));
        QVERIFY(tool.findChild<QLabel *>("AirImageSummary")->text().contains(QStringLiteral("暗通道")));
        QVERIFY(!tool.findChild<QSpinBox *>("AirImageRadius")->isVisible());
        direct->save(tmp.filePath("direct"), AirImageView::report({direct}));
        {
            ImagingH5 h5(tmp.filePath("direct/air_image.h5"));
            QCOMPARE(h5.read("/net_counts"), direct->raw.values);
            QCOMPARE(h5.read("/radiance_sum"), direct->raw.values);
        }
        method->setCurrentIndex(2);
        QTRY_VERIFY_WITH_TIMEOUT(!tool.isBusy() && tool.frame(), 10000);
        QVERIFY(!tool.frame()->unchanged());
        const auto saved = tool.state();
        QCOMPARE(saved["method"].toString(), QString("frame_dcp_rate_v1"));
        const auto net = tool.frame()->field.net;
        QVERIFY(std::abs(net.front()) < .2);
        tool.frame()->save(tmp.filePath("low"), AirImageView::report({tool.frame()}));
        QFile csv(tmp.filePath("low/frames.csv"));
        QVERIFY(csv.open(QIODevice::ReadOnly));
        const auto lines = csv.readAll().trimmed().split('\n');
        QCOMPARE(lines.size(), 3);
        QVERIFY(lines[1].startsWith("1,") && lines[2].startsWith("2,"));
        auto old = legacy;
        old.remove("method");
        tool.restoreState(old, {file});
        QTRY_VERIFY_WITH_TIMEOUT(!tool.isBusy() && tool.frame(), 10000);
        QCOMPARE(method->currentIndex(), 0);
        QVERIFY(tool.findChild<QSpinBox *>("AirImageRadius")->isVisible());
        tool.restoreState(saved, {file});
        QTRY_VERIFY_WITH_TIMEOUT(!tool.isBusy() && tool.frame(), 10000);
        QCOMPARE(method->currentIndex(), 2);
        QVERIFY(net == tool.frame()->field.net);
        method->setCurrentIndex(1);
        tool.cancel();
        QTRY_VERIFY_WITH_TIMEOUT(!tool.isBusy(), 10000);
        QVERIFY(!tool.frame());
    }

    void learnedAirImageWorkflow() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        constexpr int w = 64, h = 48, n = w * h;
        const auto scan = tmp.filePath("test.nxs"), grid = tmp.filePath("motion.nxs");
        QVector<double> frames(3 * n), move(18 * n), energies, positions;
        for (int k = 0; k < 18; ++k) {
            positions.append(double(k / 2));
            energies.append(9.685 + .0004 * (k % 2));
            for (int p = 0; p < n; ++p) {
                const auto base = 5. + .5 * (p % w) + (p / w == 20 ? 50. : 0.);
                const int x = p % w, y = p / w;
                move[k * n + p] = base + (x == 6 * (k / 2) && y == 20 ? 300. : 0.);
                if (k < 2)
                    frames[(1 + k) * n + p] =
                        base + ((x - 28) * (x - 28) + (y - 20) * (y - 20) < 9 ? 1022. - base : 0.);
            }
        }
        {
            ImagingH5 f(scan, true), training(grid, true);
            f.write("/entry/data/D_MINIPIX", {3, h, w}, frames.constData());
            const double e[]{9.684, 9.685, 9.686};
            f.write("/entry/instrument/M_DCM_B5Energy", {3}, e);
            training.write("/entry/data/D_MINIPIX", {18, h, w}, move.constData());
            training.write("/entry/instrument/M_DCM_B5Energy_setpoint", {18}, energies.constData());
            training.write("/entry/instrument/M_Stage_X_setpoint", {18}, positions.constData());
        }
        AirImageWorkspace page;
        page.resize(1050, 670);
        page.show();
        page.setSources({scan}, scan, "MINIPIX", FrameRange{1, 2});
        QTRY_VERIFY_WITH_TIMEOUT(!page.isBusy() && page.frame(), 10000);
        auto *method = page.findChild<QComboBox *>("AirImageMethod");
        method->setCurrentIndex(method->findData("frame_masked_ridge_v1"));
        QTRY_VERIFY_WITH_TIMEOUT(!page.isBusy() && page.frame(), 10000);
        QVERIFY(page.frame()->learning && !page.frame()->library);
        auto *select = page.findChild<QPushButton *>("AirImageTraining");
        QVERIFY(select && select->isVisible());
        chooseWorkflowFile(select, grid);
        QTRY_VERIFY_WITH_TIMEOUT(!page.isBusy() && page.frame(), 10000);
        const auto result = page.frame();
        QVERIFY(result->library && result->learning);
        QCOMPARE(result->learning->matchedFrames, 1);
        QCOMPARE(result->learning->clippedReadings, std::uint64_t(50));
        QCOMPARE(result->learning->clippedHits[20 * w + 28], 2u);
        QCOMPARE(result->field.frames[0].index, std::uint64_t(1));
        const auto state = page.state();
        QCOMPARE(state["training"].toObject()["source_path"].toString(), grid);
        const auto run = tmp.filePath("ml-test");
        result->save(run, AirImageView::report({result}));
        {
            ImagingH5 h5(run + "/air_image.h5");
            QVector<quint64> dims;
            const auto net = h5.read("/net_frames", &dims), bg = h5.read("/background_frames");
            QCOMPARE(dims, (QVector<quint64>{2, h, w}));
            for (int i = 0; i < 2 * n; ++i)
                QVERIFY(std::abs(net[i] + bg[i] - frames[n + i]) < 1.e-10);
            QCOMPARE(h5.read("/training_energy_ev").size(), 2);
            QCOMPARE(h5.read("/stationary_templates").size(), 2 * n);
            QCOMPARE(h5.read("/suspected_clipped_hits").at(20 * w + 28), 2.);
            QCOMPARE(h5.read("/excluded_from_fit").at(20 * w + 28), 1.);
            QCOMPARE(h5.read("/regression_weights").size(), 2 * 3 * int(AirImage::AirWeights{}.size()));
            QCOMPARE(h5.read("/localization_input").size(), n);
            QVERIFY(!h5.contains("/radiance_sum"));
        }
        page.findChild<QPushButton *>("AirImageTrainingClear")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!page.isBusy() && page.frame(), 10000);
        QVERIFY(!page.frame()->library && !page.state().contains("training"));
        page.restoreState(state, {scan});
        QTRY_VERIFY_WITH_TIMEOUT(!page.isBusy() && page.frame(), 10000);
        QVERIFY(page.frame()->library && page.frame()->field.net == result->field.net);
        page.findChild<QSpinBox *>("AirImageGuard")->setValue(7);
        QVERIFY(!page.frame() && !page.findChild<QPushButton *>("AirImageExport")->isEnabled());
        std::atomic_bool stop{false};
        QVERIFY_EXCEPTION_THROWN(
            AirImageData::read(scan, "MINIPIX", {}, result->parameters, stop, nullptr, scan),
            std::invalid_argument);
    }

    void airImageEmptyProject() {
        MainWindow host;
        host.show();
        auto *tool = host.openAirBackground();
        QVERIFY(tool && tool->source().isEmpty());
        QVERIFY(host.addSample("Field"));
        QCOMPARE(host.findChild<QComboBox *>("ActiveSample")->count(), 1);
        QCOMPARE(host.currentSampleName(), "Field");
        QVERIFY(host.findChild<AirImageWorkspace *>()->isVisible());
        QVERIFY(!host.findChild<SpectroscopyDialog *>());
    }

    void airToolProject() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto example = qEnvironmentVariable("XRI_AIR_DEMO_DIRECTORY");
        const QDir dir(example.isEmpty() ? temp.path() : example);
        QVERIFY(example.isEmpty() || !dir.exists());
        const auto data = dir.filePath("Data");
        const auto project = dir.filePath("AirLab.xri");
        QVERIFY(QDir().mkpath(data));
        const auto elastic = AirFixture::create(data, AirFixture::Elastic);
        const auto scan = AirFixture::create(data, AirFixture::Sample);
        const auto blank = AirFixture::create(data, AirFixture::Blank);
        QVector<double> net;
        {
            MainWindow window;
            window.show();
            QVERIFY(window.addSample(QStringLiteral("模拟空气散射")));
            auto *tool = window.openSpectralAir();
            auto *setup = tool->findChild<QPushButton *>("AirSetupMeasurement");
            auto *mode = tool->findChild<QComboBox *>("AirMode");
            QVERIFY(setup && setup->isVisible() && mode && !mode->isVisible());
            setup->click();
            auto *spec = window.findChild<SpectroscopyDialog *>();
            QVERIFY(spec && spec->isVisible() && !tool->isVisible());
            QCOMPARE(spec->findChild<QTabWidget *>("SpectroscopySteps")->currentIndex(), 0);
            spec->findChild<QLineEdit *>("ElasticFile")->setText(elastic);
            QVERIFY(spec->loadRois(dir.filePath("Data/air.roi.json")));
            QVERIFY(spec->addEdgeGroup("O", "K"));
            spec->addScans({scan});
            spec->findChild<QComboBox *>("ElasticFitModel")->setCurrentIndex(1);
            QCOMPARE(window.openSpectralAir(), tool);
            auto *apply = tool->findChild<QPushButton *>("ApplyAirBackground");
            auto *cancel = tool->findChild<QPushButton *>("CancelAirCalculation");
            QVERIFY(apply->isVisible() && !setup->isVisible());
            apply->click();
            QTRY_VERIFY_WITH_TIMEOUT(!spec->isBusy(), 10000);
            QVERIFY2(spec->hasCalibration(), qPrintable(spec->statusText()));
            mode->setCurrentIndex(int(AirMode::Blank));
            tool->findChild<QLineEdit *>("AirBlankFile")->setText(blank);
            mode->setCurrentIndex(int(AirMode::DarkNmf));
            apply->click();
            QVERIFY(cancel->isVisible() && spec->isBusy());
            cancel->click();
            QTRY_VERIFY_WITH_TIMEOUT(!spec->isBusy(), 10000);
            QVERIFY(spec->hasCalibration() && !spec->hasScans() && !cancel->isVisible());
            apply->click();
            QTRY_VERIFY_WITH_TIMEOUT(!spec->isBusy(), 10000);
            QVERIFY2(spec->hasScans(), qPrintable(spec->statusText()));
            tool->findChild<QComboBox *>("AirCrystal")->setCurrentIndex(60);
            QCOMPARE(spec->findChild<QComboBox *>("XrsCrystal")->currentIndex(), 60);
            auto *plot = tool->findChild<SpectrumPlot *>("AirSpectrum");
            QCOMPARE(plot->curves().size(), 3);
            net = plot->curves().back().y;
            QVERIFY(net.at(10) < 0.);
            QVERIFY2(window.saveProjectAs(project), qPrintable(window.sessionError()));
            QCOMPARE(SampleStore::Book::open(project).workspace["active_module"].toString(), "air_background");
        }
        MainWindow reopened;
        reopened.resize(920, 600);
        reopened.show();
        QVERIFY2(reopened.openSession(project), qPrintable(reopened.sessionError()));
        auto *stack = reopened.findChild<QStackedWidget *>("ProcessingWorkspaces");
        auto *tool = qobject_cast<AirBackgroundPanel *>(stack->currentWidget());
        QVERIFY(tool && tool->isVisible() && !tool->isWindow());
        auto *spec = reopened.findChild<SpectroscopyDialog *>();
        QVERIFY(spec && spec->hasScans() && !spec->isVisible());
        auto *plot = tool->findChild<SpectrumPlot *>("AirSpectrum");
        QCOMPARE(tool->findChild<QComboBox *>("AirCrystal")->currentIndex(), 60);
        QCOMPARE(tool->settings().mode, AirMode::DarkNmf);
        QCOMPARE(tool->settings().blankFile, blank);
        QCOMPARE(plot->curves().size(), 3);
        QCOMPARE(plot->curves().back().y, net);
        auto *refs = tool->findChild<QPushButton *>("AirReferences");
        QVERIFY(refs->isEnabled());
        refs->click();
        QVERIFY(tool->findChild<QWidget *>("AirReferenceView")->isVisible());
        refs->click();
        reopened.findChild<QAction *>("WorkbenchShortcuts")->trigger();
        auto *guide = reopened.findChild<QDialog *>("InteractionGuide");
        QVERIFY(guide && guide->isVisible());
        QCOMPARE(guide->findChild<QTabWidget *>("GuidePages")->currentIndex(), int(WorkflowUi::GuidePage::Spectroscopy));
        guide->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        auto *manual = reopened.findChild<QAction *>("SelectCrystalRois");
        QVERIFY(manual->isEnabled());
        manual->trigger();
        auto *editor = qobject_cast<RoiDialog *>(stack->currentWidget());
        QVERIFY(editor && !editor->isWindow());
        QTRY_VERIFY_WITH_TIMEOUT(!editor->isLoading(), 10000);
        auto *back = reopened.findChild<QToolButton *>("ReturnToAnalysis");
        QVERIFY(back && back->isVisible() && back->text().contains(tool->windowTitle()));
        QCOMPARE(back->shortcut(), QKeySequence("Ctrl+W"));
        back->click();
        QCOMPARE(stack->currentWidget(), tool);
        QVERIFY(spec->hasScans());
        QCOMPARE(plot->curves().back().y, net);
        QVERIFY(spec->addEdgeGroup("C", "K"));
        auto *measurement = tool->findChild<QComboBox *>("AirMeasurement");
        QCOMPARE(measurement->currentIndex(), 1);
        QVERIFY(!spec->hasScans() && plot->curves().isEmpty());
        tool->findChild<QComboBox *>("AirMode")->setCurrentIndex(int(AirMode::Off));
        spec->findChild<QLineEdit *>("ElasticFile")->clear();
        QVERIFY(!manual->isEnabled());
        measurement->setCurrentIndex(0);
        emit measurement->activated(0);
        QVERIFY(manual->isEnabled());
        QCOMPARE(tool->settings().mode, AirMode::DarkNmf);
        QCOMPARE(plot->curves().size(), 3);
        QCOMPARE(plot->curves().back().y, net);
        QVERIFY2(reopened.addSample("Other"), qPrintable(reopened.sessionError()));
        auto *other = qobject_cast<AirBackgroundPanel *>(stack->currentWidget());
        QVERIFY(other && other != tool && !tool->isVisible());
        QCOMPARE(other->settings().mode, AirMode::Off);
        QVERIFY(other->findChild<SpectrumPlot *>("AirSpectrum")->curves().isEmpty());
        QVERIFY2(reopened.selectSample(0), qPrintable(reopened.sessionError()));
        QCOMPARE(stack->currentWidget(), tool);
        QCOMPARE(plot->curves().back().y, net);
        reopened.findChild<QToolButton *>("BackToBrowser")->click();
        QVERIFY(!tool->isVisible());
        QCOMPARE(reopened.openSpectralAir(), tool);
        QCOMPARE(plot->curves().back().y, net);
        tool->findChild<QComboBox *>("AirMode")->setCurrentIndex(int(AirMode::Off));
        tool->findChild<QPushButton *>("ApplyAirBackground")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!spec->isBusy(), 10000);
        QVERIFY2(spec->hasScans(), qPrintable(spec->statusText()));
        QCOMPARE(plot->curves().size(), 1);
        QVERIFY(!refs->isVisible());
        QCOMPARE(spec->findChild<SpectrumPlot *>("XrsSpectrum")->curves().size(), 2);
    }

    void airBackgroundWorkflow() {
        QTemporaryDir temp;
        QVERIFY2(temp.isValid(), qPrintable(temp.errorString()));
        const auto elastic = AirFixture::create(temp.path(), AirFixture::Elastic);
        const auto sample = AirFixture::create(temp.path(), AirFixture::Sample);
        const auto blank = AirFixture::create(temp.path(), AirFixture::Blank);
        MainWindow window;
        window.resize(1150, 750);
        window.show();
        window.openFile(elastic);
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        auto &dialog = *window.openSpectroscopy();
        QVERIFY(dialog.loadRois(temp.path() + "/air.roi.json"));
        QVERIFY(dialog.addEdgeGroup("O", "K"));
        dialog.addScans({sample});
        dialog.selectStep(3);
        auto *steps = dialog.findChild<QTabWidget *>("SpectroscopySteps");
        QVERIFY(steps && !steps->widget(3)->findChild<QComboBox *>("AirMode"));
        window.openSpectralAir();
        auto *air = window.findChild<AirBackgroundPanel *>("AirBackgroundWorkspace");
        QVERIFY(air && air->isVisible() && !air->isWindow() && air->window() == &window);
        QVERIFY(!dialog.isVisible() && !dialog.findChild<QComboBox *>("AirMode"));
        auto *apply = air->findChild<QPushButton *>("ApplyAirBackground");
        auto *next = air->findChild<QPushButton *>("AirOpenCombination");
        auto *extracted = dialog.findChild<SpectrumPlot *>("XrsSpectrum");
        auto mode = air->findChild<QComboBox *>("AirMode");
        auto scale = air->findChild<QDoubleSpinBox *>("AirScale");
        auto file = air->findChild<QLineEdit *>("AirBlankFile");
        auto refs = air->findChild<QPushButton *>("AirReferences");
        auto plot = air->findChild<SpectrumPlot *>("AirSpectrum");
        QVERIFY(mode && scale && file && refs && plot && apply && next && extracted);
        QCOMPARE(mode->currentIndex(), 0);
        dialog.findChild<QComboBox *>("ElasticFitModel")->setCurrentIndex(1);
        QVERIFY(apply->isEnabled() && !next->isEnabled());
        apply->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 10000);
        QVERIFY2(dialog.hasCalibration(), qPrintable(dialog.statusText()));
        dialog.selectStep(3);
        mode->setCurrentIndex(1);
        QVERIFY(refs->isVisible() && !refs->isEnabled() && !file->isVisible());
        apply->click();
        QVERIFY(dialog.isBusy() && !mode->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 10000);
        QVERIFY2(dialog.hasScans(), qPrintable(dialog.statusText()));
        QVERIFY(refs->isEnabled());
        QCOMPARE(plot->curves().size(), 3);
        QVERIFY(plot->curves().last().y.at(10) < 0.);
        QCOMPARE(extracted->curves().size(), 2);
        QCOMPARE(extracted->curves().first().name, QStringLiteral("原 ROI"));
        QCOMPARE(extracted->curves().last().name, QStringLiteral("像素掩膜"));
        QVERIFY(air->isVisible() && plot->isVisible() && next->isEnabled());
        next->click();
        QVERIFY(dialog.isVisible() && !air->isVisible());
        QCOMPARE(steps->currentIndex(), 4);
        dialog.runStep(2);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 10000);
        QVERIFY2(dialog.hasResult(), qPrintable(dialog.statusText()));
        auto *combined = dialog.findChild<SpectrumPlot *>("CombinedSpectrum");
        QCOMPARE(combined->curves().size(), 3);
        auto *view = dialog.findChild<QComboBox *>("RawResultSpectrum");
        QCOMPARE(view->currentText(), QStringLiteral("空气扣除对比（总谱）"));
        const auto net = combined->curves().last().y;
        view->setCurrentText(QStringLiteral("总谱"));
        QCOMPARE(combined->curves().size(), 1);
        QCOMPARE(combined->curves().first().y, net);
        QCOMPARE(combined->curves().first().y, dialog.result().total);
        QCOMPARE(dialog.result().airProcessing["method"].toString(), "dark_patch_nmf");
        QVERIFY(dialog.findChild<QLabel *>("AirResultStatus")->isVisible());
        dialog.findChild<QPushButton *>("NextSpectrumStep")->click();
        QVERIFY(
            dialog.findChild<QLabel *>("BackgroundInputInfo")->text().contains(QStringLiteral("逐晶体谱本底")));
        dialog.findChild<QCheckBox *>("EnableBackground_polynomial")->setChecked(false);
        auto useOriginal = dialog.findChild<QPushButton *>("RunMomentumBackground");
        QCOMPARE(useOriginal->text(), QStringLiteral("使用原谱"));
        useOriginal->click();
        const auto curves = dialog.findChild<SpectrumPlot *>("CorrectedCrystalSpectrum")->curves();
        QCOMPARE(curves.size(), 2);
        QCOMPARE(curves.first().y, dialog.result().crystals.at(0));
        dialog.selectStep(3);
        QVERIFY(!mode->isVisible() && !refs->isVisible() && extracted->isVisible());
        window.openSpectralAir();
        QVERIFY(air->isVisible() && mode->isVisible());
        mode->setCurrentIndex(2);
        QVERIFY(dialog.hasCalibration() && !dialog.hasScans() && !dialog.hasResult());
        QVERIFY(file->isVisible() && !refs->isVisible() && plot->curves().isEmpty());
        QVERIFY(!apply->isEnabled());
        file->setText(blank);
        scale->setValue(.95);
        QVERIFY(apply->isEnabled());
        apply->click();
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 10000);
        QVERIFY2(dialog.hasScans(), qPrintable(dialog.statusText()));
        QCOMPARE(plot->curves().size(), 3);
        scale->setValue(.9);
        QVERIFY(!dialog.hasScans());
        const auto config = temp.path() + "/with-air.config.json";
        QVERIFY2(dialog.saveConfiguration(config), qPrintable(dialog.statusText()));
        SpectroscopyDialog restored;
        QVERIFY2(restored.importConfiguration(config), qPrintable(restored.statusText()));
        QCOMPARE(restored.findChild<QComboBox *>("AirMode")->currentIndex(), 2);
        QCOMPARE(restored.findChild<QLineEdit *>("AirBlankFile")->text(), blank);
        QCOMPARE(restored.findChild<QDoubleSpinBox *>("AirScale")->value(), .9);
        QVERIFY(restored.addEdgeGroup("C", "K"));
        QCOMPARE(restored.findChild<QComboBox *>("AirMode")->currentIndex(), 0);
        QVERIFY(restored.findChild<QLineEdit *>("AirBlankFile")->text().isEmpty());
        QFile source(config);
        QVERIFY(source.open(QIODevice::ReadOnly));
        auto doc = QJsonDocument::fromJson(source.readAll()).object();
        auto group = doc["groups"].toArray().first().toObject();
        auto params = group["parameters"].toObject();
        params.remove("save_individual_crystal_text");
        for (const auto &key : params.keys())
            if (key.startsWith("air_"))
                params.remove(key);
        group["parameters"] = params;
        doc["groups"] = QJsonArray{group};
        QFile old(temp.path() + "/without-air.config.json");
        QVERIFY(old.open(QIODevice::WriteOnly));
        old.write(QJsonDocument(doc).toJson());
        old.close();
        QVERIFY2(dialog.importConfiguration(old.fileName()), qPrintable(dialog.statusText()));
        QCOMPARE(mode->currentIndex(), 0);
        QCOMPARE(scale->value(), 1.);
    }

    void airBackgroundMeasurement() {
        const auto config = qEnvironmentVariable("XRI_AIR_CONFIG");
        const auto dir = qEnvironmentVariable("XRI_AIR_SCREENSHOTS");
        if (config.isEmpty() || dir.isEmpty())
            QSKIP("Optional real air-background configuration and output directory");
        QVERIFY(QDir().mkpath(dir));
        MainWindow host;
        host.resize(1340, 800);
        host.show();
        auto &dialog = *host.openSpectroscopy();
        QVERIFY2(dialog.importConfiguration(config), qPrintable(dialog.statusText()));
        auto *tool = host.openSpectralAir();
        auto mode = tool->findChild<QComboBox *>("AirMode");
        mode->setCurrentIndex(1);
        dialog.runStep(0);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 30000);
        QVERIFY2(dialog.hasCalibration(), qPrintable(dialog.statusText()));
        dialog.runStep(1);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 90000);
        QVERIFY2(dialog.hasScans(), qPrintable(dialog.statusText()));
        auto crystal = dialog.findChild<QComboBox *>("XrsCrystal");
        const auto selected = qEnvironmentVariable("XRI_AIR_CRYSTAL");
        if (!selected.isEmpty())
            crystal->setCurrentText(selected);
        QTest::qWait(80);
        QVERIFY(tool->isVisible() && !dialog.isVisible());
        QCOMPARE(tool->findChild<QComboBox *>("AirCrystal")->currentIndex(), crystal->currentIndex());
        QCOMPARE(tool->findChild<SpectrumPlot *>("AirSpectrum")->curves().size(), 3);
        auto *choice = tool->findChild<QComboBox *>("AirScan");
        auto *original = dialog.findChild<QComboBox *>("ExtractedXrsScan");
        if (choice->count() > 1) {
            const int scan = original->currentIndex();
            const int other = (scan + 1) % choice->count();
            choice->setCurrentIndex(other);
            emit choice->activated(other);
            QCOMPARE(original->currentIndex(), other);
            original->setCurrentIndex(scan);
            QCOMPARE(choice->currentIndex(), scan);
        }
        QVERIFY(host.grab().save(dir + "/air-tool.png"));
        host.openSpectroscopy(3);
        QVERIFY(!mode->isVisible());
        QCOMPARE(dialog.findChild<SpectrumPlot *>("XrsSpectrum")->curves().size(), 2);
        QVERIFY(host.grab().save(dir + "/step4.png"));
        QCOMPARE(host.openSpectralAir(), tool);
        auto refs = tool->findChild<QPushButton *>("AirReferences");
        QVERIFY(refs->isEnabled());
        refs->click();
        auto *view = tool->findChild<QWidget *>("AirReferenceView");
        QVERIFY(view && !view->isWindow() && view->isVisible() && !QApplication::activeModalWidget());
        QVERIFY(!dialog.currentDetail() && !tool->findChild<QDialog *>());
        QTest::qWait(50);
        QVERIFY(host.grab().save(dir + "/references.png"));
        refs->click();
        QVERIFY(tool->findChild<SpectrumPlot *>("AirSpectrum")->isVisible());
        host.openSpectroscopy(4);
        dialog.runStep(2);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 30000);
        QVERIFY2(dialog.hasResult(), qPrintable(dialog.statusText()));
        QTest::qWait(80);
        QVERIFY(dialog.grab().save(dir + "/step5.png"));
        QVERIFY(dialog.saveConfiguration(dir + "/air.config.json"));
        const auto &result = dialog.result();
        qInfo() << "Included" << result.included.count(true) << "bins" << result.total.size() << "corrected"
                << result.airProcessing["applied_crystals"].toArray().size();
        QVERIFY2(dialog.saveSpectrumResult(dir + "/stack"), qPrintable(dialog.statusText()));
        const auto air = result.airTotal;
        const auto after = result.total;
        const auto energy = result.energyTransferEv;
        {
            SpectroscopyDialog restored;
            restored.restoreSampleState("Air", dialog.sampleState());
            QVERIFY(restored.hasResult());
            QCOMPARE(restored.result().airProcessing, result.airProcessing);
            QCOMPARE(restored.result().airTotal, air);
            QCOMPARE(restored.result().total, after);
            QCOMPARE(restored.result().energyTransferEv, energy);
        }
        host.openSpectralAir();
        mode->setCurrentIndex(0);
        dialog.runStep(1);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 90000);
        QVERIFY2(dialog.hasScans(), qPrintable(dialog.statusText()));
        dialog.runStep(2);
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isBusy(), 30000);
        QVERIFY2(dialog.hasResult(), qPrintable(dialog.statusText()));
        QCOMPARE(dialog.result().energyTransferEv, energy);
        for (int i = 0; i < energy.size(); ++i)
            QVERIFY(std::abs(dialog.result().total[i] - after[i] - air[i]) <
                    1.e-10 * std::max(1., std::abs(dialog.result().total[i])));
        QVERIFY2(dialog.saveSpectrumResult(dir + "/baseline"), qPrintable(dialog.statusText()));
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
        const auto overviewTotal = curve->curves().first().y;
        rawNext->click();
        QCOMPARE(rawChoice->currentText(), QStringLiteral("总谱"));
        QCOMPARE(curve->curves().size(), 1);
        QCOMPARE(curve->curves().first().x, dialog->result().energyTransferEv);
        QCOMPARE(curve->curves().first().y, overviewTotal);
        QCOMPARE(curve->curves().first().y, dialog->result().total);
        if (const auto shots = qEnvironmentVariable("XRI_MODULE_SHOTS"); !shots.isEmpty()) {
            QTest::qWait(50);
            QVERIFY(window.grab().save(QDir(shots).filePath("raw-total.png")));
        }
        rawNext->click();
        QCOMPARE(rawChoice->currentText(), QStringLiteral("各模组谱"));
        QCOMPARE(curve->curves().size(), dialog->result().modules.size());
        for (const auto &module : curve->curves())
            QCOMPARE(module.y, dialog->result().modules.value(module.name));
        rawNext->click();
        QCOMPARE(rawChoice->currentText(), QStringLiteral("全部单晶体谱"));
        QCOMPARE(curve->curves().size(), 3);
        const auto rawCrystals = curve->curves();
        rawPrevious->click();
        QCOMPARE(rawChoice->currentText(), QStringLiteral("各模组谱"));
        rawChoice->setCurrentIndex(rawChoice->findData("VB"));
        QCOMPARE(curve->curves().size(), 1);
        QCOMPARE(curve->curves().first().y, dialog->result().modules.value("VB"));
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
        auto fitBackground = dialog->findChild<QPushButton *>("RunMomentumBackground");
        auto backgroundInput = dialog->findChild<QLabel *>("BackgroundInputInfo");
        auto backgroundPlot = dialog->findChild<SpectrumPlot *>("MomentumBackgroundDiagnostics");
        auto backgroundSidebar = dialog->findChild<QWidget *>("BackgroundParameters");
        auto toggleBackground = dialog->findChild<QToolButton *>("ToggleBackgroundParameters");
        auto corrected = dialog->findChild<SpectrumPlot *>("CorrectedCrystalSpectrum");
        auto scope = dialog->findChild<QComboBox *>("BackgroundScope");
        auto diagnostic = dialog->findChild<QComboBox *>("BackgroundDiagnosticCrystal");
        auto previousPreview = dialog->findChild<QToolButton *>("PreviousBackgroundPreview");
        auto nextPreview = dialog->findChild<QToolButton *>("NextBackgroundPreview");
        auto batchList = dialog->findChild<QListWidget *>("BackgroundBatchTargets");
        auto batchModule = dialog->findChild<QPushButton *>("SelectBackgroundBatchModules");
        auto batchAll = dialog->findChild<QPushButton *>("SelectAllBackgroundTargets");
        auto batchInvert = dialog->findChild<QPushButton *>("InvertBackgroundTargets");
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
        QVERIFY(previousPreview && nextPreview && batchList && batchModule && batchAll && batchInvert);
        QVERIFY(nearChoice && nearPrevious && nearNext && fullScan);
        QVERIFY(polynomialOrder && smoothSpectrum && smoothingWindow && smoothingOrder);
        QVERIFY(backgroundSidebar && toggleBackground);
        QCOMPARE(fitBackground->parentWidget(), next->parentWidget());
        QVERIFY(!fitBackground->isVisible());
        QVERIFY(!dialog->findChild<QPushButton *>("FitComptonPeak"));
        QVERIFY(!dialog->findChild<QComboBox *>("BackgroundSpectrumSource"));
        auto finishBackgroundManually = [&] {
            QVERIFY(!next->isEnabled() && !tabs->isTabEnabled(7) && fitBackground->isEnabled());
            fitBackground->click();
            QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
            QCOMPARE(tabs->currentIndex(), 6);
            QVERIFY(next->isEnabled() && tabs->isTabEnabled(7));
            next->click();
        };
        auto importOriginals = [&] {
            QCOMPARE(fitBackground->text(), QStringLiteral("使用原谱"));
            QVERIFY(fitBackground->isEnabled() && !next->isEnabled());
            fitBackground->click();
            QCOMPARE(tabs->currentIndex(), 7);
            QCOMPARE(nearChoice->currentText(), QStringLiteral("全部单晶体谱"));
            QCOMPARE(corrected->curves().size(), rawCrystals.size());
            for (qsizetype i = 0; i < rawCrystals.size(); ++i) {
                QCOMPARE(corrected->curves()[i].name, rawCrystals[i].name);
                QCOMPARE(corrected->curves()[i].x, rawCrystals[i].x);
                QCOMPARE(corrected->curves()[i].y, rawCrystals[i].y);
                QVERIFY(nearChoice->findText(rawCrystals[i].name) >= 0);
            }
        };

        QVERIFY(!measureCompton->isChecked() && !tabs->isTabEnabled(5));
        next->click();
        QCOMPARE(tabs->currentIndex(), 6);
        QVERIFY(backgroundInput->text().contains(QStringLiteral("第 5 步原始谱")));
        QVERIFY(backgroundSidebar->isVisible() && fitBackground->isVisible());
        QTRY_VERIFY(fitBackground->geometry().right() < next->geometry().left());
        QCOMPARE(fitBackground->geometry().center().y(), next->geometry().center().y());
        const int expandedPlotWidth = backgroundPlot->width();
        toggleBackground->click();
        QTRY_VERIFY(!backgroundSidebar->isVisible() && backgroundPlot->width() > expandedPlotWidth);
        QVERIFY(toggleBackground->isVisible() && fitBackground->isVisible());
        toggleBackground->click();
        QTRY_VERIFY(backgroundSidebar->isVisible() && fitBackground->isVisible());
        QVERIFY(!enableHf->isEnabled() && !enableAsym->isEnabled() && !enableCompton->isEnabled());
        batchList->item(0)->setCheckState(Qt::Unchecked);
        enablePolynomial->setChecked(false);
        importOriginals();
        QCOMPARE(tabs->currentIndex(), 7);
        QVERIFY(!fitBackground->isVisible());
        nearChoice->setCurrentIndex(0);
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
        QVERIFY(!backgroundResults->isVisible());
        nearChoice->setCurrentIndex(nearChoice->findText(QStringLiteral("全部晶体等权平均")));
        QCOMPARE(corrected->curves().size(), 1);
        QVERIFY(std::abs(corrected->curves().first().y[10] * 3. - dialog->result().total[10]) < 1e-8);

        dialog->selectStep(6);
        QCOMPARE(batchList->item(0)->checkState(), Qt::Unchecked);
        scope->setCurrentIndex(1);
        importOriginals();
        QCOMPARE(tabs->currentIndex(), 7);

        dialog->selectStep(6);
        QCOMPARE(scope->currentIndex(), 1);
        scope->setCurrentIndex(2);
        QCOMPARE(backgroundPlot->curves().size(), 1);
        const auto raw = backgroundPlot->curves().first();
        batchList->item(0)->setCheckState(Qt::Unchecked);
        protectedWindows->setText("unused");
        importOriginals();
        QCOMPARE(tabs->currentIndex(), 7);
        nearChoice->setCurrentIndex(nearChoice->findText(QStringLiteral("总谱")));
        QVERIFY(nearPrevious->isEnabled() && nearNext->isEnabled());
        QCOMPARE(corrected->curves().size(), 1);
        QCOMPARE(corrected->curves().first().name, QStringLiteral("原谱"));
        QCOMPARE(corrected->curves().first().x, raw.x);
        QCOMPARE(corrected->curves().first().y, raw.y);
        auto previous = dialog->findChild<QPushButton *>("PreviousSpectrumStep");
        QVERIFY(previous);
        previous->click();
        QCOMPARE(tabs->currentIndex(), 6);
        QCOMPARE(scope->currentIndex(), 2);
        QCOMPARE(batchList->item(0)->checkState(), Qt::Unchecked);
        previous->click();
        QCOMPARE(tabs->currentIndex(), 4);

        measureCompton->setChecked(true);
        QCOMPARE(tabs->isTabEnabled(5), true);
        scope->setCurrentIndex(0);
        QVERIFY(!tabs->isTabEnabled(6));
        QVERIFY(!enableHf->isChecked() && !enableAsym->isChecked() && !enableCompton->isChecked());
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
        QVERIFY(batchModule->isEnabled() && batchAll->isEnabled() && batchInvert->isEnabled());
        batchInvert->click();
        for (int i = 0; i < batchList->count(); ++i)
            QCOMPARE(batchList->item(i)->checkState(), Qt::Unchecked);
        batchAll->click();
        for (int i = 0; i < batchList->count(); ++i)
            QCOMPARE(batchList->item(i)->checkState(), Qt::Checked);
        batchModule->click();
        auto *batchPicker = dialog->currentDetail();
        QVERIFY(batchPicker && !batchPicker->isWindow() && !QApplication::activeModalWidget());
        bool pickedVb = false;
        for (auto *module : batchPicker->findChildren<QCheckBox *>())
            if (module->property("module").toString() == "VB") {
                module->setChecked(true);
                pickedVb = true;
            }
        batchPicker->done(pickedVb ? QDialog::Accepted : QDialog::Rejected);
        QVERIFY(!dialog->currentDetail());
        QVERIFY(pickedVb);
        nextPreview->click();
        for (int i = 0; i < batchList->count(); ++i) {
            auto *target = batchList->item(i);
            QCOMPARE(target->checkState(), target->data(Qt::UserRole).toString().startsWith("VB-")
                                              ? Qt::Checked : Qt::Unchecked);
        }
        if (!resultImages.isEmpty()) {
            for (auto *toggle : tabs->widget(6)->findChildren<QToolButton *>())
                if (toggle->text() == QStringLiteral("批量目标"))
                    toggle->click();
            QVERIFY(batchList->isVisible());
            QVERIFY(dialog->grab().save(resultImages + "/background-targets.png"));
        }
        batchInvert->click();
        for (int i = 0; i < batchList->count(); ++i) {
            auto *target = batchList->item(i);
            QCOMPARE(target->checkState(), target->data(Qt::UserRole).toString().startsWith("VB-")
                                              ? Qt::Unchecked : Qt::Checked);
        }
        dialog->findChild<QLineEdit *>("BackgroundWindows_polynomial")->setText("0:1,9:10");
        scope->setCurrentIndex(1);
        QVERIFY(!enableHf->isEnabled() && !enableAsym->isEnabled() && enableCompton->isEnabled());
        diagnostic->setCurrentIndex(diagnostic->findData("VB"));
        QCOMPARE(backgroundPlot->curves().first().y[10], dialog->result().modules.value("VB")[10]);
        scope->setCurrentIndex(2);
        QCOMPARE(backgroundPlot->curves().first().y[10], dialog->result().total[10]);
        QVERIFY(!previousPreview->isEnabled() && !nextPreview->isEnabled() && !batchModule->isEnabled());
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
        QCOMPARE(nearChoice->count(), 1);
        QVERIFY(!nearPrevious->isEnabled() && !nearNext->isEnabled());
        QVERIFY(backgroundResults->isVisible());
        dialog->findChild<QDoubleSpinBox *>("CorrectedEnergyMinimum")->setValue(2);
        dialog->findChild<QDoubleSpinBox *>("CorrectedEnergyMaximum")->setValue(4);
        QCOMPARE(corrected->curves().first().x.first(), 2.);
        QCOMPARE(corrected->curves().first().x.last(), 4.);
        dialog->selectStep(6);
        polynomialOrder->setValue(1);
        scope->setCurrentIndex(0);
        QVERIFY(enableHf->isEnabled() && enableAsym->isEnabled() && !fitBackground->isEnabled());
        QVERIFY(corrected->curves().isEmpty());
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
        QCOMPARE(backgroundPlot->curves().size(), 4);
        QCOMPARE(backgroundPlot->curves().last().name, QStringLiteral("总背景"));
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
        auto *fullRange = dialog->findChild<QPushButton *>("FullNearEdgeRange");
        auto *toggleResults = dialog->findChild<QToolButton *>("ToggleNearEdgeParameters");
        auto *lo = dialog->findChild<QDoubleSpinBox *>("CorrectedEnergyMinimum");
        auto *hi = dialog->findChild<QDoubleSpinBox *>("CorrectedEnergyMaximum");
        QVERIFY(fullRange && toggleResults && lo && hi);
        const auto previousLo = lo->value(), previousHi = hi->value();
        lo->setValue(previousLo + (previousHi - previousLo) / 4);
        fullRange->click();
        QVERIFY(lo->value() <= previousLo && hi->value() >= previousHi);
        lo->setValue(previousLo);
        hi->setValue(previousHi);
        toggleResults->click();
        QVERIFY(!resultColumns->widget(0)->isVisible() && corrected->isVisible());
        toggleResults->click();
        QVERIFY(resultColumns->widget(0)->isVisible());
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

            // The splice contains only one crystal and divides its intensity by two.
            // Importing the originals must restore all three unscaled near-edge spectra.
            smoothSpectrum->setChecked(false);
            dialog->findChild<QDoubleSpinBox *>("CorrectedEnergyMaximum")->setValue(280.);
            dialog->findChild<QDoubleSpinBox *>("CorrectedEnergyMinimum")->setValue(120.);
            dialog->selectStep(6);
            scope->setCurrentIndex(2);
            batchInvert->click();
            QCOMPARE(batchList->item(0)->checkState(), Qt::Unchecked);
            enableCompton->setChecked(false);
            enablePolynomial->setChecked(false);
            importOriginals();
            QCOMPARE(tabs->currentIndex(), 7);
            QCOMPARE(corrected->curves().first().draw, SpectrumCurve::Draw::Samples);
            saveNearEdge->click();
            QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
            saveNearEdgeText->click();
            QTRY_VERIFY_WITH_TIMEOUT(!dialog->isBusy(), 10000);
            auto rawHdf = exports.entryList({"*.h5"}, QDir::Files);
            auto rawText = exports.entryList({"*.txt"}, QDir::Files);
            rawHdf.removeAll(hdfFiles.first());
            rawText.removeAll(textFiles.first());
            QCOMPARE(rawHdf.size(), 1);
            QCOMPARE(rawText.size(), 1);
            const auto path = exports.filePath(rawHdf.first());
            const auto inputs = SpectrumProcessing::load(path, {});
            QCOMPARE(inputs.energyEv, dialog->result().energyTransferEv);
            QCOMPARE(inputs.crystals.size(), rawCrystals.size());
            QCOMPARE(SpectrumProcessing::load(path, savedLayout).crystals, inputs.crystals);
            const ImagingH5 file(path);
            const auto metadata = QJsonDocument::fromJson(file.text("/entry/spectrum/processing_json").toUtf8()).object();
            QCOMPARE(metadata.value("background_scope").toInt(-1), 0);
            QVERIFY(metadata.value("background_order").toArray().isEmpty());
            QVERIFY(!metadata.contains("compton_splice") && !metadata.contains("near_edge_scan_divisor"));
            QFile textFile(exports.filePath(rawText.first()));
            QVERIFY(textFile.open(QIODevice::ReadOnly));
            const auto fields = textFile.readLine().trimmed().split('\t');
            const auto values = textFile.readLine().trimmed().split('\t');
            for (const auto &original : rawCrystals) {
                QCOMPARE(inputs.crystals.value(original.name), original.y);
                const auto column = fields.indexOf(original.name.toUtf8() + "_input");
                QVERIFY(column > 0 && column + 2 < values.size());
                QCOMPARE(values[column].toDouble(), original.y.first());
                QCOMPARE(values[column + 1].toDouble(), 0.);
                QCOMPARE(values[column + 2].toDouble(), original.y.first());
            }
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
        measureCompton->setChecked(false);
        dialog->selectStep(6);
        fitBackground->click();
        QCOMPARE(tabs->currentIndex(), 7);
        QCOMPARE(nearChoice->findText(rawCrystals.first().name), -1);
        QCOMPARE(corrected->curves().size(), rawCrystals.size() - 1);
        for (qsizetype i = 1; i < rawCrystals.size(); ++i)
            QCOMPARE(corrected->curves()[i - 1].name, rawCrystals[i].name);
        dialog->hide();
        window.openSpectroscopy(4);
        QCOMPARE(window.findChild<SpectroscopyDialog *>(), dialog);
        QVERIFY(dialog->hasResult());
        auto corrections = dialog->findChild<QTableWidget *>("RoiCorrections");
        corrections->item(0, 1)->setText("1");
        QVERIFY(!dialog->hasCalibration() && !dialog->hasScans() && !dialog->hasResult());
        QVERIFY(!save->isEnabled() && !extract->isEnabled());
    }
    void pearsonExtractionWithoutWideScan() {
        SpectroscopyDialog dialog;
        QVERIFY(dialog.addEdgeGroup("C", "K"));
        auto *page = dialog.findChild<SpectrumProcessingPage *>();
        auto *method = dialog.findChild<QComboBox *>("ExtractionMethod");
        auto *scope = dialog.findChild<QComboBox *>("BackgroundScope");
        auto *window = dialog.findChild<QLineEdit *>("PearsonPreEdge");
        auto *preview = dialog.findChild<QPushButton *>("PreviewExtraction");
        auto *fit = dialog.findChild<SpectrumPlot *>("MomentumBackgroundDiagnostics");
        auto *result = dialog.findChild<SpectrumPlot *>("CorrectedCrystalSpectrum");
        auto *tabs = dialog.findChild<QTabWidget *>("SpectroscopySteps");
        QVERIFY(page && method && scope && window && preview && fit && result && tabs);
        QCOMPARE(method->currentIndex(), 0);
        QVERIFY(!tabs->isTabEnabled(5));

        // A known tail with two signed residuals outside the fit window.
        ProcessedSpectrum input;
        input.intensityUnit = "Intensity / |I0|";
        input.geometry["VD-A1"] = {2.6, 9.69, 30.};
        for (int e = 0; e <= 320; ++e) {
            input.energyEv.append(e);
            input.crystals["VD-A1"].append(pearsonTail(e) + (e == 285 ? 4. : e == 296 ? -.02 : 0.));
        }
        page->setCurrentResult(input);
        dialog.selectStep(6);
        QVERIFY(page->prepareAnalysisInput(false));
        auto *compare = dialog.findChild<QPushButton *>("ComparePolynomialBaselines");
        auto *alternate = dialog.findChild<QLineEdit *>("PolynomialComparisonWindows");
        auto *polynomial = dialog.findChild<QLineEdit *>("BackgroundWindows_polynomial");
        auto *order = dialog.findChild<QSpinBox *>("BackgroundPolynomialOrder");
        QVERIFY(compare && alternate && polynomial && order);
        polynomial->setText("240:275");
        alternate->setText("230:270");
        compare->click();
        QCOMPARE(fit->curves().size(), 5);
        QCOMPARE(order->value(), 1);
        QCOMPARE(polynomial->text(), QStringLiteral("240:275"));
        QVERIFY(!page->backgroundRunButton()->isEnabled());
        captureExtractionPage(dialog, 7, "step7-polynomial-comparison.png");
        scope->setCurrentIndex(2);
        method->setCurrentIndex(1);
        QCOMPARE(scope->currentIndex(), 0);
        window->setText("1:255");
        auto *run = page->backgroundRunButton();
        QVERIFY(preview->isEnabled() && run->isEnabled());
        preview->click();
        QTRY_VERIFY_WITH_TIMEOUT(!page->isBusy(), 10000);
        QVERIFY2(fit->curves().size() >= 2, qPrintable(dialog.statusText()));
        QVERIFY(result->curves().isEmpty());
        captureExtractionPage(dialog, 7, "step7-pearson.png");
        run->click();
        QTRY_VERIFY_WITH_TIMEOUT(!page->isBusy(), 10000);
        QVERIFY2(tabs->isTabEnabled(7), qPrintable(dialog.statusText()));
        QCOMPARE(result->curves().size(), 1);
        const auto residual = result->curves().first();
        QCOMPARE(residual.x, input.energyEv);
        QVERIFY(std::abs(residual.y.at(285) - 4.) < 1e-4);
        QVERIFY(std::abs(residual.y.at(296) + .02) < 1e-4);
        window->setText("1:230");
        QVERIFY(result->curves().isEmpty() && !tabs->isTabEnabled(7));
        QCOMPARE(fit->curves().size(), 1);
        QVERIFY(!tabs->isTabEnabled(5) && run->isEnabled());
        run->click(); // Batch processing must also work without a preview.
        QTRY_VERIFY_WITH_TIMEOUT(!page->isBusy(), 10000);
        QCOMPARE(result->curves().size(), 1);
        QVERIFY(std::abs(result->curves().first().y.at(285) - 4.) < 1e-4);
    }

    void valenceReferenceWorkflow() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        SpectroscopyDialog dialog;
        QVERIFY(dialog.addEdgeGroup("C", "K"));
        auto *page = dialog.findChild<SpectrumProcessingPage *>();
        auto *tabs = dialog.findChild<QTabWidget *>("SpectroscopySteps");
        auto *measure = dialog.findChild<QCheckBox *>("MeasureCompton");
        auto *use = dialog.findChild<QCheckBox *>("UseValenceReference");
        auto *composition = dialog.findChild<QLineEdit *>("BackgroundHfComposition");
        auto *references = dialog.findChild<QLineEdit *>("ValenceReferenceCrystals");
        auto *normalization = dialog.findChild<QLineEdit *>("ValenceNormalization");
        auto *transmission = dialog.findChild<QLineEdit *>("TransmissionTable");
        auto *coreTail = dialog.findChild<QLineEdit *>("ValenceCoreTail");
        auto *clean = dialog.findChild<QLineEdit *>("ValenceCleanWindows");
        auto *sigma = dialog.findChild<QDoubleSpinBox *>("ValenceSigma");
        auto *build = dialog.findChild<QPushButton *>("BuildValenceReference");
        auto *profile = dialog.findChild<SpectrumPlot *>("ValenceProfilePlot");
        auto *method = dialog.findChild<QComboBox *>("ExtractionMethod");
        auto *split = dialog.findChild<QDoubleSpinBox *>("ValenceSplitQ");
        auto *window = dialog.findChild<QLineEdit *>("PearsonPreEdge");
        auto *residual = dialog.findChild<QLineEdit *>("ValenceResidualWindows");
        auto *targets = dialog.findChild<QListWidget *>("BackgroundBatchTargets");
        auto *choice = dialog.findChild<QComboBox *>("BackgroundResultSpectrum");
        auto *result = dialog.findChild<SpectrumPlot *>("CorrectedCrystalSpectrum");
        QVERIFY(page && tabs && measure && use && composition && references && normalization && transmission && coreTail &&
                clean && sigma && build && profile && method && split && window && residual && targets &&
                choice && result);
        QVERIFY(!use->isChecked());
        measure->setChecked(true);
        composition->setText("C:1");
        ProcessedSpectrum wide;
        wide.intensityUnit = "Intensity / |I0|";
        wide.geometry["VB-A1"] = {9.65, 9.69, 150.};
        wide.geometry["HB-E1"] = {8.65, 9.69, 120.};
        wide.geometry["VD-A1"] = {2.6, 9.69, 30.};
        for (int e = 0; e <= 860; ++e) {
            wide.energyEv.append(e);
            wide.crystals["VB-A1"].append(3. + 500. * std::exp(-std::pow((e - 355.) / 95., 2.)));
            wide.crystals["HB-E1"].append(3. + 500. * std::exp(-std::pow((e - 282.) / 90., 2.)));
            wide.crystals["VD-A1"].append(pearsonTail(e) + (e == 285 ? 4. : 0.));
        }
        page->setCurrentResult(wide);
        dialog.selectStep(5);
        use->setChecked(true);
        references->setText("VB-A1");
        normalization->setText("60:810");
        coreTail->setText("700:820");
        clean->setText("40:700");
        QFile table(temp.filePath("transmission.tsv"));
        QVERIFY(table.open(QIODevice::WriteOnly));
        QVERIFY(table.write("loss_eV\tall\n0\t0.5\n860\t0.5\n") > 0);
        table.close();
        transmission->setText(table.fileName());
        QVERIFY(build->isEnabled() && profile->curves().isEmpty());
        QVERIFY(!tabs->isTabEnabled(6));
        build->click();
        QTRY_VERIFY_WITH_TIMEOUT(!page->isBusy(), 20000);
        QVERIFY2(profile->curves().size() == 4, qPrintable(dialog.statusText()));
        QCOMPARE(method->currentIndex(), 2);
        QVERIFY(tabs->isTabEnabled(6));
        QVERIFY(dialog.findChild<QLabel *>("ActiveSpectrumSummary")->isHidden());
        QVERIFY(!dialog.findChild<QLabel *>("SpectrumNextAction")->text().contains("弹性参考"));
        captureExtractionPage(dialog, 6, "step6-valence-reference.png");
        dialog.selectStep(6);
        QVERIFY(page->prepareAnalysisInput(false));
        QVERIFY(page->backgroundRunButton()->isEnabled());
        auto *diagnostic = dialog.findChild<QComboBox *>("BackgroundDiagnosticCrystal");
        auto *preview = dialog.findChild<QPushButton *>("PreviewExtraction");
        auto *fit = dialog.findChild<SpectrumPlot *>("MomentumBackgroundDiagnostics");
        QVERIFY(diagnostic && preview && fit);
        diagnostic->setCurrentIndex(diagnostic->findData("HB-E1"));
        QVERIFY(diagnostic->currentIndex() >= 0 && preview->isEnabled());
        preview->click();
        QTRY_VERIFY_WITH_TIMEOUT(!page->isBusy(), 20000);
        QVERIFY2(fit->curves().size() >= 3, qPrintable(dialog.statusText()));
        QVERIFY(std::isfinite(fit->curves().last().y.at(285)));
        QVERIFY(result->curves().isEmpty() && !tabs->isTabEnabled(7));
        method->setCurrentIndex(3);
        split->setValue(6.);
        window->setText("1:255");
        residual->setText("242:260");
        QCOMPARE(targets->count(), 3);
        for (int i = 0; i < targets->count(); ++i) {
            auto *item = targets->item(i);
            const bool reference = item->data(Qt::UserRole).toString() == "VB-A1";
            QCOMPARE(item->checkState(), reference ? Qt::Unchecked : Qt::Checked);
        }
        auto *run = page->backgroundRunButton();
        QVERIFY(run->isEnabled());
        run->click();
        QTRY_VERIFY_WITH_TIMEOUT(!page->isBusy(), 20000);
        QVERIFY2(tabs->isTabEnabled(7), qPrintable(dialog.statusText()));
        QCOMPARE(choice->findText("VB-A1"), -1);
        captureExtractionPage(dialog, 7, "step7-q-split.png");
        dialog.findChild<QDoubleSpinBox *>("CorrectedEnergyMinimum")->setValue(wide.energyEv.first());
        dialog.findChild<QDoubleSpinBox *>("CorrectedEnergyMaximum")->setValue(wide.energyEv.last());
        for (const auto *label : {"VD-A1", "HB-E1"}) {
            const int index = choice->findText(label);
            QVERIFY2(index >= 0, qPrintable(dialog.statusText()));
            choice->setCurrentIndex(index);
            QCOMPARE(result->curves().size(), 1);
            const auto &curve = result->curves().first();
            const auto point = curve.x.indexOf(285.);
            QVERIFY(point >= 0 && std::isfinite(curve.y.at(point)));
            if (choice->currentText() == "VD-A1") {
                // The transmission correction must apply to the low-q route exactly once.
                QVERIFY(std::abs(curve.y.at(point) - 8.) < 1e-4);
            } else {
                QVERIFY(std::abs(curve.y.at(point) - 2. * wide.crystals["HB-E1"].at(285)) > 1e-4);
                QVERIFY(std::isnan(curve.y.last())); // Beyond the measured pz coverage.
            }
        }

        const auto path = temp.filePath("valence.config.json");
        QVERIFY2(dialog.saveConfiguration(path), qPrintable(dialog.statusText()));
        residual->setText("244:260");
        QVERIFY(result->curves().isEmpty() && !tabs->isTabEnabled(7));
        QVERIFY(!profile->curves().isEmpty());
        sigma->setValue(sigma->value() + .01);
        QVERIFY(profile->curves().isEmpty() && !tabs->isTabEnabled(6));
        QVERIFY(!page->prepareAnalysisInput(false) && !run->isEnabled());
        QVERIFY2(dialog.importConfiguration(path), qPrintable(dialog.statusText()));
        QVERIFY(measure->isChecked() && use->isChecked());
        QCOMPARE(method->currentIndex(), 3);
        QCOMPARE(split->value(), 6.);
        QCOMPARE(references->text(), QStringLiteral("VB-A1"));
        QCOMPARE(normalization->text(), QStringLiteral("60:810"));
        QCOMPARE(transmission->text(), table.fileName());
        QCOMPARE(coreTail->text(), QStringLiteral("700:820"));
        QCOMPARE(clean->text(), QStringLiteral("40:700"));
        QCOMPARE(window->text(), QStringLiteral("1:255"));
        QCOMPARE(residual->text(), QStringLiteral("242:260"));
        QVERIFY(profile->curves().isEmpty() && result->curves().isEmpty());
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
        const auto file = realElasticScan(qEnvironmentVariable("XRI_TEST_FILE"));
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
        const auto file = realElasticScan(grid);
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

        // Check both detectors against the integer totals for scan 15469.
        auto *sumMode = window.findChild<QToolButton *>("BrowserFrameSum");
        auto *singleMode = window.findChild<QToolButton *>("BrowserSingleFrame");
        auto *summary = window.findChild<QLabel *>("BrowserSliceSummary");
        QVERIFY(sumMode && sumMode->isVisible() && singleMode && summary);
        sumMode->click();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 60000);
        QCOMPARE(window.currentData().summedFrames, quint64(7056));
        QCOMPARE(window.currentData().sum, 16138775499.);
        QCOMPARE(window.currentData().maximum, 3675973.);
        QVERIFY(summary->text().contains("16138775499"));
        window.setFrameSum({121, 205});
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().summedFrames, quint64(85));
        QCOMPARE(window.currentData().sum, 338911839.);
        window.selectPath("/entry/data/D_MINIPIX");
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().summedFrames, quint64(85));
        QCOMPARE(window.currentData().sum, 8776619.);
        window.setFrameSum();
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 30000);
        QCOMPARE(window.currentData().sum, 607131515.);
        singleMode->click();
        window.selectPath("/entry/data/D_LAMBDA");
        QTRY_VERIFY_WITH_TIMEOUT(!window.isReading(), 10000);
        QCOMPARE(window.currentData().values, firstFrame);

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

        const QString scanFile = realElasticScan(file);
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
