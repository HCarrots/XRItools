#pragma once
#include "DabaxPrediction.h"
#include <QJsonObject>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QToolButton;
class SpectrumPlot;

namespace prediction {
// A project-level workspace. Only value types cross the boundary into comparison.
class PredictionPage final : public QWidget {
    Q_OBJECT
  public:
    explicit PredictionPage(QWidget *parent = nullptr);
    void loadCrossSection(const QString &path);
    void restore(const QJsonObject &state);
    static void validateState(const QJsonObject &state);
    QJsonObject state() const;
    bool isBusy() const { return busy_; }
    bool hasResult() const;
    void showError(const QString &message);

  signals:
    void edited();
    void calculated(const QString &summary);
    void addRequested(const QString &name, const QVector<double> &energyEv, const QVector<double> &intensity,
                      const QString &description, bool energyLoss);

  private:
    enum Source { File, Dabax };
    enum Plot { Sections, CountRate, Shells };
    enum Field { Analyzer, Angle, First, Last, Step, Cutoff, Polarization, FieldCount };
    QWidget *parameters();
    void updateSource();
    void invalidate();
    void run(bool restoring = false, int view = -1, int shell = 0, int component = 0);
    void refresh();
    void refreshTarget();
    void exportSpectrum();
    void markEdited();
    QString outputTitle() const;
    QString spectrumName() const;
    QString displayName() const;
    QString description() const;
    const QVector<double> &outputValues() const;
    bool fromTable() const;
    const CrossSection &section() const;

    bool busy_ = false, restoring_ = false;
    QString filePath_;
    CrossSection imported_;
    DabaxPrediction dabax_;
    QVector<double> rate_;
    QToolButton *open_, *run_, *export_;
    QPushButton *add_;
    QWidget *material_, *filePanel_, *rates_;
    QScrollArea *scroll_;
    QComboBox *source_, *unit_, *view_, *shell_, *component_;
    QCheckBox *counts_;
    QLineEdit *composition_, *name_;
    QLabel *status_, *fileName_, *sampleInfo_, *cursor_, *empty_;
    SpectrumPlot *plot_;
    std::array<QDoubleSpinBox *, FieldCount> parameters_{};
    std::array<QLineEdit *, FactorCount> factors_{};
};
} // namespace prediction
