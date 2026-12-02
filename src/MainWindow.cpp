#include "MainWindow.h"
#include "BondWorkspace.h"
#include "ImagingDialog.h"
#include "ImagingIO.h"
#include "RoiDetectionDialog.h"
#include "RoiDialog.h"
#include "ScientificPlot.h"
#include "SpectroscopyDialog.h"
#include "UiLanguage.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include <QDataStream>
#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QTemporaryDir>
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
              LoadingRole = Qt::UserRole + 6;
constexpr auto WorkspaceFormat = "xri-workspace";
constexpr int WorkspaceVersion = 1;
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
    QString file, error;
};

FileCheck checkFile(const QString &path) {
    const auto file = resolvedFilePath(path);
    try {
        HdfFile::checkReadable(file);
        return {file, {}};
    } catch (const std::exception &e) {
        return {{}, QFileInfo(file).fileName() + "\n" + QString::fromUtf8(e.what())};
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
QString value(double v) {
    return QString::number(v, 'g', 10);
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

void presentWindow(QWidget *window) {
    window->setWindowState(window->windowState() & ~Qt::WindowMinimized);
    window->show();
    window->raise();
    window->activateWindow();
}

void placeAnalysisWindow(QWidget *window, const QMenuBar *mainMenu) {
    window->setWindowFlags(Qt::Window | Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    auto bounds = mainMenu->screen()->availableGeometry().adjusted(12, 36, -12, -12);
    const auto belowMenu = mainMenu->mapToGlobal(QPoint(0, mainMenu->height())).y() + 8;
    if (belowMenu > bounds.top() && bounds.bottom() - belowMenu + 1 >= window->minimumHeight())
        bounds.setTop(belowMenu);
    window->resize(window->size().boundedTo(bounds.size()));
    window->move(bounds.topLeft() + QPoint(std::max(0, (bounds.width() - window->width()) / 2),
                                           std::max(0, (bounds.height() - window->height()) / 2)));
}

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
    void setSlice(const DataSlice &s) {
        beginResetModel();
        slice = s;
        endResetModel();
    }
    int rowCount(const QModelIndex &p = {}) const override {
        return p.isValid() ? 0 : (slice.yAxis >= 0 ? slice.height : slice.width);
    }
    int columnCount(const QModelIndex &p = {}) const override {
        return p.isValid() ? 0 : (slice.yAxis >= 0 ? slice.width : 1);
    }
    QVariant data(const QModelIndex &i, int role) const override {
        if (!i.isValid() || slice.values.isEmpty())
            return {};
        if (role == Qt::TextAlignmentRole)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        if (role == Qt::DisplayRole) {
            int n = slice.yAxis >= 0 ? i.row() * slice.width + i.column() : i.row();
            return value(slice.values.value(n));
        }
        return {};
    }
    QVariant headerData(int s, Qt::Orientation o, int role) const override {
        if (role != Qt::DisplayRole)
            return {};
        if (slice.yAxis < 0 && o == Qt::Horizontal)
            return QStringLiteral("Value");
        int axis = o == Qt::Horizontal ? slice.xAxis : (slice.yAxis >= 0 ? slice.yAxis : slice.xAxis);
        return QString::number(quint64(s) * slice.strides.value(axis, 1));
    }
};

MainWindow::MainWindow(QWidget *parent, Relaunch relaunch, const QString &language)
    : QMainWindow(parent), m_relaunch(std::move(relaunch)),
      m_language(language.isEmpty() ? UiLanguage::preference() : language) {
    setObjectName("XRI.MainWindow");
    setWindowTitle(tr("XRI — 非共振非弹性散射成像数据处理工具"));
    resize(1440, 940);
    setMinimumSize(1080, 720);
    setAcceptDrops(true);
    buildUi();
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(90);
    connect(&m_debounce, &QTimer::timeout, this, &MainWindow::startRead);
    connect(&m_inspector, &QFutureWatcher<Inspection>::finished, this, &MainWindow::finishInspection);
    connect(&m_watcher, &QFutureWatcher<DataSlice>::finished, this, &MainWindow::finishRead);
    connect(&m_exportWatcher, &QFutureWatcher<QString>::finished, this, [this] {
        m_exporting = false;
        m_exportError = m_exportWatcher.result();
        m_exportProgress->hide();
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
    QSettings settings;
    restoreGeometry(settings.value("geometry").toByteArray());
    if (!m_browser->restoreState(settings.value("browser/splitterState").toByteArray()))
        m_browser->setSizes({310, width() - 310});
}
MainWindow::~MainWindow() {
    m_exportCancel.store(true);
    m_readCancel.store(true);
    m_exportWatcher.waitForFinished();
    m_watcher.waitForFinished();
}

void MainWindow::buildUi() {
    auto fileMenu = menuBar()->addMenu(tr("文件(&F)"));
    fileMenu->setObjectName("FileMenu");
    fileMenu->setToolTipsVisible(true);
    auto selectWorkspace = fileMenu->addAction(WorkflowUi::icon("folder-open"), tr("工作区…"));
    selectWorkspace->setObjectName("SpecifyWorkspace");
    const auto describeRoot = [selectWorkspace] {
        const auto path = WorkspacePaths::root();
        selectWorkspace->setToolTip(path.isEmpty() ? QString{}
                                                  : tr("当前工作区 %1").arg(QDir::toNativeSeparators(path)));
    };
    describeRoot();
    connect(fileMenu, &QMenu::aboutToShow, this, describeRoot);
    connect(selectWorkspace, &QAction::triggered, this, [this, describeRoot] {
        const auto path = QFileDialog::getExistingDirectory(this, tr("指定工作区"), WorkspacePaths::root());
        if (path.isEmpty())
            return;
        try {
            setWorkspaceRoot(path);
            describeRoot();
            statusBar()->showMessage(
                tr("当前工作区 %1").arg(QDir::toNativeSeparators(WorkspacePaths::root())), 3500);
        } catch (const std::exception &error) {
            showAlert(this, QMessageBox::Critical, tr("无法设置工作区。\n%1").arg(QString::fromUtf8(error.what())));
        }
    });
    auto saveWorkspace = fileMenu->addAction(tr("保存工作区…"), this, &MainWindow::saveWorkspace);
    saveWorkspace->setObjectName("SaveWorkspace");
    fileMenu->addSeparator();
    auto open =
        fileMenu->addAction(WorkflowUi::icon("folder-open"), tr("导入(&O)…"), QKeySequence::Open);
    open->setObjectName("ImportHdfFiles");
    connect(open, &QAction::triggered, this, &MainWindow::importHdfFiles);
    auto importDatabase = fileMenu->addAction(WorkflowUi::icon("folder-open"), tr("从数据库导入…"));
    importDatabase->setObjectName("ImportDatabaseHdfFiles");
    connect(importDatabase, &QAction::triggered, this, &MainWindow::importDatabaseFiles);
    m_exportAction = fileMenu->addAction(WorkflowUi::icon("download"), tr("导出副本…"));
    m_exportAction->setObjectName("ExportHdfFile");
    connect(m_exportAction, &QAction::triggered, this, [this] {
        auto path = QFileDialog::getSaveFileName(this, tr("导出完整 HDF5 / NeXus 文件副本"),
                                                 QFileInfo(m_file).absolutePath() + "/" +
                                                     QFileInfo(m_file).completeBaseName() + "_copy." +
                                                     QFileInfo(m_file).suffix(),
                                                 "HDF5 / NeXus (*.nxs *.h5 *.hdf5);;All files (*)");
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
    m_roiAction = roiMenu->addAction(tr("手动选取 ROI"));
    m_roiAction->setObjectName("SelectCrystalRois");
    m_roiAction->setEnabled(false);
    connect(m_roiAction, &QAction::triggered, this, [this] { openRoi(); });
    m_automaticRoiAction = roiMenu->addAction(tr("自动识别 ROI"));
    m_automaticRoiAction->setObjectName("DetectSpotRois");
    connect(m_automaticRoiAction, &QAction::triggered, this, &MainWindow::openAutomaticRoi);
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
    connect(spectrum, &QAction::triggered, this, [this] { openSpectroscopy(); });
    auto imaging = analysisMenu->addAction(WorkflowUi::icon("image"), tr("成像"));
    imaging->setObjectName("ImagingStep0");
    connect(imaging, &QAction::triggered, this, [this] { openImaging(); });
    analysisMenu
        ->addAction(WorkflowUi::icon("layers"), tr("IXS 衬度分析"), this, [this] { openBondImaging(); })
        ->setObjectName("OpenBondWorkspace");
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
    auto explorerFont = m_fileCount->font();
    explorerFont.setBold(true);
    m_fileCount->setFont(explorerFont);
    explorerHeader->addWidget(m_fileCount);
    explorerHeader->addStretch();
    m_importedFiles = new QToolButton;
    m_importedFiles->setObjectName("ShowImportedFiles");
    m_importedFiles->setText(tr("文件清单"));
    explorerHeader->addWidget(m_importedFiles);
    connect(m_importedFiles, &QToolButton::clicked, this, &MainWindow::showImportedFiles);
    explorerLayout->addLayout(explorerHeader);
    m_filter = new QLineEdit;
    m_filter->setPlaceholderText(tr("筛选"));
    m_filter->setToolTip(tr("筛选已展开节点"));
    m_filter->setClearButtonEnabled(true);
    explorerLayout->addWidget(m_filter);
    m_tree = new QTreeWidget;
    m_tree->setObjectName("BrowserFileTree");
    m_tree->setHeaderLabels({tr("名称"), tr("维度")});
    m_tree->setAlternatingRowColors(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setAnimated(false);
    m_tree->setColumnWidth(0, 220);
    m_tree->setMinimumWidth(270);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    explorerLayout->addWidget(m_tree);
    connect(m_filter, &QLineEdit::textChanged, this, &MainWindow::updateFilter);
    connect(m_tree, &QTreeWidget::itemExpanded, this, &MainWindow::expandBranch);
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item, QTreeWidgetItem *) {
        if (item && !item->parent() && sourceFile(item) != m_file)
            activateFile(sourceFile(item));
        else if (item)
            selectItem(item);
        else if (!m_file.isEmpty()) {
            rememberFile();
            clearPreview();
        }
    });
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item, int) {
        if (!item->parent() && item == m_tree->currentItem())
            selectItem(item, true);
    });

    auto center = new QWidget;
    auto layout = new QVBoxLayout(center);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(4);
    auto plotPage = new QWidget;
    auto plotLayout = new QVBoxLayout(plotPage);
    plotLayout->setContentsMargins(0, 0, 0, 0);
    plotLayout->setSpacing(4);
    auto plotTools = new QHBoxLayout;
    plotTools->setContentsMargins(4, 2, 0, 0);
    plotTools->addWidget(new QLabel(tr("X 轴")));
    m_xAxis = new QComboBox;
    m_xAxis->setMinimumWidth(100);
    plotTools->addWidget(m_xAxis);
    plotTools->addSpacing(8);
    plotTools->addWidget(new QLabel(tr("Y 轴")));
    m_yAxis = new QComboBox;
    m_yAxis->setMinimumWidth(100);
    plotTools->addWidget(m_yAxis);
    plotTools->addStretch();
    auto palette = new QComboBox;
    palette->addItems({"Viridis", "Inferno", tr("灰度")});
    plotTools->addWidget(palette);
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
    plotLayout->addLayout(plotTools);
    m_tabs = new QTabWidget;
    m_tabs->setObjectName("BrowserModes");
    m_tabs->setDocumentMode(true);
    m_plot = new ScientificPlot;
    m_plot->setObjectName("ScientificPlot");
    connect(reset, &QToolButton::clicked, m_plot, &ScientificPlot::resetView);
    plotLayout->addWidget(m_plot, 1);
    m_tabs->addTab(plotPage, tr("图形"));
    auto table = new QTableView;
    m_tableModel = new SliceTableModel(this);
    table->setModel(m_tableModel);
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
    layout->addWidget(m_tabs, 1);
    m_frameControls = new QWidget;
    auto frames = new QHBoxLayout(m_frameControls);
    frames->setContentsMargins(0, 0, 0, 0);
    m_play = new QToolButton;
    m_play->setText(tr("播放"));
    const auto playIcon = WorkflowUi::icon("play");
    const auto pauseIcon = WorkflowUi::icon("pause");
    m_play->setIcon(playIcon);
    m_play->setIconSize(QSize(16, 16));
    m_play->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_play->setCheckable(true);
    UiTheme::setTone(m_play, UiTheme::Tone::Ready);
    frames->addWidget(m_play);
    auto frameLabel = new QLabel(tr("帧"));
    frameLabel->setToolTip(tr("首个固定维度的索引"));
    frames->addWidget(frameLabel);
    m_slider = new QSlider(Qt::Horizontal);
    m_slider->setObjectName("FrameSlider");
    frames->addWidget(m_slider, 1);
    m_frame = new QSpinBox;
    m_frame->setObjectName("FrameIndex");
    m_frame->setMinimumWidth(100);
    frames->addWidget(m_frame);
    layout->addWidget(m_frameControls);
    m_frameControls->hide();
    m_browser = new QSplitter(Qt::Horizontal);
    m_browser->setObjectName("DataBrowserSplitter");
    m_browser->setChildrenCollapsible(false);
    m_browser->setHandleWidth(6);
    m_browser->addWidget(explorerBody);
    m_browser->addWidget(center);
    m_browser->setStretchFactor(0, 0);
    m_browser->setStretchFactor(1, 1);
    m_backToBrowser = new QToolButton;
    m_backToBrowser->setText(tr("返回数据浏览器"));
    m_backToBrowser->setAutoRaise(true);
    m_backToBrowser->setIcon(WorkflowUi::icon("chevron-left"));
    m_backToBrowser->setIconSize(QSize(16, 16));
    m_backToBrowser->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_backToBrowser->setObjectName("BackToBrowser");
    menuBar()->setCornerWidget(m_backToBrowser);
    m_backToBrowser->hide();
    m_workspaces = new QStackedWidget;
    m_workspaces->setObjectName("ProcessingWorkspaces");
    m_workspaces->addWidget(m_browser);
    setCentralWidget(m_workspaces);
    connect(m_backToBrowser, &QToolButton::clicked, this, [this] { showWorkspace(m_browser); });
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
    connect(m_slider, &QSlider::valueChanged, m_frame, &QSpinBox::setValue);
    connect(m_frame, &QSpinBox::valueChanged, m_slider, &QSlider::setValue);
    connect(m_frame, &QSpinBox::valueChanged, this, [this](int v) {
        if (m_frameDimension >= 0) {
            m_indices[m_frameDimension] = quint64(v);
            scheduleRead();
        }
    });
    connect(m_play, &QToolButton::toggled, this, [this, playIcon, pauseIcon](bool play) {
        m_play->setText(play ? tr("暂停") : tr("播放"));
        m_play->setIcon(play ? pauseIcon : playIcon);
        UiTheme::setTone(m_play, play ? UiTheme::Tone::Active : UiTheme::Tone::Ready);
        if (play)
            m_playTimer.start();
        else
            m_playTimer.stop();
    });
    connect(m_plot, &ScientificPlot::cursorChanged, this,
            [this](const QString &s) { statusBar()->showMessage(s, 1600); });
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
    syncFiles();
}

void MainWindow::setWorkspaceRoot(const QString &path) {
    WorkspacePaths::setRoot(path);
    if (m_imaging)
        m_imaging->refreshOutputDestination();
    if (m_bond)
        m_bond->refreshOutputDestination();
}

void MainWindow::saveWorkspace() {
    const auto root = WorkspacePaths::root();
    const auto initial = QFileInfo(root).isDir() ? root : QSettings().value("lastDirectory").toString();
    QFileDialog picker(this, tr("保存工作区"), QDir(initial).filePath("XRI.workspace.json"),
                       tr("XRI 工作区 (*.workspace.json *.json)"));
    picker.setAcceptMode(QFileDialog::AcceptSave);
    picker.setDefaultSuffix("json");
    if (picker.exec() != QDialog::Accepted)
        return;
    const auto path = picker.selectedFiles().constFirst();
    if (QFileInfo(path).suffix().compare("json", Qt::CaseInsensitive) != 0) {
        showAlert(this, QMessageBox::Critical, tr("请选择扩展名为 .json 的文件名。"));
        return;
    }
    if (fileRoot(path)) {
        showAlert(this, QMessageBox::Critical, tr("工作区 JSON 不能覆盖已导入的数据文件。"));
        return;
    }
    const auto base = QFileInfo(path).absoluteDir();
    const auto storedPath = [&base](const QString &file) {
        if (file.isEmpty())
            return file;
        const auto relative = base.relativeFilePath(file);
        return relative == ".." || relative.startsWith("../") ? file : relative;
    };
    rememberFile();
    QJsonArray files;
    for (const auto &file : openedFiles()) {
        QJsonObject entry{{"path", storedPath(file)}};
        if (const auto view = m_fileViews.constFind(file); view != m_fileViews.cend()) {
            QJsonArray indices;
            for (auto index : view->indices)
                indices.append(qint64(index));
            entry.insert("view", QJsonObject{{"dataset", view->path}, {"xAxis", view->x}, {"yAxis", view->y},
                                            {"indices", indices}, {"tab", view->tab}});
        }
        files.append(entry);
    }
    const QJsonObject json{{"format", WorkspaceFormat}, {"version", WorkspaceVersion}, {"root", storedPath(root)},
                           {"activeFile", storedPath(m_file)}, {"files", files}};
    const auto manifest = QJsonDocument(json).toJson();
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly) || output.write(manifest) != manifest.size() || !output.commit())
        showAlert(this, QMessageBox::Critical, tr("无法保存工作区。"), output.errorString());
}

MainWindow::WorkspaceSnapshot MainWindow::readWorkspace(const QString &path) {
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly))
        ImageUtil::fail(input.errorString());
    const auto manifest = input.readAll();
    if (input.error() != QFileDevice::NoError)
        ImageUtil::fail(input.errorString());
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(manifest, &error);
    if (error.error != QJsonParseError::NoError)
        ImageUtil::fail(error.errorString());
    const auto json = document.object();
    if (json.value("format").toString() != WorkspaceFormat)
        ImageUtil::fail(tr("请选择由 XRI 保存的工作区 JSON。"));
    if (json.value("version").toInt() != WorkspaceVersion)
        ImageUtil::fail(tr("此工作区 JSON 版本不受支持。"));
    if (!json.value("files").isArray())
        ImageUtil::fail(tr("工作区文件清单无效。"));

    const auto base = QFileInfo(path).absoluteDir();
    const auto resolved = [&base](const QString &file) {
        return file.isEmpty() ? QString{} : resolvedFilePath(base.absoluteFilePath(QDir::fromNativeSeparators(file)));
    };
    WorkspaceSnapshot workspace;
    workspace.root = resolved(json.value("root").toString());
    workspace.activeFile = resolved(json.value("activeFile").toString());
    QSet<QString> seen;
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
        const auto view = entry.value("view").toObject();
        const auto dataset = view.value("dataset").toString();
        if (!dataset.startsWith('/') || dataset == "/")
            continue;
        FileView saved{dataset, {}, view.value("xAxis").toInt(-1), view.value("yAxis").toInt(-1),
                       view.value("tab").toInt()};
        for (const auto &index : view.value("indices").toArray())
            saved.indices.append(quint64(std::max(qint64(0), index.toInteger())));
        workspace.views.insert(key, saved);
    }
    return workspace;
}

