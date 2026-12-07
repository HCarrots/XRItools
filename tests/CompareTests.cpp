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
#include <QListWidget>
#include <QLineEdit>
#include <QProgressBar>
#include <QTableWidget>
#include <QPushButton>
#include <QToolButton>
#include <QStandardPaths>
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
    void uniqueness();
    void twoWayBinding();
    void undo();
    void batch();
    void groupIsolation();
    void emptyState();
    void loadFailure();
    void saveFailure();
    void layout();
    void projectWorkflow();
    void importProducts();
    void importDrawer();
    void reloadSourceSnapshot();
    void automaticGroupWindow();
    void importArbitraryNames();
    void exports();
    void realCarbon();
    void realImportResults();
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

static void dropUrls(QWidget &window, const QList<QUrl> &urls) {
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
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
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

static void useSettings(const QTemporaryDir &directory) {
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, "XRItools", "XRICompare");
    settings.clear();
    settings.setValue("compare/recentProjects", QStringList{});
}

static QString makeProject(const QTemporaryDir &directory, int groupCount = 1, int seriesCount = 3) {
    auto project = CompareProject::create("Fixture");
    const auto trace = writeFile(directory, "Energy(eV)\tIntensity\n240\t1\n270\t2\n280\t3\n290\t6\n310\t4\n340\t2\n360\t2\n");
    if (trace.isEmpty())
        return {};
    for (int g = 0; g < groupCount; ++g) {
        auto &group = g == 0 ? project.groups[0] : project.addGroup();
        group.autoWindow = false;
        for (int i = 0; i < seriesCount; ++i) {
            SpectrumSeries spectrum;
            spectrum.id = newId();
            spectrum.sourcePath = trace;
            spectrum.displayName = QStringLiteral("Trace %1").arg(i + 1);
            spectrum.channel = "Intensity";
            spectrum.offset = i * .05;
            group.series.append(spectrum);
        }
    }
    project.activeGroup = project.groups.first().id;
    QString error;
    const auto path = directory.filePath("fixture.compare.json");
    return project.save(path, error) ? path : QString{};
}

static void clickChip(QListWidget *bar, int index, Qt::KeyboardModifiers mods = Qt::NoModifier) {
    QTest::mouseClick(bar->viewport(), Qt::LeftButton, mods, bar->visualItemRect(bar->item(index)).center());
}

static void dragBand(RootCanvas *canvas, QWidget *band, int dx) {
    const auto point = band->geometry().center();
    const auto end = point + QPoint(dx, 0);
    QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, point);
    QMouseEvent motion(QEvent::MouseMove, QPointF(end), QPointF(canvas->mapToGlobal(end)),
                       Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(canvas, &motion);
    QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, end);
}

static void acceptRemoval(ProjectWindow &window) {
    QTimer::singleShot(0, &window, [] {
        auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (dialog)
            dialog->button(QMessageBox::Yes)->click();
    });
}

static void pickPath(ProjectWindow &window, const QString &path) {
    QTimer::singleShot(0, &window, [path] {
        auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (!chooser)
            return;
        chooser->selectFile(path);
        static_cast<QDialog *>(chooser)->accept();
    });
}

void CompareTests::uniqueness() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory, 2)));
    window.show();
    for (const auto *name : {"AddSpectra", "ProjectMenu", "ExportMenu", "AddGroupButton", "ResetView"})
        QCOMPARE(window.findChildren<QToolButton *>(name).size(), 1);
    for (const auto *name : {"GroupNormalizationMode", "ViewModeSelector", "RatioReference", "SeriesChannel"})
        QCOMPARE(window.findChildren<QComboBox *>(name).size(), 1);
    for (const auto *name : {"WindowLabel", "SavedStateLabel", "CursorReadout", "SeriesSummary", "UndoHint"})
        QCOMPARE(window.findChildren<QLabel *>(name).size(), 1);
    for (const auto *name : {"AddFolder", "SaveProjectButton", "ExportPng", "BandLow", "BandHigh"})
        QVERIFY(window.findChildren<QObject *>(name).isEmpty());
    auto *groups = window.findChild<QListWidget *>("GroupList");
    QCOMPARE(groups->count(), 2);
    QVERIFY(groups->findChildren<QWidget *>("SeriesChip").isEmpty());
    const auto *axes = window.findChild<QWidget *>("AxesGroupBox");
    for (const auto *id : {"XRange", "YRange"}) {
        QCOMPARE(window.findChildren<QLineEdit *>(id).size(), 1);
        QVERIFY(axes->isAncestorOf(window.findChild<QLineEdit *>(id)));
    }
    QCOMPARE(window.findChild<QToolButton *>("ExportMenu")->menu()->actions().size(), 4);
    QCOMPARE(window.findChild<QToolButton *>("AddSpectra")->menu()->actions().size(), 2);
    QTRY_VERIFY(window.findChild<RootCanvas *>("PlotCanvas")->curves().front().normalized.area > 0);
}

