#pragma once
#include "AirBackground.h"
#include <QMap>
#include <QWidget>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class SpectrumPlot;
class AirRegionImage;

// The project owns one tool per sample. The spectroscopy workbench and this
// view share a measurement, its extraction settings and the selected scan.
class AirBackgroundPanel final : public QWidget {
    Q_OBJECT
  public:
    AirBackgroundPanel(QComboBox *measurement, QComboBox *scan, QComboBox *crystal, QWidget *parent);
    AirSettings settings() const;
    QMap<QString, QWidget *> fields() const;
    static QJsonObject defaults();
    enum class Step { Inputs, Masks, Calibration, Extraction };
    struct Context {
        int measurement, scans, rois;
        Step next;
        bool editing, busy, cancellable, extracted;
        QString reference;
    };
    void setContext(const Context &context);
    void setProgress(int value);
    void showMessage(const QString &text, bool error);
    void resetPreview();
    void showScan(const SpectrumScan &, const ElasticCalibration &, int scan, int crystal, bool filtered,
                  bool normalized, bool omitZeroFirstFrame = false);

  signals:
    void changed();
    void measurementSelected(int row);
    void spectroscopyRequested(int step);
    void calculateRequested(bool calibration);
    void cancelRequested();

  private:
    void updateMode();
    void updateActions();
    void showEstimate(const SpectrumScan &, const ElasticCalibration &, int row, int firstFrame);
    void showReferences(bool visible);
    QComboBox *m_measurement, *m_scan, *m_crystal, *m_mode;
    QDoubleSpinBox *m_scale;
    QSpinBox *m_gap, *m_width, *m_rank;
    QLineEdit *m_blank;
    QWidget *m_settings, *m_localFields, *m_blankFields, *m_scaleFields, *m_selectors, *m_empty, *m_regions;
    QWidget *m_sidebar;
    QPushButton *m_preview, *m_apply, *m_cancel, *m_next, *m_inputs, *m_setup;
    QLabel *m_context, *m_help, *m_status, *m_hint, *m_message, *m_cursor, *m_caption;
    QProgressBar *m_progress;
    QStackedWidget *m_views;
    SpectrumPlot *m_plot;
    AirRegionImage *m_counts, *m_overlay;
    Context m_state{};
};
