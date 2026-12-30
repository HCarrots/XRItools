#include "MainWindow.h"
#include "AirBackgroundPanel.h"
#include "AirImageWorkspace.h"
#include "BondWorkspace.h"
#include "ImagingDialog.h"
#include "ImagingIO.h"
#include "RoiDetectionDialog.h"
#include "RoiDialog.h"
#include "SampleBrowser.h"
#include "ScanEnergy.h"
#include "ScientificPlot.h"
#include "SpectroscopyDialog.h"
#include "UiLanguage.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include "compare/ProjectWindow.h"
#include "prediction/PredictionPage.h"
#include "qmerge/QMergePage.h"
#include <QDataStream>
#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QtConcurrent/QtConcurrentRun>
#include <QtWidgets>
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

namespace {
constexpr int PathRole = Qt::UserRole, GroupRole = Qt::UserRole + 1, LoadedRole = Qt::UserRole + 2,
              DepthRole = Qt::UserRole + 3, FileRole = Qt::UserRole + 4, SessionRole = Qt::UserRole + 5,
              LoadingRole = Qt::UserRole + 6, EnergyPathRole = Qt::UserRole + 7, EnergySummaryRole = Qt::UserRole + 8;
const QString energyChannel = QStringLiteral("/entry/instrument/M_DCM_B5Energy");
const QString energyReadback = energyChannel + "_readback";
const QString energySetpoint = energyChannel + "_setpoint";
#ifdef Q_OS_WIN
constexpr auto FilePathCase = Qt::CaseInsensitive;
#else
constexpr auto FilePathCase = Qt::CaseSensitive;
#endif

QString resolvedFilePath(const QString &path) {
    const QFileInfo info(path);
    const auto canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? info.absoluteFilePath() : canonical;
}

struct FileCheck {
    QString file, error, energyPath, energySummary;
};

FileCheck checkFile(const QString &path) {
    const auto file = resolvedFilePath(path);
    try {
        HdfFile::checkReadable(file);
        FileCheck result{file, {}, {}, {}};
        // Check one-dimensional scans during the normal file import. Retain
        // only the short warning, never a second copy of the detector data.
        if (HdfFile::formatFromFileName(file) == ScanFormat::Scan) {
            for (const auto &channel : {energyChannel, energyReadback, energySetpoint}) {
                const auto axis = HdfFile::read({file, channel, {}, 0, -1});
                if (!axis.error.isEmpty() || axis.sampled || axis.dims.size() != 1 || axis.values.size() < 2)
                    continue;
                const auto report = ScanEnergy::inspect(axis.values);
                if (!report.empty()) {
                    result.energyPath = channel;
                    result.energySummary = report.summary();
                    break;
                }
            }
        }
        return result;
    } catch (const std::exception &e) {
        return {{}, QFileInfo(file).fileName() + "\n" + QString::fromUtf8(e.what()), {}, {}};
    }
}

struct Branch {
    QVector<HdfNode> children;
    QString error;
};

Branch readBranch(const QString &file, const QString &path) {
    try {
        return {HdfFile::children(file, path), {}};
    } catch (const std::exception &e) {
        return {{}, QString::fromUtf8(e.what())};
    }
}

qsizetype memoryCost(const HdfNode &node) {
    qsizetype bytes = sizeof(node) + node.dims.size() * sizeof(quint64) +
                      2 * (node.name.size() + node.path.size() + node.type.size() + node.shape.size() +
                           node.link.size());
    for (const auto &[name, value] : node.attributes)
        bytes += sizeof(QPair<QString, QString>) + 2 * (name.size() + value.size());
    return bytes;
}

qsizetype memoryCost(const DataSlice &slice) {
    return sizeof(slice) + slice.values.size() * sizeof(double) +
           (slice.dims.size() + slice.starts.size() + slice.strides.size()) * sizeof(quint64) +
           2 * (slice.path.size() + slice.text.size());
}

QString filePathKey(const QString &path) {
    return FilePathCase == Qt::CaseInsensitive ? path.toCaseFolded() : path;
}

QTreeWidget *importFileList(QWidget *parent) {
    auto list = new QTreeWidget(parent);
    list->setHeaderLabels({QCoreApplication::translate("MainWindow", "文件名"),
                           QCoreApplication::translate("MainWindow", "完整路径")});
    list->setColumnWidth(0, 240);
    list->setRootIsDecorated(false);
    list->setAlternatingRowColors(true);
    list->setUniformRowHeights(true);
    return list;
}

void appendImportFile(QTreeWidget *list, const QString &path) {
    const auto displayPath = QDir::toNativeSeparators(path);
    auto item = new QTreeWidgetItem(list, {QFileInfo(path).fileName(), displayPath});
    item->setData(0, FileRole, path);
    item->setToolTip(0, displayPath);
    item->setToolTip(1, displayPath);
}

QString sourceFile(QTreeWidgetItem *item) {
    if (!item)
        return {};
    while (item->parent())
        item = item->parent();
    return item->data(0, FileRole).toString();
}
QString sliceValue(const DataSlice &slice, double v, int precision = 10) {
    // Integer counts can exceed ten digits across a long scan. Keep all
    // exactly representable digits in the readout and the statistics dialog.
    if (slice.summedFrames && std::abs(v) <= 0x1p53 && std::trunc(v) == v)
        return QString::number(v, 'f', 0);
    return QString::number(v, 'g', precision);
}

void showAlert(QWidget *parent, QMessageBox::Icon severity, const QString &summary,
               const QString &details = {}) {
    const auto title = severity == QMessageBox::Warning ? QCoreApplication::translate("MainWindow", "警告")
                                                        : QCoreApplication::translate("MainWindow", "报错");
    QMessageBox dialog(severity, title, summary, QMessageBox::Ok, parent);
    dialog.setTextFormat(Qt::PlainText);
    dialog.button(QMessageBox::Ok)->setText(QCoreApplication::translate("MainWindow", "确定"));
    if (!details.isEmpty())
        dialog.setDetailedText(details);
    dialog.exec();
}

// Keep the scan number and file extension readable when the toolbar is narrow.
class WorkspaceCaption : public QLabel {
    void paintEvent(QPaintEvent *) override {
        QStylePainter painter(this);
        painter.drawItemText(contentsRect(), alignment(), palette(), isEnabled(),
                             fontMetrics().elidedText(text(), Qt::ElideMiddle, contentsRect().width()), foregroundRole());
    }
};

class DatabaseFileModel : public QAbstractTableModel {
  public:
    using QAbstractTableModel::QAbstractTableModel;

    int rowCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() ? 0 : int(paths.size());
    }
    int columnCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() ? 0 : 2;
    }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override {
        if (orientation == Qt::Horizontal && role == Qt::DisplayRole)
            return section == 0 ? QCoreApplication::translate("MainWindow", "文件名")
                                : QCoreApplication::translate("MainWindow", "相对目录");
        return {};
    }
    QVariant data(const QModelIndex &index, int role) const override {
        if (!index.isValid())
            return {};
        const auto &path = paths.at(index.row());
        if (role == Qt::ToolTipRole)
            return QDir::toNativeSeparators(path);
        if (role != Qt::DisplayRole)
            return {};
        const auto separator = path.lastIndexOf('/');
        if (index.column() == 0)
            return path.mid(separator + 1);
        return separator < 0 ? QStringLiteral(".") : QDir::toNativeSeparators(path.left(separator));
    }
    void setPaths(QStringList files) {
        beginResetModel();
        paths = std::move(files);
        endResetModel();
    }
    const QString &pathAt(int row) const {
        return paths.at(row);
    }

  private:
    QStringList paths;
};
} // namespace

class SliceTableModel : public QAbstractTableModel {
  public:
    explicit SliceTableModel(QObject *parent) : QAbstractTableModel(parent) {}
    DataSlice slice;
    ScanEnergy::Report energy;
    void setSlice(const DataSlice &s, const ScanEnergy::Report &report = {}) {
        beginResetModel();
        slice = s;
        energy = report;
        endResetModel();
    }
    int rowCount(const QModelIndex &p = {}) const override {
        return p.isValid() ? 0 : (slice.yAxis >= 0 ? slice.height : slice.width);
    }
    int columnCount(const QModelIndex &p = {}) const override {
        return p.isValid() ? 0 : (slice.yAxis >= 0 ? slice.width : energy.empty() ? 1 : 3);
    }
    QVariant data(const QModelIndex &i, int role) const override {
        if (!i.isValid() || slice.values.isEmpty())
            return {};
        if (role == Qt::TextAlignmentRole)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        if (!energy.empty()) {
            const int n = i.row();
            const auto mark = energy.marks.value(n);
            if (mark != ScanEnergy::Mark::Normal) {
                if (role == Qt::BackgroundRole)
                    return QColor(mark == ScanEnergy::Mark::Repeat ? "#fce0df" :
                                  mark == ScanEnergy::Mark::Jump ? "#ffebc5" : "#f0e4fa");
                if (role == Qt::ForegroundRole)
                    return QColor("#612e14");
                if (role == Qt::ToolTipRole)
                    return ScanEnergy::label(mark) + "  " + QString::number(n);
            }
            if (role == Qt::DisplayRole || role == Qt::UserRole) {
                if (i.column() == 2)
                    return ScanEnergy::label(mark);
                if (i.column() == 1)
                    return n ? QString::number(1000. * (slice.values[n] - slice.values[n-1]), 'g',
                                               role == Qt::UserRole ? 17 : 8) : QString{};
            }
        }
        if (role == Qt::DisplayRole || role == Qt::UserRole) {
            int n = slice.yAxis >= 0 ? i.row() * slice.width + i.column() : i.row();
            if (role == Qt::UserRole)
                return QString::number(slice.values.value(n), 'g', std::numeric_limits<double>::max_digits10);
            return sliceValue(slice, slice.values.value(n));
        }
        return {};
    }
    QVariant headerData(int s, Qt::Orientation o, int role) const override {
        if (role != Qt::DisplayRole)
            return {};
        if (!energy.empty() && o == Qt::Horizontal)
            return s == 0 ? QStringLiteral("E / keV") : s == 1 ? QStringLiteral("ΔE / eV")
                     : QCoreApplication::translate("MainWindow", "能量检查");
        if (slice.yAxis < 0 && o == Qt::Horizontal)
            return QStringLiteral("Value");
        int axis = o == Qt::Horizontal ? slice.xAxis : (slice.yAxis >= 0 ? slice.yAxis : slice.xAxis);
        return QString::number(slice.starts.value(axis, 0) + quint64(s) * slice.strides.value(axis, 1));
    }
};

MainWindow::MainWindow(QWidget *parent, Relaunch relaunch, const QString &language)
    : QMainWindow(parent), m_relaunch(std::move(relaunch)),
      m_language(language.isEmpty() ? UiLanguage::preference() : language) {
    setObjectName("XRI.MainWindow");
    setWindowTitle(tr("XRI — 非共振非弹性散射成像数据处理工具"));
    resize(1440, 940);
    setMinimumSize(920, 580);
    setAcceptDrops(true);
    m_book.startProject(tr("未命名项目"));
    m_book.samples.append(SampleStore::Sample::create(tr("样品 1")));
    buildUi();
    refreshSampleContext();
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(90);
    connect(&m_debounce, &QTimer::timeout, this, &MainWindow::startRead);
    connect(&m_inspector, &QFutureWatcher<Inspection>::finished, this, &MainWindow::finishInspection);
    connect(&m_watcher, &QFutureWatcher<DataSlice>::finished, this, &MainWindow::finishRead);
    connect(&m_exportWatcher, &QFutureWatcher<QString>::finished, this, [this] {
        m_exporting = false;
        m_exportError = m_exportWatcher.result();
        m_exportProgress->hide();
        updateStatusVisibility();
        syncFiles();
        if (m_exportError.isEmpty())
            statusBar()->showMessage(tr("导出完成"), 3500);
        else if (m_exportError == tr("文件导出已取消。"))
            statusBar()->showMessage(m_exportError, 3500);
        else
            showAlert(this, QMessageBox::Critical, tr("导出失败。\n%1").arg(m_exportError));
    });
    m_playTimer.setInterval(120);
    connect(&m_playTimer, &QTimer::timeout, this, [this] {
        if (!isReading()) {
            if (m_frame->value() >= m_frame->maximum()) {
                m_play->setChecked(false);
                return;
            }
            m_frame->setValue(m_frame->value() + 1);
        }
    });
    restoreGeometry(StateStore::value(StateStore::Key::Geometry).toByteArray());
    if (!m_browser->restoreState(StateStore::value(StateStore::Key::Splitter).toByteArray()))
        m_browser->setSizes({345, width() - 345});
}
MainWindow::~MainWindow() {
    SavePaths::releaseSampleDirectory(this);
    m_exportCancel.store(true);
    m_readCancel.store(true);
    m_exportWatcher.waitForFinished();
    m_watcher.waitForFinished();
}