void CompareTests::twoWayBinding() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory)));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *band = canvas->findChild<QWidget *>("NormalizationBand");
    auto *label = window.findChild<QLabel *>("WindowLabel");
    QTRY_VERIFY(canvas->curves().front().normalized.area > 0);
    const QString originalLabel = label->text();
    const auto original = canvas->curves().front().effective.window;
    const auto x = band->geometry().left();
    QSignalSpy preview(canvas, &RootCanvas::bandPreview);
    QElapsedTimer milliseconds;
    milliseconds.start();
    dragBand(canvas, band, 23);
    QVERIFY(milliseconds.elapsed() <= 50);
    QCOMPARE(preview.count(), 1);
    QVERIFY(label->text() != originalLabel);
    const auto dragged = canvas->curves().front().effective.window;
    QVERIFY(dragged.low > original.low);
    QVERIFY(band->geometry().left() > x);

    label->setFocus();
    QTest::keyClick(label, Qt::Key_Up);
    const auto stepped = canvas->curves().front();
    QVERIFY(std::abs(stepped.effective.window.low - dragged.low - .2) < 1e-10);
    QVERIFY(std::abs(stepped.effective.window.high - dragged.high - .2) < 1e-10);
    const auto expected = normalize(stepped.energy, stepped.raw, stepped.effective.window, stepped.effective.settings);
    QCOMPARE(stepped.normalized.values, expected.values);
    QCOMPARE(stepped.normalized.area, expected.area);
    QTest::keyClick(label, Qt::Key_Down);
    const auto again = canvas->curves().front();
    QCOMPARE(again.effective.window.low, dragged.low);
    QCOMPARE(again.normalized.values, normalize(again.energy, again.raw, dragged, again.effective.settings).values);

    QTest::mouseDClick(canvas, Qt::LeftButton, Qt::NoModifier, band->geometry().center());
    auto *popup = window.findChild<QWidget *>("BandPopover");
    QVERIFY(popup && popup->isVisible());
    QVERIFY(!QApplication::activeModalWidget());
    popup->findChild<QDoubleSpinBox *>("BandHigh")->setValue(dragged.high + 1);
    QVERIFY(std::abs(canvas->curves().front().effective.window.high - dragged.high - 1) < 1e-5);
    popup->close();
}

void CompareTests::undo() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory)));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *bar = window.findChild<QListWidget *>("SeriesBar");
    auto *hint = window.findChild<QLabel *>("UndoHint");
    QTRY_VERIFY(canvas->curves().front().normalized.area > 0);
    QVERIFY(hint->isHidden());
    QStringList order;
    for (const auto &curve : canvas->curves())
        order.append(curve.style.id);
    clickChip(bar, 1);
    acceptRemoval(window);
    QTest::keyClick(bar, Qt::Key_Delete);
    QCOMPARE(canvas->curves().size(), 2);
    QVERIFY(hint->isVisible());
    window.activateWindow();
    bar->setFocus();
    QTRY_COMPARE(QApplication::activeWindow(), &window);
    QTest::keyClick(bar, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(canvas->curves().size(), 3);
    for (int i = 0; i < order.size(); ++i)
        QCOMPARE(canvas->curves()[i].style.id, order[i]);
    QTest::keyClick(bar, Qt::Key_Y, Qt::ControlModifier);
    QCOMPARE(canvas->curves().size(), 2);
    QTest::keyClick(bar, Qt::Key_Z, Qt::ControlModifier);
    const auto original = canvas->curves().front().effective.window;
    dragBand(canvas, canvas->findChild<QWidget *>("NormalizationBand"), 21);
    QVERIFY(canvas->curves().front().effective.window.low > original.low);
    QTest::keyClick(canvas, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(canvas->curves().front().effective.window.low, original.low);
    QCOMPARE(canvas->curves().front().effective.window.high, original.high);
    QTRY_VERIFY(!window.isWindowModified());
}

void CompareTests::batch() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory)));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *bar = window.findChild<QListWidget *>("SeriesBar");
    QTRY_VERIFY(canvas->curves().front().normalized.area > 0);
    clickChip(bar, 1);
    clickChip(bar, 2, Qt::ControlModifier);
    clickChip(bar, 0, Qt::ControlModifier);
    QCOMPARE(bar->selectedItems().size(), 3);
    window.findChild<QToolButton *>("SeriesColor5")->click();
    for (const auto &[index, color] : {std::pair{1, 5}, {2, 6}, {0, 0}})
        QCOMPARE(canvas->curves()[index].style.colorKey, RootStyle::color(color).name());
    window.findChild<QDoubleSpinBox *>("SeriesOffset")->setValue(.55);
    for (const auto &curve : canvas->curves())
        QCOMPARE(curve.style.offset, .55);
    window.findChild<QCheckBox *>("SeriesVisible")->setChecked(false);
    for (const auto &curve : canvas->curves())
        QVERIFY(!curve.style.visible);
    QTest::keyClick(bar, Qt::Key_Z, Qt::ControlModifier);
    for (const auto &curve : canvas->curves())
        QVERIFY(curve.style.visible);
}

void CompareTests::groupIsolation() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory, 2)));
    window.show();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *mode = window.findChild<QComboBox *>("GroupNormalizationMode");
    auto *groups = window.findChild<QListWidget *>("GroupList");
    auto *bar = window.findChild<QListWidget *>("SeriesBar");
    QTRY_VERIFY(canvas->curves().front().normalized.area > 0);
    mode->setCurrentIndex(int(NormalizationMode::Peak));
    const auto original = canvas->curves().front().effective.window;
    dragBand(canvas, canvas->findChild<QWidget *>("NormalizationBand"), 20);
    const auto modified = canvas->curves().front().effective.window;
    QVERIFY(modified.low != original.low);
    clickChip(bar, 0);
    auto *scale = window.findChild<QCheckBox *>("AutoScale");
    scale->setChecked(false);
    const auto zoom = canvas->view();
    QVERIFY(zoom);
    groups->setCurrentRow(1);
    QCOMPARE(mode->currentIndex(), int(NormalizationMode::Area));
    QCOMPARE(canvas->curves().front().effective.window.low, original.low);
    QVERIFY(!canvas->view());
    QVERIFY(bar->selectedItems().isEmpty());
    groups->setCurrentRow(0);
    QCOMPARE(mode->currentIndex(), int(NormalizationMode::Peak));
    QCOMPARE(canvas->curves().front().effective.window.low, modified.low);
    QCOMPARE(bar->selectedItems().size(), 1);
    QVERIFY(canvas->view());
    QCOMPARE(canvas->view()->x.low, zoom->x.low);
}