void MainWindow::restoreWorkspace(const WorkspaceSnapshot &workspace) {
    if (!workspace.root.isEmpty()) {
        try {
            setWorkspaceRoot(workspace.root);
        } catch (const std::exception &error) {
            showAlert(this, QMessageBox::Warning,
                      tr("无法恢复工作区目录 %1。").arg(QDir::toNativeSeparators(workspace.root)),
                      QString::fromUtf8(error.what()));
        }
    }
    importSelectedFiles(workspace.files);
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
    auto restore = new QPushButton(tr("恢复工作区…"));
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
    std::optional<WorkspaceSnapshot> workspace;
    connect(restore, &QPushButton::clicked, &dialog, [&] {
        const auto path = QFileDialog::getOpenFileName(&dialog, tr("恢复工作区"), WorkspacePaths::root(),
                                                       tr("XRI 工作区 (*.workspace.json *.json)"));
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
        restoreWorkspace(*workspace);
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
        activateFile(item->data(0, FileRole).toString());
        dialog.accept();
    });
    dialog.exec();
}

void MainWindow::showStatistics() {
    if (m_slice.values.isEmpty() || !m_slice.error.isEmpty())
        return;
    const auto text = tr("%1 · %2 × %3\n最小值 %4\n最大值 %5\n平均值 %6\n总和 %7\n有限值 %8 / %9")
                          .arg(m_slice.sampled ? tr("采样预览") : tr("完整切片"))
                          .arg(m_slice.width)
                          .arg(m_slice.height)
                          .arg(value(m_slice.minimum), value(m_slice.maximum), value(m_slice.mean),
                               value(m_slice.sum))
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
        parent, tr("导入 HDF5 / NeXus 文件（可多选）"), QSettings().value("lastDirectory").toString(),
        "HDF5 / NeXus (*.nxs *.h5 *.hdf5 *.hdf *.nx5);;All files (*)");
}