void MainWindow::buildUi() {
    auto *project = menuBar()->addMenu(tr("项目(&P)"));
    project->setObjectName("ProjectMenu");
    project->setToolTipsVisible(true);
    auto *create = project->addAction(WorkflowUi::icon("plus"), tr("新建项目…"), QKeySequence::New);
    create->setObjectName("NewProject");
    connect(create, &QAction::triggered, this, &MainWindow::createProject);
    auto *restore = project->addAction(WorkflowUi::icon("folder-open"), tr("打开项目…"), QKeySequence::Open);
    restore->setObjectName("RestoreWorkspace");
    connect(restore, &QAction::triggered, this, [this] {
        const auto start = m_book.path.isEmpty() ? StateStore::lastDirectory(StateStore::Directory::Data)
                                                : QFileInfo(m_book.path).absolutePath();
        openSessionInteractive(QFileDialog::getOpenFileName(this, tr("打开项目"), start,
            tr("XRI 项目 (*.xri);;旧版工作区与样品 (*.workspace.json *.sample.json);;JSON (*.json)")));
    });
    buildSampleActions(project);
    auto *selectWorkspace = project->addAction(WorkflowUi::icon("folder-open"), tr("打开项目工作区"));
    selectWorkspace->setObjectName("SpecifyWorkspace");
    connect(selectWorkspace, &QAction::triggered, this, [this] {
        if (m_book.root.isEmpty() && !saveCurrent())
            return;
        if (!QFileInfo(m_book.root).isDir() || !QDesktopServices::openUrl(QUrl::fromLocalFile(m_book.root)))
            statusBar()->showMessage(tr("项目工作区不可用：%1").arg(m_book.root), 5000);
    });
    auto fileMenu = menuBar()->addMenu(tr("文件(&F)"));
    fileMenu->setObjectName("FileMenu");
    fileMenu->setToolTipsVisible(true);
    auto open =
        fileMenu->addAction(WorkflowUi::icon("folder-open"), tr("导入扫描(&I)…"), QKeySequence("Ctrl+I"));
    open->setObjectName("ImportHdfFiles");
    connect(open, &QAction::triggered, this, &MainWindow::importHdfFiles);
    auto batch = fileMenu->addAction(WorkflowUi::icon("plus"), tr("批量导入…"), this, &MainWindow::promptToLoadData);
    batch->setObjectName("BatchImportFiles");
    batch->setShortcut(QKeySequence("Ctrl+Shift+O"));
    auto importDatabase = fileMenu->addAction(WorkflowUi::icon("folder-open"), tr("从数据库导入…"));
    importDatabase->setObjectName("ImportDatabaseHdfFiles");
    connect(importDatabase, &QAction::triggered, this, &MainWindow::importDatabaseFiles);
    m_exportAction = fileMenu->addAction(WorkflowUi::icon("download"), tr("导出副本…"));
    m_exportAction->setObjectName("ExportHdfFile");
    connect(m_exportAction, &QAction::triggered, this, [this] {
        const QFileInfo file(m_file);
        const auto path = SavePaths::manualFile(this, tr("导出完整 HDF5 / NeXus 文件副本"),
                                                "HDF5 / NeXus (*.nxs *.h5 *.hdf5);;All files (*)",
                                                file.absoluteDir().filePath(file.completeBaseName() + "_copy." +
                                                                            file.suffix()),
                                                file.suffix(), SavePaths::Existing::Reject);
        if (!path.isEmpty())
            exportFile(path);
    });
    m_cancelExportAction = fileMenu->addAction(WorkflowUi::icon("square"), tr("停止导出"));
    m_cancelExportAction->setObjectName("CancelHdfExport");
    connect(m_cancelExportAction, &QAction::triggered, this, [this] { m_exportCancel.store(true); });
    fileMenu->addSeparator();
    m_closeFileAction =
        fileMenu->addAction(tr("关闭当前文件"), QKeySequence::Close, this, &MainWindow::closeCurrentFile);
    m_closeFileAction->setObjectName("CloseBrowserFile");
    m_closeAllAction = fileMenu->addAction(tr("关闭全部文件"), this, &MainWindow::closeAllFiles);
    m_closeAllAction->setObjectName("CloseAllBrowserFiles");
    fileMenu->addSeparator();
    fileMenu->addAction(tr("退出(&X)"), QKeySequence::Quit, this, &QWidget::close);
    auto roiMenu = menuBar()->addMenu(tr("ROI(&R)"));
    roiMenu->setObjectName("RoiMenu");
    m_roiAction = roiMenu->addAction(WorkflowUi::icon("scan"), tr("手动选取 ROI"));
    m_roiAction->setObjectName("SelectCrystalRois");
    m_roiAction->setEnabled(false);
    connect(m_roiAction, &QAction::triggered, this, [this] { openRoi(); });
    m_automaticRoiAction = roiMenu->addAction(WorkflowUi::icon("crosshair"), tr("自动识别 ROI"));
    m_automaticRoiAction->setObjectName("DetectSpotRois");
    connect(m_automaticRoiAction, &QAction::triggered, this, [this] { openAutomaticRoi(); });
    auto textRoi = roiMenu->addAction(tr("转换旧版 ROI…"));
    textRoi->setObjectName("ConvertTextRois");
    connect(textRoi, &QAction::triggered, this, &MainWindow::convertTextRois);
    auto exportRoi = roiMenu->addAction(tr("导出旧版 ROI…"));
    exportRoi->setObjectName("ExportTextRois");
    connect(exportRoi, &QAction::triggered, this, &MainWindow::exportTextRois);
    auto analysisMenu = menuBar()->addMenu(tr("分析(&A)"));
    analysisMenu->setObjectName("AnalysisMenu");
    auto spectrum = analysisMenu->addAction(WorkflowUi::icon("chart-line"), tr("谱学"));
    spectrum->setObjectName("SpectroscopyStep0");
    connect(spectrum, &QAction::triggered, this, [this] { enterModule("spectroscopy"); });
    auto imaging = analysisMenu->addAction(WorkflowUi::icon("image"), tr("成像"));
    imaging->setObjectName("ImagingStep0");
    connect(imaging, &QAction::triggered, this, [this] { enterModule("imaging"); });
    auto contrast = analysisMenu->addAction(WorkflowUi::icon("layers"), tr("IXS 衬度分析"), this,
                                            [this] { enterModule("ixs"); });
    contrast->setObjectName("OpenBondWorkspace");
    auto *tools = menuBar()->addMenu(tr("工具(&T)"));
    tools->setObjectName("ToolsMenu");
    auto *compareData = tools->addAction(QIcon(":/assets/compare-spectra.svg"), tr("数据比较"));
    compareData->setObjectName("OpenDataComparison");
    compareData->setToolTip(tr("在主窗口中导入、归一化和比较谱线"));
    connect(compareData, &QAction::triggered, this, [this] { openDataComparison(); });
    auto *predict = tools->addAction(QIcon(":/assets/predict-spectrum.svg"), tr("谱预测"));
    predict->setObjectName("OpenSpectrumPrediction");
    predict->setToolTip(tr("用 DABAX 或截面文件预测谱线和计数率"));
    connect(predict, &QAction::triggered, this, [this] { openPrediction(); });
    auto *air = tools->addAction(QIcon(":/assets/air-scattering.svg"), tr("去空气散射"));
    air->setObjectName("OpenAirBackground");
    air->setToolTip(tr("从探测器图像估计弥散本底，对照原图、扣除图和光斑增强预览。"));
    connect(air, &QAction::triggered, this, [this] { enterModule("air_image", -1, {}, true); });
    auto *qMerge = tools->addAction(QIcon(":/assets/q-merge.svg"), tr("多角度 q 合并"));
    qMerge->setObjectName("OpenQMerge");
    qMerge->setIconText(tr("q 合并"));
    qMerge->setToolTip(tr("按 q 合并同一样品不同角度的逐晶体谱，检查重叠和缺测区"));
    connect(qMerge, &QAction::triggered, this, [this] { enterModule("q_merge"); });
    buildBrowserTools(open, batch, restore, m_saveSession, spectrum, imaging, contrast, compareData, predict, air, qMerge,
                      selectWorkspace);
    buildWorkspaceTools(spectrum, imaging, contrast, compareData, predict, air, qMerge);
    auto language = menuBar()->addMenu(tr("语言(&L)"));
    language->setObjectName("LanguageMenu");
    auto choices = new QActionGroup(language);
    auto addLanguage = [&](const QString &name, const QString &code) {
        auto action = language->addAction(name);
        action->setObjectName("Language_" + code);
        action->setCheckable(true);
        action->setChecked(code == m_language);
        action->setData(code);
        choices->addAction(action);
    };
    addLanguage(tr("简体中文"), "zh_CN");
    addLanguage(QStringLiteral("English"), "en");
    connect(choices, &QActionGroup::triggered, this, [this, choices](QAction *action) {
        if (action->data().toString() != m_language && !restartForLanguage(action->data().toString())) {
            for (auto *option : choices->actions())
                option->setChecked(option->data().toString() == m_language);
        }
    });
    auto help = menuBar()->addMenu(tr("帮助(&H)"));
    auto *shortcuts = help->addAction(tr("操作与快捷键…"), this, [this] {
        const auto *page = m_workspaces->currentWidget();
        const auto guide = page == m_browser ? WorkflowUi::GuidePage::Browser
                         : page == m_comparison ? WorkflowUi::GuidePage::Comparison
                         : page == m_prediction ? WorkflowUi::GuidePage::Prediction
                         : page == m_qMerge ? WorkflowUi::GuidePage::QMerge
                         : page == m_airImage ? WorkflowUi::GuidePage::AirScattering
                         : page == m_spectroscopy || qobject_cast<const AirBackgroundPanel *>(page)
                                                  ? WorkflowUi::GuidePage::Spectroscopy
                                                  : WorkflowUi::GuidePage::Analysis;
        WorkflowUi::showGuide(this, guide);
    });
    shortcuts->setObjectName("WorkbenchShortcuts");
    shortcuts->setShortcut(QKeySequence("F1"));
    help->addAction(tr("关于"), this, [this] {
        QMessageBox::about(
            this, tr("关于 XRI"),
            tr("<h3>XRI %1</h3>"
               "<p>非弹性非共振数据处理工具</p>"
               "<p>用于同步辐射 HDF5 / NeXus 数据浏览、分析晶体 ROI "
               "选取、谱学处理、三维成像与四维衬度分析。</p>"
               "<p>作者：Hu Shiqi<br>"
               "邮箱：<a href=\"mailto:husq@ihep.ac.cn\">husq@ihep.ac.cn</a><br>"
               "Copyright &copy; 2026 Hu Shiqi</p>"
               "<p>本项目源代码采用 <a href=\"https://opensource.org/license/mit\">MIT 开源协议</a>发布。<br>"
               "第三方组件遵循各自许可证，详见随附的 THIRD_PARTY.md。</p>"
               "<p>源代码：<a href=\"https://github.com/HCarrots/XRItools\">HCarrots/XRItools</a></p>")
                .arg(QCoreApplication::applicationVersion()));
    });
    auto explorerBody = new QWidget;
    auto explorerLayout = new QVBoxLayout(explorerBody);
    explorerLayout->setContentsMargins(6, 6, 6, 6);
    explorerLayout->setSpacing(6);
    auto explorerHeader = new QHBoxLayout;
    m_fileCount = new QLabel;
    m_fileCount->setObjectName("BrowserFileCount");
    m_fileCount->setProperty("sectionTitle", true);
    explorerHeader->addWidget(m_fileCount);
    explorerHeader->addStretch();
    m_followFiles = new QCheckBox(tr("同一通道"));
    m_followFiles->setObjectName("FollowBrowserDataset");
    m_followFiles->setToolTip(tr("切换文件时保持数据集、坐标轴、帧和视图类型。超过范围的索引取末帧。"));
    connect(m_followFiles, &QCheckBox::toggled, this, [this](bool follow) {
        m_followView = follow ? currentView() : FileView{};
        if (!follow)
            m_jumpLinked = false;
        m_followFiles->setEnabled(follow || m_node.numeric);
    });
    explorerHeader->addWidget(m_followFiles);
    m_importedFiles = new QToolButton;
    m_importedFiles->setObjectName("ShowImportedFiles");
    m_importedFiles->setText(tr("文件清单"));
    explorerHeader->addWidget(m_importedFiles);
    connect(m_importedFiles, &QToolButton::clicked, this, &MainWindow::showImportedFiles);
    explorerLayout->addLayout(explorerHeader);
    auto fileRow = new QHBoxLayout;
    fileRow->setSpacing(3);
    m_previousFile = WorkflowUi::tool("chevron-left", tr("上一个文件") + "  (Alt+↑)");
    m_previousFile->setObjectName("PreviousBrowserFile");
    fileRow->addWidget(m_previousFile);
    m_fileChoice = new QComboBox;
    m_fileChoice->setObjectName("BrowserActiveFile");
    m_fileChoice->setAccessibleName(tr("当前文件"));
    m_fileChoice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_fileChoice->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    fileRow->addWidget(m_fileChoice, 1);
    m_nextFile = WorkflowUi::tool("chevron-right", tr("下一个文件") + "  (Alt+↓)");
    m_nextFile->setObjectName("NextBrowserFile");
    fileRow->addWidget(m_nextFile);
    explorerLayout->addLayout(fileRow);
    connect(m_previousFile, &QToolButton::clicked, this, [this] { browseAdjacentFile(-1); });
    connect(m_nextFile, &QToolButton::clicked, this, [this] { browseAdjacentFile(1); });
    connect(m_fileChoice, &QComboBox::activated, this, [this](int index) {
        const auto file = m_fileChoice->itemData(index).toString();
        if (file != m_file)
            browseFile(file);
    });
    m_filter = new QLineEdit;
    m_filter->setObjectName("BrowserFilter");
    m_filter->setPlaceholderText(tr("筛选已加载的节点") + "  (Ctrl+F)");
    m_filter->setToolTip(tr("筛选已展开节点"));
    m_filter->setClearButtonEnabled(true);
    explorerLayout->addWidget(m_filter);
    m_filterNote = new QLabel(tr("已加载的节点中没有匹配项。"));
    m_filterNote->setProperty("muted", true);
    m_filterNote->setWordWrap(true);
    m_filterNote->hide();
    explorerLayout->addWidget(m_filterNote);
    m_tree = new QTreeWidget;
    m_tree->setObjectName("BrowserFileTree");
    m_tree->setHeaderLabels({tr("名称"), tr("维度")});
    m_tree->setAlternatingRowColors(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setAnimated(false);
    m_tree->setIndentation(15);
    m_tree->setColumnWidth(0, 216);
    m_tree->setMinimumWidth(212);
    m_tree->setTextElideMode(Qt::ElideMiddle);
    m_tree->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        auto *item = m_tree->itemAt(pos);
        if (!item)
            return;
        const QString file = sourceFile(item), node = item->data(0, PathRole).toString();
        auto *menu = new QMenu(m_tree);
        menu->setObjectName("BrowserNodeMenu");
        menu->setAttribute(Qt::WA_DeleteOnClose);
        if (HdfFile::formatFromFileName(file) != ScanFormat::GridScan) {
            auto *locate = menu->addAction(WorkflowUi::icon("chart-line"), tr("在谱学列表中定位此扫描"), this,
                                           [this, file] {
                if (fileRoot(file) && (!m_spectroscopy || !m_spectroscopy->isBusy()))
                    openSpectroscopy(-1, file);
            });
            locate->setObjectName("LocateScanInSpectroscopy");
            locate->setEnabled(!m_spectroscopy || !m_spectroscopy->isBusy());
            menu->addSeparator();
        }
        auto *copyNode = menu->addAction(tr("复制节点路径"), this, [node] {
            QApplication::clipboard()->setText(node);
        });
        copyNode->setObjectName("CopyBrowserNodePath");
        auto *copyFile = menu->addAction(tr("复制文件路径"), this, [file] {
            QApplication::clipboard()->setText(QDir::toNativeSeparators(file));
        });
        copyFile->setObjectName("CopyBrowserFilePath");
        menu->popup(m_tree->viewport()->mapToGlobal(pos));
    });
    explorerLayout->addWidget(m_tree, 1);
    m_datasetInfo = new QLabel;
    m_datasetInfo->setObjectName("BrowserDatasetInfo");
    m_datasetInfo->setWordWrap(true);
    m_datasetInfo->setTextFormat(Qt::PlainText);
    m_datasetInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_datasetInfo->setProperty("muted", true);
    m_datasetInfo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_datasetInfo->hide();
    explorerLayout->addWidget(m_datasetInfo);
    connect(m_filter, &QLineEdit::textChanged, this, &MainWindow::updateFilter);
    connect(m_tree, &QTreeWidget::itemExpanded, this, &MainWindow::expandBranch);
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item, QTreeWidgetItem *) {
        if (item && !item->parent() && sourceFile(item) != m_file)
            browseFile(sourceFile(item));
        else if (item)
            selectItem(item);
        else if (!m_file.isEmpty()) {
            rememberFile();
            clearPreview();
        }
    });
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item, int) {
        if (!item->parent() && item == m_tree->currentItem() && m_jumpPath.isEmpty())
            selectItem(item, true);
    });

    auto center = new QWidget;
    auto layout = new QVBoxLayout(center);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(4);
    m_channelBar = browserChannelBar();
    layout->addWidget(m_channelBar);
    m_energyBar = new QWidget;
    m_energyBar->setObjectName("BrowserEnergyBar");
    auto energyRow = new QHBoxLayout(m_energyBar);
    energyRow->setContentsMargins(4, 0, 0, 0);
    energyRow->setSpacing(4);
    m_energyWarning = new QLabel;
    m_energyWarning->setObjectName("BrowserEnergyWarning");
    m_energyWarning->setWordWrap(true);
    m_energyWarning->setTextFormat(Qt::PlainText);
    m_energyWarning->setTextInteractionFlags(Qt::TextSelectableByMouse);
    energyRow->addWidget(m_energyWarning, 1);
    m_previousIssue = new QToolButton;
    m_previousIssue->setObjectName("PreviousEnergyIssue");
    m_previousIssue->setText(tr("上一处"));
    m_nextIssue = new QToolButton;
    m_nextIssue->setObjectName("NextEnergyIssue");
    m_energyTable = new QToolButton;
    m_energyTable->setObjectName("EnergyIssueTable");
    m_energyTable->setText(tr("查看表格"));
    for (auto *button : {m_previousIssue, m_nextIssue, m_energyTable})
        energyRow->addWidget(button);
    connect(m_previousIssue, &QToolButton::clicked, this, [this] { locateEnergyIssue(-1); });
    connect(m_nextIssue, &QToolButton::clicked, this, [this] { locateEnergyIssue(1); });
    layout->addWidget(m_energyBar);
    m_energyBar->hide();
    auto plotPage = new QWidget;
    auto plotLayout = new QVBoxLayout(plotPage);
    plotLayout->setContentsMargins(0, 0, 0, 0);
    plotLayout->setSpacing(4);
    auto plotTools = new QHBoxLayout;
    plotTools->setContentsMargins(4, 2, 0, 0);
    plotTools->addWidget(new QLabel("X"));
    m_xAxis = new QComboBox;
    m_xAxis->setAccessibleName(tr("X 轴"));
    m_xAxis->setObjectName("BrowserXAxis");
    m_xAxis->setMinimumWidth(78);
    m_xAxis->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_xAxis->setMinimumContentsLength(10);
    plotTools->addWidget(m_xAxis);
    auto swap = new QToolButton;
    swap->setObjectName("SwapBrowserAxes");
    swap->setText("⇄");
    swap->setToolTip(tr("交换 X 和 Y 轴"));
    swap->setAccessibleName(swap->toolTip());
    plotTools->addWidget(swap);
    plotTools->addWidget(new QLabel("Y"));
    m_yAxis = new QComboBox;
    m_yAxis->setObjectName("BrowserYAxis");
    m_yAxis->setAccessibleName(tr("Y 轴"));
    m_yAxis->setMinimumWidth(78);
    m_yAxis->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_yAxis->setMinimumContentsLength(10);
    connect(swap, &QToolButton::clicked, this, [this] {
        const auto x = m_xAxis->currentData(), y = m_yAxis->currentData();
        if (!y.isValid() || y.toInt() < 0 || !x.isValid())
            return;
        QSignalBlocker blockX(m_xAxis), blockY(m_yAxis);
        m_xAxis->setCurrentIndex(m_xAxis->findData(y));
        m_yAxis->setCurrentIndex(m_yAxis->findData(x));
        buildSliceControls();
        scheduleRead();
    });
    plotTools->addWidget(m_yAxis);
    plotTools->addStretch();
    auto palette = new QComboBox;
    palette->setAccessibleName(tr("色表"));
    palette->addItems({"Viridis", "Inferno", tr("灰度")});
    plotTools->addWidget(palette);
    auto curve = new QComboBox;
    curve->setObjectName("BrowserCurveStyle");
    curve->setAccessibleName(tr("曲线样式"));
    curve->addItems({tr("自动"), tr("连线"), tr("散点")});
    curve->setToolTip(tr("自动模式对密集数据和异常能量轴显示散点。连线模式也会在异常步长处断开。"));
    plotTools->addWidget(curve);
    auto log = new QCheckBox(tr("对数"));
    log->setToolTip(tr("符号保留的 log(1+|值|)，支持零及负数"));
    plotTools->addWidget(log);
    auto aspect = new QCheckBox(tr("等比例"));
    aspect->setChecked(true);
    plotTools->addWidget(aspect);
    auto reset = new QToolButton;
    reset->setObjectName("ResetBrowserPlot");
    reset->setText(tr("重置视图"));
    reset->setIcon(WorkflowUi::icon("rotate-ccw"));
    reset->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    plotTools->addWidget(reset);
    auto updatePlotTools = [this, swap, palette, aspect, log, reset, curve] {
        const bool numeric = m_node.numeric;
        const bool image = numeric && m_yAxis->currentData().isValid() && m_yAxis->currentData().toInt() >= 0;
        swap->setEnabled(image);
        palette->setVisible(image);
        aspect->setVisible(image);
        curve->setVisible(numeric && !image && !m_node.dims.isEmpty());
        log->setEnabled(numeric);
        reset->setEnabled(numeric);
    };
    connect(m_yAxis, &QComboBox::currentIndexChanged, this, updatePlotTools);
    connect(m_xAxis, &QComboBox::currentIndexChanged, this, updatePlotTools);
    connect(m_yAxis, &QComboBox::currentTextChanged, this, updatePlotTools);
    updatePlotTools();
    plotLayout->addLayout(plotTools);
    m_tabs = new QTabWidget;
    m_tabs->setObjectName("BrowserModes");
    m_tabs->setDocumentMode(true);
    m_plot = new ScientificPlot;
    m_plot->setObjectName("ScientificPlot");
    m_plot->setNavigationEnabled(true);
    m_plot->setCurveStyle(ScientificPlot::CurveStyle::Auto);
    connect(curve, &QComboBox::currentIndexChanged, m_plot, [this](int index) {
        m_plot->setCurveStyle(static_cast<ScientificPlot::CurveStyle>(index));
    });
    connect(reset, &QToolButton::clicked, m_plot, &ScientificPlot::resetView);
    plotLayout->addWidget(m_plot, 1);
    m_welcome = browserWelcome(create, restore, open, batch, compareData);
    plotLayout->addWidget(m_welcome, 1);
    m_tabs->addTab(plotPage, tr("图形"));
    auto table = new QTableView;
    table->setObjectName("BrowserValueTable");
    m_tableModel = new SliceTableModel(this);
    table->setModel(m_tableModel);
    connect(m_energyTable, &QToolButton::clicked, this, [this] {
        const int row = m_energyIndex;
        m_tabs->setCurrentIndex(m_tabs->currentIndex() == 1 ? 0 : 1);
        m_energyIndex = row;
        locateEnergyIssue(row < 0 ? 1 : 0);
    });
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int tab) {
        m_energyTable->setText(tab == 1 ? tr("返回图形") : tr("查看表格"));
    });
    connect(table->selectionModel(), &QItemSelectionModel::currentRowChanged, this, [this](const QModelIndex &cell) {
        if (!cell.isValid() || m_tabs->currentIndex() != 1 || m_tableModel->energy.empty() || isReading())
            return;
        m_energyIndex = cell.row();
        m_plot->highlightSample({m_energyIndex, 0});
        updateEnergyWarning();
    });
    table->setSelectionMode(QAbstractItemView::ContiguousSelection);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setToolTip(tr("双击数值返回图形并标出该采样点。"));
    m_plot->setToolTip(tr("Ctrl 单击查看表格数值，拖动放大，Shift 拖动平移，双击复位。"));
    connect(m_plot, &ScientificPlot::samplePicked, this, [this, table](const QPoint &point) {
        if (isReading() || m_slice.values.isEmpty())
            return;
        m_play->setChecked(false);
        const bool image = m_slice.yAxis >= 0;
        const auto cell = m_tableModel->index(image ? point.y() : point.x(), image ? point.x() : 0);
        if (!cell.isValid())
            return;
        m_tabs->setCurrentIndex(1);
        table->setCurrentIndex(cell);
        table->scrollTo(cell, QAbstractItemView::PositionAtCenter);
        table->setFocus();
    });
    connect(table, &QTableView::doubleClicked, this, [this](const QModelIndex &cell) {
        if (!cell.isValid() || isReading() || m_slice.values.isEmpty())
            return;
        m_play->setChecked(false);
        const bool image = m_slice.yAxis >= 0;
        const auto point = image ? QPoint(cell.column(), cell.row()) : QPoint(cell.row(), 0);
        m_tabs->setCurrentIndex(0);
        m_plot->highlightSample(point);
        m_plot->setFocus();
        const auto value = m_tableModel->energy.empty() ? cell : cell.siblingAtColumn(0);
        statusBar()->showMessage(tr("选中值 %1    双击图形清除标记并复位。").arg(value.data().toString()), 6000);
    });
    auto *copy = WorkflowUi::enableTableCopy(table, Qt::UserRole);
    table->setAlternatingRowColors(true);
    table->horizontalHeader()->setDefaultSectionSize(105);
    table->verticalHeader()->setDefaultSectionSize(24);
    m_tabs->addTab(table, tr("表格"));
    m_text = new QPlainTextEdit;
    m_text->setReadOnly(true);
    m_tabs->addTab(m_text, tr("详情"));
    auto previewActions = new QWidget;
    auto previewLayout = new QHBoxLayout(previewActions);
    previewLayout->setContentsMargins(0, 0, 0, 2);
    auto *copyButton = new QToolButton;
    copyButton->setObjectName("CopyBrowserSelection");
    copyButton->setDefaultAction(copy);
    copyButton->setToolTip(tr("复制选区 (Ctrl+C)，右键可选附带行列索引。"));
    copyButton->hide();
    connect(m_tabs, &QTabWidget::currentChanged, copyButton, [copyButton](int tab) {
        copyButton->setVisible(tab == 1);
    });
    previewLayout->addWidget(copyButton);
    m_sampleNote = new QLabel(tr("采样预览"));
    m_sampleNote->setToolTip(tr("统计仅包含预览中的采样点"));
    m_sampleNote->hide();
    previewLayout->addWidget(m_sampleNote);
    m_stats = new QToolButton;
    m_stats->setObjectName("BrowserStatistics");
    m_stats->setText(tr("切片统计"));
    m_stats->setEnabled(false);
    previewLayout->addWidget(m_stats);
    connect(m_stats, &QToolButton::clicked, this, &MainWindow::showStatistics);
    m_tabs->setCornerWidget(previewActions);
    buildFrameBar();
    layout->addWidget(m_previewStack, 1);
    m_sliceSummary = new QLabel;
    m_sliceSummary->setObjectName("BrowserSliceSummary");
    m_sliceSummary->setTextFormat(Qt::PlainText);
    m_sliceSummary->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_sliceSummary->setWordWrap(true);
    layout->addWidget(m_sliceSummary);
    layout->addWidget(m_frameControls);
    m_browser = new QSplitter(Qt::Horizontal);
    m_browser->setObjectName("DataBrowserSplitter");
    m_browser->setChildrenCollapsible(false);
    m_browser->setHandleWidth(6);
    m_browser->addWidget(explorerBody);
    m_browser->addWidget(center);
    m_browser->setStretchFactor(0, 0);
    m_browser->setStretchFactor(1, 1);
    connect(m_showExplorer, &QAction::toggled, this, [this, explorerBody](bool visible) {
        if (!visible)
            m_explorerWidth = m_browser->sizes().value(0);
        explorerBody->setVisible(visible);
        if (visible && m_explorerWidth > 0)
            m_browser->setSizes({m_explorerWidth, std::max(1, m_browser->width() - m_explorerWidth - m_browser->handleWidth())});
    });
    auto bind = [this](QKeySequence sequence, const std::function<void()> &callback) {
        auto shortcut = new QShortcut(sequence, m_browser);
        shortcut->setContext(Qt::WindowShortcut);
        connect(shortcut, &QShortcut::activated, this, callback);
    };
    bind(QKeySequence::Find, [this] {
        m_showExplorer->setChecked(true);
        m_filter->setFocus();
        m_filter->selectAll();
    });
    bind(QKeySequence("Ctrl+L"), [this] { m_path->setFocus(); m_path->selectAll(); });
    bind(QKeySequence("Alt+Up"), [this] { browseAdjacentFile(-1); });
    bind(QKeySequence("Alt+Down"), [this] { browseAdjacentFile(1); });
    bind(QKeySequence("Alt+Left"), [this] { stepFrame(-1); });
    bind(QKeySequence("Alt+Right"), [this] { stepFrame(1); });
    for (int i = 0; i < 3; ++i)
        bind(QKeySequence(QString("Ctrl+%1").arg(i + 1)), [this, i] {
            if (m_tabs->isTabEnabled(i))
                m_tabs->setCurrentIndex(i);
        });
    buildSampleSelector();
    m_workspaces = new QStackedWidget;
    m_workspaces->setObjectName("ProcessingWorkspaces");
    m_workspaces->addWidget(m_browser);
    setCentralWidget(m_workspaces);
    // Tool pages handle their own imports. Ctrl+O and Ctrl+S remain project commands.
    connect(m_workspaces, &QStackedWidget::currentChanged, this, [this, open] {
        const bool comparing = m_comparison && m_workspaces->currentWidget() == m_comparison;
        const bool predicting = m_prediction && m_workspaces->currentWidget() == m_prediction;
        const bool field = m_airImage && m_workspaces->currentWidget() == m_airImage;
        const bool merging = m_qMerge && m_workspaces->currentWidget() == m_qMerge;
        open->setShortcut(comparing || predicting || field || merging ? QKeySequence{} : QKeySequence("Ctrl+I"));
        updateWorkspaceTools();
    });
    connect(palette, &QComboBox::currentIndexChanged, m_plot, &ScientificPlot::setPalette);
    connect(log, &QCheckBox::toggled, m_plot, &ScientificPlot::setLogarithmic);
    connect(aspect, &QCheckBox::toggled, m_plot, &ScientificPlot::setAspectLocked);
    connect(m_xAxis, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_configuring) {
            if (m_xAxis->currentData() == m_yAxis->currentData()) {
                QSignalBlocker b(m_yAxis);
                m_yAxis->setCurrentIndex(0);
            }
            buildSliceControls();
            scheduleRead();
        }
    });
    connect(m_yAxis, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_configuring) {
            if (m_yAxis->currentData() == m_xAxis->currentData() && m_yAxis->currentData().toInt() >= 0) {
                int other =
                    m_node.dims.size() > 1 ? (m_yAxis->currentData().toInt() + 1) % m_node.dims.size() : -1;
                QSignalBlocker b(m_xAxis);
                m_xAxis->setCurrentIndex(m_xAxis->findData(other));
                if (other < 0) {
                    QSignalBlocker c(m_yAxis);
                    m_yAxis->setCurrentIndex(0);
                    m_xAxis->setCurrentIndex(0);
                }
            }
            buildSliceControls();
            scheduleRead();
        }
    });
    m_browserCursor = new QLabel;
    m_browserCursor->setObjectName("BrowserCursorReadout");
    m_browserCursor->setTextFormat(Qt::PlainText);
    statusBar()->addPermanentWidget(m_browserCursor);
    connect(m_plot, &ScientificPlot::cursorChanged, this, [this](const QString &s) {
        m_browserCursor->setText(isReading() ? QString{} : s);
    });
    connect(m_tabs, &QTabWidget::currentChanged, m_browserCursor, &QLabel::clear);
    m_progress = new QProgressBar;
    m_progress->setRange(0, 0);
    m_progress->setMaximumWidth(140);
    m_progress->setToolTip(tr("正在读取切片…"));
    m_progress->hide();
    statusBar()->addPermanentWidget(m_progress);
    m_exportProgress = new QProgressBar;
    m_exportProgress->setRange(0, 100);
    m_exportProgress->setMaximumWidth(170);
    m_exportProgress->setFormat(tr("文件导出 %p%"));
    m_exportProgress->hide();
    statusBar()->addPermanentWidget(m_exportProgress);
    connect(statusBar(), &QStatusBar::messageChanged, this, &MainWindow::updateStatusVisibility);
    syncFiles();
}