void CompareTests::emptyState() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    window.show();
    for (const auto *id : {"NewProject", "OpenProject", "RecentProjects"}) {
        auto *control = window.findChild<QPushButton *>(id);
        QVERIFY(control && control->isVisible());
        QVERIFY(!control->visibleRegion().isEmpty());
    }
}

void CompareTests::loadFailure() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory, 1, 0)));
    window.show();
    auto *summary = window.findChild<QLabel *>("SeriesSummary");
    QCOMPARE(summary->property("missing").toInt(), 0);
    dropUrls(*window.findChild<QLineEdit *>("GroupName"), {QUrl::fromLocalFile(directory.filePath("absent.txt"))});
    QTRY_COMPARE(summary->property("missing").toInt(), 1);
    auto *trigger = window.findChild<QLabel *>("ProblemsIndicator");
    QVERIFY(trigger && trigger->isVisible());
    QVERIFY(QMetaObject::invokeMethod(trigger, "linkActivated", Q_ARG(QString, "activate")));
    auto *problems = window.findChild<QListWidget *>("ProblemList");
    QVERIFY(problems->isVisible());
    QCOMPARE(problems->count(), 1);
    QVERIFY(problems->item(0)->toolTip().contains(directory.filePath("absent.txt")));
    QVERIFY(!QApplication::activeModalWidget());
    problems->window()->hide();
}

void CompareTests::saveFailure() {
    QTemporaryDir directory;
    useSettings(directory);
    QTemporaryDir projectDirectory(directory.filePath("project-XXXXXX"));
    const auto path = makeProject(projectDirectory, 1, 0);
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    const auto moved = projectDirectory.path() + "-away";
    QVERIFY(QDir().rename(projectDirectory.path(), moved));
    window.findChild<QComboBox *>("GroupNormalizationMode")->setCurrentIndex(int(NormalizationMode::Peak));
    auto *retry = window.findChild<QLabel *>("RetrySave");
    QTRY_VERIFY(retry->isVisible());
    QVERIFY(window.isWindowModified());
    QVERIFY(!QApplication::activeModalWidget());
    QVERIFY(QDir().rename(moved, projectDirectory.path()));
    QVERIFY(QMetaObject::invokeMethod(retry, "linkActivated", Q_ARG(QString, "activate")));
    QVERIFY(retry->isHidden());
    QVERIFY(!window.isWindowModified());
    CompareProject stored;
    QString error;
    QVERIFY2(CompareProject::load(path, stored, error), qPrintable(error));
    QCOMPARE(stored.groups.front().normalization.mode, NormalizationMode::Peak);
}

void CompareTests::layout() {
    QTemporaryDir directory;
    useSettings(directory);
    auto check = [](ProjectWindow &window, const char *id) {
        auto *control = window.findChild<QWidget *>(id);
        QVERIFY2(control && control->isVisible() && !control->visibleRegion().isEmpty(), id);
    };
    const auto path = makeProject(directory, 5);
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    QTRY_VERIFY(window.findChild<RootCanvas *>("PlotCanvas")->curves().front().normalized.area > 0);
    window.resize(1280, 800);
    QCoreApplication::processEvents();
    const auto capture = qEnvironmentVariable("XRI_COMPARE_ACCEPTANCE_DIRECTORY");
    if (!capture.isEmpty()) {
        QVERIFY(QDir().mkpath(capture));
        QVERIFY(window.grab().save(QDir(capture).filePath("workspace.png")));
    }
    for (const auto *id : {"SavedStateLabel", "ProjectMenu", "AddGroupButton", "AddSpectra", "ExportMenu",
                           "GroupList", "SeriesBar", "ViewModeSelector", "AutoScale", "ResetView", "Grid", "LogY",
                           "GroupName", "WindowLabel", "GroupNormalizationMode", "PercentDisplay", "PlotCanvas"})
        check(window, id);
    const auto visibleControls = [&window] {
        int n = 0;
        for (const auto *widget : window.findChildren<QWidget *>())
            if (widget->isVisible() && !widget->visibleRegion().isEmpty() &&
                (qobject_cast<const QAbstractButton *>(widget) || qobject_cast<const QComboBox *>(widget)))
                ++n;
        return n;
    };
    QVERIFY(visibleControls() <= 12);
    auto *mode = window.findChild<QComboBox *>("ViewModeSelector");
    mode->setCurrentIndex(1);
    check(window, "WaterfallOffset");
    mode->setCurrentIndex(2);
    check(window, "RatioReference");
    QVERIFY(visibleControls() <= 12);
    for (const auto *id : {"AdvancedGroupBoxToggle", "AxesGroupBoxToggle"}) {
        auto *toggle = window.findChild<QLabel *>(id);
        QVERIFY(QMetaObject::invokeMethod(toggle, "linkActivated", Q_ARG(QString, "activate")));
        QCoreApplication::processEvents();
        QVERIFY(visibleControls() <= 12);
    }
    window.resize(1024, 640);
    QCoreApplication::processEvents();
    for (const auto *widget : window.findChildren<QWidget *>())
        if (widget->isVisible())
            QVERIFY(widget->width() >= 0 && widget->height() >= 0);
    mode->setCurrentIndex(3);
    const auto tiles = window.findChildren<QWidget *>("OverviewTile");
    QCOMPARE(tiles.size(), 5);
    for (auto *tile : tiles)
        QTRY_VERIFY(tile->isVisible() && !tile->visibleRegion().isEmpty());
    if (!capture.isEmpty())
        QVERIFY(window.grab().save(QDir(capture).filePath("overview.png")));
    QTest::mouseClick(tiles[3], Qt::LeftButton);
    QCOMPARE(mode->currentIndex(), 0);
    window.findChild<QAction *>("ToggleNavigation")->trigger();
    window.findChild<QAction *>("ToggleInspector")->trigger();
    QVERIFY(window.findChild<QWidget *>("GroupNavigation")->isHidden());
    QVERIFY(window.findChild<QWidget *>("Inspector")->isHidden());
    QVERIFY(window.close());
    QSettings stored(QSettings::IniFormat, QSettings::UserScope, "XRItools", "XRICompare");
    QCOMPARE(stored.value("compare/layout/leftCollapsed").toBool(), true);
    QCOMPARE(stored.value("compare/layout/rightCollapsed").toBool(), true);
    ProjectWindow reopened;
    QVERIFY(reopened.openProject(path));
    reopened.show();
    QVERIFY(reopened.findChild<QWidget *>("GroupNavigation")->isHidden());
    QVERIFY(reopened.findChild<QWidget *>("Inspector")->isHidden());
    QCOMPARE(reopened.size(), QSize(1024, 640));
    QTRY_VERIFY(!reopened.findChild<QProgressBar *>("LoadProgress")->isVisible());
}

