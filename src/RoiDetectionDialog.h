#pragma once
#include "Save.h"
#include "SpotRoiPlan.h"
#include <QMap>
#include <QPixmap>
#include <QProcess>
#include <QWidget>
#include <memory>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTableWidget;

class RoiDetectionDialog : public QWidget {
    Q_OBJECT
  public:
    explicit RoiDetectionDialog(const QString &source, QWidget *parent = nullptr);
    ~RoiDetectionDialog() override;
    void setBrowserSource(const QString &source);
    const QString &source() const { return m_source; }
    const QString &displayedSource() const { return m_source; }
    bool reviewing() const;
    void returnToDetection();
    bool isBusy() const { return m_running; }
    QJsonArray sampleState() const;
    void restoreSampleState(const QJsonArray &entries);
    QString savedScheme(const QString &scan) const;

  signals:
    void contextChanged();
    void assignmentsChanged();
    void edited();
    void schemeSaved(const QString &scan, const QString &path);
    void spectroscopyRequested(const QString &scan, const QString &path);

  private:
    class ResultPreview;
    void inspectSource();
    bool syncBrowserSource();
    int detector() const;
    void updateFrameRange();
    void updateDetectionInput();
    void changeDetector();
    void run(bool both);
    void startWorker();
    void completed(int code, QProcess::ExitStatus status);
    void finishRun(const QString &message = {}, bool error = false);
    void displayDetection();
    void loadReports();
    void loadSchemes();
    void matchReference();
    void showReview();
    void removeReview();
    void updateProgress();
    void markEdited();
    void savePlan();
    void setRunning(bool running);
    QJsonObject currentDraft() const;
    void restoreCurrentDraft();
    void rememberDraft();

    std::unique_ptr<FileCommit::ScratchDirectory> m_work;
    QProcess m_process;
    QString m_browserSource, m_source, m_savedPath, m_referencePath;
    SpotRoiPlan m_plan;
    QMap<QString, QJsonObject> m_drafts;
    std::array<QPixmap, 2> m_overlays;
    std::array<QByteArray, 2> m_previewPng;
    QStackedWidget *m_pages = nullptr;
    QWidget *m_detection = nullptr, *m_parameters = nullptr;
    QLineEdit *m_nativeModel = nullptr;
    QComboBox *m_detector = nullptr, *m_mode = nullptr, *m_input = nullptr;
    std::array<bool, 2> m_useAir{};
    std::array<QString, 2> m_training;
    QSpinBox *m_frame = nullptr;
    QDoubleSpinBox *m_score = nullptr, *m_maskThreshold = nullptr;
    QLabel *m_message = nullptr, *m_counts = nullptr, *m_issue = nullptr;
    QProgressBar *m_progress = nullptr;
    ResultPreview *m_preview = nullptr;
    QTableWidget *m_table = nullptr;
    QPushButton *m_run = nullptr, *m_runBoth = nullptr, *m_cancel = nullptr;
    QPushButton *m_matchSaved = nullptr, *m_load = nullptr, *m_matchCurrent = nullptr;
    QPushButton *m_matchReference = nullptr;
    QPushButton *m_save = nullptr, *m_use = nullptr;
    QList<int> m_queue;
    int m_runningDetector = -1;
    bool m_running = false, m_cancelled = false, m_resumeReview = false;
};
