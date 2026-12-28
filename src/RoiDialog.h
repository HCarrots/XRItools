#pragma once
#include "CrystalRoi.h"
#include "HdfFile.h"
#include <QDialog>
#include <QFutureWatcher>
#include <QTimer>
#include <atomic>

class ScientificPlot;
class QTableWidget;
class QLabel;
class QComboBox;
class QSpinBox;
class QCheckBox;
class QPushButton;
class QGroupBox;
class RoiReferencePicker;
class QToolButton;
class RoiDialog : public QDialog {
    Q_OBJECT
  public:
    RoiDialog(const QString &file, const QString &workflow, QWidget *parent = nullptr, bool autoDraft = true,
              const QString &sampleId = {});
    ~RoiDialog() override;
    bool isLoading() const {
        return m_loading;
    }
    bool imagesReady() const;
    const CrystalRois &rois() const {
        return m_rois;
    }
    bool saveTo(const QString &path);
    bool loadFrom(const QString &path);
    QByteArray sampleState() const;
    bool restoreSampleState(const QByteArray &bytes);
    QString currentSchemePath() const;
    void updateDraftLocation(const QString &sampleId);

  protected:
    void closeEvent(QCloseEvent *) override;
    void reject() override;

  private:
    void loadImages();
    void refresh();
    void selectRow();
    QVector<int> selectedRows() const;
    void assign(int detector, const QRect &rect);
    void selectModule(int module);
    void translateModule(const QPoint &step);
    void adoptReference();
    void centerOnPixel(int detector, const QPoint &pixel);
    void findNearby();
    void commitEdit(const CrystalRois &next, const QString &message = {});
    void undo();
    const CrystalRoi &seed(int row) const;
    void nextPending();
    bool storeDraft();
    void updateProfiles();
    QString m_file, m_draftPath, m_workspaceScheme;
    CrystalRois m_rois;
    QVector<CrystalRois> m_history;
    RoiReferencePicker *m_reference = nullptr;
    QComboBox *m_module = nullptr;
    QSpinBox *m_step = nullptr;
    QCheckBox *m_clip = nullptr;
    QPushButton *m_adopt = nullptr, *m_find = nullptr, *m_undo = nullptr, *m_selectModule = nullptr;
    QToolButton *m_arrows[4]{};
    QVector<QSize> m_sizes;
    QVector<quint64> m_frames;
    ScientificPlot *m_plots[2]{};
    QTableWidget *m_table = nullptr;
    QLabel *m_progress = nullptr, *m_message = nullptr, *m_current = nullptr;
    QComboBox *m_mode = nullptr;
    QSpinBox *m_frame = nullptr, *m_coords[4]{};
    QCheckBox *m_advance = nullptr;
    QPushButton *m_finish = nullptr;
    QPushButton *m_apply = nullptr, *m_invalid = nullptr, *m_clear = nullptr;
    QCheckBox *m_showProfiles = nullptr, *m_singleDetector = nullptr;
    QGroupBox *m_detectorPanels[2]{};
    QGroupBox *m_profileGroup = nullptr;
    QComboBox *m_profileDetector = nullptr;
    QSpinBox *m_profileX = nullptr, *m_profileY = nullptr;
    ScientificPlot *m_profiles[2]{};
    QPushButton *m_profileCenter = nullptr;
    QFutureWatcher<QVector<DataSlice>> m_watcher;
    std::atomic_bool m_cancel{false};
    std::atomic<int> m_loadPercent{0}, m_activeDetector{0};
    QTimer m_progressTimer;
    bool m_loading = false, m_autoDraft = true;
};