static void acceptImport(ProjectWindow &window, bool currentTarget = false, bool includeDuplicates = false) {
    QTRY_VERIFY(window.findChild<QTableWidget *>("ImportTable") && window.findChild<QTableWidget *>("ImportTable")->isVisible());
    auto *table = window.findChild<QTableWidget *>("ImportTable");
    const auto target = window.findChild<QListWidget *>("GroupList")->currentItem();
    for (int i = 0; i < table->rowCount(); ++i) {
        if (includeDuplicates && table->item(i, 0)->flags().testFlag(Qt::ItemIsUserCheckable))
            table->item(i, 0)->setCheckState(Qt::Checked);
        if (currentTarget && target)
            if (auto *cell = table->cellWidget(i, 6))
                if (auto *combo = cell->findChild<QComboBox *>("ImportTarget"))
                    combo->setCurrentIndex(combo->findData(target->data(Qt::UserRole)));
    }
    auto *apply = window.findChild<QPushButton *>("ApplyImport");
    QVERIFY(apply && apply->isEnabled());
    apply->click();
    QTRY_VERIFY(!window.findChild<QWidget *>("ImportDrawer") || !window.findChild<QWidget *>("ImportDrawer")->isVisible());
}

static QByteArray nearTable(const QStringList &groups, bool corrected = true, double low = 277, double high = 311) {
    QString data = "Energy Transfer (eV)";
    for (const auto &group : groups) {
        data += '\t' + group + "_input";
        data += '\t' + group + "_background_polynomial";
        data += '\t' + group + "_background_total";
        if (corrected)
            data += '\t' + group + "_corrected";
    }
    data += '\n';
    for (int i = 0; i < 3; ++i) {
        data += QString::number(low + (high - low) / 2 * i);
        for (int j = 0; j < groups.size(); ++j) {
            data += QStringLiteral("\t%1\t1\t1").arg(i + j + 4);
            if (corrected)
                data += QStringLiteral("\t%1").arg(i + j + 3);
        }
        data += '\n';
    }
    return data.toUtf8();
}

