#pragma once
#include "AnalysisPage.h"
#include "BondVolume.h"
#include <QColor>
#include <QFutureWatcher>
#include <QThread>
#include <QTimer>
#include <memory>

class QFormLayout;
class QGroupBox;
class BondFigures;
class QCheckBox;
class QComboBox;
class QDialog;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTabWidget;
class QTableWidget;
class QVBoxLayout;
class ScientificPlot;
class SpectrumPlot;

class BondWorkspace : public AnalysisPage {
    Q_OBJECT
  public:
    enum Stage { Inputs, Calibrate, Bin, Volume, Results };
    explicit BondWorkspace(const QString &sample, QWidget *parent = nullptr);
    ~BondWorkspace() override;
    bool importConfiguration(const QString &);
    bool saveConfiguration(const QString &);
    QJsonObject sampleState() const;
    QJsonObject projectState() const;
    void restoreProjectState(const QJsonObject &state);
    QString saveProjectVolume(const QString &sampleDirectory) const;
    void acceptProjectVolume(const QString &file);
    void showSaveStatus(const QString &text, bool error = false) { status(text, error); }
    void applyConfiguration(const QJsonObject &);
    void setAvailableFiles(const QStringList &files) {
        m_availableFiles = files;
    }
    void useRoiDraft(const QString &file, const QString &path);
    void refreshOutputDestination();
    void openVolume(const QString &, bool carbonModel = false, const QString &waterfall = {});
    bool isBusy() const;
    QString statusText() const;
    void useGlobalStatus();
    bool hasResult() const {
        return hasVolume();
    }
    void selectStage(Stage);

  signals:
    void roiRequested(const QString &file);
    void statusChanged(const QString &text);

  private:
    struct MeanProcessing {
        QVector<BondSpectralProcessor> crystals;
        std::optional<BondSpectralProcessor> mean;
    };
    struct Work {
        std::shared_ptr<const BondInputs> inputs;
        std::shared_ptr<const DirectSpatial> spatial;
        std::shared_ptr<DirectVolume> direct;
        std::optional<BondVolume> volume;
        std::optional<BondReferenceSlice> referenceSlice;
        std::optional<BondConcentration> concentration;
        std::optional<QVector<double>> processed;
        std::optional<MeanProcessing> meanProcessing;
        std::optional<std::array<QVector<BondTriangle>, 2>> surfaces;
        std::array<QColor, 2> surfaceColors;
        QString message, error, meshCaption, processingMethod, resultPath, waterfall;
        bool savedVolume = false, normalized = false, subtracted = false, concentrationJob = false;
        bool carbonModel = false;
        double concentrationMs = 0.;
    };
    void launch(const QString &, std::function<Work()>, bool io = false);
    void setBusy(bool busy);
    void status(const QString &, bool error = false);
    QJsonObject configuration(bool validate = true) const;
    QJsonObject savedConfiguration(bool validate) const;
    QJsonObject binConfiguration(QJsonObject) const;
    QString outputPath() const;
    void createCalibrationInputs(QVBoxLayout *left, QVBoxLayout *right);
    QWidget *createCalibrationPage();
    void refreshGeometryControls();
    QString depthAxisLabel() const;
    QWidget *createBinPage();
    void showValidation(const ImagingValidation &);
    void showGeometry();
    void showElasticFit(int row);
    void showMonitorCalibration();
    void showChannelSummary(const DirectVolume *result = nullptr);
    QVector<CrystalGeometry> selectedGeometry() const;
    void updateBinEstimate();
    void refreshWorkflow();
    void invalidateGeometry();
    void validateInputs();
    void binCrystals();
    void saveResult();
    void installVolume(BondVolume, bool keepWaterfallRange = false);
    void installDirect(std::shared_ptr<DirectVolume>);
    void restoreVolumeView();
    void projectControls(QJsonObject &view, bool restore) const;
    static constexpr int crystalChoiceColumn = 6;
    void selectCrystal(int);
    QString spectralMeanTitle() const;
    QVector<double> meanSpectrumAt(qsizetype voxel, const QVector<qsizetype> &indices = {}) const;
    QString meanIntensityLabel() const;
    void resetProcessing();
    QWidget *createReferenceMaps(QWidget *controls);
    void fitReferenceMaps();
    void showReferenceMaps(const BondReferenceSlice &);
    void reportProgress(const QString &, int);
    bool hasVolume() const { return m_volume.voxelCount() > 0; }
    QVector<QVector<double>> spatialAxes() const;
    QVector<double> energy() const;
    double displayedEnergy(double incidentKev) const;
    double incidentEnergy(double displayedEnergy) const;
    QString energyLabel() const;
    QString intensityLabel() const;
    QString mapIntensityLabel() const;
    bool showingProcessed() const;
    const QVector<double> &values() const;
    void syncViewControls();
    void invalidateInputs();
    void refreshVoxel(bool refreshSection = true, bool refreshSlice = true);
    void resetWaterfallRange();
    void openDiamondWaterfall(const QString &settings);
    void refreshSpectralSection();
    void refreshMap();
    void calculateEnergyMap();
    void calculateCarbonMap();
    const BondCarbonContrast &allCrystalCarbon();
    void showCarbonModel();
    void focusCarbonDip();
    void calculateConcentration();
    void showConcentration(BondConcentration, double milliseconds);
    void refreshMontage();
    void createComptonOptions();
    void applySpectralProcessing();
    void updateSpectralWindowLabels();
    void convertSpectralWindows(std::optional<double> from, std::optional<double> to);
    void buildSurfaces();
    void changeEnergyUnits();
    struct MapAxis {
        bool loss;
        double referenceKev;
    };
    MapAxis mapAxis() const;
    void configureMapEnergies(std::optional<MapAxis> previous = {});