void MainWindow::importDatabaseFiles() {
    importSelectedFiles(chooseDatabaseFiles(this));
}

QStringList MainWindow::chooseDatabaseFiles(QWidget *parent) {
    QSettings settings;
    const auto root = QFileDialog::getExistingDirectory(
        parent, tr("选择数据库目录"),
        settings.value("databaseDirectory", settings.value("lastDirectory")).toString());
    if (root.isEmpty())
        return {};
    settings.setValue("databaseDirectory", root);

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
    showWorkspace(m_browser);
    QDialog dialog(this);
    dialog.setWindowTitle(tr("正在导入数据"));
    dialog.setMinimumWidth(400);
    auto layout = new QVBoxLayout(&dialog);
    auto status = new QLabel(tr("正在导入 %1").arg(QFileInfo(paths.first()).fileName()));
    status->setTextFormat(Qt::PlainText);
    layout->addWidget(status);
    auto progress = new QProgressBar;
    progress->setObjectName("DataImportProgress");
    progress->setRange(0, int(paths.size()));
    progress->setValue(0);
    progress->setFormat(tr("%v / %m 个文件"));
    layout->addWidget(progress);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    UiTheme::setTone(buttons->button(QDialogButtonBox::Cancel), UiTheme::Tone::Stop);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    int completed = 0;
    QStringList errors;
    QFutureWatcher<FileCheck> watcher;
    const auto start = [&] {
        const auto path = paths[completed];
        watcher.setFuture(QtConcurrent::run([path] { return checkFile(path); }));
    };
    connect(&watcher, &QFutureWatcher<FileCheck>::finished, &dialog, [&] {
        const auto result = watcher.result();
        if (result.error.isEmpty())
            registerFile(result.file);
        else
            errors.append(result.error);
        progress->setValue(++completed);
        if (completed == paths.size()) {
            status->setText(tr("已处理 %1 个文件").arg(completed));
            QTimer::singleShot(150, &dialog, &QDialog::accept);
        } else {
            status->setText(tr("正在导入 %1").arg(QFileInfo(paths[completed]).fileName()));
            start();
        }
    });
    start();
    dialog.exec();
    reportImportErrors(errors);
}