void CompareTests::importProducts() {
    QTemporaryDir directory;
    QVERIFY(QDir(directory.path()).mkpath("level1/a/b/c/d"));
    QVERIFY(QDir(directory.path()).mkpath("level2"));
    const QByteArray stack = "Energy(eV)\tIntensity\tVB\tVU\n277\t9\t4\t5\n284\t13\t7\t6\n311\t14\t6\t8\n";
    const auto full = writeFile(directory, stack, "level1/spectrum_data.txt");
    const auto partial = writeFile(directory, stack, "level2/spectrum_data.txt");
    QVERIFY(!writeFile(directory, R"({"schema":"xri.run","status":"completed"})", "level1/run.json").isEmpty());
    QVERIFY(!writeFile(directory, R"({"edge_group":"C_K","sample_name":"Diamond","energy_step_eV":0.2,"normalize_xrs":true,"normalize_elastic":false,"modules":["VB","VU"]})", "level1/spectrum_info.json").isEmpty());
    QVERIFY(!writeFile(directory, R"({"edge_group":"C_K","sample_name":"Graphite","normalize_xrs":false})", "level2/spectrum_info.json").isEmpty());
    const auto first = writeFile(directory, nearTable({"VU"}), "near_C_K_vu.txt");
    const auto second = writeFile(directory, nearTable({"VB"}), "near_C_K_vb.txt");
    const auto both = writeFile(directory, nearTable({"VB","VU"}), "near_C_K_mixed.txt");
    const auto raw = writeFile(directory, nearTable({"VB"}, false), "near_C_K_raw.txt");
    const auto attach = writeFile(directory, "{}", "example.roi.json");
    const auto h5 = writeFile(directory, "placeholder", "example.h5");
    const auto other = writeFile(directory, "not spectroscopy", "notes.md");
    const auto depth3 = writeFile(directory, nearTable({"VB"}), "level1/a/b/depth3.txt");
    const auto tooDeep = writeFile(directory, nearTable({"VB"}), "level1/a/b/c/depth4.txt");
    const auto rows = inspectImports({directory.path()});
    const auto matching = [&rows](const QString &path) {
        QVector<ImportRow> result;
        for (const auto &row : rows)
            if (row.source.path == path)
                result.append(row);
        return result;
    };
    QCOMPARE(matching(full).size(), 1);
    QCOMPARE(matching(partial).size(), 1);
    QCOMPARE(matching(full).front().product, Product::Stack);
    QCOMPARE(matching(full).front().source.level, MetadataLevel::Complete);
    QCOMPARE(matching(full).front().source.edge, QStringLiteral("C_K"));
    QCOMPARE(matching(full).front().source.sample, QStringLiteral("Diamond"));
    QCOMPARE(matching(full).front().source.step, std::optional<double>(.2));
    QCOMPARE(matching(full).front().source.normalizeXrs, std::optional<bool>(true));
    QCOMPARE(matching(full).front().source.normalizeElastic, std::optional<bool>(false));
    QCOMPARE(matching(partial).front().source.level, MetadataLevel::Partial);
    QVERIFY(mixedI0({matching(full).front().source, matching(partial).front().source}));
    const auto vu = matching(first), vb = matching(second), mixed = matching(both);
    QCOMPARE(vu.size(), 1);
    QCOMPARE(vb.size(), 1);
    QCOMPARE(mixed.size(), 2);
    QCOMPARE(vu[0].product, Product::NearEdge);
    QCOMPARE(vu[0].name, QStringLiteral("near_C_K_vu · VU corrected"));
    QCOMPARE(vb[0].name, QStringLiteral("near_C_K_vb · VB corrected"));
    QCOMPARE(mixed[0].name, QStringLiteral("near_C_K_mixed · VB corrected"));
    QCOMPARE(mixed[1].name, QStringLiteral("near_C_K_mixed · VU corrected"));
    QCOMPARE(matching(raw).front().column, QStringLiteral("VB_input"));
    QCOMPARE(vu[0].source.level, MetadataLevel::Inferred);
    QCOMPARE(vu[0].edgeHint, QStringLiteral("C_K"));
    QVERIFY(vu[0].source.edge.isEmpty());
    QCOMPARE(matching(attach).front().product, Product::Attachment);
    QCOMPARE(matching(h5).front().product, Product::Attachment);
    QCOMPARE(matching(other).front().product, Product::Unknown);
    QCOMPARE(matching(depth3).size(), 1);
    QVERIFY(matching(tooDeep).isEmpty());

    const auto unsorted = writeFile(directory, "Energy(eV)\tIntensity\n299\t2\n298\t4\n", "unsorted.txt");
    const auto nonfinite = writeFile(directory, "Energy(eV)\tIntensity\n298\t2\n299\tnan\n300\t5\n", "nonfinite.txt");
    for (const auto &path : {unsorted, nonfinite})
        QVERIFY(!inspectImports({path}).front().error.isEmpty());

    useSettings(directory);
    auto project = CompareProject::create("Metadata");
    auto &target = project.groups.front();
    target.name = "C_K";
    target.autoWindow = false;
    target.window = {500, 520};
    const auto destination = directory.filePath("metadata.compare.json");
    QString error;
    QVERIFY(project.save(destination, error));
    ProjectWindow window;
    QVERIFY(window.openProject(destination));
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(full), QUrl::fromLocalFile(partial), QUrl::fromLocalFile(first)});
    QTRY_VERIFY(window.findChild<QTableWidget *>("ImportTable"));
    auto *table = window.findChild<QTableWidget *>("ImportTable");
    for (const auto &[row, level] : {std::pair{0, MetadataLevel::Complete}, {1, MetadataLevel::Partial}, {2, MetadataLevel::Inferred}})
        QCOMPARE(table->item(row, 2)->data(Qt::UserRole).toInt(), int(level));
    auto *targetChoice = table->cellWidget(0, 6)->findChild<QComboBox *>("ImportTarget");
    QCOMPARE(targetChoice->currentData().toString(), QStringLiteral("@unclassified"));
    table->item(1, 0)->setCheckState(Qt::Checked);
    auto *i0 = window.findChild<QLabel *>("ImportI0Warning");
    QVERIFY(i0->isVisible());
    window.findChild<QPushButton *>("ApplyImport")->click();
    QVERIFY(window.findChild<QLabel *>("GroupImportWarning")->isVisible());
}

