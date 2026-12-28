#pragma once
#include "AirImageData.h"
#include <QFutureWatcher>
#include <QWidget>
#include <functional>
#include <optional>

class AirImageView;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTimer;
class QToolButton;

class AirImageWorkspace final : public QWidget {
    Q_OBJECT
  public:
    explicit AirImageWorkspace(QWidget *parent = nullptr,
                               AirImage::Method initialMethod = AirImage::Method::SumPlane,
                               const QString &training = {});
    ~AirImageWorkspace() override;

    void setSources(const QStringList &files, const QString &preferred = {}, const QString &detector = {},
                    std::optional<FrameRange> range = {});
    QString source() const;
    bool isBusy() const {
        return m_busy;
    }
    AirImagePtr frame() const {
        return m_frame;
    }
    QJsonObject state() const;
    void restoreState(const QJsonObject &state, const QStringList &files);
    void calculate();
    void cancel();

  signals:
    void importRequested();
    void edited();
    void calculated(const QString &summary);
    void exported(const QString &directory);

  private:
    struct Job {
        AirImagePtr frame;
        QString error;
    };
    void finish();
    void markChanged();
    void refresh();
    void exportImage();
    void message(const QString &text, bool error = false);
    void updateFooter(const QString &values = {});
    FrameRange range() const;
    AirImage::Parameters parameters() const;
    void setRange(FrameRange range);

    QComboBox *m_source, *m_detector, *m_mode, *m_method;
    QCheckBox *m_all, *m_enhance, *m_markers;
    QSpinBox *m_first, *m_last, *m_radius, *m_guard;
    QDoubleSpinBox *m_threshold;
    QPushButton *m_import, *m_export, *m_run, *m_cancel;
    QToolButton *m_reset, *m_previous, *m_next;
    QLabel *m_summary, *m_hint, *m_message, *m_footer;
    QLabel *m_radiusLabel, *m_guardLabel, *m_recipe;
    QWidget *m_learningRow;
    QPushButton *m_chooseGrid, *m_clearGrid;
    QLabel *m_gridName;
    QString m_training;
    QStackedWidget *m_stack;
    QProgressBar *m_progress;
    QTimer *m_timer;
    AirImageView *m_view;
    QFutureWatcher<Job> m_watcher;
    std::atomic_bool m_stop{false};
    std::atomic<int> m_percent{0};
    bool m_busy = false, m_configuring = false, m_replaying = false;
    std::function<void()> m_queued;
    AirImagePtr m_frame;
};