void MainWindow::showWorkspace(QWidget *page, const QString &title) {
    m_play->setChecked(false);
    const auto previous = m_workspaces->currentWidget();
    if (previous != page)
        statusBar()->clearMessage();
    if (auto editor = qobject_cast<RoiDialog *>(previous); editor && editor != page)
        shareRoiDraft(m_roiEditors.key(editor), editor->currentSchemePath());
    m_workspaces->setCurrentWidget(page);
    page->show();
    if (page == m_browser)
        updateBrowserTitle();
    else
        setWindowTitle(tr("%1 — XRI").arg(title));
    m_backToBrowser->setVisible(page != m_browser);
    m_roiAction->setEnabled(!m_file.isEmpty() || (page != m_browser && page != m_automaticRoi));
    show();
}

void MainWindow::updateBrowserTitle() {
    if (m_workspaces->currentWidget() == m_browser)
        setWindowTitle(m_file.isEmpty()
                           ? tr("XRI — 非共振非弹性散射成像数据处理工具")
                           : QFileInfo(m_file).fileName() + " [" + formatLabel() + tr("] — XRI"));
}
SpectroscopyDialog *MainWindow::openSpectroscopy(int step) {
    if (!m_spectroscopy) {
        m_spectroscopy = new SpectroscopyDialog(m_file, this);
        placeAnalysisWindow(m_spectroscopy, menuBar());
        connect(m_spectroscopy, &SpectroscopyDialog::roiRequested, this, [this](const QString &file) {
            openAnalysisRoi(m_spectroscopy, file, m_spectroscopy->findChild<QLineEdit *>("SpectrumRoiScheme")->text());
        });
    }
    m_spectroscopy->setAvailableFiles(openedFiles());
    if (step >= 0)
        m_spectroscopy->selectStep(step);
    presentWindow(m_spectroscopy);
    return m_spectroscopy;
}
ImagingDialog *MainWindow::openImaging(int step) {
    if (!m_imaging) {
        m_imaging = new ImagingDialog(m_file, this);
        placeAnalysisWindow(m_imaging, menuBar());
        connect(m_imaging, &ImagingDialog::roiRequested, this, [this](const QString &file) {
            openAnalysisRoi(m_imaging, file, m_imaging->findChild<QLineEdit *>("input.roi_table")->text());
        });
        connect(m_imaging, &ImagingDialog::openFileRequested, this, [this](const QString &path) {
            const auto error = loadFile(path);
            if (!error.isEmpty()) {
                showAlert(m_imaging, QMessageBox::Critical, tr("无法打开文件。\n%1").arg(error));
                return;
            }
            selectPath("/reinterp_insect_ck");
            m_imaging->hide();
            showWorkspace(m_browser);
            presentWindow(this);
        });
    }
    m_imaging->setAvailableFiles(openedFiles());
    if (step >= 0)
        m_imaging->selectStep(step);
    presentWindow(m_imaging);
    return m_imaging;
}
BondWorkspace *MainWindow::openBondImaging() {
    if (!m_bond) {
        m_bond = new BondWorkspace(m_file, this);
        m_bond->setWindowTitle(tr("IXS 衬度分析"));
        m_bond->resize(1280, 820);
        placeAnalysisWindow(m_bond, menuBar());
        connect(m_bond, &BondWorkspace::roiRequested, this, [this](const QString &file) {
            openAnalysisRoi(m_bond, file, m_bond->findChild<QLineEdit *>("input.roi_table")->text());
        });
    }
    m_bond->setAvailableFiles(openedFiles());
    presentWindow(m_bond);
    return m_bond;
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

void MainWindow::openAnalysisRoi(QWidget *owner, const QString &source, const QString &scheme) {
    const auto file = QFileInfo(source).canonicalFilePath();
    if (file.isEmpty()) {
        showAlert(owner, QMessageBox::Warning, tr("请先为当前处理步骤选择有效的数据文件。"));
        return;
    }
    RoiDialog editor(file, tr("ROI"), owner);
    if (QFileInfo(scheme).isFile() &&
        resolvedFilePath(scheme).compare(resolvedFilePath(editor.currentSchemePath()), FilePathCase) != 0)
        editor.loadFrom(scheme);
    editor.exec();
    const auto path = editor.currentSchemePath();
    if (!QFileInfo(path).isFile())
        return;
    if (auto manual = m_roiEditors.value(file))
        manual->loadFrom(path);
    shareRoiDraft(file, path);
}

RoiDialog *MainWindow::openRoi(const QString &source, const QString &scheme) {
    if (source.isEmpty())
        if (auto current = qobject_cast<RoiDialog *>(m_workspaces->currentWidget()))
            return current;
    const QString file = QFileInfo(source.isEmpty() ? m_file : source).canonicalFilePath();
    if (file.isEmpty()) {
        showAlert(this, QMessageBox::Warning, tr("请先为当前处理步骤选择有效的数据文件。"));
        return nullptr;
    }
    auto editor = m_roiEditors.value(file);
    if (!editor) {
        editor = new RoiDialog(file, tr("ROI"), this);
        editor->setWindowFlags(Qt::Widget);
        editor->setMinimumSize(0, 0);
        m_workspaces->addWidget(editor);
        m_roiEditors.insert(file, editor);
        connect(editor, &QDialog::finished, this, [this] { showWorkspace(m_browser); });
    }
    if (scheme.endsWith(".json", Qt::CaseInsensitive) && QFileInfo(scheme).isFile())
        editor->loadFrom(scheme);
    showWorkspace(editor, tr("ROI · 75 个分析晶体 — %1").arg(QFileInfo(file).fileName()));
    return editor;
}

void MainWindow::openAutomaticRoi() {
    if (m_file.isEmpty())
        return;
    if (!m_automaticRoi) {
        m_automaticRoi = new RoiDetectionDialog(m_file, this);
        m_workspaces->addWidget(m_automaticRoi);
    } else
        m_automaticRoi->setBrowserSource(m_file);
    showWorkspace(m_automaticRoi, m_automaticRoi->windowTitle());
}

void MainWindow::convertTextRois() {
    const auto title = tr("文本式ROI转换");
    QSettings settings;
    auto directory = settings.value("roi/textImportDirectory").toString();
    if (directory.isEmpty()) {
        const auto workspace = WorkspacePaths::root();
        const auto legacy = workspace.isEmpty() ? QDir::current().filePath("workspace/ROI/old_ROI")
                                                : QDir(workspace).filePath("ROI/old_ROI");
        directory = QFileInfo(legacy).isDir() ? legacy : settings.value("lastDirectory").toString();
    }
    const auto files = QFileDialog::getOpenFileNames(this, tr("选择一个或多个文本 ROI 表"), directory,
                                                     tr("文本 ROI (*.txt *.tsv)"));
    if (files.isEmpty())
        return;
    const auto first = QFileInfo(files.first());
    settings.setValue("roi/textImportDirectory", first.absolutePath());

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
        const auto path = WorkspacePaths::saveFile(
            this, WorkspacePaths::Workflow::Roi, WorkspacePaths::Kind::Config, first.fileName(), title,
            "converted.roi.json", "XRI ROI (*.roi.json)", first.absoluteDir().filePath("converted.roi.json"));
        if (path.isEmpty())
            return;
        QSaveFile output(path);
        if (!output.open(QIODevice::WriteOnly) || output.write(bytes) != bytes.size() || !output.commit())
            throw std::runtime_error(output.errorString().toStdString());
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
    QSettings settings;
    const auto configDirectory = WorkspacePaths::directory(WorkspacePaths::Workflow::Roi, WorkspacePaths::Kind::Config);
    const auto path = QFileDialog::getOpenFileName(
        this, tr("选择 ROI JSON 方案"), settings.value("roi/jsonExportSourceDirectory", configDirectory).toString(),
        tr("XRI ROI (*.roi.json *.json)"));
    if (path.isEmpty())
        return;
    const QFileInfo source(path);
    settings.setValue("roi/jsonExportSourceDirectory", source.absolutePath());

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

        auto initialDirectory = settings.value("roi/textExportDirectory").toString();
        if (!QFileInfo(initialDirectory).isDir()) {
            const auto workspace = WorkspacePaths::root();
            const auto legacy = workspace.isEmpty() ? QString{} : QDir(workspace).filePath("ROI/old_ROI");
            initialDirectory = QFileInfo(legacy).isDir() ? legacy : source.absolutePath();
        }
        const auto parent = QFileDialog::getExistingDirectory(this, tr("选择旧版 ROI 的输出目录"), initialDirectory);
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

        QTemporaryDir staging(folder.filePath(".xri-roi-export-XXXXXX"));
        if (!staging.isValid())
            throw std::runtime_error(staging.errorString().toStdString());
        const QStringList names{"roi_lambda.txt", "roi_minipix.txt"};
        QStringList written;
        for (int i = 0; i < names.size(); ++i) {
            if (tables[i].isEmpty())
                continue;
            QSaveFile output(staging.filePath(names[i]));
            if (!output.open(QIODevice::WriteOnly) || output.write(tables[i]) != tables[i].size() || !output.commit())
                throw std::runtime_error(output.errorString().toStdString());
            written.append(names[i]);
        }
        if (!folder.rename(staging.path(), destination))
            throw std::runtime_error(
                tr("无法创建旧版 ROI 输出目录 %1。").arg(QDir::toNativeSeparators(destination)).toStdString());
        staging.setAutoRemove(false);
        settings.setValue("roi/textExportDirectory", parent);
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
            showAlert(this, QMessageBox::Critical, tr("无法展开文件结构。\n%1").arg(branch.error));
            return;
        }
        installChildren(item, branch.children, depth);
        updateFilter(m_filter->text());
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
        registerFile(result.file);
    return result.error;
}