void CompareTests::importDrawer() {
    QTemporaryDir directory;
    useSettings(directory);
    QVERIFY(QDir(directory.path()).mkpath("bad"));
    const auto data = nearTable({"VU"});
    const auto first = writeFile(directory, data, "near_C_K_a.txt");
    const auto same = writeFile(directory, data, "near_C_K_b.txt");
    const auto bad = writeFile(directory, "Energy(eV)\tIntensity\tVU\n277\t3\t5\n311\t4\t7\n", "bad/spectrum_data.txt");
    const auto unknown = writeFile(directory, "anything", "notes.md");
    const auto raw = writeFile(directory, nearTable({"VB"}, false, 278.6, 311.2), "near_C_K_raw.txt");
    const auto attachment = writeFile(directory, "{}", "data.roi.json");
    const auto path = makeProject(directory, 1, 0);
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(first)});
    QTRY_VERIFY(window.findChild<QTableWidget *>("ImportTable") && window.findChild<QTableWidget *>("ImportTable")->isVisible());
    auto *table = window.findChild<QTableWidget *>("ImportTable");
    table->item(0, 0)->setText("Reviewed");
    dropUrls(window, {QUrl::fromLocalFile(same), QUrl::fromLocalFile(bad), QUrl::fromLocalFile(unknown),
                      QUrl::fromLocalFile(raw), QUrl::fromLocalFile(attachment)});
    QTRY_COMPARE(table->rowCount(), 6);
    QCOMPARE(table->item(0, 0)->text(), QStringLiteral("Reviewed"));
    QCOMPARE(table->item(0, 0)->checkState(), Qt::Checked);
    QCOMPARE(table->item(1, 0)->checkState(), Qt::Unchecked);
    QVERIFY(!table->item(2, 0)->flags().testFlag(Qt::ItemIsUserCheckable));
    QVERIFY(!table->item(3, 0)->flags().testFlag(Qt::ItemIsUserCheckable));
    QVERIFY(!table->item(2, 7)->text().isEmpty());
    QCOMPARE(table->item(0, 2)->data(Qt::UserRole).toInt(), int(MetadataLevel::Inferred));
    auto *destination = table->cellWidget(0, 6)->findChild<QComboBox *>("ImportTarget");
    QCOMPARE(destination->currentData().toString(), QStringLiteral("@unclassified"));
    auto *apply = window.findChild<QPushButton *>("ApplyImport");
    auto *confirm = window.findChild<QCheckBox *>("ConfirmMixedQuantities");
    QVERIFY(confirm->isVisible());
    QVERIFY(!apply->isEnabled());
    QVERIFY(!QApplication::activeModalWidget());
    confirm->setChecked(true);
    table->item(5, 0)->setCheckState(Qt::Checked);
    apply->click();
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    QTRY_COMPARE(canvas->curves().size(), 2);
    QTRY_VERIFY(!window.isWindowModified());
    CompareProject saved;
    QString error;
    QVERIFY2(CompareProject::load(path, saved, error), qPrintable(error));
    QCOMPARE(saved.attachments.size(), 1);
    const auto &unclassified = saved.groups.back();
    QVERIFY(unclassified.unclassified);
    QCOMPARE(unclassified.window.low, 278.6);
    QCOMPARE(unclassified.window.high, 311.);
    const auto &source = unclassified.series[0].source.value();
    QCOMPARE(source.level, MetadataLevel::Inferred);
    QCOMPARE(source.sha256.size(), 64);
    QCOMPARE(source.contentSha256.size(), 64);
    QVERIFY(source.edge.isEmpty() && source.sample.isEmpty());
    QVERIFY(source.modified.isValid());
    QCOMPARE(source.size, QFileInfo(first).size());
    QCOMPARE(saved.sourceCache.size(), 2);
}

void CompareTests::reloadSourceSnapshot() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto source = writeFile(directory, nearTable({"VB"}), "sample_C_K.txt");
    const auto path = makeProject(directory, 1, 0);
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(source)});
    acceptImport(window);
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    const auto previous = canvas->curves().front().raw;
    const auto digest = canvas->curves().front().style.source->sha256;
    QTRY_VERIFY(!window.isWindowModified());
    auto revised = nearTable({"VB"});
    revised.replace("\t3\n", "\t13\n");
    QCOMPARE(writeFile(directory, revised, "sample_C_K.txt"), source);
    QVERIFY(window.openProject(path));
    QCOMPARE(canvas->curves().front().raw, previous);
    auto *bar = window.findChild<QListWidget *>("SeriesBar");
    clickChip(bar, 0);
    auto *link = window.findChild<QLabel *>("ReloadSource");
    QVERIFY(QMetaObject::invokeMethod(link, "linkActivated", Q_ARG(QString, "activate")));
    QTRY_VERIFY(window.findChild<QAction *>("KeepSourceData"));
    window.findChild<QAction *>("KeepSourceData")->trigger();
    QCOMPARE(canvas->curves().front().raw, previous);
    if (auto *menu = window.findChild<QMenu *>("ReloadSourceMenu"))
        menu->close();
    QVERIFY(QMetaObject::invokeMethod(link, "linkActivated", Q_ARG(QString, "activate")));
    QTRY_VERIFY(window.findChild<QAction *>("RefreshSourceData") && window.findChild<QMenu *>("ReloadSourceMenu")->isVisible());
    window.findChild<QAction *>("RefreshSourceData")->trigger();
    QVERIFY(canvas->curves().front().style.source->sha256 != digest);
    QVERIFY(canvas->curves().front().raw != previous);
    QTRY_VERIFY(!window.isWindowModified());
}

void CompareTests::automaticGroupWindow() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto path = makeProject(directory, 1, 0);
    const auto first = writeFile(directory, "Energy(eV)\tIntensity\n519.25\t2\n535\t3\n552\t2\n", "first");
    const auto higher = writeFile(directory, "Energy(eV)\tIntensity\n520.5\t2\n551\t3\n555.75\t2\n", "higher");
    const auto wider = writeFile(directory, "Energy(eV)\tIntensity\n518.125\t2\n540\t3\n563.25\t2\n", "wider");
    ProjectWindow window;
    QVERIFY(window.openProject(path));
    window.show();
    auto *automatic = window.findChild<QCheckBox *>("AutomaticWindow");
    automatic->setChecked(true);
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    dropUrls(window, {QUrl::fromLocalFile(first), QUrl::fromLocalFile(higher)});
    acceptImport(window, true);
    QTRY_COMPARE(canvas->curves().size(), 2);
    QCOMPARE(canvas->curves().front().effective.window.low, 520.5);
    QCOMPARE(canvas->curves().front().effective.window.high, 552.0);
    automatic->setChecked(false);
    dropUrls(window, {QUrl::fromLocalFile(wider)});
    acceptImport(window, true);
    QTRY_COMPARE(canvas->curves().size(), 3);
    QCOMPARE(canvas->curves().front().effective.window.low, 520.5);
    automatic->setChecked(true);
    QCOMPARE(canvas->curves().front().effective.window.low, 520.5);
    QCOMPARE(canvas->curves().front().effective.window.high, 552.0);
    auto *bar = window.findChild<QListWidget *>("SeriesBar");
    clickChip(bar, 2);
    acceptRemoval(window);
    QTest::keyClick(bar, Qt::Key_Delete);
    QCOMPARE(canvas->curves().size(), 2);
    QCOMPARE(canvas->curves().front().effective.window.high, 552.0);
    QTRY_VERIFY(!window.isWindowModified());
    CompareProject loaded;
    QString error;
    QVERIFY2(CompareProject::load(path, loaded, error), qPrintable(error));
    QCOMPARE(loaded.groups.front().window.low, 520.5);
    QCOMPARE(loaded.groups.front().window.high, 552.0);
}

