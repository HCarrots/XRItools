#pragma once
#include "AirImage.h"
#include "HdfFile.h"
#include "SampleStore.h"
#include <QCache>
#include <QFutureWatcher>
#include <QHash>
#include <QMainWindow>
#include <QTimer>
#include <QVector>
#include <functional>
#include <optional>

class ScientificPlot;
class QTreeWidget;
class QTreeWidgetItem;
class QLineEdit;
class QLabel;
class QComboBox;
class QSpinBox;
class QSlider;
class QTableView;
class QPlainTextEdit;
class QTabWidget;
class QProgressBar;
class QToolButton;
class QToolBar;
class QCheckBox;
class SliceTableModel;
class QAction;
class QMenu;
class SpectroscopyDialog;
class AirBackgroundPanel;
class AirImageWorkspace;
class QMergePage;
class AnalysisPage;
class ImagingDialog;
class BondWorkspace;
class RoiDialog;
class RoiDetectionDialog;
class SampleBrowser;
class QSplitter;
class QStackedWidget;
namespace compare {
class ProjectWindow;
}
namespace prediction {
class PredictionPage;
}

class MainWindow : public QMainWindow {
    Q_OBJECT
  public:
    using Relaunch = std::function<bool(const QStringList &)>;
    explicit MainWindow(QWidget *parent = nullptr, Relaunch relaunch = {}, const QString &language = {});
    ~MainWindow() override;
    void promptToLoadData();
    bool openSession(const QString &path);
    bool saveProjectAs(const QString &path);
    QString currentProjectName() const { return m_book.projectName; }
    bool addSample(const QString &name);
    bool selectSample(int index);
    QString currentSampleName() const { return m_book.samples.at(m_book.active).name; }
    QString currentSessionPath() const;
    QString sessionError() const { return m_sessionError; }
    void openFile(const QString &path);
    void openFiles(const QStringList &paths);
    void activateFile(const QString &path);
    QStringList openedFiles() const;
    QString currentFile() const {
        return m_file;
    }
    void closeCurrentFile();
    void closeAllFiles();
    bool exportFile(const QString &destination);
    bool isExporting() const {
        return m_exporting;
    }
    QString exportError() const {
        return m_exportError;
    }
    void selectPath(const QString &path);
    void selectDefaultDataset();
    bool isReading() const {
        return m_reading || m_debounce.isActive() || m_pending || m_inspecting || !m_pendingPath.isEmpty() ||
               !m_jumpPath.isEmpty();
    }
    const DataSlice &currentData() const {
        return m_slice;
    }
    void setSliceIndex(int dimension, int index);
    void setFrameSum(FrameRange range = {});
    SpectroscopyDialog *openSpectroscopy(int step = -1, const QString &focusScan = {});
    ImagingDialog *openImaging(int step = -1);
    BondWorkspace *openBondImaging();
    compare::ProjectWindow *openDataComparison(const QString &directory = {});
    prediction::PredictionPage *openPrediction();
    QMergePage *openQMerge();
    AirImageWorkspace *openAirBackground(bool followBrowser = true,
                                         AirImage::Method initialMethod = AirImage::Method::SumPlane,
                                         const QString &training = {});
    AirBackgroundPanel *openSpectralAir();
    RoiDialog *openRoi(const QString &file = {}, const QString &scheme = {});

