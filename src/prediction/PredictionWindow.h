#pragma once

#include "DabaxPrediction.h"

#include <QMainWindow>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QStackedWidget;
class QToolButton;
namespace compare { class RootCanvas; }

namespace prediction {
class PredictionWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit PredictionWindow(const QString &language);
    void retranslate();
    void loadCrossSection(const QString &path);

signals:
    void languageRequested(const QString &language);

protected:
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;

private:
    enum SourceMode { File, Dabax };
    enum PlotMode { CrossSections, CountRate, Shells };
    enum DabaxField { Analyzer, Angle, First, Last, Step, Cutoff, Polarization, DabaxFieldCount };
    QWidget *createDabaxPanel(QWidget *parent);
    void sourceChanged();
    void refreshPlot();
    void invalidate();
    void runPrediction();
    void exportSpectrum();
    void showError(const QString &message);

    CrossSection crossSection_;
    CrossSection imported_;
    DabaxPrediction dabax_;
    QVector<double> rate_;
    QString source_;
    std::array<QLineEdit *, FactorCount> factors_{};
    QToolButton *open_;
    QToolButton *predict_;
    QToolButton *export_;
    QComboBox *axisMode_;
    QComboBox *languageChoice_;
    QComboBox *unit_;
    QComboBox *sourceMode_;
    QComboBox *shellChoice_;
    QStackedWidget *pages_;
    QStackedWidget *sourcePages_;
    compare::RootCanvas *canvas_;
    QLabel *sourceTitle_;
    QLabel *sourceName_;
    QLabel *sourceRange_;
    QLabel *parameterTitle_;
    QLabel *unitLabel_;
    QLabel *empty_;
    QLabel *status_;
    std::array<QLabel *, FactorCount> factorLabels_{};
    QLineEdit *composition_;
    QLabel *compositionLabel_;
    std::array<QDoubleSpinBox *, DabaxFieldCount> dabaxFields_{};
    std::array<QLabel *, DabaxFieldCount> dabaxLabels_{};
};
} // namespace prediction