void CompareTests::importArbitraryNames() {
    QTemporaryDir directory;
    useSettings(directory);
    QVERIFY(QDir(directory.path()).mkpath("batch/first/second/third"));
    const QByteArray tsv = QByteArray::fromHex("efbbbf") +
        "Intensity\t energy Transfer ( eV )\r\n2\t280\r\n3\t290\r\n2\t310\r\n";
    const auto selected = writeFile(directory, tsv, QStringLiteral("样品 1.CSV"));
    const auto dropped = writeFile(directory, tsv, QStringLiteral("sample.compare.json"));
    const auto noExtension = writeFile(directory, tsv, QStringLiteral("无后缀"));
    const auto canonical = writeFile(directory, QByteArray("Energy(eV)\tIntensity\n280\t2\n290\t3\n310\t2\n"), "batch/first/second/spectrum_data.txt");
    const auto nested = writeFile(directory, QByteArray("Energy(eV)\tIntensity\n280\t2\n290\t4\n310\t2\n"), "batch/first/second/third/spectrum_data.txt");
    QVERIFY(!writeFile(directory, tsv, "batch/other.bin").isEmpty());
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(directory, 1, 0)));
    window.show();
    const auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    pickPath(window, selected);
    window.findChild<QAction *>("AddFromFiles")->trigger();
    acceptImport(window, true);
    QTRY_COMPARE(canvas->curves().size(), 1);
    dropUrls(window, {QUrl::fromLocalFile(dropped), QUrl::fromLocalFile(noExtension),
                      QUrl::fromLocalFile(directory.filePath("batch"))});
    acceptImport(window, true, true);
    QTRY_COMPARE(canvas->curves().size(), 5);
    QStringList sources;
    for (const auto &curve : canvas->curves()) {
        QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
        sources.append(curve.style.sourcePath);
    }
    for (const auto &source : {selected, dropped, noExtension, canonical, nested})
        QVERIFY(sources.contains(QFileInfo(source).canonicalFilePath()));
}

void CompareTests::projectWorkflow() {
    QTemporaryDir directory;
    useSettings(directory);
    ProjectWindow window;
    window.show();
    QTest::mouseClick(window.findChild<QPushButton *>("NewProject"), Qt::LeftButton);
    QVERIFY(!QApplication::activeModalWidget());
    const auto tsv = QByteArray("Energy(eV)\tIntensity\n240\t1\n270\t2\n280\t3\n300\t6\n350\t4\n");
    auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    auto *label = window.findChild<QLabel *>("WindowLabel");
    auto *groupList = window.findChild<QListWidget *>("GroupList");
    for (int group = 0; group < 2; ++group) {
        if (group > 0)
            QTest::mouseClick(window.findChild<QToolButton *>("AddGroupButton"), Qt::LeftButton);
        QList<QUrl> paths;
        for (int i = 0; i < 3; ++i)
            paths.append(QUrl::fromLocalFile(writeFile(directory, tsv, QStringLiteral("%1_%2").arg(group).arg(i))));
        dropUrls(window, paths);
        acceptImport(window, true, true);
        QTRY_COMPARE(canvas->curves().size(), 3);
        QVERIFY(canvas->curves().front().normalized.area > 0);
        auto *band = canvas->findChild<QWidget *>("NormalizationBand");
        // Narrow the window by dragging its right endpoint into the measured span.
        const auto point = band->geometry().topRight() - QPoint(2, -5);
        const auto end = point - QPoint(20 + group * 10, 0);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, point);
        QMouseEvent move(QEvent::MouseMove, QPointF(end), QPointF(canvas->mapToGlobal(end)),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(canvas, &move);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, end);
        QVERIFY(canvas->curves().front().effective.window.high < 350);
    }
    groupList->setCurrentRow(0);
    QVERIFY(!QApplication::activeModalWidget());
    QTest::keyClick(label, Qt::Key_Z, Qt::ControlModifier);
    const auto destination = directory.filePath("Saved.compare.json");
    pickPath(window, destination);
    window.findChild<QAction *>("ProjectSaveAs")->trigger();
    QVERIFY(QFileInfo(destination).isFile());
    QVERIFY(window.openProject(destination));
    QTRY_VERIFY(canvas->curves().front().normalized.area > 0);
    QCOMPARE(groupList->count(), 2);
    QCOMPARE(canvas->curves().size(), 3);
    groupList->setCurrentRow(1);
    QCOMPARE(canvas->curves().size(), 3);
    QCOMPARE(canvas->curves().front().effective.window.high, 350.);
    QVERIFY(!QApplication::activeModalWidget());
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
    const auto overview = directory.filePath("overview.svg");
    QVERIFY2(exportOverview(overview, ExportFormat::Svg, {group, group, group}, sources, error), qPrintable(error));
    QVERIFY(QSvgRenderer(overview).isValid());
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
    group.name = "C_K";
    group.autoWindow = true;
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
    acceptImport(window);
    const auto *canvas = window.findChild<RootCanvas *>("PlotCanvas");
    QVERIFY(canvas);
    QTRY_COMPARE(canvas->curves().size(), 2);
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWindowModified(), 2000);
    for (const auto &curve : canvas->curves()) {
        QVERIFY2(curve.error.isEmpty(), qPrintable(curve.error));
        QCOMPARE(curve.normalized.coverage, 1.0);
        QCOMPARE(curve.plotted.size(), curve.energy.size());
        QVERIFY(curve.normalized.area > 0);
        const auto unitArea = normalize(curve.energy, curve.normalized.values, curve.effective.window, {}).area;
        QVERIFY(std::abs(unitArea - 1) < 1e-12);
    }

    if (!acceptance.isEmpty()) {
        for (const auto &[format, file] : {std::pair{ExportFormat::Png, "Carbon-K.png"},
                 {ExportFormat::Svg, "Carbon-K.svg"}, {ExportFormat::Pdf, "Carbon-K.pdf"},
                 {ExportFormat::Tsv, "Carbon-K.tsv"}})
            QVERIFY2(exportGroup(QDir(qa).filePath(file), format, 177.8, group, *canvas, error), qPrintable(error));
    }
}