void MainWindow::updateStatusVisibility() {
    auto *page = m_workspaces->currentWidget();
    statusBar()->setVisible(page == m_browser || (page != m_comparison &&
                            (!statusBar()->currentMessage().isEmpty() || m_exporting)));
}

void MainWindow::buildBrowserTools(QAction *open, QAction *batch, QAction *restore, QAction *save, QAction *spectrum,
                                   QAction *imaging, QAction *contrast, QAction *compare, QAction *predict,
                                   QAction *air, QAction *qMerge, QAction *workspace) {
    m_browserTools = addToolBar(tr("数据浏览"));
    m_browserTools->setObjectName("BrowserToolbar");
    m_browserTools->setMovable(false);
    m_browserTools->setFloatable(false);
    m_browserTools->setIconSize({17, 17});
    m_browserTools->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    // Reuse the menu actions so enabled state and keyboard shortcuts cannot drift.
    open->setIconText(tr("导入"));
    batch->setIconText(tr("批量导入"));
    restore->setIconText(tr("打开项目"));
    save->setIconText(tr("保存项目"));
    m_roiAction->setIconText(tr("手动 ROI"));
    m_automaticRoiAction->setIconText(tr("自动 ROI"));
    contrast->setIconText(tr("IXS 衬度"));
    spectrum->setShortcut(QKeySequence("Ctrl+Shift+S"));
    m_browserTools->addActions({open, batch, restore, save});
    m_browserTools->addSeparator();
    m_browserTools->addActions({m_roiAction, m_automaticRoiAction});
    m_browserTools->addSeparator();
    m_browserTools->addActions({spectrum, imaging, contrast});
    m_browserTools->addSeparator();
    m_browserTools->addActions({compare, predict, air, qMerge});
    auto spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_browserTools->addWidget(spacer);
    workspace->setIconText(tr("工作区"));
    m_browserTools->addAction(workspace);
    m_showExplorer = m_browserTools->addAction(WorkflowUi::icon("filter"), tr("文件树"));
    m_showExplorer->setObjectName("ToggleBrowserExplorer");
    m_showExplorer->setCheckable(true);
    m_showExplorer->setChecked(true);
    m_showExplorer->setShortcut(QKeySequence("F6"));
    m_showExplorer->setToolTip(tr("显示或隐藏文件树") + "  (F6)");
    // Keep the shortcut reachable even if the toolbar is hidden from the context menu.
    addAction(m_showExplorer);
    for (auto *secondary : {batch, restore, save, workspace}) {
        secondary->setProperty("browserSecondary", true);
        secondary->setToolTip(secondary->text().remove('&') +
                              (secondary->shortcut().isEmpty() ? "" : "  (" + secondary->shortcut().toString() + ")"));
    }
}

void MainWindow::buildWorkspaceTools(QAction *spectrum, QAction *imaging, QAction *contrast, QAction *compare,
                                     QAction *predict, QAction *air, QAction *qMerge) {
    m_workspaceTools = addToolBar(tr("工作区切换"));
    m_workspaceTools->setObjectName("WorkspaceNavigation");
    m_workspaceTools->setMovable(false);
    m_workspaceTools->setFloatable(false);
    m_workspaceTools->setIconSize({16, 16});
    m_workspaceTools->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_workspaceTools->toggleViewAction()->setVisible(false);
    m_workspaceTools->hide();
    m_backToBrowser = WorkflowUi::tool("chevron-left", tr("返回数据浏览器"));
    m_backToBrowser->setText(tr("数据浏览"));
    m_backToBrowser->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_backToBrowser->setObjectName("BackToBrowser");
    m_workspaceTools->addWidget(m_backToBrowser);
    connect(m_backToBrowser, &QToolButton::clicked, this, [this] { showWorkspace(m_browser); });
    // Share actions with the menus. Highlight the current page on this toolbar only.
    m_moduleActions = {{"roi", m_roiAction}, {"automatic_roi", m_automaticRoiAction},
                       {"spectroscopy", spectrum}, {"imaging", imaging}, {"ixs", contrast},
                       {"comparison", compare}, {"prediction", predict}, {"air_image", air}, {"q_merge", qMerge}};
    m_workspaceTools->addSeparator();
    m_workspaceTools->addActions({m_roiAction, m_automaticRoiAction});
    m_workspaceTools->addSeparator();
    m_workspaceTools->addActions({spectrum, imaging, contrast});
    m_workspaceTools->addSeparator();
    m_workspaceTools->addActions({compare, predict, air, qMerge});
    auto *context = new QWidget;
    context->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *layout = new QHBoxLayout(context);
    layout->setContentsMargins(6, 0, 2, 0);
    m_workspaceCaption = new WorkspaceCaption;
    m_workspaceCaption->setObjectName("WorkspaceCaption");
    m_workspaceCaption->setTextFormat(Qt::PlainText);
    m_workspaceCaption->setAlignment(Qt::AlignVCenter | Qt::AlignRight);
    m_workspaceCaption->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(m_workspaceCaption, 1);
    m_returnToAnalysis = WorkflowUi::tool("chevron-left", tr("返回分析"));
    m_returnToAnalysis->setObjectName("ReturnToAnalysis");
    m_returnToAnalysis->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    layout->addWidget(m_returnToAnalysis);
    m_workspaceTools->addWidget(context);
    connect(m_returnToAnalysis, &QToolButton::clicked, this, &MainWindow::returnToParentPage);
}

QString MainWindow::currentModule() const {
    auto *page = m_workspaces->currentWidget();
    if (page == m_spectroscopy)
        return "spectroscopy";
    if (page == m_imaging)
        return "imaging";
    if (page == m_bond)
        return "ixs";
    if (page == m_comparison)
        return "comparison";
    if (page == m_prediction)
        return "prediction";
    if (page == m_qMerge)
        return "q_merge";
    if (page == m_airImage)
        return "air_image";
    if (qobject_cast<AirBackgroundPanel *>(page))
        return "air_background";
    if (page == m_automaticRoi)
        return "automatic_roi";
    if (qobject_cast<RoiDialog *>(page))
        return "roi";
    return "browser";
}

bool MainWindow::openAnalysisModule(const QString &module) {
    if (module == "spectroscopy")
        openSpectroscopy();
    else if (module == "imaging")
        openImaging();
    else if (module == "ixs")
        openBondImaging();
    else if (module == "prediction")
        openPrediction();
    else if (module == "q_merge")
        openQMerge();
    else if (module == "air_image")
        openAirBackground(false);
    else if (module == "air_background")
        openSpectralAir();
    else
        return false;
    return true;
}

void MainWindow::returnToParentPage() {
    if (m_automaticRoi && m_workspaces->currentWidget() == m_automaticRoi && m_automaticRoi->reviewing()) {
        m_automaticRoi->returnToDetection();
        return;
    }
    if (auto *page = qobject_cast<AnalysisPage *>(m_workspaces->currentWidget()); page && page->currentDetail()) {
        page->returnToSteps();
        return;
    }
    if (!openAnalysisModule(m_roiOrigin))
        showWorkspace(m_browser);
}

void MainWindow::updateWorkspaceTools() {
    const auto module = currentModule();
    updateSampleControls();
    const bool browser = module == "browser";
    const bool roi = module == "roi" || module == "automatic_roi";
    if (!roi) {
        m_roiOrigin.clear();
        m_roiSource.clear();
    }
    auto *analysis = qobject_cast<AnalysisPage *>(m_workspaces->currentWidget());
    auto *detail = analysis ? analysis->currentDetail() : nullptr;
    const bool matching = module == "automatic_roi" && m_automaticRoi->reviewing();
    const bool spectralAir = !detail && !matching && m_roiOrigin == "air_background";
    auto *origin = m_moduleActions.value(spectralAir ? "spectroscopy" : detail || matching ? module : m_roiOrigin);
    const QKeySequence back("Ctrl+W");
    m_closeFileAction->setShortcut(browser ? QKeySequence(QKeySequence::Close) : QKeySequence{});
    m_backToBrowser->setShortcut(!browser && !origin ? back : QKeySequence{});
    m_backToBrowser->setToolTip(tr("返回数据浏览器") + (origin ? QString{} : "  (Ctrl+W)"));
    m_returnToAnalysis->setVisible(origin != nullptr);
    if (origin) {
        const auto text = spectralAir ? tr("返回%1").arg(tr("逐晶体谱本底"))
                        : origin == m_moduleActions.value("ixs") ? tr("返回 IXS 衬度")
                                                                 : tr("返回%1").arg(origin->iconText());
        m_returnToAnalysis->setText(text);
        m_returnToAnalysis->setAccessibleName(text);
        m_returnToAnalysis->setToolTip(text + "  (Ctrl+W)");
    }
    // QAbstractButton::setText resets any previously assigned mnemonic.
    m_returnToAnalysis->setShortcut(origin ? back : QKeySequence{});
    const auto &source = matching ? m_automaticRoi->displayedSource() : m_roiSource;
    m_workspaceCaption->setText(detail ? detail->windowTitle() : QFileInfo(source).fileName());
    m_workspaceCaption->setToolTip(detail ? detail->windowTitle() : QDir::toNativeSeparators(source));
    for (auto it = m_moduleActions.cbegin(); it != m_moduleActions.cend(); ++it)
        UiTheme::setTone(m_workspaceTools->widgetForAction(it.value()),
                         it.key() == (module == "air_background" ? "spectroscopy" : module)
                             ? UiTheme::Tone::Active : UiTheme::Tone::Neutral);
    m_browserTools->setVisible(browser);
    m_workspaceTools->setVisible(!browser);
    m_showExplorer->setEnabled(browser);
    m_browserCursor->setVisible(browser);
    updateStatusVisibility();
    refreshRoiActions();
    fitWorkspaceTools();
}

void MainWindow::fitWorkspaceTools() {
    if (!m_workspaceTools || m_workspaceTools->isHidden())
        return;
    // Use Qt's actual layout widths. Translated captions, padding and DPI
    // rounding can otherwise push the active tool or the return action offscreen.
    auto *layout = m_workspaceTools->layout();
    const auto module = currentModule();
    const auto active = m_moduleActions.value(module == "air_background" ? "spectroscopy" : module);
    QList<QToolButton *> buttons;
    for (const auto *key : {"q_merge", "air_image", "automatic_roi", "roi", "imaging", "spectroscopy", "ixs",
                            "comparison", "prediction"}) {
        auto *action = m_moduleActions.value(key);
        auto *button = qobject_cast<QToolButton *>(m_workspaceTools->widgetForAction(action));
        if (!button)
            continue;
        button->ensurePolished();
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        if (action != active)
            buttons.append(button);
    }
    // The eliding filename label has an ignored size policy, so reserve its
    // space separately from the return button measured by the toolbar.
    const int caption = m_workspaceCaption->text().isEmpty() ? 0 : qMin(126, m_workspaceCaption->sizeHint().width());
    const int available = width() - caption - 8;
    layout->invalidate();
    for (auto *button : buttons) {
        if (layout->sizeHint().width() <= available)
            break;
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        layout->invalidate();
    }
    // Qt can leave the trailing return action in the overflow menu until the
    // next event after a page switch. Apply the compact widths immediately.
    layout->activate();
}