    QJsonObject m_base;
    QJsonObject m_lastSavedResults;
    QJsonObject m_projectView;
    bool m_openingProjectVolume = false;
    QMap<QString, QWidget *> m_inputs;
    QStringList m_availableFiles;
    QByteArray m_roiBytes;
    QPair<QString, QString> m_pendingRoi;
    bool m_busy = false, m_refreshing = false, m_mapPending = false;
    std::atomic_bool m_stop{false};
    QFutureWatcher<Work> m_watcher;
    QThread m_ioThread;
    QObject *m_ioWorker = nullptr;
    QTimer m_concentrationTimer;
    BondVolume m_volume;
    std::shared_ptr<const BondInputs> m_checkedInputs;
    std::shared_ptr<const DirectSpatial> m_spatial;
    std::shared_ptr<DirectVolume> m_direct;
    std::optional<BondSpectralMean> m_spectralMean;
    std::optional<BondCarbonContrast> m_allCarbon;
    std::optional<MeanProcessing> m_meanProcessing;
    std::optional<BondReferenceSlice> m_projectReference;
    int m_activeCrystal = 0;
    bool m_volumePendingSave = false;
    QVector<double> m_processed, m_field, m_piField;
    double m_referenceKev = 0., m_lo = 0., m_hi = 1.;
    bool m_transfer = false, m_normalized = false, m_subtracted = false;
    QString m_fieldLabel;
    QTabWidget *m_tabs = nullptr, *m_figures = nullptr;
    QLineEdit *m_sample = nullptr, *m_roi = nullptr, *m_output = nullptr,
              *m_background = nullptr, *m_normalization = nullptr, *m_xStep = nullptr,
              *m_qGeometry = nullptr, *m_defaultAnalyzer = nullptr, *m_elasticScan = nullptr;
    QLineEdit *m_modulePitch = nullptr, *m_referenceFile = nullptr;
    QMap<QString, QLineEdit *> m_moduleAngles;
    QComboBox *m_geometrySource = nullptr, *m_geometryAnchor = nullptr, *m_referenceUse = nullptr;
    QFormLayout *m_geometryForm = nullptr;
    QLabel *m_referenceFileLabel = nullptr, *m_xPositionLabel = nullptr;
    QLineEdit *m_magnification = nullptr, *m_trajectoryAngle = nullptr,
              *m_anchorRow = nullptr, *m_anchorColumn = nullptr, *m_xOrigin = nullptr, *m_fwhmPixels = nullptr;
    QStackedWidget *m_geometryModeStack = nullptr;
    QWidget *m_depthOrigin = nullptr;
    QGroupBox *m_referenceCard = nullptr;
    QLabel *m_energySource = nullptr, *m_referenceStatus = nullptr, *m_geometrySummary = nullptr;
    QLabel *m_fitInfo = nullptr, *m_monitorSummary = nullptr;
    SpectrumPlot *m_elasticPeak = nullptr, *m_sampleI0 = nullptr, *m_elasticI0 = nullptr;
    QTabWidget *m_calibrationPlots = nullptr;
    QTableWidget *m_moduleTable = nullptr;
    QDialog *m_comptonOptions = nullptr;
    QLineEdit *m_wideSpectrum = nullptr, *m_hfTable = nullptr, *m_composition = nullptr;
    std::array<QLineEdit *, 5> m_comptonWindows{};
    QDoubleSpinBox *m_highQ = nullptr, *m_coreScale = nullptr, *m_valenceCutoff = nullptr;
    QCheckBox *m_monitorNormalized = nullptr, *m_loss = nullptr, *m_secondSurface = nullptr;
    QComboBox *m_threads = nullptr;
    QDoubleSpinBox *m_analyzer = nullptr, *m_point = nullptr, *m_ea = nullptr, *m_eb = nullptr, *m_integralLo = nullptr,
                   *m_integralHi = nullptr, *m_level = nullptr, *m_level2 = nullptr;
    QDoubleSpinBox *m_concentrationFloor = nullptr;
    QDoubleSpinBox *m_carbonFwhm = nullptr, *m_carbonRate = nullptr, *m_carbonSigma = nullptr,
                   *m_carbonSupport = nullptr, *m_dipLevel = nullptr, *m_piLevel = nullptr;
    QCheckBox *m_showPi = nullptr;
    QWidget *m_carbonControls = nullptr, *m_carbonLevels = nullptr, *m_standardLevels = nullptr;
    QFormLayout *m_viewFields = nullptr;
    QDoubleSpinBox *m_waterfallFrom = nullptr, *m_waterfallTo = nullptr;
    QCheckBox *m_diamondFill = nullptr;
    QLabel *m_diamondInfo = nullptr;
    QComboBox *m_mode = nullptr, *m_dataSource = nullptr, *m_spectralStyle = nullptr,
              *m_backgroundMode = nullptr, *m_crystalChoice = nullptr;
    QSpinBox *m_channel = nullptr, *m_x = nullptr, *m_y = nullptr, *m_z = nullptr, *m_firstZ = nullptr,
             *m_countZ = nullptr, *m_strideZ = nullptr;
    QSpinBox *m_offChannel = nullptr, *m_onChannel = nullptr;
    QLabel *m_status = nullptr, *m_mapInfo = nullptr, *m_voxelInfo = nullptr, *m_quality = nullptr;
    QLabel *m_selectedEnergy = nullptr, *m_volumeQuality = nullptr, *m_energyRange = nullptr;
    QLabel *m_linearWindowLabel = nullptr, *m_normalizationWindowLabel = nullptr;
    QLabel *m_spatialStatus = nullptr, *m_channelStatus = nullptr;
    QLabel *m_volumeFileStatus = nullptr, *m_stepHint = nullptr;
    QPushButton *m_chooseOutput = nullptr;
    QProgressBar *m_progress = nullptr;
    QPushButton *m_cancel = nullptr, *m_run = nullptr, *m_nextAfterSpatial = nullptr,
                *m_previous = nullptr, *m_checkInputs = nullptr,
                *m_toFigures = nullptr, *m_saveVolume = nullptr,
                *m_applyProcessing = nullptr, *m_buildSurface = nullptr,
                *m_fitReference = nullptr;
    QWidget *m_configTools = nullptr, *m_viewBar = nullptr, *m_channelControls = nullptr, *m_singleEnergy = nullptr,
            *m_crystalControls = nullptr, *m_energyControls = nullptr,
            *m_dualEnergy = nullptr, *m_integralBounds = nullptr, *m_xControl = nullptr,
            *m_spectralStyleControl = nullptr, *m_waterfallRange = nullptr, *m_volumeSaveTools = nullptr;
    QVBoxLayout *m_voxelControlsLayout = nullptr, *m_resultControlsLayout = nullptr;
    QTabWidget *m_plots = nullptr;
    QWidget *m_referencePage = nullptr, *m_mapControls = nullptr;
    QWidget *m_concentrationControls = nullptr;
    std::array<QLineEdit *, 2> m_referenceFiles{};
    QLineEdit *m_referenceWindow = nullptr;
    QDoubleSpinBox *m_referenceAnalyzer = nullptr, *m_referenceThreshold = nullptr;
    QSpinBox *m_referenceZ = nullptr;
    std::array<ScientificPlot *, 3> m_referenceMaps{};
    SpectrumPlot *m_referenceSpectra = nullptr;
    QTableWidget *m_spatialTable = nullptr, *m_channelTable = nullptr;
    QPlainTextEdit *m_diagnostics = nullptr;
    ScientificPlot *m_slice = nullptr;
    SpectrumPlot *m_spectrum = nullptr;
    BondFigures *m_montage = nullptr, *m_spectralFigure = nullptr, *m_surface = nullptr;
};