void CompareTests::realImportResults() {
    const auto input = qEnvironmentVariable("XRI_COMPARE_REAL_ROOT");
    if (input.isEmpty() || !QFileInfo(input).isDir())
        QSKIP("Local spectroscopy results are unavailable.");
    const QDir directory(input);
    const auto names = directory.entryList({"black_Ni_L23_near_edge_*.txt"}, QDir::Files, QDir::Name);
    if (names.size() < 2)
        QSKIP("The two real near-edge duplicates are unavailable.");
    const auto rows = inspectImports({input});
    QVector<ImportRow> black;
    int stacks = 0, attachments = 0, unknown = 0;
    for (const auto &row : rows) {
        if (row.product == Product::Stack && row.error.isEmpty())
            ++stacks;
        if (row.product == Product::Attachment)
            ++attachments;
        if (row.product == Product::Unknown)
            ++unknown;
        const auto name = QFileInfo(row.source.path).fileName();
        if (name == names[0] || name == names[1])
            black.append(row);
    }
    QVERIFY(stacks >= 3);
    QVERIFY(attachments > 0);
    QVERIFY(unknown > 0);
    QCOMPARE(black.size(), 4);
    for (const auto &row : black) {
        QVERIFY2(row.error.isEmpty(), qPrintable(row.error));
        QCOMPARE(row.product, Product::NearEdge);
        QCOMPARE(row.source.level, MetadataLevel::Inferred);
        QCOMPARE(row.edgeHint, QStringLiteral("Si_L23"));
        QVERIFY(row.source.edge.isEmpty());
        QCOMPARE(row.spectrum.energy.size(), 339);
    }
    QCOMPARE(fingerprint(black[0].spectrum, black[0].column), fingerprint(black[2].spectrum, black[2].column));
    QCOMPARE(fingerprint(black[1].spectrum, black[1].column), fingerprint(black[3].spectrum, black[3].column));

    QTemporaryDir settings;
    useSettings(settings);
    ProjectWindow window;
    QVERIFY(window.openProject(makeProject(settings, 1, 0)));
    window.show();
    dropUrls(window, {QUrl::fromLocalFile(input)});
    QTRY_VERIFY(window.findChild<QTableWidget *>("ImportTable") && window.findChild<QTableWidget *>("ImportTable")->isVisible());
    auto *table = window.findChild<QTableWidget *>("ImportTable");
    QCOMPARE(table->rowCount(), rows.size());
    int checkedBlack = 0;
    for (int row = 0; row < table->rowCount(); ++row)
        if (table->item(row, 0)->toolTip().contains("black_Ni_L23_near_edge_") &&
            table->item(row, 0)->checkState() == Qt::Checked)
            ++checkedBlack;
    QCOMPARE(checkedBlack, 2);
    const auto acceptance = qEnvironmentVariable("XRI_COMPARE_ACCEPTANCE_DIRECTORY");
    if (!acceptance.isEmpty()) {
        QVERIFY(QDir().mkpath(acceptance));
        QVERIFY(window.grab().save(QDir(acceptance).filePath("import-review.png")));
    }
}

void CompareTests::languageSwitch() {
    QTemporaryDir directory;
    useSettings(directory);
    const auto path = makeProject(directory, 1, 0);
    QStringList args;
    QString chineseLabel;
    {
        QTranslator translator;
        UiLanguage::configure(*qApp, "zh_CN", translator);
        const auto remove = qScopeGuard([&] { qApp->removeTranslator(&translator); });
        QVERIFY(!translator.isEmpty());
        ProjectWindow window(nullptr, [&](const QStringList &arguments) { args = arguments; return true; });
        QVERIFY(window.openProject(path));
        window.show();
        auto *add = window.findChild<QToolButton *>("AddSpectra");
        auto *english = window.findChild<QAction *>("Language_en");
        auto *chinese = window.findChild<QAction *>("Language_zh_CN");
        QVERIFY(add && english && chinese && chinese->isChecked());
        chineseLabel = add->text();
        QVERIFY(!chineseLabel.isEmpty());
        english->trigger();
        QCOMPARE(args, (QStringList{"--language", "en", "--project", path}));
        QVERIFY(!window.isVisible());
    }
    {
        QTranslator translator;
        UiLanguage::configure(*qApp, "en", translator);
        const auto remove = qScopeGuard([&] { qApp->removeTranslator(&translator); });
        QVERIFY(!translator.isEmpty());
        ProjectWindow window(nullptr, [&](const QStringList &arguments) { args = arguments; return true; }, "en");
        QVERIFY(window.openProject(path));
        window.show();
        auto *add = window.findChild<QToolButton *>("AddSpectra");
        auto *english = window.findChild<QAction *>("Language_en");
        auto *chinese = window.findChild<QAction *>("Language_zh_CN");
        QVERIFY(add && english && chinese && english->isChecked());
        QVERIFY(add->text() != chineseLabel);
        chinese->trigger();
        QCOMPARE(args, (QStringList{"--language", "zh_CN", "--project", path}));
    }
}

QTEST_MAIN(CompareTests)
#include "CompareTests.moc"