  protected:
    void resizeEvent(QResizeEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
    void closeEvent(QCloseEvent *) override;

  private:
    struct FileView {
        QString path;
        QVector<quint64> indices;
        int x = -1, y = -1, tab = 0, frameDimension = -1;
        std::optional<FrameRange> sum;
    };
    struct WorkspaceSnapshot {
        QString activeFile;
        QStringList files;
        QHash<QString, FileView> views;
    };

    void buildUi();
    void buildBrowserTools(QAction *open, QAction *batch, QAction *restore, QAction *save,
                           QAction *spectrum, QAction *imaging, QAction *contrast, QAction *compare,
                           QAction *predict, QAction *air, QAction *qMerge, QAction *workspace);
    void buildWorkspaceTools(QAction *spectrum, QAction *imaging, QAction *contrast, QAction *compare,
                             QAction *predict, QAction *air, QAction *qMerge);
    void ensureSpectroscopy(const QString &focusScan = {});
    void embedAnalysis(AnalysisPage *page);
    QString currentModule() const;
    int moduleSample(const QString &module) const;
    void rememberModuleSample();
    void enterModule(const QString &module, int sample = -1, const QString &measurement = {},
                     bool followBrowser = false);
    bool openAnalysisModule(const QString &module);
    void updateWorkspaceTools();
    void fitWorkspaceTools();
    void updateStatusVisibility();
    void returnToParentPage();
    QString roiSource() const;
    AnalysisPage *roiAnalysis() const;
    QString roiScheme() const;
    void refreshRoiActions();
    void syncCurrentRoi(bool force = false);
    QWidget *browserChannelBar();
    QWidget *browserWelcome(QAction *create, QAction *restore, QAction *open, QAction *batch, QAction *compare);
    void jumpToDataset(const QString &path, const QStringList &alternatives = {}, bool follow = false);
    void updateChannelSelection(const QString &path);
    QString selectedTreePath() const;
    void continueDatasetJump();
    void browseFile(const QString &file);
    void browseAdjacentFile(int offset);
    void buildFrameBar();
    bool supportsFrameSum() const;
    std::optional<FrameRange> currentFrameSum() const;
    void configureFrameSum(const std::optional<FrameRange> &range);
    void updateFrameMode();
    QString summedFrameLabel() const;
    void stepFrame(int offset);
    void updateFrameTools();
    void updateBrowserReadout();
    void updateEnergyWarning();
    void locateEnergyIssue(int direction);
    void createProject();
    void projectContents(bool logs = false);
    void projectEvent(const QString &message);
    void restoreProjectPage();
    void buildSampleActions(QMenu *file);
    void buildSampleSelector();
    void updateSampleControls();
    bool switchSample(int index);
    void refreshSampleContext();
    void promptSampleName(bool create);
    bool renameSample(const QString &name);
    bool appendSample(SampleStore::Sample sample);
    bool hasEmptySample() const;
    bool hasNewSpectroscopySample() const;
    void importSample();
    void openSessionInteractive(const QString &path);
    void configureSpectroscopy();
    void configureAnalysis(QWidget *window, const QString &configButton);
    void ensureComparisonPage();
    void chooseSampleSpectra();
    void restoreRoiPlan(const QString &file, RoiDialog *editor);
    void captureSample();
    void parkSample();
    void discardSessionWindows();
    void resumeSample();
    bool sessionBusy() const;
    bool confirmSessionChange();
    bool saveCurrent(bool copy = false);
    QJsonObject browserState() const;
    void restoreBrowser(const QJsonObject &state);
    static SampleStore::Book readWorkspace(const QString &path);
    bool restoreWorkspace(SampleStore::Book book, bool confirmed = false);
    void importHdfFiles();
    void importDatabaseFiles();
    QStringList chooseHdfFiles(QWidget *parent);
    QStringList chooseDatabaseFiles(QWidget *parent);
    void importSelectedFiles(const QStringList &paths);
    void showImportedFiles();
    void showStatistics();
    bool restartForLanguage(const QString &language);
    void openAutomaticRoi(const QString &file = {});
    void convertTextRois();
    void exportTextRois();
    void showWorkspace(QWidget *page, const QString &title = {});
    void shareRoiDraft(const QString &file, const QString &path);
    void updateBrowserTitle();
    QTreeWidgetItem *fileRoot(const QString &file) const;
    QTreeWidgetItem *itemAtPath(QTreeWidgetItem *root, const QString &path);
    QString loadFile(const QString &path);
    void registerFile(const QString &file, const QString &energyPath, const QString &energySummary);
    void removeCachedFile(quint64 session);
    QByteArray cacheKey(const QString &path) const;
    void reportImportErrors(const QStringList &errors);
    void rememberFile();
    FileView currentView() const;
    void syncFiles();
    void clearPreview();
    QString populate(QTreeWidgetItem *parent, const QString &path, int depth);
    void expandBranch(QTreeWidgetItem *parent);
    void installChildren(QTreeWidgetItem *parent, const QVector<HdfNode> &nodes, int depth);
    void selectItem(QTreeWidgetItem *item, bool inspectRoot = false);
    void startInspection();
    void finishInspection();
    void applyMetadata(const HdfNode &node);
    void configureAxes();
    void buildSliceControls();
    void scheduleRead();
    void startRead();
    void finishRead();
    void presentSlice(const DataSlice &slice);
    void updateFilter(const QString &text);
    QString formatLabel() const;
    QString metadataText() const;
    QString m_file;
    ScanFormat m_format = ScanFormat::Generic;
    HdfNode m_node;
    DataSlice m_slice;
    quint64 m_generation = 0, m_readGeneration = 0, m_inspectGeneration = 0;
    quint64 m_fileSession = 0, m_nextSession = 0;
    bool m_pending = false, m_configuring = false, m_reading = false;
    bool m_inspecting = false;
    struct Inspection {
        HdfNode node;
        QString error;
    };
    QString m_pendingPath, m_jumpPath;
    QStringList m_jumpAlternatives;
    FileView m_followView;
    bool m_jumpLinked = false, m_deferSources = false;
    QHash<int, int> m_deferredIndices;
    std::optional<FrameRange> m_deferredSum;
    QByteArray m_inspectKey, m_readKey, m_readFileKey;
    QCache<QByteArray, HdfNode> m_metadataCache{4 * 1024 * 1024};
    QCache<QByteArray, DataSlice> m_sliceCache{64 * 1024 * 1024};
    QFutureWatcher<Inspection> m_inspector;
    QFutureWatcher<DataSlice> m_watcher;
    std::atomic_bool m_readCancel{false};
    std::atomic<int> m_sumPercent{0};
    QTimer m_sumTimer;
    QTimer m_debounce, m_playTimer;
    QTreeWidget *m_tree = nullptr;
    QLineEdit *m_filter = nullptr, *m_path = nullptr;
    QToolBar *m_browserTools = nullptr;
    QToolBar *m_workspaceTools = nullptr;
    QHash<QString, QAction *> m_moduleActions;
    QToolButton *m_returnToAnalysis = nullptr;
    QLabel *m_workspaceCaption = nullptr;
    QString m_roiOrigin, m_roiSource;
    QByteArray m_unchangedRoi;
    QComboBox *m_fileChoice = nullptr, *m_fixedAxis = nullptr;
    QToolButton *m_previousFile = nullptr, *m_nextFile = nullptr;
    QToolButton *m_previousFrame = nullptr, *m_nextFrame = nullptr;
    QLabel *m_sliceSummary = nullptr, *m_frameLimit = nullptr, *m_filterNote = nullptr;
    QLabel *m_datasetInfo = nullptr, *m_browserCursor = nullptr;
    QWidget *m_energyBar = nullptr;
    QLabel *m_energyWarning = nullptr;
    QToolButton *m_previousIssue = nullptr, *m_nextIssue = nullptr, *m_energyTable = nullptr;
    int m_energyIndex = -1;
    QCheckBox *m_followFiles = nullptr;
    QWidget *m_channelBar = nullptr, *m_welcome = nullptr;
    QAction *m_showExplorer = nullptr;
    int m_explorerWidth = 0;
    QComboBox *m_xAxis = nullptr, *m_yAxis = nullptr;
    QLabel *m_fileCount = nullptr, *m_sampleNote = nullptr;
    QToolButton *m_importedFiles = nullptr, *m_stats = nullptr;
    QHash<QString, FileView> m_fileViews;
    QList<QPair<qsizetype, QJsonObject>> m_unavailableFiles;
    QVector<quint64> m_indices;
    int m_frameDimension = -1;
    ScientificPlot *m_plot = nullptr;
    SliceTableModel *m_tableModel = nullptr;
    QPlainTextEdit *m_text = nullptr;
    QTabWidget *m_tabs = nullptr;
    QSlider *m_slider = nullptr;
    QStackedWidget *m_previewStack = nullptr;
    QWidget *m_frameModes = nullptr, *m_scrubber = nullptr, *m_sumBounds = nullptr;
    QToolButton *m_singleMode = nullptr, *m_sumMode = nullptr, *m_allFrames = nullptr;
    QSpinBox *m_sumFirst = nullptr, *m_sumLast = nullptr;
    QLabel *m_sumCount = nullptr, *m_sumMessage = nullptr;
    QProgressBar *m_sumProgress = nullptr;
    QSpinBox *m_frame = nullptr;
    QToolButton *m_play = nullptr;
    QProgressBar *m_progress = nullptr;
    QAction *m_roiAction = nullptr, *m_automaticRoiAction = nullptr;
    QAction *m_exportAction = nullptr, *m_closeFileAction = nullptr, *m_closeAllAction = nullptr,
            *m_cancelExportAction = nullptr;
    QFutureWatcher<QString> m_exportWatcher;
    std::atomic_bool m_exportCancel{false};
    bool m_exporting = false;
    QString m_exportError;
    QProgressBar *m_exportProgress = nullptr;
    SpectroscopyDialog *m_spectroscopy = nullptr;
    ImagingDialog *m_imaging = nullptr;
    BondWorkspace *m_bond = nullptr;
    compare::ProjectWindow *m_comparison = nullptr;
    prediction::PredictionPage *m_prediction = nullptr;
    AirImageWorkspace *m_airImage = nullptr;
    QMergePage *m_qMerge = nullptr;
    SampleBrowser *m_sampleBrowser = nullptr;
    RoiDetectionDialog *m_automaticRoi = nullptr;
    QStackedWidget *m_workspaces = nullptr;
    QSplitter *m_browser = nullptr;
    QWidget *m_frameControls = nullptr;
    QCheckBox *m_scaleLock = nullptr;
    QToolButton *m_backToBrowser = nullptr;
    QHash<QString, RoiDialog *> m_roiEditors;
    struct SampleWindows {
        SpectroscopyDialog *spectroscopy = nullptr;
        ImagingDialog *imaging = nullptr;
        BondWorkspace *bond = nullptr;
        RoiDetectionDialog *automaticRoi = nullptr;
        AirImageWorkspace *airImage = nullptr;
        QMergePage *qMerge = nullptr;
        QHash<QString, RoiDialog *> roiEditors;
    };
    QHash<QString, SampleWindows> m_parked;
    SampleStore::Book m_book;
    QWidget *m_sampleControls = nullptr;
    QComboBox *m_samples = nullptr;
    QToolButton *m_projectTitle = nullptr;
    bool m_spectroscopyStartedEmpty = false;
    bool m_restoring = false;
    QAction *m_saveSession = nullptr, *m_newSample = nullptr;
    QString m_sessionError;
    bool m_dirty = false;
    Relaunch m_relaunch;
    QString m_language;
};