void MainWindow::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    fitWorkspaceTools();
    if (!m_browserTools)
        return;
    // Keep the analysis pages and file-tree toggle reachable at laptop widths,
    // including the longer English labels and scaled system fonts.
    int fullWidth = 20, mainWidth = 20;
    for (auto *command : m_browserTools->actions()) {
        auto *button = qobject_cast<QToolButton *>(m_browserTools->widgetForAction(command));
        const int base = button ? m_browserTools->iconSize().width() + 23 : 14;
        const int caption = button ? button->fontMetrics().horizontalAdvance(command->iconText()) + 6 : 0;
        fullWidth += base + caption;
        mainWidth += base + (command->property("browserSecondary").toBool() ? 0 : caption);
    }
    for (auto *command : m_browserTools->actions()) {
        auto *button = qobject_cast<QToolButton *>(m_browserTools->widgetForAction(command));
        if (!button)
            continue;
        const bool compact = width() < fullWidth && (command->property("browserSecondary").toBool() ||
                                                      command == m_moduleActions.value("air_image") ||
                                                      command == m_moduleActions.value("q_merge"));
        const bool tight = width() < mainWidth && (command == m_roiAction || command == m_automaticRoiAction ||
                                                    command == m_showExplorer);
        const bool narrow = width() < mainWidth - 80 &&
                            (command == m_moduleActions.value("comparison") || command == m_moduleActions.value("prediction"));
        button->setToolButtonStyle(compact || tight || narrow ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    }
}

QWidget *MainWindow::browserWelcome(QAction *create, QAction *restore, QAction *open, QAction *batch, QAction *compare) {
    auto *page = new QFrame;
    page->setObjectName("BrowserWelcome");
    auto *layout = new QVBoxLayout(page);
    layout->setSpacing(12);
    layout->addStretch(2);
    auto *icon = new QLabel;
    icon->setPixmap(WorkflowUi::icon("layers").pixmap(40, 40));
    layout->addWidget(icon, 0, Qt::AlignHCenter);
    auto *title = new QLabel;
    title->setTextFormat(Qt::PlainText);
    title->setObjectName("BrowserWelcomeTitle");
    layout->addWidget(title, 0, Qt::AlignHCenter);
    auto *hint = new QLabel;
    hint->setObjectName("ProjectWelcomeHint");
    hint->setTextFormat(Qt::PlainText);
    hint->setProperty("muted", true);
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    const auto add = [](QHBoxLayout *row, QAction *command, const QString &icon, const QString &text,
                        UiTheme::Tone tone = UiTheme::Tone::Neutral) {
        auto *button = WorkflowUi::button(icon, text, tone);
        button->setObjectName("Welcome" + command->objectName());
        button->setToolTip(command->toolTip() + "  " + command->shortcut().toString(QKeySequence::NativeText));
        connect(button, &QPushButton::clicked, command, &QAction::trigger);
        row->addWidget(button);
    };
    auto *project = new QHBoxLayout;
    project->addStretch();
    add(project, create, "plus", tr("新建项目…"), UiTheme::Tone::Active);
    add(project, restore, "folder-open", tr("打开项目…"));
    add(project, findChild<QAction *>("ProjectContents"), "layers", tr("项目概览"), UiTheme::Tone::Active);
    add(project, m_moduleActions.value("spectroscopy"), "chart-line", tr("谱学"));
    project->addStretch();
    layout->addLayout(project);
    auto *imports = new QHBoxLayout;
    imports->addStretch();
    add(imports, open, "folder-open", tr("导入扫描…"));
    add(imports, batch, "plus", tr("批量导入…"));
    add(imports, compare, "chart-line", tr("数据比较"));
    imports->addStretch();
    layout->addLayout(imports);
    layout->addStretch(3);
    return page;
}

QWidget *MainWindow::browserChannelBar() {
    auto *bar = new QFrame;
    bar->setObjectName("BrowserChannelBar");
    auto *row = new QHBoxLayout(bar);
    WorkflowUi::compact(row);
    auto *label = new QLabel(tr("数据集"));
    label->setProperty("sectionTitle", true);
    row->addWidget(label);
    m_path = new QLineEdit;
    m_path->setObjectName("BrowserPath");
    m_path->setPlaceholderText(tr("输入数据集路径，按 Enter 跳转") + "  (Ctrl+L)");
    m_path->setAccessibleName(tr("数据集路径"));
    m_path->setMinimumWidth(80);
    m_path->setClearButtonEnabled(true);
    row->addWidget(m_path, 1);
    connect(m_path, &QLineEdit::returnPressed, this, [this] { jumpToDataset(m_path->text()); });
    auto *cancelPath = new QShortcut(QKeySequence(Qt::Key_Escape), m_path);
    cancelPath->setContext(Qt::WidgetShortcut);
    connect(cancelPath, &QShortcut::activated, this, [this] {
        m_jumpPath.clear();
        m_path->setText(selectedTreePath());
        statusBar()->clearMessage();
        m_tree->setFocus();
    });
    connect(m_path, &QLineEdit::editingFinished, this, [this] {
        if (!m_path->hasFocus() && m_jumpPath.isEmpty())
            m_path->setText(selectedTreePath());
    });
    const QList<QPair<QString, QString>> channels{
        {"LAMBDA", "/entry/data/D_LAMBDA"}, {"MINIPIX", "/entry/data/D_MINIPIX"},
        {"I₀", "/entry/data/D_SiC_Current1"}, {tr("能量"), energyReadback}};
    for (const auto &[name, path] : channels) {
        auto *button = new QToolButton;
        button->setText(name);
        button->setObjectName("JumpTo_" + path.section('/', -1));
        button->setCheckable(true);
        button->setAutoRaise(true);
        QStringList alternatives;
        if (path == energyReadback) {
            alternatives = {energyChannel, energySetpoint};
            auto *menu = new QMenu(button);
            const QList<QPair<QString, QString>> fields{{tr("能量回读值"), energyReadback},
                                                        {tr("能量设定值"), energySetpoint},
                                                        {"M_DCM_B5Energy", energyChannel}};
            for (const auto &field : fields) {
                auto *action = menu->addAction(field.first);
                action->setObjectName("Choose_" + field.second.section('/', -1));
                action->setToolTip(field.second);
                connect(action, &QAction::triggered, this, [this, target = field.second] { jumpToDataset(target); });
            }
            menu->setToolTipsVisible(true);
            button->setMenu(menu);
            button->setPopupMode(QToolButton::MenuButtonPopup);
            button->setToolTip(tr("优先显示回读值。下拉菜单可指定回读、设定或原始能量通道。"));
        } else
            button->setToolTip(path);
        button->setProperty("datasetPath", path);
        row->addWidget(button);
        connect(button, &QToolButton::clicked, this, [this, target = path, alternatives] {
            jumpToDataset(target, alternatives);
        });
    }
    return bar;
}

QString MainWindow::selectedTreePath() const {
    const auto *item = m_tree->currentItem();
    return item ? item->data(0, PathRole).toString() : m_node.path;
}

void MainWindow::updateChannelSelection(const QString &path) {
    for (auto *button : m_channelBar->findChildren<QToolButton *>(QString{}, Qt::FindDirectChildrenOnly)) {
        const auto field = button->property("datasetPath").toString();
        const bool energy = field == energyReadback;
        if (energy)
            button->setText(path == energySetpoint ? tr("能量 · 设定") :
                            path == energyReadback ? tr("能量 · 回读") :
                            path == energyChannel ? QStringLiteral("B5Energy") : tr("能量"));
        button->setChecked(!path.isEmpty() && (field == path || (energy && (path == energyChannel || path == energySetpoint))));
    }
}

void MainWindow::jumpToDataset(const QString &path, const QStringList &alternatives, bool follow) {
    if (m_file.isEmpty())
        return;
    m_play->setChecked(false);
    m_filter->clear();
    m_jumpPath = "/" + path.trimmed().split('/', Qt::SkipEmptyParts).join('/');
    m_jumpAlternatives = alternatives;
    m_jumpLinked = follow;
    m_path->setText(m_jumpPath);
    updateChannelSelection(m_node.path);
    statusBar()->showMessage(tr("正在定位 %1").arg(m_jumpPath));
    continueDatasetJump();
}

void MainWindow::continueDatasetJump() {
    if (m_jumpPath.isEmpty())
        return;
    auto *item = fileRoot(m_file);
    const auto parts = m_jumpPath.split('/', Qt::SkipEmptyParts);
    for (const auto &part : parts) {
        if (!item || !item->data(0, GroupRole).toBool() || item->data(0, DepthRole).toInt() >= 32) {
            item = nullptr;
            break;
        }
        item->setExpanded(true);
        if (!item->data(0, LoadedRole).toBool()) {
            // Continue when expandBranch finishes. No HDF5 I/O on the event thread.
            expandBranch(item);
            return;
        }
        QTreeWidgetItem *next = nullptr;
        for (int i = 0; i < item->childCount(); ++i) {
            if (item->child(i)->text(0) == part) {
                next = item->child(i);
                break;
            }
        }
        item = next;
    }
    const auto path = std::exchange(m_jumpPath, QString{});
    const auto linked = std::exchange(m_jumpLinked, false);
    if (!item) {
        if (!m_jumpAlternatives.isEmpty()) {
            auto more = std::exchange(m_jumpAlternatives, QStringList{});
            const auto next = more.takeFirst();
            jumpToDataset(next, more, linked);
            return;
        }
        statusBar()->showMessage(tr("当前文件中未找到 %1").arg(path), 5500);
        m_path->setText(selectedTreePath());
        return;
    }
    statusBar()->clearMessage();
    if (linked && !item->data(0, GroupRole).toBool()) {
        auto view = m_followView;
        view.path = path;
        m_fileViews.insert(m_file, view);
    }
    if (item != m_tree->currentItem())
        m_tree->setCurrentItem(item);
    else if (m_node.path != path)
        selectItem(item);
    else if (m_node.numeric)
        m_tabs->setCurrentIndex(0);
    // The frame controls and slice summary can shrink the viewport after selection.
    m_tree->scrollToItem(item, QAbstractItemView::PositionAtCenter);
}

void MainWindow::browseFile(const QString &file) {
    if (file == m_file)
        return;
    if (m_followFiles->isChecked() && m_node.numeric)
        m_followView = currentView();
    if (!m_followFiles->isChecked() || m_followView.path.isEmpty()) {
        activateFile(file);
        return;
    }
    auto *root = fileRoot(file);
    if (!root)
        return;
    // Do not read the target's previously saved slice before resolving the linked channel.
    m_filter->clear();
    {
        QSignalBlocker block(m_tree);
        if (auto *old = fileRoot(m_file))
            old->setExpanded(false);
        m_tree->setCurrentItem(root);
    }
    selectItem(root);
    // A setpoint must never silently replace a readback during a linked comparison.
    jumpToDataset(m_followView.path, {}, true);
}

void MainWindow::browseAdjacentFile(int offset) {
    const auto index = m_fileChoice->currentIndex() + offset;
    if (index >= 0 && index < m_fileChoice->count())
        browseFile(m_fileChoice->itemData(index).toString());
}

void MainWindow::stepFrame(int offset) {
    if (m_frameDimension < 0 || currentFrameSum())
        return;
    m_play->setChecked(false);
    m_frame->stepBy(offset);
}

void MainWindow::updateFrameTools() {
    m_previousFrame->setEnabled(m_frameDimension >= 0 && m_frame->value() > 0);
    m_nextFrame->setEnabled(m_frameDimension >= 0 && m_frame->value() < m_frame->maximum());
    m_frameLimit->setText(QString("/ %1").arg(m_frame->maximum()));
    for (int i = 0; i < m_fixedAxis->count(); ++i) {
        const int axis = m_fixedAxis->itemData(i).toInt();
        m_fixedAxis->setItemText(i, QString("Dim %1  [%2]").arg(axis).arg(m_indices.value(axis)));
    }
}

void MainWindow::updateEnergyWarning() {
    const auto &report = m_tableModel->energy;
    QString summary;
    QString tip;
    if (!report.empty()) {
        summary = tr("能量 · %1").arg(report.summary(true));
        const int i = m_energyIndex;
        if (i >= 0 && i < report.marks.size()) {
            summary += report.marks[i] == ScanEnergy::Mark::Normal
                ? tr("    索引 %1").arg(i) : tr("    索引 %1 · %2").arg(i).arg(ScanEnergy::label(report.marks[i]));
            if (i)
                summary += QString("    ΔE %1 eV").arg(1000. * (m_slice.values[i] - m_slice.values[i - 1]), 0, 'g', 6);
        }
        tip = tr("红色 ▼ 表示重复，橙色 ▲ 表示疑似跳步，紫色方块表示反向或无效。索引从 0 开始，标记落在变化后的帧。"
                 "非零步长中位数为 %1 eV，大于其 1.5 倍的步长仅作提示。").arg(report.typicalStepEv, 0, 'g', 6);
    } else if (auto *root = fileRoot(m_file)) {
        const auto note = root->data(0, EnergySummaryRole).toString();
        if (!note.isEmpty()) {
            tip = root->data(0, EnergyPathRole).toString();
            summary = tip.section('/', -1) + " · " + note;
        }
    }
    m_energyBar->setVisible(!summary.isEmpty());
    m_previousIssue->setVisible(!report.empty());
    m_energyTable->setVisible(!report.empty());
    m_nextIssue->setText(report.empty() ? tr("查看能量") : tr("下一处"));
    m_energyWarning->setToolTip(tip);
    UiTheme::setStatus(m_energyWarning, summary, UiTheme::Tone::Warning);
}

void MainWindow::locateEnergyIssue(int direction) {
    const auto &marks = m_tableModel->energy.marks;
    if (marks.isEmpty()) {
        if (auto *root = fileRoot(m_file)) {
            const auto path = root->data(0, EnergyPathRole).toString();
            if (!path.isEmpty())
                jumpToDataset(path);
        }
        return;
    }
    if (isReading())
        return;
    const int count = int(marks.size());
    if (direction) {
        int i = m_energyIndex < 0 && direction < 0 ? 0 : m_energyIndex;
        for (int n = 0; n < count; ++n) {
            i = (i + direction + count) % count;
            if (marks[i] != ScanEnergy::Mark::Normal) {
                m_energyIndex = i;
                break;
            }
        }
    }
    if (m_energyIndex < 0)
        return;
    if (m_tabs->currentIndex() == 1) {
        auto *table = static_cast<QTableView *>(m_tabs->widget(1));
        const auto cell = m_tableModel->index(m_energyIndex, 0);
        table->setCurrentIndex(cell);
        table->scrollTo(cell, QAbstractItemView::PositionAtCenter);
    } else {
        m_tabs->setCurrentIndex(0);
    }
    m_plot->highlightSample({m_energyIndex, 0});
    updateEnergyWarning();
}

void MainWindow::updateBrowserReadout() {
    m_browserCursor->clear();
    const bool ready = m_slice.error.isEmpty() && !m_slice.values.isEmpty() && !m_pending &&
                       (!m_reading || m_readGeneration != m_generation);
    m_stats->setEnabled(ready);
    m_scaleLock->setEnabled(m_scaleLock->isChecked() ||
                            (ready && m_slice.yAxis >= 0 && m_slice.finiteCount && m_slice.maximum > m_slice.minimum));
    m_sampleNote->setVisible(ready && m_slice.sampled);
    if (ready) {
        const QString dimensions = m_slice.yAxis < 0 ? tr("%1 点").arg(m_slice.width)
                                                     : QString("%1 × %2").arg(m_slice.width).arg(m_slice.height);
        const auto number = [this](double v) { return m_slice.finiteCount ? sliceValue(m_slice, v, 8) : QString("—"); };
        const auto detail = tr("%1    最小 %2    最大 %3    平均 %4    总和 %5")
                                .arg(dimensions, number(m_slice.minimum), number(m_slice.maximum),
                                     number(m_slice.mean), number(m_slice.sum));
        m_sliceSummary->setText(m_slice.summedFrames ? summedFrameLabel() + "    " + detail : detail);
    } else if (m_pending || !m_pendingPath.isEmpty() || (m_reading && m_readGeneration == m_generation))
        m_sliceSummary->setText(currentFrameSum() ? tr("正在逐像素累加原始计数…") : tr("正在读取切片…"));
    else
        m_sliceSummary->clear();
    m_sliceSummary->setVisible(!m_sliceSummary->text().isEmpty());
}

QJsonObject MainWindow::browserState() const {
    QJsonArray files;
    for (const auto &file : openedFiles()) {
        QJsonObject entry{{"path", file}};
        auto view = file == m_file ? currentView() : FileView{};
        if (view.path.isEmpty())
            view = m_fileViews.value(file);
        if (!view.path.isEmpty()) {
            QJsonArray indices;
            for (auto index : view.indices)
                indices.append(qint64(index));
            QJsonObject saved{{"dataset", view.path}, {"xAxis", view.x}, {"yAxis", view.y},
                              {"indices", indices}, {"tab", view.tab}, {"frameDimension", view.frameDimension}};
            if (view.sum)
                saved["frame_sum"] = QJsonArray{view.sum->first, view.sum->last};
            entry.insert("view", saved);
        }
        files.append(entry);
    }
    // Keep offline scans and their saved views across a save on another computer.
    for (const auto &[index, entry] : m_unavailableFiles)
        if (!fileRoot(entry.value("path").toString()))
            files.insert(std::min(index, files.size()), entry);
    const auto previous = m_book.workspace.value("browser").toObject();
    return {{"files", files}, {"activeFile", m_file.isEmpty() && !m_unavailableFiles.isEmpty() ?
                                 previous.value("activeFile").toString() : m_file}};
}

void MainWindow::restoreBrowser(const QJsonObject &json) {
    const auto resolved = [](const QString &file) { return file.isEmpty() ? QString{} : resolvedFilePath(file); };
    WorkspaceSnapshot workspace;
    // On project open the browser is empty. Importing a legacy sample into an
    // existing project only appends new files and must keep the current view.
    workspace.activeFile = m_file.isEmpty() ? resolved(json.value("activeFile").toString()) : m_file;
    QSet<QString> seen;
    for (const auto &file : openedFiles())
        seen.insert(filePathKey(file));
    for (const auto &unavailable : std::as_const(m_unavailableFiles))
        seen.insert(filePathKey(resolved(unavailable.second.value("path").toString())));
    qsizetype position = seen.size();
    QJsonArray entries;
    for (const auto &value : json.value("files").toArray()) {
        const auto entry = value.toObject();
        const auto name = entry.value("path").toString();
        if (name.trimmed().isEmpty())
            ImageUtil::fail(tr("工作区文件清单无效。"));
        const auto file = resolved(name);
        const auto key = filePathKey(file);
        if (seen.contains(key))
            continue;
        seen.insert(key);
        workspace.files.append(file);
        entries.append(entry);
        const auto view = entry.value("view").toObject();
        const auto dataset = view.value("dataset").toString();
        if (!dataset.startsWith('/') || dataset == "/")
            continue;
        FileView saved{dataset, {}, view.value("xAxis").toInt(-1), view.value("yAxis").toInt(-1),
                       view.value("tab").toInt(), view.value("frameDimension").toInt(-1), {}};
        const auto sum = view.value("frame_sum").toArray();
        if (sum.size() == 2 && sum[0].toInt(-1) >= 0 && sum[1].toInt(-2) >= -1)
            saved.sum = FrameRange{sum[0].toInt(), sum[1].toInt()};
        for (const auto &index : view.value("indices").toArray())
            saved.indices.append(quint64(std::max(qint64(0), index.toInteger())));
        workspace.views.insert(key, saved);
    }
    if (workspace.files.isEmpty())
        return;
    importSelectedFiles(workspace.files);
    for (const auto &value : std::as_const(entries)) {
        const auto entry = value.toObject();
        if (!fileRoot(resolved(entry.value("path").toString())))
            m_unavailableFiles.append({position, entry});
        ++position;
    }
    for (const auto &file : openedFiles())
        if (const auto view = workspace.views.constFind(filePathKey(file)); view != workspace.views.cend())
            m_fileViews.insert(file, *view);
    const auto active = !workspace.activeFile.isEmpty() && fileRoot(workspace.activeFile) ? workspace.activeFile
                                                                                        : m_file;
    if (!active.isEmpty())
        activateFile(active);
}