void MainWindow::registerFile(const QString &file) {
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
    root->setToolTip(0, file + "\n" + label);
    root->setToolTip(1, label);
    root->setData(0, PathRole, "/");
    root->setData(0, FileRole, file);
    root->setData(0, GroupRole, true);
    root->setData(0, DepthRole, 0);
    root->setData(0, SessionRole, ++m_nextSession);
    root->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
    QSettings().setValue("lastDirectory", info.absolutePath());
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
    for (const auto &path : paths) {
        const auto error = loadFile(path);
        if (!error.isEmpty())
            errors.append(error);
    }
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
    if (!m_file.isEmpty() && !m_node.path.isEmpty() && !m_node.group)
        m_fileViews[m_file] = {m_node.path, m_indices, m_xAxis->currentData().toInt(),
                               m_yAxis->currentData().toInt(), m_tabs->currentIndex()};
}
void MainWindow::syncFiles() {
    const auto files = openedFiles();
    if (m_automaticRoi && m_workspaces->currentWidget() == m_automaticRoi)
        m_automaticRoi->setBrowserSource(m_file);
    if (m_spectroscopy)
        m_spectroscopy->setAvailableFiles(files);
    if (m_imaging)
        m_imaging->setAvailableFiles(files);
    if (m_bond)
        m_bond->setAvailableFiles(files);
    m_fileCount->setText(tr("文件（%1）").arg(files.size()));
    m_importedFiles->setEnabled(!files.isEmpty());
    m_roiAction->setEnabled(!m_file.isEmpty());
    m_automaticRoiAction->setEnabled(!m_file.isEmpty());
    m_exportAction->setEnabled(!m_file.isEmpty() && !m_exporting);
    m_closeFileAction->setEnabled(!m_file.isEmpty());
    m_closeAllAction->setEnabled(!files.isEmpty());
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
    m_tree->scrollToItem(target);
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
    m_tree->scrollToItem(item);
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
    m_pending = false;
    m_pendingPath.clear();
    m_deferredIndices.clear();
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
    m_text->clear();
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
    m_exportProgress->setValue(0);
    m_exportProgress->show();
    syncFiles();
    m_exportWatcher.setFuture(QtConcurrent::run([this, source, destination] {
        QFile input(source);
        if (!input.open(QIODevice::ReadOnly))
            return input.errorString();
        QSaveFile output(destination);
        if (!output.open(QIODevice::WriteOnly))
            return output.errorString();
        qint64 total = input.size(), done = 0;
        int previous = -1;
        while (done < total) {
            if (m_exportCancel.load())
                return tr("文件导出已取消。");
            auto data = input.read(std::min<qint64>(8 * 1024 * 1024, total - done));
            if (data.isEmpty())
                return tr("源文件读取中断，导出未完成。");
            if (output.write(data) != data.size())
                return output.errorString();
            done += data.size();
            int percent = int(done * 100 / std::max<qint64>(total, 1));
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
        if (m_exportCancel.load())
            return tr("文件导出已取消。");
        if (input.size() != total)
            return tr("源文件大小在导出期间发生变化，请等待采集完成后重试。");
        if (!output.commit())
            return output.errorString();
        return QString();
    }));
    return true;
}
void MainWindow::selectItem(QTreeWidgetItem *item, bool inspectRoot) {
    rememberFile();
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
    m_readCancel.store(true);
    m_debounce.stop();
    m_play->setChecked(false);
    m_slice = {};
    m_plot->setData({});
    m_tableModel->setSlice({});
    m_stats->setEnabled(false);
    m_sampleNote->hide();
    m_text->clear();
    m_node = {};
    m_indices.clear();
    configureAxes();
    syncFiles();
    updateBrowserTitle();
    const auto path = item->data(0, PathRole).toString();
    if (item == root && !inspectRoot) {
        HdfNode placeholder;
        placeholder.path = path;
        placeholder.type = QStringLiteral("Group");
        placeholder.group = true;
        applyMetadata(placeholder);
    } else {
        m_pendingPath = path;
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
    m_text->setPlainText(metadataText());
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
        buildSliceControls();
        m_configuring = false;
        m_tabs->setCurrentIndex(std::clamp(saved.tab, 0, 2));
    }
    const auto deferred = std::exchange(m_deferredIndices, QHash<int, int>{});
    for (auto it = deferred.cbegin(); it != deferred.cend(); ++it)
        setSliceIndex(it.key(), it.value());
    if (!m_node.group)
        scheduleRead();
}
void MainWindow::configureAxes() {
    m_configuring = true;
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
    m_play->setChecked(false);
    m_indices.resize(m_node.dims.size());
    m_frameDimension = -1;
    const int x = m_xAxis->currentData().toInt(), y = m_yAxis->currentData().toInt();
    for (int i = 0; i < m_node.dims.size(); ++i) {
        const quint64 maximum = m_node.dims[i] ? m_node.dims[i] - 1 : 0;
        m_indices[i] = std::min(m_indices[i], maximum);
        const bool fixed = m_node.type.contains("string") || (i != x && i != y && m_node.numeric);
        if (fixed && m_frameDimension < 0)
            m_frameDimension = i;
    }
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
}
void MainWindow::scheduleRead() {
    if (m_file.isEmpty() || m_node.path.isEmpty() || m_node.group)
        return;
    ++m_generation;
    m_readCancel.store(true);
    m_pending = true;
    m_debounce.start();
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
    m_readFileKey = m_node.cacheable ? cacheKey(request.path) : QByteArray{};
    m_readKey = m_readFileKey;
    if (!m_readKey.isEmpty()) {
        QDataStream stream(&m_readKey, QIODevice::Append | QIODevice::WriteOnly);
        stream << request.xAxis << request.yAxis << request.indices;
        if (const auto cached = m_sliceCache.object(m_readKey)) {
            presentSlice(*cached);
            return;
        }
    }
    m_progress->show();
    m_reading = true;
    m_readCancel.store(false);
    m_watcher.setFuture(QtConcurrent::run([request, cancel = &m_readCancel] { return HdfFile::read(request, cancel); }));
}
void MainWindow::finishRead() {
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
    m_slice = slice;
    const bool numeric = slice.error.isEmpty() && !slice.values.isEmpty();
    m_plot->setData(numeric ? slice : DataSlice{});
    m_tableModel->setSlice(numeric ? slice : DataSlice{});
    m_stats->setEnabled(numeric);
    m_sampleNote->setVisible(numeric && slice.sampled);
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
    if (dimension == m_frameDimension)
        m_frame->setValue(int(std::min<quint64>(bounded, std::numeric_limits<int>::max())));
    else if (m_indices[dimension] != bounded) {
        m_indices[dimension] = bounded;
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
        for (int i = 0; i < item->childCount(); ++i)
            show = filter(item->child(i)) || show;
        item->setHidden(!show);
        return show;
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        filter(m_tree->topLevelItem(i));
}
void MainWindow::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasUrls() && e->mimeData()->urls().first().isLocalFile())
        e->acceptProposedAction();
}
void MainWindow::dropEvent(QDropEvent *e) {
    if (e->mimeData()->hasUrls()) {
        QStringList paths;
        for (const auto &url : e->mimeData()->urls())
            if (url.isLocalFile() && QFileInfo(url.toLocalFile()).isFile())
                paths.append(url.toLocalFile());
        importSelectedFiles(paths);
        e->acceptProposedAction();
    }
}
void MainWindow::closeEvent(QCloseEvent *e) {
    m_playTimer.stop();
    for (auto *window : {static_cast<QWidget *>(m_spectroscopy), static_cast<QWidget *>(m_imaging),
                         static_cast<QWidget *>(m_bond)})
        if (window)
            window->close();
    QSettings settings;
    settings.setValue("geometry", saveGeometry());
    settings.setValue("browser/splitterState", m_browser->saveState());
    QMainWindow::closeEvent(e);
}

