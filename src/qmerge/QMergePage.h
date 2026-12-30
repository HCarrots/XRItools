#pragma once
#include "QMerge.h"
#include <QFutureWatcher>
#include <QTimer>
#include <QWidget>
#include <memory>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QMergeView;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTableWidget;
class QTabWidget;
class SpectrumPlot;

class QMergePage final : public QWidget {
    Q_OBJECT
  public:
    explicit QMergePage(QWidget *parent = nullptr);
    ~QMergePage() override;
    bool isBusy() const {
        return m_busy || m_debounce.isActive();
    }
    bool hasSources() const {
        return !m_sources.isEmpty();
    }
    const QMerge::Result *result() const {
        return m_result.get();
    }
    void addPaths(const QStringList &paths);
    void setProjectResults(const QJsonObject &spectroscopy);
    void showError(const QString &message);
    QJsonObject state() const;
    void restore(const QJsonObject &state);
    void exportResult(const QString &directory);

  signals:
    void edited();
    void exported(const QString &directory);
    void compareRequested(const QString &name, const QVector<double> &energy, const QVector<double> &y,
                          const QString &description, double q);

  private:
    struct Job {
        QVector<QMerge::Source> sources;
        std::shared_ptr<const QMerge::Result> result;
        QString error, directory;
    };
    QWidget *buildControls();
    QWidget *buildPreview();
    QMerge::Settings settings() const;
    void chooseFiles();
    void chooseGeometry();
    void chooseExport();
    void compare();
    void schedule();
    void calculate();
    void finish();
    void setBusy(bool busy);
    void updateControls();
    void updateSources();
    void updateSourceInfo();
    void updateCrystals();
    void toggleCrystals(bool checked);
    void updateResult();
    void updateGaps();
    void selectBin(int index);
    void updatePlot();
    void status(const QString &message, bool warning = false);
    QVector<QMerge::Source> m_sources;
    std::shared_ptr<const QMerge::Result> m_result;
    QFutureWatcher<Job> m_watcher;
    QTimer m_debounce;
    std::atomic_bool m_stop{false};
    bool m_busy = false, m_restoring = false;
    int m_sourceIndex = 0;
    double m_focusQ = NAN;
    QString m_notice, m_directory, m_exported;
    QStringList m_pendingPaths;
    QWidget *m_controls = nullptr, *m_actions = nullptr;
    QStackedWidget *m_view = nullptr;
    QTabWidget *m_tabs = nullptr;
    QMergeView *m_coverage = nullptr, *m_map = nullptr;
    QTableWidget *m_files = nullptr, *m_crystals = nullptr, *m_bins = nullptr;
    QTableWidget *m_gaps = nullptr;
    QLabel *m_gapNote = nullptr;
    QLabel *m_sourceInfo = nullptr, *m_summary = nullptr, *m_detail = nullptr, *m_status = nullptr;
    QLabel *m_empty = nullptr, *m_noSpectrum = nullptr;
    QProgressBar *m_progress = nullptr;
    QPushButton *m_remove = nullptr, *m_reload = nullptr, *m_geometry = nullptr, *m_project = nullptr;
    QPushButton *m_autoGeometry = nullptr;
    QPushButton *m_export = nullptr, *m_compare = nullptr, *m_cancel = nullptr, *m_openFolder = nullptr;
    QComboBox *m_signal = nullptr, *m_assignment = nullptr, *m_average = nullptr, *m_mapMode = nullptr;
    QCheckBox *m_auto = nullptr, *m_shiftEdges = nullptr, *m_perScan = nullptr, *m_fill = nullptr,
              *m_showStates = nullptr;
    QDoubleSpinBox *m_lo = nullptr, *m_hi = nullptr, *m_width = nullptr, *m_energyStep = nullptr;
    QSpinBox *m_gap = nullptr;
    SpectrumPlot *m_plot = nullptr;
};
