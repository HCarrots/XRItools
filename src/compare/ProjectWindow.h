#pragma once
#include "RootCanvas.h"

#include <QMainWindow>
#include <QSettings>
#include <functional>

class QAction;
class QCheckBox;
class QDockWidget;
class QComboBox;
class QCloseEvent;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QProgressBar;
class QPushButton;
class QSplitter;
class QStackedWidget;
class QTimer;
class QToolButton;
class QUndoStack;

namespace compare {
enum class ExportFormat;
class ImportDrawer;
class ProjectWindow : public QMainWindow {
    Q_OBJECT

public:
    using Relaunch = std::function<bool(const QStringList &)>;
    explicit ProjectWindow(QWidget *parent = nullptr, Relaunch relaunch = {},
                           const QString &language = QStringLiteral("zh_CN"));
    bool openProject(const QString &path);

protected:
    void showEvent(QShowEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    enum class ExportScope { Image, Data, Groups, Overview };
    struct GroupSession {
        QStringList selected;
        QString anchor;
        std::optional<RootCanvas::View> view;
    };
    struct Snapshot {
        CompareProject project;
        QHash<QString, GroupSession> groups;
    };
    struct Issue {
        QString group, series, path, reason;
    };
    EnergyGroup *group();
    EnergyGroup *findGroup(const QString &id);
    GroupSession &session();
    QStringList selected() const;
    QStringList selectedGroups() const;
    Range bandRange(RootCanvas::Band band) const;
    void setBand(EnergyGroup &entry, RootCanvas::Band band, Range value) const;
    bool resolveWindow(EnergyGroup &entry);

    QWidget *startup();
    QWidget *editor();
    QWidget *commands();
    QWidget *groupPanel();
    QWidget *seriesPanel();
    void setupStatus();
    void setupShortcuts();
    void updateRecent();
    void showProjectSettings();
    void editBand(RootCanvas::Band band, QPoint position);
    void setBandValue(RootCanvas::Band band, Range value, bool merge);
    void moveBand(RootCanvas::Band band, double step);
    void groupContext(QPoint point);
    void seriesContext(QPoint point);
    void showProblems();
    void locate(const Issue &issue);
    void togglePanel(bool left);
    void applyPanelLayout();
    void storeLayout();
    void rebuildGroups();
    void rebuildSeries();
    void sizeSeriesBar();
    void rebuildOverview();
    void enterGroup(const QString &id, bool fromOverview = false);
    void selectSeries(const QString &id, Qt::KeyboardModifiers modifiers);
    void selectionChanged();
    void refresh();
    void controls();
    void draw();
    void feedback(const QString &message, bool error = false);
    void working(bool active, const QString &message = {});

    void startProject();
    void chooseProject();
    void resetProject(CompareProject project, const QString &path);
    bool restartForLanguage(const QString &language);
    bool finishPending();
    bool save(bool asNew = false);
    void changed(bool immediate = false);
    void title();
    Snapshot snapshot() const;
    void commit(Snapshot before, const QString &merge = {});
    void restore(Snapshot snapshot);

    void addGroup();
    void deleteGroups();
    void reorder(bool groups, const QStringList &ids, const QString &target, bool after);
    void removeSeries();
    void copySeries(const QString &destination = {});
    void updateGroup(const QString &field, const std::function<void(EnergyGroup &)> &change);
    void updateSeries(const QString &field, const std::function<void(SpectrumSeries &, int)> &change);
    void chooseFiles(bool folder);
    void addFiles(const QStringList &paths, bool opening = false);
    void scanImport(const QStringList &paths);
    void closeImport();
    void applyImports(QVector<ImportRow> rows, const QStringList &targets);
    void refreshImportTargets();
    void reloadSource();
    std::optional<Range> groupExtent(const EnergyGroup &entry) const;
    void exportCurrent(ExportScope scope, std::optional<ExportFormat> batchFormat = {});
    void setViewMode(int index);
    void resetView();
    void updateAxis(bool x);
    void loadView();

    QSettings settings_;
    Relaunch relaunch_;
    QString language_;
    std::optional<CompareProject> project_;
    QHash<QString, SpectrumFile> files_;
    QHash<QString, GroupSession> sessions_;
    QHash<QString, qsizetype> groupWarnings_;
    QVector<Issue> issues_;
    QString path_, saveError_, retryPath_;
    bool dirty_ = false, updating_ = false, busy_ = false, overview_ = false, closing_ = false;
    int leftWidth_ = 240, rightWidth_ = 300;
    bool leftCollapsed_ = false, rightCollapsed_ = false;
    int viewMode_ = 0;
    QUndoStack *undo_ = nullptr;
    QTimer *autosave_ = nullptr, *busyDelay_ = nullptr;
    QStackedWidget *pages_ = nullptr, *views_ = nullptr, *inspector_ = nullptr;
    QSplitter *splitter_ = nullptr;
    QWidget *overviewGrid_ = nullptr, *leftPanel_ = nullptr, *rightPanel_ = nullptr, *workspace_ = nullptr;
    QListWidget *groups_ = nullptr, *seriesBar_ = nullptr, *problems_ = nullptr;
    RootCanvas *canvas_ = nullptr;
    QMenu *recentMenu_ = nullptr, *recentStartup_ = nullptr;
    QToolButton *projectButton_ = nullptr, *addGroupButton_ = nullptr, *addButton_ = nullptr, *exportButton_ = nullptr;
    QAction *settingsAction_ = nullptr;
    QLabel *projectName_ = nullptr, *savedState_ = nullptr, *emptyPlot_ = nullptr;
    QLabel *cursor_ = nullptr, *summary_ = nullptr, *selectedArea_ = nullptr, *undoHint_ = nullptr;
    QLabel *feedback_ = nullptr, *retry_ = nullptr, *problemLink_ = nullptr;
    QProgressBar *progress_ = nullptr;

    QLineEdit *groupName_ = nullptr;
    QLabel *groupArea_ = nullptr, *bandLabels_[3]{}, *overrideCount_ = nullptr;
    QLabel *groupImportWarning_ = nullptr, *reloadSource_ = nullptr;
    ImportDrawer *importDrawer_ = nullptr;
    QComboBox *mode_ = nullptr, *view_ = nullptr, *reference_ = nullptr, *figureWidth_ = nullptr;
    QDoubleSpinBox *step_ = nullptr, *customWidth_ = nullptr;
    QCheckBox *percent_ = nullptr, *baseline_ = nullptr, *automaticWindow_ = nullptr;
    QCheckBox *autoScale_ = nullptr, *log_ = nullptr, *grid_ = nullptr, *invert_ = nullptr;
    QLineEdit *xRange_ = nullptr, *yRange_ = nullptr;

    QLineEdit *seriesName_ = nullptr;
    QComboBox *channel_ = nullptr, *marker_ = nullptr;
    QCheckBox *visible_ = nullptr;
    QDoubleSpinBox *scale_ = nullptr, *offset_ = nullptr, *width_ = nullptr;
    QLabel *color_ = nullptr, *source_ = nullptr, *coverage_ = nullptr, *seriesArea_ = nullptr, *seriesError_ = nullptr;
};
} // namespace compare
