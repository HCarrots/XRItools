#pragma once
#include "HdfFile.h"
#include <QCache>
#include <QFutureWatcher>
#include <QHash>
#include <QMainWindow>
#include <QTimer>
#include <QVector>
#include <functional>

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
class SliceTableModel;
class QAction;
class SpectroscopyDialog;
class ImagingDialog;
class BondWorkspace;
class RoiDialog;
class RoiDetectionDialog;
class QSplitter;
class QStackedWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
  public:
    using Relaunch = std::function<bool(const QStringList &)>;
    explicit MainWindow(QWidget *parent = nullptr, Relaunch relaunch = {}, const QString &language = {});
    ~MainWindow() override;
    void promptToLoadData();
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
        return m_reading || m_debounce.isActive() || m_pending || m_inspecting || !m_pendingPath.isEmpty();
    }
    const DataSlice &currentData() const {
        return m_slice;
    }
    void setSliceIndex(int dimension, int index);
    SpectroscopyDialog *openSpectroscopy(int step = -1);
    ImagingDialog *openImaging(int step = -1);
    BondWorkspace *openBondImaging();
    RoiDialog *openRoi(const QString &file = {}, const QString &scheme = {});

  protected:
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
    void closeEvent(QCloseEvent *) override;

  private:
    struct FileView {
        QString path;
        QVector<quint64> indices;
        int x = -1, y = -1, tab = 0;
    };
    struct WorkspaceSnapshot {
        QString root, activeFile;
        QStringList files;
        QHash<QString, FileView> views;
    };

    void buildUi();
    void setWorkspaceRoot(const QString &path);
    void saveWorkspace();
    static WorkspaceSnapshot readWorkspace(const QString &path);
    void restoreWorkspace(const WorkspaceSnapshot &workspace);
    void importHdfFiles();
    void importDatabaseFiles();
    QStringList chooseHdfFiles(QWidget *parent);
    QStringList chooseDatabaseFiles(QWidget *parent);
    void importSelectedFiles(const QStringList &paths);
    void showImportedFiles();
    void showStatistics();
    bool restartForLanguage(const QString &language);
    void openAutomaticRoi();
    void convertTextRois();
    void exportTextRois();
    void showWorkspace(QWidget *page, const QString &title = {});
    void openAnalysisRoi(QWidget *owner, const QString &file, const QString &scheme);
    void shareRoiDraft(const QString &file, const QString &path);
    void updateBrowserTitle();
    QTreeWidgetItem *fileRoot(const QString &file) const;
    QTreeWidgetItem *itemAtPath(QTreeWidgetItem *root, const QString &path);
    QString loadFile(const QString &path);
    void registerFile(const QString &file);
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
    QString m_pendingPath;
    QHash<int, int> m_deferredIndices;
    QByteArray m_inspectKey, m_readKey, m_readFileKey;
    QCache<QByteArray, HdfNode> m_metadataCache{4 * 1024 * 1024};
    QCache<QByteArray, DataSlice> m_sliceCache{64 * 1024 * 1024};
    QFutureWatcher<Inspection> m_inspector;
    QFutureWatcher<DataSlice> m_watcher;
    std::atomic_bool m_readCancel{false};
    QTimer m_debounce, m_playTimer;
    QTreeWidget *m_tree = nullptr;
    QLineEdit *m_filter = nullptr;
    QComboBox *m_xAxis = nullptr, *m_yAxis = nullptr;
    QLabel *m_fileCount = nullptr, *m_sampleNote = nullptr;
    QToolButton *m_importedFiles = nullptr, *m_stats = nullptr;
    QHash<QString, FileView> m_fileViews;
    QVector<quint64> m_indices;
    int m_frameDimension = -1;
    ScientificPlot *m_plot = nullptr;
    SliceTableModel *m_tableModel = nullptr;
    QPlainTextEdit *m_text = nullptr;
    QTabWidget *m_tabs = nullptr;
    QSlider *m_slider = nullptr;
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
    RoiDetectionDialog *m_automaticRoi = nullptr;
    QStackedWidget *m_workspaces = nullptr;
    QSplitter *m_browser = nullptr;
    QWidget *m_frameControls = nullptr;
    QToolButton *m_backToBrowser = nullptr;
    QHash<QString, RoiDialog *> m_roiEditors;
    Relaunch m_relaunch;
    QString m_language;
};