void MainWindow::promptToLoadData() {
    QDialog dialog(this);
    dialog.setObjectName("StartupDataImport");
    dialog.setWindowTitle(tr("加载数据"));
    dialog.resize(820, 460);
    auto layout = new QVBoxLayout(&dialog);
    auto sources = new QHBoxLayout;
    auto hdf = new QPushButton(tr("添加本地文件…"));
    hdf->setObjectName("StartupImportHdf");
    hdf->setAutoDefault(false);
    auto database = new QPushButton(tr("添加数据库文件…"));
    database->setObjectName("StartupImportDatabase");
    database->setAutoDefault(false);
    sources->addWidget(hdf);
    sources->addWidget(database);
    sources->addStretch();
    auto restore = new QPushButton(tr("打开项目…"));
    restore->setObjectName("StartupRestoreWorkspace");
    restore->setAutoDefault(false);
    sources->addWidget(restore);
    layout->addLayout(sources);

    auto list = importFileList(&dialog);
    list->setObjectName("PendingImportFiles");
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    auto count = new QLabel;
    auto queueActions = new QHBoxLayout;
    queueActions->addWidget(count);
    queueActions->addStretch();
    auto remove = new QPushButton(tr("移除所选文件"));
    remove->setObjectName("RemovePendingImportFiles");
    remove->setAutoDefault(false);
    queueActions->addWidget(remove);
    layout->addLayout(queueActions);
    layout->addWidget(list, 1);

    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    auto confirm = buttons->addButton(tr("导入"), QDialogButtonBox::AcceptRole);
    UiTheme::setTone(confirm, UiTheme::Tone::Warning);
    confirm->setObjectName("ConfirmStartupImport");
    layout->addWidget(buttons);
    confirm->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    QSet<QString> queued;
    const auto updateSelection = [&] {
        count->setText(tr("待导入文件（%1）").arg(list->topLevelItemCount()));
        confirm->setEnabled(list->topLevelItemCount() > 0);
        remove->setEnabled(!list->selectedItems().isEmpty());
    };
    const auto addFiles = [&](const QStringList &paths) {
        for (const auto &path : paths) {
            const auto resolved = resolvedFilePath(path);
            const auto key = filePathKey(resolved);
            if (!queued.contains(key)) {
                queued.insert(key);
                appendImportFile(list, resolved);
            }
        }
        updateSelection();
    };
    connect(hdf, &QPushButton::clicked, &dialog, [&] { addFiles(chooseHdfFiles(&dialog)); });
    connect(database, &QPushButton::clicked, &dialog, [&] { addFiles(chooseDatabaseFiles(&dialog)); });
    std::optional<SampleStore::Book> workspace;
    connect(restore, &QPushButton::clicked, &dialog, [&] {
        const auto path = QFileDialog::getOpenFileName(&dialog, tr("打开项目"), QFileInfo(m_book.path).absolutePath(),
            tr("XRI 项目 (*.xri);;旧版工作区与样品 (*.workspace.json *.sample.json);;JSON (*.json)"));
        if (path.isEmpty())
            return;
        try {
            workspace = readWorkspace(path);
            dialog.accept();
        } catch (const std::exception &error) {
            showAlert(&dialog, QMessageBox::Critical, tr("无法恢复工作区。"), QString::fromUtf8(error.what()));
        }
    });
    connect(list, &QTreeWidget::itemSelectionChanged, &dialog, updateSelection);
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        for (auto item : list->selectedItems()) {
            queued.remove(filePathKey(item->data(0, FileRole).toString()));
            delete item;
        }
        updateSelection();
    });
    updateSelection();
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (workspace) {
        if (!restoreWorkspace(std::move(*workspace)) && !m_sessionError.isEmpty())
            showAlert(this, QMessageBox::Warning, m_sessionError);
        return;
    }

    QStringList paths;
    for (int row = 0; row < list->topLevelItemCount(); ++row)
        paths.append(list->topLevelItem(row)->data(0, FileRole).toString());
    importSelectedFiles(paths);
}

void MainWindow::showImportedFiles() {
    QDialog dialog(this);
    dialog.setWindowTitle(tr("已导入文件"));
    dialog.resize(820, 450);
    auto layout = new QVBoxLayout(&dialog);
    auto list = importFileList(&dialog);
    list->setObjectName("ImportedBrowserFiles");
    for (const auto &file : openedFiles())
        appendImportFile(list, file);
    layout->addWidget(list);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    buttons->button(QDialogButtonBox::Close)->setText(tr("关闭"));
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(list, &QTreeWidget::itemActivated, &dialog, [this, &dialog](QTreeWidgetItem *item) {
        browseFile(item->data(0, FileRole).toString());
        dialog.accept();
    });
    dialog.exec();
}

void MainWindow::showStatistics() {
    if (m_slice.values.isEmpty() || !m_slice.error.isEmpty())
        return;
    const auto text = tr("%1 · %2 × %3\n最小值 %4\n最大值 %5\n平均值 %6\n总和 %7\n有限值 %8 / %9")
                          .arg(m_slice.summedFrames ? summedFrameLabel() : m_slice.sampled ? tr("采样预览") : tr("完整切片"))
                          .arg(m_slice.width)
                          .arg(m_slice.height)
                          .arg(sliceValue(m_slice, m_slice.minimum), sliceValue(m_slice, m_slice.maximum),
                               sliceValue(m_slice, m_slice.mean), sliceValue(m_slice, m_slice.sum))
                          .arg(m_slice.finiteCount)
                          .arg(m_slice.values.size());
    QMessageBox dialog(QMessageBox::Information, tr("切片统计"), text, QMessageBox::Ok, this);
    dialog.setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    dialog.button(QMessageBox::Ok)->setText(tr("关闭"));
    dialog.exec();
}

void MainWindow::importHdfFiles() {
    importSelectedFiles(chooseHdfFiles(this));
}

QStringList MainWindow::chooseHdfFiles(QWidget *parent) {
    return QFileDialog::getOpenFileNames(
        parent, tr("导入 HDF5 / NeXus 文件（可多选）"), StateStore::lastDirectory(StateStore::Directory::Data),
        "HDF5 / NeXus (*.nxs *.h5 *.hdf5 *.hdf *.nx5);;All files (*)");
}

void MainWindow::importDatabaseFiles() {
    importSelectedFiles(chooseDatabaseFiles(this));
}