bool MainWindow::restartForLanguage(const QString &language) {
    const bool loadingRois = std::any_of(m_roiEditors.cbegin(), m_roiEditors.cend(),
                                         [](const RoiDialog *editor) { return editor->isLoading(); });
    if (isReading() || isExporting() || loadingRois || (m_spectroscopy && m_spectroscopy->isBusy()) ||
        (m_imaging && m_imaging->isBusy()) || (m_bond && m_bond->isBusy())) {
        showAlert(this, QMessageBox::Warning, tr("请等待当前任务结束后再切换语言。"));
        return false;
    }

    auto files = openedFiles();
    if (files.removeOne(m_file))
        files.append(m_file);
    QStringList arguments{QStringLiteral("--language"), language};
    if (!files.isEmpty()) {
        if (!m_node.path.isEmpty() && !m_node.group)
            arguments << "--dataset" << m_node.path;
        if (m_frameDimension == 0 && !m_indices.isEmpty())
            arguments << "--frame" << QString::number(m_indices[0]);
        arguments << "--" << files;
    }

    const bool quitOnClose = QApplication::quitOnLastWindowClosed();
    QApplication::setQuitOnLastWindowClosed(false);
    const bool closed = close();
    const bool relaunched = closed && m_relaunch && m_relaunch(arguments);
    QApplication::setQuitOnLastWindowClosed(quitOnClose);
    if (relaunched)
        return true;
    if (closed)
        show();
    showAlert(this, QMessageBox::Critical, tr("无法重新启动 XRI。"));
    return false;
}