QStringList MainWindow::chooseDatabaseFiles(QWidget *parent) {
    const auto root = SavePaths::manualDirectory(
        parent, tr("选择数据库目录"),
        StateStore::lastDirectory(StateStore::Directory::Database,
                                  StateStore::lastDirectory(StateStore::Directory::Data)));
    if (root.isEmpty())
        return {};
    StateStore::setLastDirectory(StateStore::Directory::Database, root);

    QDialog dialog(parent);
    dialog.setObjectName("DatabaseHdfFilePicker");
    dialog.setWindowTitle(tr("选择数据库文件"));
    dialog.resize(820, 520);
    auto layout = new QVBoxLayout(&dialog);
    auto folder = new QLabel(QDir::toNativeSeparators(root));
    folder->setTextFormat(Qt::PlainText);
    folder->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(folder);
    auto status = new QLabel(tr("正在搜索目录及其子目录…"));
    status->setTextFormat(Qt::PlainText);
    layout->addWidget(status);
    auto list = new QTableView;
    list->setObjectName("DatabaseHdfFiles");
    auto model = new DatabaseFileModel(list);
    list->setModel(model);
    list->setSelectionBehavior(QAbstractItemView::SelectRows);
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->verticalHeader()->hide();
    list->horizontalHeader()->resizeSection(0, 320);
    list->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(list);
    auto progress = new QProgressBar;
    progress->setRange(0, 0);
    layout->addWidget(progress);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    auto import = buttons->addButton(tr("确认"), QDialogButtonBox::AcceptRole);
    import->setObjectName("ImportSelectedDatabaseFiles");
    import->setEnabled(false);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(list->selectionModel(), &QItemSelectionModel::selectionChanged, &dialog,
            [list, import] { import->setEnabled(list->selectionModel()->hasSelection()); });

    QFutureWatcher<QStringList> scan;
    const auto stop = std::make_shared<std::atomic_bool>(false);
    connect(&scan, &QFutureWatcher<QStringList>::finished, &dialog, [&] {
        model->setPaths(scan.result());
        progress->hide();
        const auto count = model->rowCount();
        status->setText(count ? tr("找到 %1 个文件 · Ctrl 点选，Shift 连选").arg(count)
                              : tr("此目录及其子目录没有找到 HDF5 或 NeXus 文件。"));
    });
    scan.setFuture(QtConcurrent::run([root, stop] {
        const QDir base(root);
        QDirIterator iterator(root, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        const QStringList extensions{"h5", "hdf5", "hdf", "nxs", "nx5"};
        QStringList files;
        while (!stop->load() && iterator.hasNext()) {
            const auto path = iterator.next();
            if (extensions.contains(iterator.fileInfo().suffix(), Qt::CaseInsensitive))
                files.append(base.relativeFilePath(path));
        }
        if (!stop->load())
            files.sort(Qt::CaseInsensitive);
        return files;
    }));
    const auto result = dialog.exec();
    stop->store(true);
    if (result != QDialog::Accepted)
        return {};

    auto selection = list->selectionModel()->selectedRows();
    std::sort(selection.begin(), selection.end(),
              [](const QModelIndex &a, const QModelIndex &b) { return a.row() < b.row(); });
    const QDir base(root);
    QStringList files;
    for (const auto &index : selection)
        files.append(base.filePath(model->pathAt(index.row())));
    return files;
}

void MainWindow::importSelectedFiles(const QStringList &paths) {
    if (paths.isEmpty())
        return;
    if (!qobject_cast<AnalysisPage *>(m_workspaces->currentWidget()) && m_workspaces->currentWidget() != m_airImage)
        showWorkspace(m_browser);
    WorkflowUi::InlineProgress progress(this, tr("正在导入 %1").arg(QFileInfo(paths.first()).fileName()),
                                        int(paths.size()), tr("取消"));
    progress.bar->setObjectName("DataImportProgress");
    progress.bar->setFormat(tr("%v / %m 个文件"));
    connect(progress.cancel, &QPushButton::clicked, &progress, &WorkflowUi::InlineProgress::finish);
    int completed = 0;
    QStringList errors;
    QFutureWatcher<FileCheck> watcher;
    const auto start = [&] {
        const auto path = paths[completed];
        watcher.setFuture(QtConcurrent::run([path] { return checkFile(path); }));
    };
    connect(&watcher, &QFutureWatcher<FileCheck>::finished, &progress, [&] {
        const auto result = watcher.result();
        if (result.error.isEmpty())
            registerFile(result.file, result.energyPath, result.energySummary);
        else
            errors.append(result.error);
        progress.bar->setValue(++completed);
        if (completed == paths.size()) {
            progress.finish();
        } else {
            progress.label->setText(tr("正在导入 %1").arg(QFileInfo(paths[completed]).fileName()));
            start();
        }
    });
    {
        // Avoid rebuilding each analysis page's scan list for each imported file.
        QScopedValueRollback<bool> defer(m_deferSources, true);
        QTimer::singleShot(0, &progress, start);
        progress.run();
    }
    syncFiles();
    if (m_airImage && m_workspaces->currentWidget() == m_airImage && completed > errors.size()) {
        const bool reloaded = m_airImage->source() == m_file;
        m_airImage->setSources(openedFiles(), m_file);
        if (reloaded)
            m_airImage->calculate();
    }
    reportImportErrors(errors);
}

void MainWindow::showWorkspace(QWidget *page, const QString &title) {
    m_play->setChecked(false);
    if (m_workspaces->currentWidget() != page) {
        statusBar()->clearMessage();
        syncCurrentRoi();
        m_workspaces->setCurrentWidget(page);
    } else {
        updateWorkspaceTools();
    }
    rememberModuleSample();
    page->show();
    if (page == m_browser)
        updateBrowserTitle();
    else
        setWindowTitle(tr("%1 — XRI").arg(title));
    show();
}

void MainWindow::updateBrowserTitle() {
    if (m_workspaces->currentWidget() == m_browser)
        setWindowTitle(m_file.isEmpty()
                           ? tr("%1 — XRI").arg(m_book.projectName)
                           : QFileInfo(m_file).fileName() + " [" + formatLabel() + "] · " + m_book.projectName + " — XRI");
}
QMergePage *MainWindow::openQMerge() {
    const auto &sample = m_book.samples.at(m_book.active);
    if (!m_qMerge) {
        m_qMerge = new QMergePage(m_workspaces);
        m_workspaces->addWidget(m_qMerge);
        connect(m_qMerge, &QMergePage::edited, this, [this] { m_dirty = true; });
        connect(m_qMerge, &QMergePage::exported, this,
                [this](const QString &path) { projectEvent(tr("导出 q 合并结果 · %1").arg(path)); });
        connect(m_qMerge, &QMergePage::compareRequested, this,
                [this](const QString &name, const QVector<double> &x, const QVector<double> &y,
                       const QString &description, double q) {
            ensureComparisonPage();
            const auto error = m_comparison->addProjectSpectrum(name, x, y, description, true, q);
            if (!error.isEmpty()) {
                m_qMerge->showError(error);
                return;
            }
            projectEvent(tr("合并谱加入数据比较 · %1").arg(name));
            showWorkspace(m_comparison, tr("数据比较"));
        });
        m_qMerge->restore(sample.state.value("q_merge").toObject());
    }
    m_qMerge->setProjectResults(m_spectroscopy && !m_spectroscopy->isBusy()
                                    ? m_spectroscopy->sampleState(false)
                                    : sample.state.value("spectroscopy").toObject());
    showWorkspace(m_qMerge, m_qMerge->windowTitle());
    return m_qMerge;
}

prediction::PredictionPage *MainWindow::openPrediction() {
    if (!m_prediction) {
        m_prediction = new prediction::PredictionPage(m_workspaces);
        m_workspaces->addWidget(m_prediction);
        connect(m_prediction, &prediction::PredictionPage::edited, this, [this] { m_dirty = true; });
        connect(m_prediction, &prediction::PredictionPage::calculated, this,
                [this](const QString &details) { projectEvent(tr("谱预测 · %1").arg(details)); });
        connect(m_prediction, &prediction::PredictionPage::addRequested, this,
                [this](const QString &name, const QVector<double> &x, const QVector<double> &y,
                       const QString &description, bool energyLoss) {
            ensureComparisonPage();
            const auto error = m_comparison->addProjectSpectrum(name, x, y, description, energyLoss);
            if (!error.isEmpty()) {
                m_prediction->showError(error);
                return;
            }
            projectEvent(tr("预测谱加入数据比较 · %1").arg(name));
            showWorkspace(m_comparison, tr("数据比较"));
        });
        m_prediction->restore(m_book.workspace.value("prediction").toObject());
    }
    showWorkspace(m_prediction, tr("谱预测"));
    return m_prediction;
}

void MainWindow::ensureComparisonPage() {
    if (!m_comparison) {
        m_comparison = new compare::ProjectWindow(m_workspaces, {}, m_language,
                                                  compare::ProjectWindow::Presentation::Embedded);
        m_comparison->setObjectName("DataComparisonWorkspace");
        m_workspaces->addWidget(m_comparison);
        m_sampleBrowser = new SampleBrowser;
        m_comparison->installSampleBrowser(m_sampleBrowser);
        m_comparison->setNativeSpectrumReader(&SampleCatalog::readHdf);
        connect(m_sampleBrowser, &SampleBrowser::openRequested, m_comparison, &compare::ProjectWindow::openPaths);
        connect(m_sampleBrowser, &SampleBrowser::returnRequested, m_comparison,
                [this] { m_comparison->showSampleBrowser(false); });
        connect(m_comparison, &compare::ProjectWindow::sampleDirectoryDropped, m_sampleBrowser, &SampleBrowser::setDirectory);
        connect(m_comparison, &compare::ProjectWindow::sampleSpectraRequested, this, &MainWindow::chooseSampleSpectra);
        connect(m_comparison, &compare::ProjectWindow::sessionOpenRequested, this, &MainWindow::openSessionInteractive,
                Qt::QueuedConnection);
        connect(m_comparison, &compare::ProjectWindow::comparisonEdited, this, [this] {
            m_dirty = true;
            projectEvent(tr("更新数据比较"));
        });
        refreshSampleContext();
    }
}

compare::ProjectWindow *MainWindow::openDataComparison(const QString &directory) {
    ensureComparisonPage();
    if (m_comparison->browsingSamples() || !directory.isEmpty())
        chooseSampleSpectra();
    if (!directory.isEmpty())
        m_sampleBrowser->setDirectory(directory);
    showWorkspace(m_comparison, tr("数据比较"));
    return m_comparison;
}

void MainWindow::embedAnalysis(AnalysisPage *page) {
    // A parked sample must never impose its minimum dimensions on the active page.
    page->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    m_workspaces->addWidget(page);
    connect(page, &AnalysisPage::detailChanged, this, [this, page] {
        if (m_workspaces->currentWidget() == page)
            updateWorkspaceTools();
    });
    const auto key = page == m_spectroscopy ? "ElasticFile" : "input.sample_nxs";
    connect(page->findChild<QLineEdit *>(key), &QLineEdit::textChanged, this, [this, page] {
        if (page == m_workspaces->currentWidget() ||
            (page == m_spectroscopy && m_workspaces->currentWidget() == m_spectroscopy->airBackground()))
            refreshRoiActions();
    });
}

void MainWindow::ensureSpectroscopy(const QString &focusScan) {
    if (!m_spectroscopy) {
        m_spectroscopyStartedEmpty = hasEmptySample();
        // A shared browser selection is not an elastic reference for another sample.
        const auto initial = focusScan.isEmpty() && m_book.samples.size() == 1 ? m_file : QString{};
        m_spectroscopy = new SpectroscopyDialog(initial, m_workspaces, m_book.samples.at(m_book.active).id);
        embedAnalysis(m_spectroscopy);
        configureSpectroscopy();
        if (m_automaticRoi && !m_restoring &&
            m_spectroscopy->findChild<QLineEdit *>("SpectrumRoiScheme")->text().isEmpty()) {
            const auto file = m_spectroscopy->findChild<QLineEdit *>("ElasticFile")->text();
            const auto scheme = m_automaticRoi->savedScheme(file);
            if (!scheme.isEmpty())
                m_spectroscopy->loadRois(scheme);
        }
        connect(m_spectroscopy, &SpectroscopyDialog::importScansRequested, this, [this] {
            importSelectedFiles(chooseHdfFiles(m_spectroscopy));
        });
        connect(m_spectroscopy, &SpectroscopyDialog::roiRequested, this,
                [this](const QString &file) { openRoi(file, roiScheme()); });
    }
    m_spectroscopy->setAvailableFiles(openedFiles());
}

AirImageWorkspace *MainWindow::openAirBackground(bool followBrowser, AirImage::Method initialMethod,
                                                 const QString &training) {
    const bool creating = !m_airImage;
    if (creating) {
        m_airImage = new AirImageWorkspace(m_workspaces, initialMethod, training);
        m_workspaces->addWidget(m_airImage);
        connect(m_airImage, &AirImageWorkspace::importRequested, this, &MainWindow::importHdfFiles);
        connect(m_airImage, &AirImageWorkspace::edited, this, [this] { m_dirty = true; });
        connect(m_airImage, &AirImageWorkspace::calculated, this, &MainWindow::projectEvent);
        connect(m_airImage, &AirImageWorkspace::exported, this, [this](const QString &path) {
            projectEvent(tr("导出全场图像 %1").arg(path));
        });
    }
    const auto saved = m_book.samples.at(m_book.active).state.value("air_image").toObject();
    if (creating && !saved.isEmpty()) {
        m_airImage->restoreState(saved, openedFiles());
    } else if ((creating && m_book.samples.size() == 1) ||
               (followBrowser && m_workspaces->currentWidget() == m_browser && !m_restoring)) {
        // Selection can precede asynchronous HDF metadata, including on the command line.
        const auto *item = m_tree->currentItem();
        const auto path = item && m_node.path.isEmpty() ? item->data(0, PathRole).toString() : m_node.path;
        const bool detector = path == "/entry/data/D_MINIPIX" || path == "/entry/data/D_LAMBDA";
        const auto frames = m_deferredSum ? m_deferredSum : currentFrameSum();
        m_airImage->setSources(openedFiles(), m_file, detector ? path.section('/', -1).mid(2) : QString{},
                               detector ? frames : std::nullopt);
    } else {
        auto files = openedFiles();
        const auto current = m_airImage->source();
        if (!current.isEmpty() && !files.contains(current))
            files.append(current);
        m_airImage->setSources(files, current);
    }
    showWorkspace(m_airImage, m_airImage->windowTitle());
    return m_airImage;
}

AirBackgroundPanel *MainWindow::openSpectralAir() {
    ensureSpectroscopy();
    auto *page = m_spectroscopy->airBackground();
    if (m_workspaces->indexOf(page) < 0) {
        m_workspaces->addWidget(page);
        connect(page, &AirBackgroundPanel::spectroscopyRequested, this,
                [this](int step) { openSpectroscopy(step); });
    }
    showWorkspace(page, page->windowTitle());
    return page;
}

SpectroscopyDialog *MainWindow::openSpectroscopy(int step, const QString &focusScan) {
    ensureSpectroscopy(focusScan);
    if (!focusScan.isEmpty())
        m_spectroscopy->focusImportedScan(focusScan);
    else if (step >= 0)
        m_spectroscopy->selectStep(step);
    showWorkspace(m_spectroscopy, tr("谱学"));
    return m_spectroscopy;
}

ImagingDialog *MainWindow::openImaging(int step) {
    if (!m_imaging) {
        m_imaging = new ImagingDialog(m_book.samples.size() == 1 ? m_file : QString{}, m_workspaces);
        embedAnalysis(m_imaging);
        configureAnalysis(m_imaging, "SaveImagingConfig");
        connect(m_imaging, &ImagingDialog::roiRequested, this,
                [this](const QString &file) { openRoi(file, roiScheme()); });
        connect(m_imaging, &ImagingDialog::openFileRequested, this, [this](const QString &path) {
            const auto error = loadFile(path);
            if (!error.isEmpty()) {
                showAlert(m_imaging, QMessageBox::Critical, tr("无法打开文件。\n%1").arg(error));
                return;
            }
            selectPath("/reinterp_insect_ck");
            showWorkspace(m_browser);
        });
    }
    m_imaging->setAvailableFiles(openedFiles());
    if (step >= 0)
        m_imaging->selectStep(step);
    showWorkspace(m_imaging, tr("成像"));
    return m_imaging;
}

BondWorkspace *MainWindow::openBondImaging() {
    if (!m_bond) {
        m_bond = new BondWorkspace(m_book.samples.size() == 1 ? m_file : QString{}, m_workspaces);
        m_bond->setWindowTitle(tr("IXS 衬度分析"));
        embedAnalysis(m_bond);
        configureAnalysis(m_bond, "SaveBondConfig");
        connect(m_bond, &BondWorkspace::roiRequested, this,
                [this](const QString &file) { openRoi(file, roiScheme()); });
    }
    m_bond->setAvailableFiles(openedFiles());
    showWorkspace(m_bond, tr("IXS 衬度分析"));
    return m_bond;
}

void MainWindow::syncCurrentRoi(bool force) {
    auto *editor = qobject_cast<RoiDialog *>(m_workspaces->currentWidget());
    if (!editor)
        return;
    const auto plan = editor->sampleState();
    // Viewing an existing scheme must not switch an analysis to a new draft
    // file or invalidate its results. Publish edits before project capture.
    if (force || plan != m_unchangedRoi) {
        shareRoiDraft(m_roiEditors.key(editor), editor->currentSchemePath());
        m_unchangedRoi = plan;
    }
}

void MainWindow::shareRoiDraft(const QString &file, const QString &path) {
    if (!QFileInfo(path).isFile())
        return;
    if (m_spectroscopy)
        m_spectroscopy->useRoiDraft(file, path);
    if (m_imaging)
        m_imaging->useRoiDraft(file, path);
    if (m_bond)
        m_bond->useRoiDraft(file, path);
}

AnalysisPage *MainWindow::roiAnalysis() const {
    if (auto *page = qobject_cast<AnalysisPage *>(m_workspaces->currentWidget()))
        return page;
    if (m_roiOrigin == "spectroscopy" || m_roiOrigin == "air_background" ||
        qobject_cast<AirBackgroundPanel *>(m_workspaces->currentWidget()))
        return m_spectroscopy;
    if (m_roiOrigin == "imaging")
        return m_imaging;
    if (m_roiOrigin == "ixs")
        return m_bond;
    return nullptr;
}

QString MainWindow::roiSource() const {
    auto *page = m_workspaces->currentWidget();
    if (qobject_cast<RoiDialog *>(page) || page == m_automaticRoi)
        return m_roiSource;
    if (auto *analysis = roiAnalysis()) {
        const auto key = analysis == m_spectroscopy ? "ElasticFile" : "input.sample_nxs";
        const auto file = analysis->findChild<QLineEdit *>(key)->text().trimmed();
        if (!file.isEmpty())
            return file;
    }
    return m_file;
}

QString MainWindow::roiScheme() const {
    auto *page = roiAnalysis();
    if (!page)
        return {};
    const auto input = page == m_spectroscopy ? "ElasticFile" : "input.sample_nxs";
    const auto path = page->findChild<QLineEdit *>(input)->text().trimmed();
    // Never apply a default calibration table to an unrelated browser scan.
    if (path.isEmpty() || QFileInfo(path) != QFileInfo(roiSource()))
        return {};
    const auto scheme = page == m_spectroscopy ? "SpectrumRoiScheme" : "input.roi_table";
    return page->findChild<QLineEdit *>(scheme)->text().trimmed();
}

void MainWindow::refreshRoiActions() {
    const auto file = roiSource();
    const bool available = !file.isEmpty() && QFileInfo(file).isFile();
    for (auto *action : {m_roiAction, m_automaticRoiAction}) {
        action->setEnabled(available);
        action->setToolTip(available ? action->text() + "\n" + QDir::toNativeSeparators(file) : action->text());
    }
}

RoiDialog *MainWindow::openRoi(const QString &source, const QString &scheme) {
    if (source.isEmpty())
        if (auto *current = qobject_cast<RoiDialog *>(m_workspaces->currentWidget()))
            return current;
    const QFileInfo input(source.isEmpty() ? roiSource() : source);
    const auto file = input.canonicalFilePath();
    if (!input.isFile() || file.isEmpty()) {
        showAlert(this, QMessageBox::Warning, tr("请先为当前处理步骤选择有效的数据文件。"));
        return nullptr;
    }
    const auto plan = source.isEmpty() ? roiScheme() : scheme;
    const bool loadPlan = plan.endsWith(".json", Qt::CaseInsensitive) && QFileInfo(plan).isFile();
    auto *editor = m_roiEditors.value(file);
    if (!editor) {
        editor = new RoiDialog(file, tr("ROI"), m_workspaces, true, m_book.samples.at(m_book.active).id);
        editor->setWindowFlags(Qt::Widget);
        editor->setMinimumSize(0, 0);
        editor->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        m_workspaces->addWidget(editor);
        m_roiEditors.insert(file, editor);
        if (!loadPlan)
            restoreRoiPlan(file, editor);
        connect(editor, &QDialog::finished, this, [this, editor](int result) {
            if (m_workspaces->currentWidget() == editor) {
                if (result == QDialog::Accepted)
                    syncCurrentRoi(true);
                returnToParentPage();
            }
        });
    }
    const bool loaded = loadPlan &&
        (resolvedFilePath(plan).compare(resolvedFilePath(editor->currentSchemePath()), FilePathCase) == 0 ||
         editor->loadFrom(plan));
    if (qobject_cast<AnalysisPage *>(m_workspaces->currentWidget()) ||
        qobject_cast<AirBackgroundPanel *>(m_workspaces->currentWidget()))
        m_roiOrigin = currentModule();
    m_roiSource = file;
    showWorkspace(editor, tr("ROI · 75 个分析晶体 — %1").arg(input.fileName()));
    m_unchangedRoi = loaded || m_restoring || m_roiOrigin.isEmpty() ? editor->sampleState() : QByteArray{};
    return editor;
}

void MainWindow::openAutomaticRoi(const QString &source) {
    const QFileInfo input(source.isEmpty() ? roiSource() : source);
    const auto file = input.canonicalFilePath();
    if (!input.isFile() || file.isEmpty()) {
        showAlert(this, QMessageBox::Warning, tr("请先为当前处理步骤选择有效的数据文件。"));
        return;
    }
    if (!m_automaticRoi) {
        m_automaticRoi = new RoiDetectionDialog(file, m_workspaces);
        m_automaticRoi->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        m_workspaces->addWidget(m_automaticRoi);
        m_automaticRoi->restoreSampleState(m_book.samples.at(m_book.active).state.value("automatic_roi").toArray());
        connect(m_automaticRoi, &RoiDetectionDialog::edited, this, [this] { m_dirty = true; });
        connect(m_automaticRoi, &RoiDetectionDialog::schemeSaved, this,
                [this](const QString &scan, const QString &path) {
            projectEvent(tr("保存通用 ROI · %1").arg(QFileInfo(path).fileName()));
            // Only the analysis that opened this editor should receive changes implicitly.
            if ((m_roiOrigin == "spectroscopy" || m_roiOrigin == "air_background") && m_spectroscopy)
                m_spectroscopy->useRoiDraft(scan, path);
            else if (m_roiOrigin == "imaging" && m_imaging)
                m_imaging->useRoiDraft(scan, path);
            else if (m_roiOrigin == "ixs" && m_bond)
                m_bond->useRoiDraft(scan, path);
        });
        connect(m_automaticRoi, &RoiDetectionDialog::spectroscopyRequested, this,
                [this](const QString &scan, const QString &path) {
            if (m_spectroscopy && m_spectroscopy->isBusy()) {
                statusBar()->showMessage(tr("请等待谱学计算完成，再载入 ROI。"), 6000);
                return;
            }
            auto *page = openSpectroscopy(0);
            auto *elastic = page->findChild<QLineEdit *>("ElasticFile");
            // Reuse the geometry on a compatible existing reference without changing the scan.
            if (elastic->text().isEmpty())
                elastic->setText(scan);
            if (page->loadRois(path))
                projectEvent(tr("谱学载入通用 ROI · %1").arg(QFileInfo(path).fileName()));
        });
        connect(m_automaticRoi, &RoiDetectionDialog::contextChanged, this, [this, automatic = m_automaticRoi] {
            if (m_workspaces->currentWidget() == automatic) {
                m_roiSource = automatic->source();
                updateWorkspaceTools();
            }
        });
    } else
        m_automaticRoi->setBrowserSource(file);
    if (qobject_cast<AnalysisPage *>(m_workspaces->currentWidget()) ||
        qobject_cast<AirBackgroundPanel *>(m_workspaces->currentWidget()))
        m_roiOrigin = currentModule();
    m_roiSource = m_automaticRoi->source();
    showWorkspace(m_automaticRoi, m_automaticRoi->windowTitle());
}

void MainWindow::convertTextRois() {
    const auto title = tr("文本式ROI转换");
    auto directory = StateStore::lastDirectory(StateStore::Directory::RoiInput);
    if (directory.isEmpty()) {
        const auto workspace = WorkspacePaths::root();
        const auto legacy = workspace.isEmpty() ? QDir::current().filePath("workspace/ROI/old_ROI")
                                                : QDir(workspace).filePath("ROI/old_ROI");
        directory = QFileInfo(legacy).isDir() ? legacy : StateStore::lastDirectory(StateStore::Directory::Data);
    }
    const auto files = QFileDialog::getOpenFileNames(this, tr("选择一个或多个文本 ROI 表"), directory,
                                                     tr("文本 ROI (*.txt *.tsv)"));
    if (files.isEmpty())
        return;
    const auto first = QFileInfo(files.first());
    StateStore::setLastDirectory(StateStore::Directory::RoiInput, first.absolutePath());

    QVector<QSize> sizes{{516, 516}, {256, 256}};
    const QStringList detectors{"D_LAMBDA", "D_MINIPIX"};
    for (int i = 0; !m_file.isEmpty() && i < detectors.size(); ++i) {
        try {
            const auto shape = HdfFile::inspect(m_file, "/entry/data/" + detectors[i]).dims;
            if (shape.size() == 3 && shape[1] > 0 && shape[2] > 0 && shape[1] <= 100000 && shape[2] <= 100000)
                sizes[i] = QSize(int(shape[2]), int(shape[1]));
        } catch (const std::exception &) {
            // A detector missing from the active file keeps the standard detector size.
        }
    }
    try {
        QStringList notes;
        const auto bytes = CrystalRois::convertTextFiles(files, sizes, &notes);
        const auto path = SavePaths::saveConfigDialog(
            this, SavePaths::Workflow::Roi, first.fileName(), title,
            "converted.roi.json", "XRI ROI (*.roi.json)", first.absoluteDir().filePath("converted.roi.json"));
        if (path.isEmpty())
            return;
        FileCommit::writeBytes(path, bytes);
        const auto crystals = QJsonDocument::fromJson(bytes).object().value("crystals").toArray();
        const auto valid = std::count_if(crystals.cbegin(), crystals.cend(), [](const QJsonValue &entry) {
            return entry.toObject().value("state") == "valid";
        });
        QMessageBox message(QMessageBox::Information, title,
                            tr("已保存 ROI 配置 %1\n有效 %2 个，失效 %3 个。\nLAMBDA %4×%5，MINIPIX %6×%7")
                                .arg(QDir::toNativeSeparators(path))
                                .arg(valid)
                                .arg(crystals.size() - valid)
                                .arg(sizes[0].width())
                                .arg(sizes[0].height())
                                .arg(sizes[1].width())
                                .arg(sizes[1].height()),
                            QMessageBox::Ok, this);
        if (!notes.isEmpty())
            message.setDetailedText(notes.join('\n'));
        message.exec();
    } catch (const std::exception &error) {
        showAlert(this, QMessageBox::Critical, tr("ROI 转换失败。\n%1").arg(QString::fromUtf8(error.what())));
    }
}

void MainWindow::exportTextRois() {
    const auto title = tr("JSON 转旧版 ROI 文本");
    const auto configDirectory = WorkspacePaths::directory(WorkspacePaths::Workflow::Roi, WorkspacePaths::Kind::Config);
    const auto path = QFileDialog::getOpenFileName(
        this, tr("选择 ROI JSON 方案"), StateStore::lastDirectory(StateStore::Directory::RoiSchema, configDirectory),
        tr("XRI ROI (*.roi.json *.json)"));
    if (path.isEmpty())
        return;
    const QFileInfo source(path);
    StateStore::setLastDirectory(StateStore::Directory::RoiSchema, source.absolutePath());

    try {
        QFile input(path);
        if (!input.open(QIODevice::ReadOnly))
            throw std::runtime_error(input.errorString().toStdString());
        QStringList approximatedMasks;
        const auto tables = CrystalRois::exportTextTables(input.readAll(), &approximatedMasks);
        if (!approximatedMasks.isEmpty()) {
            QMessageBox message(QMessageBox::Warning, tr("警告"),
                                tr("旧版 TXT 只能保存矩形。%1 个有效 ROI 将使用外接矩形，处理时会包含矩形内的额外像素。")
                                    .arg(approximatedMasks.size()),
                                QMessageBox::Yes | QMessageBox::Cancel, this);
            message.button(QMessageBox::Yes)->setText(tr("导出"));
            message.button(QMessageBox::Cancel)->setText(tr("取消"));
            message.setDefaultButton(QMessageBox::Cancel);
            message.setDetailedText(approximatedMasks.join('\n'));
            if (message.exec() != QMessageBox::Yes)
                return;
        }

        auto initialDirectory = StateStore::lastDirectory(StateStore::Directory::RoiOutput);
        if (!QFileInfo(initialDirectory).isDir()) {
            const auto workspace = WorkspacePaths::root();
            const auto legacy = workspace.isEmpty() ? QString{} : QDir(workspace).filePath("ROI/old_ROI");
            initialDirectory = QFileInfo(legacy).isDir() ? legacy : source.absolutePath();
        }
        const auto parent = SavePaths::manualDirectory(this, tr("选择旧版 ROI 的输出目录"), initialDirectory);
        if (parent.isEmpty())
            return;

        auto stem = source.completeBaseName();
        if (stem.endsWith(".roi", Qt::CaseInsensitive))
            stem.chop(4);
        stem += "_legacy_roi";
        QDir folder(parent);
        auto destination = folder.filePath(stem);
        for (int i = 2; QFileInfo::exists(destination); ++i)
            destination = folder.filePath(stem + '_' + QString::number(i));

        const QStringList names{"roi_lambda.txt", "roi_minipix.txt"};
        QStringList written;
        FileCommit::commitDirectory(destination, [&](const QString &staged) {
            for (int i = 0; i < names.size(); ++i) {
                if (tables[i].isEmpty())
                    continue;
                FileCommit::writeBytes(QDir(staged).filePath(names[i]), tables[i]);
                written.append(names[i]);
            }
        });
        StateStore::setLastDirectory(StateStore::Directory::RoiOutput, parent);
        QMessageBox::information(this, title,
                                 tr("已保存旧版 ROI 表。\n%1\n%2")
                                     .arg(QDir::toNativeSeparators(destination), written.join('\n')));
    } catch (const std::exception &error) {
        showAlert(this, QMessageBox::Critical, tr("ROI 导出失败。\n%1").arg(QString::fromUtf8(error.what())));
    }
}

QString MainWindow::populate(QTreeWidgetItem *parent, const QString &path, int depth) {
    if (depth > 32) {
        parent->setData(0, LoadedRole, true);
        parent->setChildIndicatorPolicy(QTreeWidgetItem::DontShowIndicator);
        showAlert(this, QMessageBox::Warning, tr("已达到 32 层浏览深度，避免循环链接。"));
        return {};
    }
    const auto branch = readBranch(sourceFile(parent), path);
    if (branch.error.isEmpty())
        installChildren(parent, branch.children, depth);
    return branch.error;
}

void MainWindow::installChildren(QTreeWidgetItem *parent, const QVector<HdfNode> &nodes, int depth) {
    parent->setData(0, LoadedRole, true);
    parent->setChildIndicatorPolicy(QTreeWidgetItem::DontShowIndicatorWhenChildless);
    const auto folder = style()->standardIcon(QStyle::SP_DirIcon);
    const auto dataset = style()->standardIcon(QStyle::SP_FileIcon);
    for (const auto &n : nodes) {
        auto item = new QTreeWidgetItem(parent, {n.name, n.shape});
        item->setData(0, PathRole, n.path);
        item->setData(0, GroupRole, n.group);
        item->setData(0, DepthRole, depth);
        item->setToolTip(0, n.path + "\n" + n.type);
        item->setToolTip(1, n.shape);
        item->setIcon(0, n.group ? folder : dataset);
        if (n.group)
            item->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
    }
}

void MainWindow::expandBranch(QTreeWidgetItem *parent) {
    if (parent->data(0, LoadedRole).toBool() || parent->data(0, LoadingRole).toBool())
        return;
    const auto path = parent->data(0, PathRole).toString();
    const int depth = parent->data(0, DepthRole).toInt() + 1;
    if (depth > 32) {
        populate(parent, path, depth);
        return;
    }
    const auto file = sourceFile(parent);
    auto root = parent;
    while (root->parent())
        root = root->parent();
    const auto session = root->data(0, SessionRole).toULongLong();
    const QPersistentModelIndex index(m_tree->indexFromItem(parent));
    parent->setData(0, LoadingRole, true);
    auto watcher = new QFutureWatcher<Branch>(this);
    connect(watcher, &QFutureWatcher<Branch>::finished, this, [this, watcher, index, session, depth] {
        const auto branch = watcher->result();
        watcher->deleteLater();
        auto item = index.isValid() ? m_tree->itemFromIndex(index) : nullptr;
        if (!item)
            return;
        auto root = item;
        while (root->parent())
            root = root->parent();
        if (root->data(0, SessionRole).toULongLong() != session)
            return;
        item->setData(0, LoadingRole, false);
        if (item->data(0, LoadedRole).toBool())
            return;
        if (!branch.error.isEmpty()) {
            item->setExpanded(false);
            if (session == m_fileSession && !m_jumpPath.isEmpty()) {
                m_jumpPath.clear();
                m_path->setText(selectedTreePath());
                statusBar()->clearMessage();
            }
            showAlert(this, QMessageBox::Critical, tr("无法展开文件结构。\n%1").arg(branch.error));
            return;
        }
        installChildren(item, branch.children, depth);
        updateFilter(m_filter->text());
        if (session == m_fileSession)
            continueDatasetJump();
    });
    watcher->setFuture(QtConcurrent::run([file, path] { return readBranch(file, path); }));
}
void MainWindow::openFile(const QString &path) {
    const auto error = loadFile(path);
    if (!error.isEmpty())
        reportImportErrors({error});
}
QString MainWindow::loadFile(const QString &path) {
    const auto result = checkFile(path);
    if (result.error.isEmpty())
        registerFile(result.file, result.energyPath, result.energySummary);
    return result.error;
}

void MainWindow::registerFile(const QString &file, const QString &energyPath, const QString &energySummary) {
    const auto setEnergyNotice = [&](QTreeWidgetItem *root) {
        root->setData(0, EnergyPathRole, energyPath);
        root->setData(0, EnergySummaryRole, energySummary);
        auto hint = file + "\n" + root->text(1);
        if (!energySummary.isEmpty())
            hint += "\n" + energyPath + " · " + energySummary;
        root->setToolTip(0, hint);
        root->setForeground(0, energySummary.isEmpty() ? QBrush{} : QBrush(QColor("#995400")));
    };
    QString reference = file;
    if (!m_book.root.isEmpty()) {
        const auto relative = QDir(m_book.root).relativeFilePath(file);
        if (QDir::isRelativePath(relative) && relative != ".." && !relative.startsWith("../"))
            reference = relative;
    }
    if (!m_restoring)
        m_book.record(tr("载入扫描 %1").arg(reference));
    m_unavailableFiles.removeIf([&](const auto &item) {
        return filePathKey(item.second.value("path").toString()) == filePathKey(file);
    });
    if (auto existing = fileRoot(file)) {
        rememberFile();
        m_fileViews.remove(sourceFile(existing));
        removeCachedFile(existing->data(0, SessionRole).toULongLong());
        {
            QSignalBlocker block(m_tree);
            existing->setExpanded(false);
            qDeleteAll(existing->takeChildren());
            existing->setData(0, LoadedRole, false);
            existing->setData(0, LoadingRole, false);
            existing->setData(0, SessionRole, ++m_nextSession);
            setEnergyNotice(existing);
            existing->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
            m_tree->setCurrentItem(existing);
        }
        m_node = {};
        m_filter->clear();
        selectItem(existing);
        m_tree->scrollToItem(existing);
        return;
    }
    QFileInfo info(file);
    auto format = HdfFile::formatFromFileName(file);
    auto label = format == ScanFormat::Scan       ? tr("scan · 一维扫描")
                 : format == ScanFormat::GridScan ? tr("grid_scan · 网格扫描")
                                                  : tr("通用 HDF5 / NeXus");
    auto root = std::make_unique<QTreeWidgetItem>(QStringList{info.fileName(), label});
    root->setIcon(0, WorkflowUi::icon("layers"));
    auto font = m_tree->font();
    font.setBold(true);
    root->setFont(0, font);
    setEnergyNotice(root.get());
    root->setToolTip(1, label);
    root->setData(0, PathRole, "/");
    root->setData(0, FileRole, file);
    root->setData(0, GroupRole, true);
    root->setData(0, DepthRole, 0);
    root->setData(0, SessionRole, ++m_nextSession);
    root->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
    StateStore::setLastDirectory(StateStore::Directory::Data, info.absolutePath());
    m_tree->addTopLevelItem(root.release());
    activateFile(file);
}

void MainWindow::removeCachedFile(quint64 session) {
    const auto prefix = QByteArray::number(session) + ':';
    const auto remove = [&prefix](auto &cache) {
        for (const auto &key : cache.keys())
            if (key.startsWith(prefix))
                cache.remove(key);
    };
    remove(m_metadataCache);
    remove(m_sliceCache);
}

QByteArray MainWindow::cacheKey(const QString &path) const {
    const QFileInfo info(m_file);
    if (!info.isFile())
        return {};
    QByteArray key = QByteArray::number(m_fileSession) + ':';
    QDataStream stream(&key, QIODevice::Append | QIODevice::WriteOnly);
    stream << info.size() << info.lastModified() << info.metadataChangeTime() << path;
    return key;
}
void MainWindow::openFiles(const QStringList &paths) {
    if (!paths.isEmpty())
        showWorkspace(m_browser);
    QStringList errors;
    {
        QScopedValueRollback<bool> defer(m_deferSources, true);
        for (const auto &path : paths) {
            const auto error = loadFile(path);
            if (!error.isEmpty())
                errors.append(error);
        }
    }
    syncFiles();
    reportImportErrors(errors);
}
void MainWindow::reportImportErrors(const QStringList &errors) {
    if (errors.size() == 1)
        showAlert(this, QMessageBox::Critical, tr("无法打开文件。\n%1").arg(errors.first()));
    else if (!errors.isEmpty())
        showAlert(this, QMessageBox::Critical, tr("%1 个文件未能打开。").arg(errors.size()), errors.join("\n\n"));
}
QStringList MainWindow::openedFiles() const {
    QStringList files;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        files.append(sourceFile(m_tree->topLevelItem(i)));
    return files;
}
QTreeWidgetItem *MainWindow::fileRoot(const QString &file) const {
    const auto name = resolvedFilePath(file);
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        auto root = m_tree->topLevelItem(i);
        if (sourceFile(root).compare(name, FilePathCase) == 0)
            return root;
    }
    return nullptr;
}
void MainWindow::rememberFile() {
    const auto view = currentView();
    if (!view.path.isEmpty())
        m_fileViews[m_file] = view;
}
MainWindow::FileView MainWindow::currentView() const {
    if (m_file.isEmpty() || m_node.path.isEmpty() || m_node.group)
        return {};
    return {m_node.path, m_indices, m_xAxis->currentData().toInt(), m_yAxis->currentData().toInt(),
            m_tabs->currentIndex(), m_frameDimension, currentFrameSum()};
}
void MainWindow::syncFiles() {
    const int count = m_tree->topLevelItemCount();
    const bool hasFile = !m_file.isEmpty();
    if (count == 0)
        m_followFiles->setChecked(false);
    m_followFiles->setEnabled(hasFile && (m_followFiles->isChecked() || m_node.numeric));
    m_channelBar->setEnabled(hasFile);
    m_channelBar->setVisible(hasFile);
    m_welcome->setVisible(!hasFile);
    updateSampleControls();
    m_plot->setVisible(hasFile);
    m_tabs->setTabEnabled(1, hasFile);
    m_tabs->setTabEnabled(2, hasFile);
    m_fileChoice->setEnabled(count > 0);
    if (m_fileChoice->count() > count)
        m_fileChoice->clear();
    for (int i = m_fileChoice->count(); i < count; ++i) {
        const auto file = sourceFile(m_tree->topLevelItem(i));
        m_fileChoice->addItem(QFileInfo(file).fileName(), file);
        m_fileChoice->setItemData(i, QDir::toNativeSeparators(file), Qt::ToolTipRole);
    }
    const int current = m_fileChoice->findData(m_file);
    m_fileChoice->setCurrentIndex(current);
    m_fileChoice->setToolTip(QDir::toNativeSeparators(m_file));
    m_previousFile->setEnabled(current > 0);
    m_nextFile->setEnabled(current + 1 < count);
    if (m_automaticRoi && m_workspaces->currentWidget() == m_automaticRoi && m_roiOrigin.isEmpty())
        m_automaticRoi->setBrowserSource(m_file);
    if (!m_deferSources && (m_spectroscopy || m_imaging || m_bond)) {
        const auto files = openedFiles();
        if (m_spectroscopy)
            m_spectroscopy->setAvailableFiles(files);
        if (m_imaging)
            m_imaging->setAvailableFiles(files);
        if (m_bond)
            m_bond->setAvailableFiles(files);
    }
    m_fileCount->setText(tr("已导入文件（%1）").arg(count));
    m_importedFiles->setEnabled(count > 0);
    refreshRoiActions();
    m_exportAction->setEnabled(!m_file.isEmpty() && !m_exporting);
    m_closeFileAction->setEnabled(!m_file.isEmpty());
    m_closeAllAction->setEnabled(count > 0);
    m_cancelExportAction->setEnabled(m_exporting);
}
void MainWindow::activateFile(const QString &file) {
    auto root = fileRoot(file);
    if (!root)
        return;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        auto other = m_tree->topLevelItem(i);
        if (other != root)
            other->setExpanded(false);
    }
    auto name = sourceFile(root);
    auto desired = m_fileViews.value(name).path;
    QTreeWidgetItem *target = nullptr;
    if (!desired.isEmpty())
        target = itemAtPath(root, desired);
    if (!target)
        target = root;
    m_filter->clear();
    {
        QSignalBlocker block(m_tree);
        m_tree->setCurrentItem(target);
    }
    selectItem(target);
    m_tree->scrollToItem(target, target == root ? QAbstractItemView::EnsureVisible
                                              : QAbstractItemView::PositionAtCenter);
}
QTreeWidgetItem *MainWindow::itemAtPath(QTreeWidgetItem *root, const QString &path) {
    auto current = root;
    if (!current)
        return nullptr;
    QString prefix;
    for (const auto &part : path.split('/', Qt::SkipEmptyParts)) {
        prefix += '/' + part;
        if (!current->data(0, LoadedRole).toBool()) {
            const auto error =
                populate(current, current->data(0, PathRole).toString(), current->data(0, DepthRole).toInt() + 1);
            if (!error.isEmpty()) {
                showAlert(this, QMessageBox::Critical, tr("无法展开文件结构。\n%1").arg(error));
                return nullptr;
            }
        }
        QTreeWidgetItem *next = nullptr;
        for (int i = 0; i < current->childCount(); ++i)
            if (current->child(i)->data(0, PathRole).toString() == prefix) {
                next = current->child(i);
                break;
            }
        if (!next)
            return nullptr;
        current->setExpanded(true);
        current = next;
    }
    return current;
}
void MainWindow::selectPath(const QString &path) {
    auto item = itemAtPath(fileRoot(m_file), path);
    if (!item)
        return;
    if (m_tree->currentItem() == item)
        selectItem(item);
    else
        m_tree->setCurrentItem(item);
    m_tree->scrollToItem(item, QAbstractItemView::PositionAtCenter);
}

void MainWindow::selectDefaultDataset() {
    auto root = fileRoot(m_file);
    auto item = itemAtPath(root, QStringLiteral("/entry/data/D_LAMBDA"));
    if (!item)
        item = itemAtPath(root, QStringLiteral("/reinterp_insect_ck"));
    if (item)
        m_tree->setCurrentItem(item);
}

void MainWindow::clearPreview() {
    ++m_generation;
    m_jumpPath.clear();
    m_datasetInfo->hide();
    statusBar()->clearMessage();
    m_path->clear();
    m_path->setToolTip({});
    updateChannelSelection({});
    m_pending = false;
    m_pendingPath.clear();
    m_deferredIndices.clear();
    m_deferredSum.reset();
    m_previewStack->setCurrentWidget(m_tabs);
    m_readCancel.store(true);
    m_debounce.stop();
    m_play->setChecked(false);
    m_file.clear();
    m_format = ScanFormat::Generic;
    m_node = {};
    m_slice = {};
    m_indices.clear();
    m_plot->setData({});
    m_tableModel->setSlice({});
    m_energyIndex = -1;
    updateEnergyWarning();
    m_text->clear();
    updateBrowserReadout();
    m_stats->setEnabled(false);
    m_sampleNote->hide();
    m_tabs->setCurrentIndex(0);
    configureAxes();
    updateBrowserTitle();
    syncFiles();
}
void MainWindow::closeCurrentFile() {
    auto root = fileRoot(m_file);
    if (!root)
        return;
    auto file = sourceFile(root);
    removeCachedFile(root->data(0, SessionRole).toULongLong());
    int index = m_tree->indexOfTopLevelItem(root);
    {
        QSignalBlocker block(m_tree);
        delete m_tree->takeTopLevelItem(index);
    }
    m_fileViews.remove(file);
    clearPreview();
    if (m_tree->topLevelItemCount())
        activateFile(sourceFile(m_tree->topLevelItem(std::min(index, m_tree->topLevelItemCount() - 1))));
}
void MainWindow::closeAllFiles() {
    {
        QSignalBlocker block(m_tree);
        m_tree->clear();
    }
    m_fileViews.clear();
    m_metadataCache.clear();
    m_sliceCache.clear();
    clearPreview();
}
bool MainWindow::exportFile(const QString &destination) {
    if (m_file.isEmpty() || m_exporting)
        return false;
    auto name = QFileInfo(destination).canonicalFilePath();
    if (name.isEmpty())
        name = QFileInfo(destination).absoluteFilePath();
    for (const auto &file : openedFiles())
        if (name.compare(file, FilePathCase) == 0) {
            m_exportError = tr("导出路径不能是任何已导入的原始文件，请选择新文件名。");
            showAlert(this, QMessageBox::Warning, m_exportError);
            return false;
        }
    const auto source = m_file;
    m_exportCancel.store(false);
    m_exportError.clear();
    m_exporting = true;
    updateStatusVisibility();
    m_exportProgress->setValue(0);
    m_exportProgress->show();
    syncFiles();
    m_exportWatcher.setFuture(QtConcurrent::run([this, source, destination] {
        try {
            FileCommit::commitFile(destination, [&](const QString &staged) {
                QFile input(source), output(staged);
                if (!input.open(QIODevice::ReadOnly))
                    ImageUtil::fail(input.errorString());
                if (!output.open(QIODevice::WriteOnly))
                    ImageUtil::fail(output.errorString());
                const auto total = input.size();
                qint64 done = 0;
                int previous = -1;
                while (done < total) {
                    if (m_exportCancel.load())
                        ImageUtil::fail(tr("文件导出已取消。"));
                    const auto chunk = input.read(std::min<qint64>(8 * 1024 * 1024, total - done));
                    if (chunk.isEmpty())
                        ImageUtil::fail(tr("源文件读取中断，导出未完成。"));
                    if (output.write(chunk) != chunk.size())
                        ImageUtil::fail(output.errorString());
                    done += chunk.size();
                    const int percent = int(done * 100 / std::max<qint64>(total, 1));
                    if (percent != previous) {
                        previous = percent;
                        QMetaObject::invokeMethod(
                            this,
                            [this, percent] {
                                if (m_exporting)
                                    m_exportProgress->setValue(percent);
                            },
                            Qt::QueuedConnection);
                    }
                }
                if (!output.flush())
                    ImageUtil::fail(output.errorString());
                if (m_exportCancel.load())
                    ImageUtil::fail(tr("文件导出已取消。"));
                if (input.size() != total)
                    ImageUtil::fail(tr("源文件大小在导出期间发生变化，请等待采集完成后重试。"));
            });
        } catch (const std::exception &error) {
            return QString::fromUtf8(error.what());
        }
        return QString();
    }));
    return true;
}
void MainWindow::selectItem(QTreeWidgetItem *item, bool inspectRoot) {
    m_datasetInfo->hide();
    if (!m_jumpPath.isEmpty()) {
        m_jumpPath.clear();
        statusBar()->clearMessage();
    }
    rememberFile();
    const auto path = item->data(0, PathRole).toString();
    const auto detector = [](const QString &p) {
        return p == "/entry/data/D_LAMBDA" || p == "/entry/data/D_MINIPIX";
    };
    // Tree selections and channel buttons use the same frame interval for
    // paired detectors, without sharing the detector pixel dimensions.
    if (m_file == sourceFile(item) && detector(path) && detector(m_node.path) && path != m_node.path &&
        m_indices.size() == 3 && m_xAxis->currentData().toInt() != 0 && m_yAxis->currentData().toInt() != 0) {
        auto paired = currentView();
        paired.path = path;
        paired.tab = 0;
        if (paired.y < 0) {
            paired.x = 2;
            paired.y = 1;
            paired.frameDimension = 0;
        }
        m_fileViews[m_file] = paired;
    }
    m_file = sourceFile(item);
    auto root = item;
    while (root->parent())
        root = root->parent();
    m_fileSession = root->data(0, SessionRole).toULongLong();
    m_format = HdfFile::formatFromFileName(m_file);
    ++m_generation;
    m_pending = false;
    m_pendingPath.clear();
    m_deferredIndices.clear();
    m_deferredSum.reset();
    m_previewStack->setCurrentWidget(m_tabs);
    m_readCancel.store(true);
    m_debounce.stop();
    m_play->setChecked(false);
    m_slice = {};
    m_plot->setData({});
    m_tableModel->setSlice({});
    m_energyIndex = -1;
    updateEnergyWarning();
    m_stats->setEnabled(false);
    m_sampleNote->hide();
    m_text->clear();
    m_node = {};
    m_indices.clear();
    configureAxes();
    syncFiles();
    updateBrowserTitle();
    m_path->setText(path);
    m_path->setToolTip(path);
    updateChannelSelection(path);
    updateBrowserReadout();
    if (item == root && !inspectRoot) {
        HdfNode placeholder;
        placeholder.path = path;
        placeholder.type = QStringLiteral("Group");
        placeholder.group = true;
        applyMetadata(placeholder);
    } else {
        m_pendingPath = path;
        updateBrowserReadout();
        startInspection();
    }
}

void MainWindow::startInspection() {
    if (m_inspecting || m_pendingPath.isEmpty())
        return;
    const auto path = std::exchange(m_pendingPath, QString{});
    const auto file = m_file;
    m_inspectKey = cacheKey(path);
    if (const auto cached = m_metadataCache.object(m_inspectKey)) {
        applyMetadata(*cached);
        return;
    }
    m_inspecting = true;
    m_inspectGeneration = m_generation;
    m_progress->show();
    m_inspector.setFuture(QtConcurrent::run([file, path] {
        try {
            return Inspection{HdfFile::inspect(file, path), {}};
        } catch (const std::exception &e) {
            return Inspection{{}, QString::fromUtf8(e.what())};
        }
    }));
}

void MainWindow::finishInspection() {
    m_inspecting = false;
    if (!m_reading)
        m_progress->hide();
    if (m_inspectGeneration == m_generation) {
        const auto result = m_inspector.result();
        if (!result.error.isEmpty()) {
            m_deferredIndices.clear();
            m_deferredSum.reset();
            updateBrowserReadout();
            showAlert(this, QMessageBox::Critical, tr("无法读取数据集。\n%1").arg(result.error));
        } else {
            const auto &node = result.node;
            if (node.cacheable && !m_inspectKey.isEmpty() && m_inspectKey == cacheKey(node.path))
                m_metadataCache.insert(m_inspectKey, new HdfNode(node), memoryCost(node));
            applyMetadata(node);
        }
    }
    startInspection();
}

void MainWindow::applyMetadata(const HdfNode &node) {
    m_node = node;
    m_followFiles->setEnabled(m_followFiles->isChecked() || m_node.numeric);
    if (!m_node.group) {
        auto info = m_node.type + (m_node.shape.isEmpty() ? QString{} : "    " + m_node.shape);
        if (m_node.path == energySetpoint)
            info += "    " + tr("能量设定值");
        else if (m_node.path == energyReadback)
            info += "    " + tr("能量回读值");
        else if (m_node.path == energyChannel)
            info += "    M_DCM_B5Energy";
        m_datasetInfo->setText(info);
        m_datasetInfo->setToolTip(m_node.path);
        m_datasetInfo->show();
    }
    updateBrowserReadout();
    m_text->setPlainText(metadataText());
    if (m_node.group && m_node.path == "/")
        m_text->appendPlainText("\n" + tr("展开左侧文件树，或单击上方通道查看数据。可在路径栏输入完整路径并按 Enter。"));
    m_tabs->setCurrentIndex(m_node.numeric ? 0 : 2);
    configureAxes();
    const auto saved = m_fileViews.value(m_file);
    if (saved.path == m_node.path && !m_node.group) {
        m_configuring = true;
        int x = m_xAxis->findData(saved.x), y = m_yAxis->findData(saved.y);
        if (x >= 0 && y >= 0 && (saved.y < 0 || saved.y != saved.x)) {
            m_xAxis->setCurrentIndex(x);
            m_yAxis->setCurrentIndex(y);
        }
        m_indices = saved.indices;
        m_frameDimension = saved.frameDimension;
        buildSliceControls();
        configureFrameSum(saved.sum);
        m_configuring = false;
        m_tabs->setCurrentIndex(std::clamp(saved.tab, 0, 2));
    }
    const auto deferred = std::exchange(m_deferredIndices, QHash<int, int>{});
    for (auto it = deferred.cbegin(); it != deferred.cend(); ++it)
        setSliceIndex(it.key(), it.value());
    if (auto sum = std::exchange(m_deferredSum, std::nullopt))
        setFrameSum(*sum);
    if (!m_node.group)
        scheduleRead();
}
void MainWindow::configureAxes() {
    m_configuring = true;
    m_frameDimension = -1;
    m_xAxis->clear();
    m_yAxis->clear();
    m_yAxis->addItem(tr("无 · 一维曲线"), -1);
    for (int i = 0; i < m_node.dims.size(); ++i) {
        auto label = QString("Dim %1 (%2)").arg(i).arg(m_node.dims[i]);
        m_xAxis->addItem(label, i);
        m_yAxis->addItem(label, i);
    }
    int rank = int(m_node.dims.size());
    m_xAxis->setCurrentIndex(rank - 1);
    m_yAxis->setCurrentIndex(rank >= 2 ? rank - 1 : 0);
    m_xAxis->setEnabled(m_node.numeric && rank > 0);
    m_yAxis->setEnabled(m_node.numeric && rank > 1);
    buildSliceControls();
    m_configuring = false;
}
void MainWindow::buildSliceControls() {
    const auto sum = currentFrameSum();
    m_play->setChecked(false);
    m_indices.resize(m_node.dims.size());
    QSignalBlocker fixedBlocker(m_fixedAxis);
    m_fixedAxis->clear();
    const int x = m_xAxis->currentData().toInt(), y = m_yAxis->currentData().toInt();
    if (m_slice.values.isEmpty() || m_slice.xAxis != x || m_slice.yAxis != y)
        m_scaleLock->setChecked(false);
    m_scaleLock->setVisible(m_node.numeric && y >= 0);
    for (int i = 0; i < m_node.dims.size(); ++i) {
        const quint64 maximum = m_node.dims[i] ? m_node.dims[i] - 1 : 0;
        m_indices[i] = std::min(m_indices[i], maximum);
        const bool fixed = m_node.type.contains("string") || (i != x && i != y && m_node.numeric);
        if (fixed)
            m_fixedAxis->addItem(QString("Dim %1").arg(i), i);
    }
    m_fixedAxis->setCurrentIndex(std::max(0, m_fixedAxis->findData(m_frameDimension)));
    m_frameDimension = m_fixedAxis->count() ? m_fixedAxis->currentData().toInt() : -1;
    m_fixedAxis->setVisible(m_fixedAxis->count() > 1);
    QSignalBlocker frameBlocker(m_frame), sliderBlocker(m_slider);
    const bool enabled = m_frameDimension >= 0;
    const int maximum =
        enabled ? int(std::min<quint64>(m_node.dims[m_frameDimension] ? m_node.dims[m_frameDimension] - 1 : 0,
                                        std::numeric_limits<int>::max()))
                : 0;
    const int index = enabled ? int(std::min<quint64>(m_indices[m_frameDimension], maximum)) : 0;
    m_frame->setRange(0, maximum);
    m_slider->setRange(0, maximum);
    m_frame->setValue(index);
    m_slider->setValue(index);
    m_frame->setEnabled(enabled);
    m_slider->setEnabled(enabled);
    m_play->setEnabled(enabled);
    m_frameControls->setVisible(enabled);
    configureFrameSum(sum);
    updateFrameTools();
}
void MainWindow::scheduleRead() {
    if (m_file.isEmpty() || m_node.path.isEmpty() || m_node.group)
        return;
    ++m_generation;
    m_readCancel.store(true);
    m_pending = true;
    const bool summing = currentFrameSum().has_value();
    if ((summing || m_slice.summedFrames) && !m_tableModel->slice.values.isEmpty())
        m_tableModel->setSlice({}); // No copying from the previous interval during debounce.
    updateBrowserReadout();
    m_debounce.start(summing ? 150 : 90);
}
void MainWindow::startRead() {
    if (m_reading)
        return;
    if (!m_pending || m_file.isEmpty() || m_node.group)
        return;
    m_pending = false;
    m_readGeneration = m_generation;
    SliceRequest request;
    request.file = m_file;
    request.path = m_node.path;
    request.xAxis = m_node.dims.isEmpty() ? -1 : m_xAxis->currentData().toInt();
    request.yAxis = m_node.dims.isEmpty() ? -1 : m_yAxis->currentData().toInt();
    request.indices = m_indices;
    const auto sum = currentFrameSum();
    m_readFileKey = m_node.cacheable ? cacheKey(request.path) : QByteArray{};
    m_readKey = m_readFileKey;
    if (!m_readKey.isEmpty()) {
        QDataStream stream(&m_readKey, QIODevice::Append | QIODevice::WriteOnly);
        stream << request.xAxis << request.yAxis << bool(sum);
        if (sum)
            stream << sum->first << sum->last;
        else
            stream << request.indices;
        if (const auto cached = m_sliceCache.object(m_readKey)) {
            presentSlice(*cached);
            return;
        }
    }
    if (sum) {
        m_sumMessage->setText(tr("%1 · 正在累加第 %2–%3 帧").arg(m_node.path.section('/', -1))
                                   .arg(m_sumFirst->value()).arg(m_sumLast->value()));
        m_sumPercent.store(0, std::memory_order_relaxed);
        m_sumProgress->setValue(0);
        m_sumTimer.start();
        m_previewStack->setCurrentIndex(1);
    } else
        m_progress->show();
    m_reading = true;
    m_readCancel.store(false);
    m_watcher.setFuture(QtConcurrent::run([request, sum, cancel = &m_readCancel, percent = &m_sumPercent] {
        if (sum)
            return HdfFile::sumFrames(request.file, request.path, *cancel, percent, *sum, request.xAxis == 1);
        return HdfFile::read(request, cancel);
    }));
}
void MainWindow::finishRead() {
    m_sumTimer.stop();
    m_reading = false;
    if (!m_inspecting)
        m_progress->hide();
    if (m_readGeneration == m_generation) {
        const auto slice = m_watcher.result();
        if (slice.error.isEmpty() && !m_readKey.isEmpty() && m_readFileKey == cacheKey(slice.path))
            m_sliceCache.insert(m_readKey, new DataSlice(slice), memoryCost(slice));
        presentSlice(slice);
    }
    if (m_pending && !m_debounce.isActive())
        startRead();
}
void MainWindow::presentSlice(const DataSlice &slice) {
    m_previewStack->setCurrentWidget(m_tabs);
    m_slice = slice;
    const bool numeric = slice.error.isEmpty() && !slice.values.isEmpty();
    const auto title = numeric && slice.summedFrames ? slice.path.section('/', -1) + "  ·  " + summedFrameLabel()
                                                     : QString{};
    const bool energy = numeric && m_format != ScanFormat::GridScan && !slice.sampled && slice.dims.size() == 1 &&
                        (slice.path == energyChannel || slice.path == energyReadback || slice.path == energySetpoint);
    const auto report = energy ? ScanEnergy::inspect(slice.values) : ScanEnergy::Report{};
    m_plot->setData(numeric ? slice : DataSlice{}, title);
    m_plot->setAxisLabels(energy ? tr("帧索引（从 0 开始）") : QString{}, energy ? tr("能量 / keV") : QString{});
    m_plot->setEnergyReport(report);
    m_tableModel->setSlice(numeric ? slice : DataSlice{}, report);
    m_energyIndex = -1;
    updateEnergyWarning();
    updateBrowserReadout();
    if (!slice.error.isEmpty()) {
        m_play->setChecked(false);
        showAlert(this, QMessageBox::Critical, tr("无法预览切片。\n%1").arg(slice.error));
    } else if (!numeric) {
        m_text->setPlainText(metadataText() + "\n\n" + slice.text);
        m_tabs->setCurrentIndex(2);
    }
}
void MainWindow::setSliceIndex(int dimension, int index) {
    if (m_node.path.isEmpty() && (m_inspecting || !m_pendingPath.isEmpty())) {
        m_deferredIndices.insert(dimension, index);
        return;
    }
    if (dimension < 0 || dimension >= m_indices.size())
        return;
    const int x = m_xAxis->currentData().toInt(), y = m_yAxis->currentData().toInt();
    if (!m_node.type.contains("string") && (!m_node.numeric || dimension == x || dimension == y))
        return;
    const quint64 maximum = m_node.dims[dimension] ? m_node.dims[dimension] - 1 : 0;
    const quint64 bounded = std::min<quint64>(quint64(std::max(0, index)), maximum);
    if (dimension == 0 && currentFrameSum())
        m_singleMode->setChecked(true);
    if (dimension == m_frameDimension)
        m_frame->setValue(int(std::min<quint64>(bounded, std::numeric_limits<int>::max())));
    else if (m_indices[dimension] != bounded) {
        m_indices[dimension] = bounded;
        updateFrameTools();
        scheduleRead();
    }
}
QString MainWindow::formatLabel() const {
    switch (m_format) {
    case ScanFormat::Scan:
        return tr("scan · 一维扫描");
    case ScanFormat::GridScan:
        return tr("grid_scan · 网格扫描");
    default:
        return tr("通用 HDF5 / NeXus");
    }
}

QString MainWindow::metadataText() const {
    QStringList lines{tr("文件：%1").arg(QDir::toNativeSeparators(m_file)),
                      tr("格式：%1").arg(formatLabel())};
    if (m_node.path != "/")
        lines.append(tr("路径：%1").arg(m_node.path));
    if (!m_node.group) {
        lines.append(tr("类型：%1").arg(m_node.type));
        if (!m_node.shape.isEmpty())
            lines.append(tr("尺寸：%1").arg(m_node.shape));
    }
    for (const auto &attr : m_node.attributes)
        lines.append("@" + attr.first + " = " + attr.second);
    return lines.join('\n');
}

void MainWindow::updateFilter(const QString &text) {
    std::function<bool(QTreeWidgetItem *)> filter = [&](QTreeWidgetItem *item) {
        bool show = text.isEmpty() || item->text(0).contains(text, Qt::CaseInsensitive);
        bool childMatches = false;
        for (int i = 0; i < item->childCount(); ++i)
            childMatches = filter(item->child(i)) || childMatches;
        if (!text.isEmpty() && childMatches)
            item->setExpanded(true);
        show = show || childMatches;
        item->setHidden(!show);
        return show;
    };
    bool any = false;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        any = filter(m_tree->topLevelItem(i)) || any;
    m_filterNote->setVisible(!text.isEmpty() && !any);
}
void MainWindow::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasUrls() && e->mimeData()->urls().first().isLocalFile())
        e->acceptProposedAction();
}
void MainWindow::dropEvent(QDropEvent *e) {
    if (e->mimeData()->hasUrls()) {
        QStringList paths;
        for (const auto &url : e->mimeData()->urls())
            if (url.isLocalFile())
                paths.append(url.toLocalFile());
        if (paths.size() == 1 && (paths.first().endsWith(".xri", Qt::CaseInsensitive) ||
                                  paths.first().endsWith(".sample.json", Qt::CaseInsensitive) ||
                                  paths.first().endsWith(".workspace.json", Qt::CaseInsensitive))) {
            openSessionInteractive(paths.first());
            e->acceptProposedAction();
            return;
        }
        if ((m_comparison && m_workspaces->currentWidget() == m_comparison) ||
            (paths.size() == 1 && paths.first().endsWith(".compare.json", Qt::CaseInsensitive))) {
            if (m_comparison && m_comparison->browsingSamples() && paths.size() == 1 && QFileInfo(paths.first()).isDir()) {
                m_sampleBrowser->setDirectory(paths.first());
                e->acceptProposedAction();
                return;
            }
            if (openDataComparison()->openPaths(paths))
                e->acceptProposedAction();
            return;
        }
        if (m_qMerge && m_workspaces->currentWidget() == m_qMerge) {
            m_qMerge->addPaths(paths);
            e->acceptProposedAction();
            return;
        }
        if (m_prediction && m_workspaces->currentWidget() == m_prediction && paths.size() == 1 &&
            QFileInfo(paths.first()).isFile() &&
            !QStringList{"h5", "hdf5", "hdf", "nxs", "nexus"}.contains(QFileInfo(paths.first()).suffix().toLower())) {
            m_prediction->loadCrossSection(paths.first());
            e->acceptProposedAction();
            return;
        }
        paths.removeIf([](const QString &path) { return !QFileInfo(path).isFile(); });
        importSelectedFiles(paths);
        e->acceptProposedAction();
    }
}
void MainWindow::closeEvent(QCloseEvent *e) {
    if (m_comparison && !m_comparison->prepareToClose()) {
        openDataComparison();
        e->ignore();
        return;
    }
    if (!confirmSessionChange()) {
        e->ignore();
        return;
    }
    m_playTimer.stop();
    StateStore::set(StateStore::Key::Geometry, saveGeometry());
    if (m_showExplorer->isChecked())
        StateStore::set(StateStore::Key::Splitter, m_browser->saveState());
    QMainWindow::closeEvent(e);
}

bool MainWindow::restartForLanguage(const QString &language) {
    if (isReading() || sessionBusy()) {
        showAlert(this, QMessageBox::Warning, tr("请等待当前任务结束后再切换语言。"));
        return false;
    }

    auto files = openedFiles();
    if (files.removeOne(m_file))
        files.append(m_file);
    QStringList arguments{QStringLiteral("--language"), language};
    const bool comparing = m_comparison && m_workspaces->currentWidget() == m_comparison;
    const bool predicting = m_prediction && m_workspaces->currentWidget() == m_prediction;
    const bool air = currentModule() == "air_image";
    const bool merging = currentModule() == "q_merge";
    if (!files.isEmpty()) {
        if (!m_node.path.isEmpty() && !m_node.group)
            arguments << "--dataset" << m_node.path;
        if (m_frameDimension == 0 && !m_indices.isEmpty())
            arguments << "--frame" << QString::number(m_indices[0]);
        if (const auto sum = currentFrameSum())
            arguments << "--sum-frames" << (sum->last < 0 ? QStringLiteral("all")
                                                           : QString("%1:%2").arg(sum->first).arg(sum->last));
        arguments << "--" << files;
    }

    const bool quitOnClose = QApplication::quitOnLastWindowClosed();
    QApplication::setQuitOnLastWindowClosed(false);
    const bool closed = close();
    if (closed) {
        const auto path = currentSessionPath();
        if (!path.isEmpty())
            arguments = {"--language", language, "--xri-session", path};
        if (comparing)
            arguments.insert(2, "--compare");
        if (air)
            arguments.insert(2, "--air-scattering");
        if (predicting)
            arguments.insert(2, "--prediction");
        if (merging)
            arguments.insert(2, "--q-merge");
    }
    const bool relaunched = closed && m_relaunch && m_relaunch(arguments);
    QApplication::setQuitOnLastWindowClosed(quitOnClose);
    if (relaunched)
        return true;
    if (!closed)
        return false;
    show();
    showAlert(this, QMessageBox::Critical, tr("无法重新启动 XRI。"));
    return false;
}
