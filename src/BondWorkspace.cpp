#include "BondWorkspace.h"
#include "AnalyzerGeometry.h"
#include "BondDirect.h"
#include <QPromise>
#include <QElapsedTimer>
#include "BondFigures.h"
#include "ComptonProcessing.h"
#include "ImagingIO.h"
#include "ImagingInputUi.h"
#include "ScientificPlot.h"
#include "SpectrumPlot.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include <QJsonArray>
#include <QStandardItemModel>
#include <QtConcurrent/QtConcurrentRun>
#include <QtWidgets>
#include <cmath>
#include <limits>
#include <new>
#include <numeric>
#include <utility>

namespace {
using WorkspacePaths::Kind;
using WorkspacePaths::Workflow;

const QString volumes = QStringLiteral("XRI HDF5 (*.h5 *.hdf5)");
enum MapMode { SingleEnergy, EnergyDifference, IntervalIntegral, Concentration, CarbonContrast };
constexpr int comparisonColumn = 7;

bool hasEnergyZero(const CrystalGeometry &crystal) {
    return std::isfinite(crystal.analyzerKev) && crystal.analyzerKev > 0.;
}

class OptionalFloor : public QDoubleSpinBox {
  public:
    OptionalFloor() {
        setDecimals(323);
        setRange(0., std::numeric_limits<double>::max());
    }

  protected:
    QValidator::State validate(QString &text, int &position) const override {
        if (text.trimmed().isEmpty())
            return QValidator::Acceptable;
        QDoubleValidator validator(0., maximum(), std::numeric_limits<double>::max_digits10);
        validator.setLocale(locale());
        validator.setNotation(QDoubleValidator::ScientificNotation);
        return validator.validate(text, position);
    }
    double valueFromText(const QString &text) const override {
        return locale().toDouble(text.trimmed());
    }
    QString textFromValue(double value) const override {
        return locale().toString(value, 'g', std::numeric_limits<double>::max_digits10);
    }
};

QLabel *infoLabel() {
    auto label = new QLabel;
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto policy = label->sizePolicy();
    policy.setVerticalPolicy(QSizePolicy::Maximum);
    label->setSizePolicy(policy);
    return label;
}

void showAlert(QWidget *parent, QMessageBox::Icon icon, const QString &title, const QString &text) {
    auto *panel = new QMessageBox(icon, title, text, QMessageBox::Ok, parent);
    panel->setAttribute(Qt::WA_DeleteOnClose);
    panel->setWindowModality(Qt::NonModal);
    panel->show();
}

QFormLayout *controlForm(QWidget *parent = nullptr) {
    auto form = new QFormLayout(parent);
    form->setContentsMargins(0, 0, 0, 0);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    return form;
}

QDoubleSpinBox *number(int decimals, double minimum, double maximum, double initial) {
    auto box = new QDoubleSpinBox;
    box->setDecimals(decimals);
    box->setRange(minimum, maximum);
    box->setValue(initial);
    box->setKeyboardTracking(false);
    box->setMinimumWidth(90);
    return box;
}

QSpinBox *index(const QString &name) {
    auto box = new QSpinBox;
    box->setObjectName(name);
    box->setRange(0, 0);
    box->setKeyboardTracking(false);
    return box;
}

QVector<QPair<double, double>> windows(const QString &input, std::optional<double> analyzerKev = std::nullopt) {
    QVector<QPair<double, double>> out;
    for (const auto &part : input.trimmed().split(QRegularExpression("[,，]+"), Qt::SkipEmptyParts)) {
        const auto bounds = part.split(QRegularExpression("[:：]"));
        bool loOk, hiOk;
        double lo = bounds.value(0).toDouble(&loOk), hi = bounds.value(1).toDouble(&hiOk);
        if (bounds.size() != 2 || !loOk || !hiOk || !std::isfinite(lo) || !std::isfinite(hi) || !(hi > lo))
            ImageUtil::fail(QObject::tr("能区格式为 起点:终点，可用逗号分隔多段。"));
        if (analyzerKev) {
            lo = *analyzerKev + lo / 1000.;
            hi = *analyzerKev + hi / 1000.;
        }
        out.append({lo, hi});
    }
    return out;
}

ProcessedSpectrum wideReference(const QString &path) {
    auto wide = SpectrumProcessing::load(path, {});
    if (!wide.wideCrystals.isEmpty())
        wide.crystals = std::move(wide.wideCrystals);
    return wide;
}

QStringList highMomentum(const ProcessedSpectrum &wide, const QStringList &labels, double minimumQ) {
    QStringList high;
    for (const auto &label : labels) {
        const double q = wide.geometry.value(label).qMean;
        if (!wide.crystals.contains(label) || !std::isfinite(q) || q <= 0)
            ImageUtil::fail(QObject::tr("参考谱缺少晶体 %1 的匹配谱或有效 q 值。").arg(label));
        if (q >= minimumQ)
            high.append(label);
    }
    return high;
}

QPair<double, double> readComptonWindows(ComptonSettings &parameters, const QStringList &ranges) {
    parameters.normalization = windows(ranges[0]);
    parameters.coreTail = windows(ranges[1]);
    parameters.cleanReference = windows(ranges[2]);
    parameters.highResidual = windows(ranges[3]);
    const auto match = windows(ranges[4]);
    if (parameters.highResidual.isEmpty() || match.size() != 1)
        ImageUtil::fail(QObject::tr("请填写高 q 残余直线区间和一段连续的参考幅度匹配区间。"));
    return match.first();
}

BondSpectralSettings comptonSettings(ComptonTransfer ref, const ComptonSettings &parameters,
                                     QPair<double, double> match) {
    const auto incidentWindow = [analyzer = ref.analyzerKev](QPair<double, double> range) {
        return qMakePair(analyzer + range.first / 1000, analyzer + range.second / 1000);
    };
    BondSpectralSettings settings;
    for (auto window : parameters.highResidual)
        settings.background.append(incidentWindow(window));
    settings.compton = BondSpectralReference{std::move(ref.correction), std::move(ref.reference),
                                            std::move(ref.valence), incidentWindow(match)};
    return settings;
}

DataSlice image(int width, int height, const QString &title, const std::function<double(int, int)> &pixel) {
    DataSlice result;
    result.path = title;
    result.width = width;
    result.height = height;
    result.xAxis = 1;
    result.yAxis = 0;
    result.dims = {quint64(height), quint64(width)};
    result.strides = {1, 1};
    result.starts = {0, 0};
    result.minimum = INFINITY;
    result.maximum = -INFINITY;
    result.values.reserve(qsizetype(width) * height);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const double value = pixel(x, y);
            result.values.append(value);
            if (std::isfinite(value)) {
                result.minimum = std::min(result.minimum, value);
                result.maximum = std::max(result.maximum, value);
                ++result.finiteCount;
            }
        }
    if (!result.finiteCount)
        result.minimum = result.maximum = 0;
    return result;
}

QString compact(double value) {
    return QString::number(value, 'g', 9);
}

QPair<int, int> channelPair(const QVector<bool> &covered, int channel) {
    const int a = std::max(0, channel - 1), b = std::max(channel, 1);
    if (!covered[a] || !covered[b]) {
        const int first = int(covered.indexOf(true)), last = int(covered.lastIndexOf(true));
        if (first >= 0 && last > first)
            return {first, last};
    }
    return {a, b};
}

QStringList contributingCrystals(const BondVolume &volume) {
    const auto keys = volume.diagnostics.value("crystal_keys").toArray();
    const auto labels = volume.diagnostics.value("crystal_labels").toArray();
    QStringList result;
    for (qsizetype i = 0; i < keys.size(); ++i) {
        const auto key = keys[i].toString();
        const auto label = labels.size() == keys.size() ? labels[i].toString() : key.section('_', 1);
        if (label.isEmpty() || result.contains(label))
            ImageUtil::fail(QObject::tr("重建结果的晶体标签缺失或重复，无法匹配逐晶体参考谱。"));
        result.append(label);
    }
    if (result.isEmpty())
        ImageUtil::fail(QObject::tr("重建结果缺少实际参与求解的晶体信息。"));
    return result;
}
} // namespace

BondWorkspace::BondWorkspace(const QString &sample, QWidget *parent)
    : AnalysisPage(parent), m_base(Imaging::defaults()) {
    m_ioWorker = new QObject;
    m_ioWorker->moveToThread(&m_ioThread);
    connect(&m_ioThread, &QThread::finished, m_ioWorker, &QObject::deleteLater);
    m_ioThread.start();
    setObjectName("BondWorkspace");
    auto root = new QVBoxLayout(steps());
    WorkflowUi::compact(root);
    m_tabs = new WorkflowUi::StageTabs({tr("数据与 ROI"), tr("标定"), tr("晶体分箱"),
                                        tr("体素谱"), tr("三维结果")});
    m_tabs->setObjectName("BondSteps");
    m_tabs->setUsesScrollButtons(true);
    m_viewBar = new QWidget(this);
    auto viewLayout = new QVBoxLayout(m_viewBar);
    viewLayout->setContentsMargins(0, 0, 0, 0);
    m_viewFields = controlForm();
    m_dataSource = new QComboBox;
    m_dataSource->setObjectName("BondViewSource");
    m_dataSource->addItem(tr("原始体素"));
    m_crystalChoice = new QComboBox;
    m_crystalChoice->setObjectName("BondCrystalChoice");
    m_crystalChoice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_crystalChoice->setMinimumContentsLength(10);
    m_crystalControls = WorkflowUi::spectrumChooser(m_crystalChoice, "BondCrystal", tr("上一晶体"), tr("下一晶体"));
    m_viewFields->addRow(tr("晶体"), m_crystalControls);
    m_viewFields->addRow(tr("显示数据"), m_dataSource);
    viewLayout->addLayout(m_viewFields);
    m_channelControls = new QWidget;
    auto energyFields = controlForm(m_channelControls);
    auto energyPicker = new QHBoxLayout;
    m_channel = index("BondSpectrumChannel");
    energyPicker->addWidget(m_channel);
    m_selectedEnergy = new QLabel;
    energyPicker->addWidget(m_selectedEnergy, 1);
    energyFields->addRow(tr("能量通道"), energyPicker);
    viewLayout->addWidget(m_channelControls);
    auto import = WorkflowUi::button("folder-open", tr("载入已有方案…"));
    import->setObjectName("ImportBondConfig");
    auto saveConfig = WorkflowUi::button("save", tr("保存当前配置…"));
    saveConfig->setObjectName("SaveBondConfig");
    auto reopen = WorkflowUi::button("folder-open", tr("查看已有结果…"));
    m_configTools = WorkflowUi::cornerTools({import, saveConfig, reopen});
    m_tabs->setCornerWidget(m_configTools);
    root->addWidget(m_tabs, 1);
    auto filePage = new QWidget;
    auto fileLayout = new QVBoxLayout(filePage);
    WorkflowUi::compact(fileLayout);
    auto columns = new QHBoxLayout;
    auto column = [&](int stretch) {
        auto body = new QWidget;
        auto layout = new QVBoxLayout(body);
        columns->addWidget(WorkflowUi::scrollBody(body), stretch);
        return layout;
    };
    auto left = column(3);
    auto right = column(3);
    auto addText = [this](QFormLayout *form, const QString &key, const QString &label, int kind = 0) {
        auto edit = new QLineEdit;
        edit->setObjectName(key);
        edit->setProperty("fieldKind", kind);
        m_inputs[key] = edit;
        form->addRow(label, edit);
        connect(edit, &QLineEdit::textChanged, this, &BondWorkspace::invalidateInputs);
    };
    auto addNumber = [this, &addText](QFormLayout *form, const QString &key, const QString &label,
                                      bool integer = false) {
        if (!integer) {
            addText(form, key, label, 1);
            return;
        }
        auto spin = new QSpinBox;
        spin->setObjectName(key);
        spin->setRange(1, std::numeric_limits<int>::max() - 1);
        spin->setKeyboardTracking(false);
        m_inputs[key] = spin;
        form->addRow(label, spin);
        connect(spin, &QSpinBox::valueChanged, this, &BondWorkspace::invalidateInputs);
    };
    ImagingInputUi::build(
        this, left, left, m_inputs, m_availableFiles, addText, addNumber, [this] { invalidateInputs(); },
        [this](const QString &file) {
            if (!QFileInfo(file).isFile())
                status(tr("请先选择样品文件。"), true);
            else
                emit roiRequested(file);
        }, false, false);
    m_sample = static_cast<QLineEdit *>(m_inputs["input.sample_nxs"]);
    m_roi = static_cast<QLineEdit *>(m_inputs["input.roi_table"]);
    createCalibrationInputs(left, right);
    left->addStretch();
    right->addStretch();
    fileLayout->addLayout(columns, 1);
    m_checkInputs = WorkflowUi::button("check", tr("校验并标定"), UiTheme::Tone::Ready);
    m_checkInputs->setObjectName("CheckBondInputs");
    m_tabs->addTab(filePage, tr("1 数据与 ROI"));

    m_tabs->addTab(createCalibrationPage(), tr("2 标定与晶体"));
    m_tabs->addTab(createBinPage(), tr("3 逐晶体分箱"));

    auto voxelPage = new QWidget;
    auto voxelLayout = new QVBoxLayout(voxelPage);
    WorkflowUi::compact(voxelLayout);
    auto voxelControls = new QWidget;
    auto voxelSidebar = new QVBoxLayout(voxelControls);
    WorkflowUi::compact(voxelSidebar);
    auto voxelSettings = new QGroupBox(tr("谱图设置"));
    voxelSettings->setObjectName("BondVoxelPlotSettings");
    m_voxelControlsLayout = new QVBoxLayout(voxelSettings);
    WorkflowUi::compact(m_voxelControlsLayout);
    voxelSidebar->addWidget(voxelSettings);
    auto voxelPreview = new QWidget;
    auto voxelPreviewLayout = new QVBoxLayout(voxelPreview);
    voxelPreviewLayout->setContentsMargins(0, 0, 0, 0);
    m_volumeQuality = infoLabel();
    m_volumeQuality->setObjectName("BondVolumeQuality");
    m_volumeFileStatus = infoLabel();
    m_volumeFileStatus->setObjectName("BondVolumeFileStatus");
    m_volumeFileStatus->setTextFormat(Qt::PlainText);
    m_volumeSaveTools = new QWidget;
    auto saveTools = new QHBoxLayout(m_volumeSaveTools);
    saveTools->setContentsMargins(0, 0, 0, 0);
    m_output = new QLineEdit;
    m_output->setObjectName("BondOutput");
    m_output->setMinimumWidth(220);
    m_output->setAccessibleName(tr("新结果文件"));
    connect(m_output, &QLineEdit::textChanged, m_output, &QLineEdit::setToolTip);
    saveTools->addWidget(m_output, 1);
    m_chooseOutput = new QPushButton(tr("浏览…"));
    saveTools->addWidget(m_chooseOutput);
    connect(m_chooseOutput, &QPushButton::clicked, this, [this] {
        const auto path = SavePaths::manualFile(this, tr("选择 HDF5 保存位置"), volumes, m_output->text(), "h5",
                                                SavePaths::Existing::Reject);
        if (!path.isEmpty())
            m_output->setText(QFileInfo(path).suffix().isEmpty() ? path + ".h5" : path);
    });
    m_saveVolume = WorkflowUi::button("save", tr("保存原始四维体素 HDF5"));
    m_saveVolume->setObjectName("SaveBondVolume");
    saveTools->addWidget(m_saveVolume);
    connect(m_saveVolume, &QPushButton::clicked, this, &BondWorkspace::saveResult);
    refreshOutputDestination();
    auto positionFields = controlForm();
    auto coordinates = new QHBoxLayout;
    m_x = index("BondVoxelX");
    m_y = index("BondVoxelY");
    m_z = index("BondVoxelZ");
    m_xControl = new QWidget;
    auto xRow = new QHBoxLayout(m_xControl);
    xRow->setContentsMargins(0, 0, 0, 0);
    m_xPositionLabel = new QLabel("X");
    m_xPositionLabel->setObjectName("BondDepthLabel");
    xRow->addWidget(m_xPositionLabel);
    xRow->addWidget(m_x);
    coordinates->addWidget(m_xControl);
    coordinates->addWidget(new QLabel("Y"));
    coordinates->addWidget(m_y);
    coordinates->addWidget(new QLabel("Z"));
    coordinates->addWidget(m_z);
    coordinates->addStretch();
    positionFields->addRow(tr("空间索引"), coordinates);
    m_voxelControlsLayout->addLayout(positionFields);
    m_spectralStyleControl = new QWidget;
    auto styleFields = controlForm(m_spectralStyleControl);
    m_spectralStyle = new QComboBox;
    m_spectralStyle->setObjectName("BondSpectralStyle");
    m_spectralStyle->addItems({tr("三维曲面"), tr("谱线瀑布")});
    styleFields->addRow(tr("图形"), m_spectralStyle);
    m_waterfallRange = new QWidget;
    auto *rangeForm = controlForm(m_waterfallRange);
    auto *rangeFields = new QHBoxLayout;
    rangeFields->setSpacing(4);
    m_waterfallFrom = number(6, 0., 0., 0.);
    m_waterfallFrom->setObjectName("BondWaterfallFrom");
    m_waterfallFrom->setAccessibleName(tr("X 起点 / mm"));
    m_waterfallTo = number(6, 0., 0., 0.);
    m_waterfallTo->setObjectName("BondWaterfallTo");
    m_waterfallTo->setAccessibleName(tr("X 终点 / mm"));
    for (auto *boundary : {m_waterfallFrom, m_waterfallTo}) {
        boundary->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        boundary->setKeyboardTracking(false);
        connect(boundary, &QDoubleSpinBox::valueChanged, this, [this, boundary](double value) {
            if (m_waterfallFrom->value() > m_waterfallTo->value()) {
                auto *other = boundary == m_waterfallFrom ? m_waterfallTo : m_waterfallFrom;
                const QSignalBlocker block(other);
                other->setValue(value);
            }
            refreshSpectralSection();
        });
    }
    rangeFields->addWidget(m_waterfallFrom, 1);
    rangeFields->addWidget(new QLabel(QStringLiteral("–")));
    rangeFields->addWidget(m_waterfallTo, 1);
    rangeForm->addRow(tr("X 范围 / mm"), rangeFields);
    auto *fullRange = WorkflowUi::button("rotate-ccw", tr("全范围"));
    fullRange->setObjectName("ResetBondWaterfallRange");
    rangeForm->addRow(fullRange);
    rangeForm->setAlignment(fullRange, Qt::AlignRight);
    connect(fullRange, &QPushButton::clicked, this, &BondWorkspace::resetWaterfallRange);
    m_diamondFill = new QCheckBox(tr("灰色填充金刚石样谱线"));
    m_diamondFill->setObjectName("BondDiamondFill");
    m_diamondFill->setToolTip(tr("按全部晶体筛选后的原始谱定位，沿用第 5 步碳 K 边参数。填充不改变当前谱线。"));
    rangeForm->addRow(m_diamondFill);
    auto *waterfallDip = number(2, 0., 100., 8.);
    waterfallDip->setObjectName("BondWaterfallDipLevel");
    waterfallDip->setSuffix(" %");
    rangeForm->addRow(tr("302 eV 谷深 ≥"), waterfallDip);
    m_diamondInfo = infoLabel();
    m_diamondInfo->setObjectName("BondDiamondInfo");
    rangeForm->addRow(m_diamondInfo);
    rangeForm->setRowVisible(waterfallDip, false);
    m_diamondInfo->hide();
    connect(m_diamondFill, &QCheckBox::toggled, this, [this, rangeForm, waterfallDip](bool on) {
        rangeForm->setRowVisible(waterfallDip, on);
        m_diamondInfo->setVisible(on);
        refreshSpectralSection();
    });
    styleFields->addRow(m_waterfallRange);
    m_voxelControlsLayout->addWidget(m_spectralStyleControl);

    m_energyControls = new QWidget;
    auto energyOptionsLayout = controlForm(m_energyControls);
    m_loss = new QCheckBox(tr("使用能量损失 (eV)"));
    m_loss->setObjectName("BondShowEnergyTransfer");
    m_analyzer = number(8, 0., 100., 0.);
    m_analyzer->setObjectName("BondAnalyzerReference");
    m_analyzer->setSpecialValueText(tr("待输入"));
    m_analyzer->setToolTip(tr("直接分箱结果使用所选晶体的分析器能量。"));
    energyOptionsLayout->addRow(m_loss);
    energyOptionsLayout->addRow(tr("分析器参考 / keV"), m_analyzer);
    viewLayout->addWidget(m_energyControls);
    auto processing = new QWidget;
    auto processingLayout = new QVBoxLayout(processing);
    processingLayout->setContentsMargins(0, 0, 0, 0);
    auto fitFields = controlForm();
    m_backgroundMode = new QComboBox;
    m_backgroundMode->setObjectName("BondBackgroundMode");
    m_backgroundMode->addItems({tr("逐体素线性扣除"), tr("按 q 分流（高 q 康普顿与低 q 线性）")});
    m_backgroundMode->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_backgroundMode->setMinimumContentsLength(14);
    createComptonOptions();
    auto reference = WorkflowUi::button("sliders-horizontal", tr("宽谱与康普顿参数…"));
    reference->setObjectName("BondComptonParameters");
    reference->hide();
    connect(reference, &QPushButton::clicked, this, [this] { showDetail(m_comptonOptions, true); });
    processingLayout->addWidget(reference);
    m_background = new QLineEdit;
    m_background->setObjectName("BondBackground");
    m_background->setPlaceholderText(tr("起点:终点，可填多段"));
    m_normalization = new QLineEdit;
    m_normalization->setObjectName("BondAreaNormalization");
    m_normalization->setPlaceholderText(tr("起点:终点"));
    m_applyProcessing = WorkflowUi::button("filter", tr("应用谱处理"), UiTheme::Tone::Ready);
    m_applyProcessing->setObjectName("ApplyBondSpectralProcessing");
    m_linearWindowLabel = new QLabel;
    m_linearWindowLabel->setObjectName("BondLinearWindowLabel");
    m_normalizationWindowLabel = new QLabel;
    m_normalizationWindowLabel->setObjectName("BondNormalizationWindowLabel");
    fitFields->addRow(tr("处理方式"), m_backgroundMode);
    fitFields->addRow(m_linearWindowLabel, m_background);
    fitFields->addRow(m_normalizationWindowLabel, m_normalization);
    updateSpectralWindowLabels();
    processingLayout->insertLayout(0, fitFields);
    processingLayout->addWidget(m_applyProcessing);
    connect(m_backgroundMode, &QComboBox::currentIndexChanged, this,
            [this, reference](int mode) {
                reference->setVisible(mode != 0);
                updateSpectralWindowLabels();
            });
    auto processingOptions = WorkflowUi::disclosureButton(tr("扣背底与归一化"), processing);
    processingOptions->setObjectName("BondProcessingOptions");
    voxelSidebar->addWidget(processingOptions, 0, Qt::AlignLeft);
    voxelSidebar->addWidget(processing);
    m_voxelInfo = infoLabel();
    m_plots = new QTabWidget;
    m_plots->setObjectName("BondSpectralPlots");
    auto pair = new QSplitter;
    m_slice = new ScientificPlot;
    m_slice->setObjectName("BondVoxelSlice");
    m_slice->setAxisLabels("Y (mm)", "X (mm)");
    m_slice->setProfilePickingEnabled(true);
    m_slice->setPickAnywhere(true);
    m_spectrum = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    m_spectrum->setObjectName("BondVoxelSpectrum");
    m_spectrum->setFineGrid(true);
    pair->addWidget(m_slice);
    pair->addWidget(m_spectrum);
    pair->setSizes({480, 480});
    m_plots->addTab(pair, tr("XY 选点与体素谱"));
    m_spectralFigure = new BondFigures;
    m_spectralFigure->setObjectName("BondEnergyPosition");
    m_plots->addTab(m_spectralFigure, tr("沿 X 三维谱图"));
    voxelPreviewLayout->addWidget(m_plots, 1);
    voxelPreviewLayout->addWidget(m_voxelInfo);
    voxelPreviewLayout->addWidget(m_volumeQuality);
    m_toFigures = WorkflowUi::button("chevron-right", tr("下一步"));
    m_toFigures->setObjectName("AnalyzeBondVolume");
    voxelSidebar->addStretch();
    voxelLayout->addWidget(WorkflowUi::analysisSplit("BondVoxelSplitter", voxelControls, voxelPreview), 1);

    auto figurePage = new QWidget;
    auto figureLayout = new QVBoxLayout(figurePage);
    WorkflowUi::compact(figureLayout);
    auto resultControls = new QWidget;
    auto resultSidebar = new QVBoxLayout(resultControls);
    WorkflowUi::compact(resultSidebar);
    m_mapControls = new QGroupBox(tr("图像设置"));
    m_resultControlsLayout = new QVBoxLayout(m_mapControls);
    WorkflowUi::compact(m_resultControlsLayout);
    m_mode = new QComboBox;
    m_mode->setObjectName("BondContrastMode");
    m_mode->addItems({tr("单能量强度"), tr("双能量差值 S(Eb) − S(Ea)"), tr("区间积分强度")});
    m_mode->addItem(tr("边前归一化浓度"));
    m_mode->addItem(tr("碳 K 边双衬度"));
    m_mode->setItemData(Concentration, tr("用两个已经重建的原始通道计算差值与边前强度的比值。论文式 (15) 另拟合晶体增益。"),
                        Qt::ToolTipRole);
    m_mode->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_mode->setMinimumContentsLength(17);
    auto mapMode = controlForm();
    mapMode->addRow(tr("显示方式"), m_mode);
    m_resultControlsLayout->addLayout(mapMode);
    m_energyRange = infoLabel();
    m_energyRange->setObjectName("BondEnergyRange");
    m_resultControlsLayout->addWidget(m_energyRange);
    m_singleEnergy = new QWidget;
    m_point = number(10, -1e5, 1e5, 0.);
    m_point->setObjectName("BondSingleEnergy");
    controlForm(m_singleEnergy)->addRow(tr("能量点"), m_point);
    m_resultControlsLayout->addWidget(m_singleEnergy);
    m_dualEnergy = new QWidget;
    auto dualEnergyFields = controlForm(m_dualEnergy);
    m_ea = number(10, -1e5, 1e5, 0.);
    m_eb = number(10, -1e5, 1e5, 0.);
    m_ea->setObjectName("BondEa");
    m_eb->setObjectName("BondEb");
    dualEnergyFields->addRow("Ea", m_ea);
    dualEnergyFields->addRow("Eb", m_eb);
    m_resultControlsLayout->addWidget(m_dualEnergy);
    m_integralBounds = new QWidget;
    auto boundsFields = controlForm(m_integralBounds);
    m_integralLo = number(10, -1e5, 1e5, 0.);
    m_integralHi = number(10, -1e5, 1e5, 0.);
    m_integralLo->setObjectName("BondIntegralLo");
    m_integralHi->setObjectName("BondIntegralHi");
    boundsFields->addRow(tr("积分下限"), m_integralLo);
    boundsFields->addRow(tr("积分上限"), m_integralHi);
    m_resultControlsLayout->addWidget(m_integralBounds);
    m_concentrationControls = new QWidget;
    auto concentrationFields = controlForm(m_concentrationControls);
    m_offChannel = index("BondConcentrationOff");
    m_onChannel = index("BondConcentrationOn");
    m_concentrationFloor = new OptionalFloor;
    m_concentrationFloor->setObjectName("BondConcentrationFloor");
    m_concentrationFloor->setKeyboardTracking(false);
    m_concentrationFloor->setSpecialValueText(tr("自动"));
    concentrationFields->addRow(tr("边前通道"), m_offChannel);
    concentrationFields->addRow(tr("边上通道"), m_onChannel);
    concentrationFields->addRow(tr("分母下限"), m_concentrationFloor);
    m_resultControlsLayout->addWidget(m_concentrationControls);
    m_carbonControls = new QWidget;
    auto *carbon = controlForm(m_carbonControls);
    m_carbonFwhm = number(3, 0., 100., .35);
    m_carbonRate = number(1, 0., 1e10, 1000.);
    m_carbonSigma = number(3, 0., 100., .05);
    m_carbonSupport = number(1, 0., 99.9, 5.);
    m_carbonFwhm->setObjectName("BondCarbonFwhm");
    m_carbonRate->setObjectName("BondCarbonRate");
    m_carbonSigma->setObjectName("BondCarbonSigma");
    m_carbonSupport->setObjectName("BondCarbonSupport");
    m_carbonFwhm->setSingleStep(.01);
    m_carbonRate->setSingleStep(100.);
    m_carbonSigma->setSingleStep(.01);
    carbon->addRow(tr("最大 FWHM / mm"), m_carbonFwhm);
    carbon->addRow(tr("最低计数率 / Hz"), m_carbonRate);
    carbon->addRow(tr("X 平滑 σ / mm"), m_carbonSigma);
    carbon->addRow(tr("分母下限 / %"), m_carbonSupport);
    for (auto *spin : {m_carbonFwhm, m_carbonRate, m_carbonSigma, m_carbonSupport}) {
        spin->setSpecialValueText(tr("关闭"));
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this] {
            m_allCarbon.reset();
            refreshMap();
            refreshSpectralSection();
        });
    }
    m_carbonControls->setToolTip(tr("按能量零点对齐原始计数率，求和后沿 X 平滑。分母下限以各参照强度的峰值为基准。"));
    m_resultControlsLayout->addWidget(m_carbonControls);
    m_mapInfo = infoLabel();
    m_mapInfo->setObjectName("BondMapInfo");
    m_resultControlsLayout->addWidget(m_mapInfo);
    resultSidebar->addWidget(m_mapControls);
    auto figureControls = new QStackedWidget;
    resultSidebar->addWidget(figureControls);
    resultSidebar->addStretch();
    m_figures = new QTabWidget;
    m_figures->setObjectName("BondResultPlots");
    auto montageControls = new QGroupBox(tr("XY 切片组"));
    auto montageFields = controlForm(montageControls);
    WorkflowUi::compact(montageFields);
    m_firstZ = index("BondFirstZ");
    m_countZ = index("BondCountZ");
    m_strideZ = index("BondStrideZ");
    m_countZ->setRange(1, 9);
    m_countZ->setValue(6);
    m_strideZ->setRange(1, 1);
    montageFields->addRow(tr("起始 Z 索引"), m_firstZ);
    montageFields->addRow(tr("切片数"), m_countZ);
    montageFields->addRow(tr("间隔"), m_strideZ);
    figureControls->addWidget(montageControls);
    m_montage = new BondFigures;
    m_montage->setObjectName("BondMontage");
    m_figures->addTab(m_montage, tr("XY 切片组"));
    auto surfaceControls = new QGroupBox(tr("三维等值面"));
    auto surfaceFields = controlForm(surfaceControls);
    WorkflowUi::compact(surfaceFields);
    m_level = number(12, -1e12, 1e12, 0);
    m_level2 = number(12, -1e12, 1e12, 0);
    m_level->setObjectName("BondSurfaceLevel");
    m_level2->setObjectName("BondSecondSurfaceLevel");
    m_secondSurface = new QCheckBox(tr("第二等值面"));
    m_buildSurface = WorkflowUi::button("layers", tr("生成等值面"), UiTheme::Tone::Ready);
    m_buildSurface->setObjectName("BuildBondSurface");
    m_standardLevels = new QWidget;
    auto *levels = controlForm(m_standardLevels);
    levels->addRow(tr("阈值"), m_level);
    levels->addRow(m_secondSurface, m_level2);
    surfaceFields->addRow(m_standardLevels);
    m_carbonLevels = new QWidget;
    auto *carbonLevels = controlForm(m_carbonLevels);
    m_dipLevel = number(2, 0., 100., 8.);
    m_piLevel = number(2, 0., 1000., 83.);
    m_dipLevel->setObjectName("BondCarbonDipLevel");
    connect(waterfallDip, &QDoubleSpinBox::valueChanged, m_dipLevel, &QDoubleSpinBox::setValue);
    connect(m_dipLevel, &QDoubleSpinBox::valueChanged, waterfallDip, &QDoubleSpinBox::setValue);
    connect(m_dipLevel, &QDoubleSpinBox::valueChanged, this, &BondWorkspace::refreshSpectralSection);
    m_piLevel->setObjectName("BondCarbonPiLevel");
    m_showPi = new QCheckBox(tr("蓝 · 285/292 / %"));
    m_showPi->setObjectName("BondCarbonShowPi");
    m_showPi->setChecked(true);
    carbonLevels->addRow(tr("橙 · 302 谷深 / %"), m_dipLevel);
    carbonLevels->addRow(m_showPi, m_piLevel);
    auto *focusDip = new QPushButton(tr("按 302 eV 谱谷聚焦 X 范围"));
    focusDip->setObjectName("BondFocusCarbonDip");
    carbonLevels->addRow(focusDip);
    connect(focusDip, &QPushButton::clicked, this, &BondWorkspace::focusCarbonDip);
    connect(m_showPi, &QCheckBox::toggled, m_piLevel, &QWidget::setEnabled);
    surfaceFields->addRow(m_carbonLevels);
    m_surface = new BondFigures;
    m_surface->setObjectName("BondIsosurface");
    m_surface->setMesh({}, {}, {}, {});
    surfaceFields->addRow(m_surface->createMeshControls("BondModel"));
    surfaceFields->addRow(m_buildSurface);
    figureControls->addWidget(surfaceControls);
    m_figures->addTab(m_surface, tr("三维等值面"));
    auto referenceControls = new QWidget;
    m_referencePage = createReferenceMaps(referenceControls);
    figureControls->addWidget(referenceControls);
    m_figures->addTab(m_referencePage, tr("参考谱拟合四联图"));
    connect(m_figures, &QTabWidget::currentChanged, figureControls, &QStackedWidget::setCurrentIndex);
    connect(m_figures, &QTabWidget::currentChanged, this, [this] { syncViewControls(); });
    figureLayout->addWidget(WorkflowUi::analysisSplit("BondResultsSplitter", resultControls, m_figures), 1);
    m_tabs->addTab(voxelPage, tr("4 四维结果与体素谱"));
    m_tabs->addTab(figurePage, tr("5 三维结果分析"));
    m_stepHint = infoLabel();
    m_stepHint->setObjectName("BondStepHint");
    auto footer = new QHBoxLayout;
    footer->setObjectName("BondStepActions");
    m_status = infoLabel();
    m_status->setObjectName("BondStatus");
    m_progress = new QProgressBar;
    m_progress->setMaximumWidth(140);
    m_progress->hide();
    m_cancel = WorkflowUi::button("square", tr("取消计算"), UiTheme::Tone::Stop);
    m_cancel->hide();
    m_previous = WorkflowUi::button("chevron-left", tr("上一步"));
    m_previous->setObjectName("PreviousBondStep");
    footer->addWidget(m_previous);
    footer->addStretch(1);
    footer->addWidget(m_progress);
    footer->addWidget(m_cancel);
    footer->addWidget(m_volumeSaveTools);
    footer->addWidget(m_checkInputs);
    footer->addWidget(m_nextAfterSpatial);
    footer->addWidget(m_run);
    footer->addWidget(m_toFigures);
    root->addLayout(footer);
    root->addWidget(m_stepHint);
    root->addWidget(m_volumeFileStatus);
    root->addWidget(m_status);

    connect(import, &QPushButton::clicked, this, [this] {
        auto path = QFileDialog::getOpenFileName(this, tr("载入已有方案"),
                                                 WorkspacePaths::directory(Workflow::Ixs, Kind::Config),
                                                 "JSON (*.json)");
        if (!path.isEmpty())
            importConfiguration(path);
    });
    connect(saveConfig, &QPushButton::clicked, this, [this] {
        const auto path = SavePaths::saveConfigDialog(this, Workflow::Ixs, m_sample->text(),
                                                   tr("保存当前配置"), "ixs.config.json", "JSON (*.json)",
                                                   "bond.config.json");
        if (!path.isEmpty())
            saveConfiguration(path);
    });
    connect(reopen, &QPushButton::clicked, this, [this] {
        const auto last = m_lastSavedResults.value("volume").toString();
        auto path = QFileDialog::getOpenFileName(this, tr("选择 XRI 四维体素结果"),
                                                 last.isEmpty() ? SavePaths::directory(Workflow::Ixs, Kind::Result)
                                                                : last, volumes);
        if (!path.isEmpty())
            openVolume(path);
    });
    connect(m_checkInputs, &QPushButton::clicked, this, &BondWorkspace::validateInputs);
    connect(m_run, &QPushButton::clicked, this, &BondWorkspace::binCrystals);
    connect(m_toFigures, &QPushButton::clicked, this, [this] { selectStage(Results); });
    connect(m_previous, &QPushButton::clicked, this, [this] { selectStage(Stage(m_tabs->currentIndex() - 1)); });
    connect(m_cancel, &QPushButton::clicked, this, [this] {
        m_stop.store(true);
        status(tr("正在取消…"));
    });
    connect(m_spatialTable, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        if (item->column() == crystalChoiceColumn)
            updateBinEstimate();
    });
    connect(m_crystalChoice, &QComboBox::currentIndexChanged, this, &BondWorkspace::selectCrystal);
    connect(m_loss, &QCheckBox::toggled, this, [this] { changeEnergyUnits(); });
    connect(m_analyzer, &QDoubleSpinBox::valueChanged, this, [this] { changeEnergyUnits(); });
    connect(m_channel, &QSpinBox::valueChanged, this, [this] {
        if (m_refreshing)
            return;
        syncViewControls();
        refreshVoxel(false);
        if (hasVolume() && !m_spectralMean)
            m_point->setValue(displayedEnergy(m_volume.axes[0][m_channel->value()]));
    });
    connect(m_tabs, &QTabWidget::currentChanged, this, [this] {
        syncViewControls();
        refreshWorkflow();
        refreshSpectralSection();
        if (m_tabs->currentIndex() == Results && m_mapPending)
            refreshMap();
    });
    connect(m_plots, &QTabWidget::currentChanged, this, [this] {
        syncViewControls();
        refreshSpectralSection();
    });
    connect(m_spectralStyle, &QComboBox::currentIndexChanged, this, [this] {
        syncViewControls();
        refreshSpectralSection();
    });
    for (auto pos : {m_x, m_y, m_z})
        connect(pos, &QSpinBox::valueChanged, this, [this, pos] { refreshVoxel(pos != m_x, pos == m_z); });
    connect(m_slice, &ScientificPlot::profilePointPicked, this, [this](QPoint p) {
        const QSignalBlocker blockX(m_x), blockY(m_y);
        m_x->setValue(p.y());
        m_y->setValue(p.x());
        refreshVoxel(true, false);
    });
    connect(m_applyProcessing, &QPushButton::clicked, this, &BondWorkspace::applySpectralProcessing);
    connect(m_dataSource, &QComboBox::currentIndexChanged, this, [this] {
        refreshVoxel();
        refreshMap();
    });
    connect(m_mode, &QComboBox::currentIndexChanged, this, [this] {
        syncViewControls();
        refreshMap();
    });
    for (auto e : {m_point, m_ea, m_eb, m_integralLo, m_integralHi})
        connect(e, &QDoubleSpinBox::valueChanged, this, [this] { refreshMap(); });
    for (auto *channel : {m_offChannel, m_onChannel})
        connect(channel, &QSpinBox::valueChanged, this, &BondWorkspace::refreshMap);
    connect(m_concentrationFloor, &QDoubleSpinBox::valueChanged, this, &BondWorkspace::refreshMap);
    m_concentrationTimer.setSingleShot(true);
    m_concentrationTimer.setInterval(80);
    connect(&m_concentrationTimer, &QTimer::timeout, this, &BondWorkspace::calculateConcentration);
    for (auto z : {m_firstZ, m_countZ, m_strideZ})
        connect(z, &QSpinBox::valueChanged, this, [this] { refreshMontage(); });
    connect(m_buildSurface, &QPushButton::clicked, this, &BondWorkspace::buildSurfaces);
    const auto invalidateCarbonSurface = [this] {
        if (m_mode->currentIndex() == CarbonContrast && !m_field.isEmpty()) {
            m_surface->setMesh({}, {}, {}, {});
            status(tr("碳 K 边等值面设置已更改，请点击「生成等值面」。"));
        }
    };
    connect(m_dipLevel, &QDoubleSpinBox::valueChanged, this, invalidateCarbonSurface);
    connect(m_piLevel, &QDoubleSpinBox::valueChanged, this, invalidateCarbonSurface);
    connect(m_showPi, &QCheckBox::toggled, this, invalidateCarbonSurface);
    m_level2->hide();
    connect(m_secondSurface, &QCheckBox::toggled, m_level2, &QDoubleSpinBox::setVisible);
    connect(&m_watcher, &QFutureWatcher<Work>::finished, this, [this] {
        auto result = m_watcher.result();
        setBusy(false);
        m_cancel->hide();
        m_progress->hide();
        const auto pending = std::exchange(m_pendingRoi, {});
        if (result.concentrationJob && m_mode->currentIndex() == Concentration) {
            if (result.concentration)
                showConcentration(std::move(*result.concentration), result.concentrationMs);
            else
                m_mapInfo->setText(result.error);
        }
        if (result.inputs) {
            m_checkedInputs = std::move(result.inputs);
            showValidation(m_checkedInputs->validation);
        }
        if (!result.error.isEmpty()) {
            if (m_openingProjectVolume) {
                m_openingProjectVolume = false;
                status(tr("项目的四维结果无法载入：%1").arg(result.error));
                refreshWorkflow();
                return;
            }
            if (!pending.second.isEmpty())
                useRoiDraft(pending.first, pending.second);
            status(result.error, true);
            return;
        }
        if (result.spatial) {
            m_spatial = std::move(result.spatial);
            showGeometry();
            selectStage(Calibrate);
        }
        if (result.direct || result.volume || result.savedVolume) {
            m_volumePendingSave = result.direct && result.resultPath.isEmpty();
            if (!result.resultPath.isEmpty())
                m_lastSavedResults["volume"] = QFileInfo(result.resultPath).absoluteFilePath();
            if (result.savedVolume)
                m_output->setText(result.resultPath);
            m_volumeFileStatus->setText(m_volumePendingSave ? tr("逐晶体分箱已完成，尚未保存。")
                                                            : tr("结果文件：%1").arg(QDir::toNativeSeparators(result.resultPath)));
        }
        if (result.direct) {
            installDirect(std::move(result.direct));
        } else if (result.volume) {
            m_direct.reset();
            m_spectralMean.reset();
            {
                const QSignalBlocker block(m_crystalChoice);
                m_crystalChoice->clear();
            }
            installVolume(std::move(*result.volume));
        }
        if (result.savedVolume || result.direct || result.volume)
            syncViewControls();
        refreshWorkflow();
        if (result.processed || result.meanProcessing) {
            if (result.processed)
                m_processed = std::move(*result.processed);
            if (result.meanProcessing)
                m_meanProcessing = std::move(result.meanProcessing);
            m_normalized = result.normalized;
            m_subtracted = result.subtracted;
            {
                const QSignalBlocker block(m_dataSource);
                if (m_dataSource->count() == 1)
                    m_dataSource->addItem(result.processingMethod);
                else
                    m_dataSource->setItemText(1, result.processingMethod);
                m_dataSource->setCurrentIndex(1);
            }
            refreshVoxel();
            refreshMap();
        }
        if (result.referenceSlice)
            showReferenceMaps(*result.referenceSlice);
        if (result.surfaces)
            m_surface->setMesh(spatialAxes(), (*result.surfaces)[0], (*result.surfaces)[1],
                               result.meshCaption, result.surfaceColors);
        status(result.message);
        if (m_openingProjectVolume && (result.direct || result.volume || hasVolume())) {
            m_openingProjectVolume = false;
            try {
                restoreVolumeView();
            } catch (const std::exception &error) {
                status(tr("已载入四维结果，部分显示参数无法恢复：%1").arg(QString::fromUtf8(error.what())));
            }
        }
        if (result.carbonModel && m_direct && hasVolume())
            showCarbonModel();
        else if (!result.waterfall.isEmpty() && m_direct && hasVolume())
            openDiamondWaterfall(result.waterfall);
        if (!pending.second.isEmpty())
            useRoiDraft(pending.first, pending.second);
    });
    auto initial = ImagingInputUi::defaultConfiguration(false);
    auto input = initial.value("input").toObject();
    if (!sample.isEmpty() && HdfFile::formatFromFileName(sample) != ScanFormat::Scan)
        input["sample_nxs"] = QFileInfo(sample).absoluteFilePath();
    initial["input"] = input;
    applyConfiguration(initial);
    syncViewControls();
}

void BondWorkspace::createCalibrationInputs(QVBoxLayout *left, QVBoxLayout *right) {
    const auto field = [this](QFormLayout *form, const QString &name, const QString &label) {
        auto *edit = new QLineEdit;
        edit->setObjectName(name);
        form->addRow(label, edit);
        connect(edit, &QLineEdit::textChanged, this, &BondWorkspace::invalidateGeometry);
        return edit;
    };
    const auto chooser = [this](QFormLayout *form, QWidget *label, QLineEdit *edit,
                                const QString &title, const QString &filter) {
        auto *row = new QWidget;
        auto *columns = new QHBoxLayout(row);
        columns->setContentsMargins(0, 0, 0, 0);
        columns->addWidget(edit, 1);
        auto *browse = WorkflowUi::button("folder-open", tr("浏览…"));
        columns->addWidget(browse);
        form->addRow(label, row);
        connect(browse, &QPushButton::clicked, this, [this, edit, title, filter] {
            const auto path = filter.isEmpty()
                                  ? WorkflowUi::selectSource(this, m_availableFiles, edit->text(), title)
                                  : QFileDialog::getOpenFileName(this, title, edit->text(), filter);
            if (!path.isEmpty())
                edit->setText(path);
        });
    };

    // 卡片 A：几何来源。参考扫描文件在三种模式下都留在原位，只有参考模式要求它非空。
    auto *sourceCard = new QGroupBox(tr("几何来源"));
    auto *sourceLayout = new QVBoxLayout(sourceCard);
    WorkflowUi::compact(sourceLayout);
    auto *sourceForm = new QFormLayout;
    sourceForm->setContentsMargins(0, 0, 0, 0);
    sourceLayout->addLayout(sourceForm);
    m_geometrySource = new QComboBox;
    m_geometrySource->setObjectName("BondGeometrySource");
    m_geometrySource->addItem(tr("解析几何"), "analytic");
    m_geometrySource->addItem(tr("几何参考扫描"), "reference");
    m_geometrySource->addItem(tr("参数表"), "table");
    sourceForm->addRow(tr("来源"), m_geometrySource);

    m_referenceFile = new QLineEdit;
    m_referenceFile->setObjectName("input.calibration_nxs");
    m_inputs["input.calibration_nxs"] = m_referenceFile;
    m_referenceFileLabel = new QLabel;
    m_referenceFileLabel->setBuddy(m_referenceFile);
    chooser(sourceForm, m_referenceFileLabel, m_referenceFile, tr("选择几何参考扫描"), {});
    connect(m_referenceFile, &QLineEdit::textChanged, this, [this] {
        refreshGeometryControls();
        invalidateGeometry();
    });

    m_geometryModeStack = new QStackedWidget;
    m_geometryModeStack->setObjectName("BondGeometryModeStack");
    sourceLayout->addWidget(m_geometryModeStack);

    auto *analytic = new QWidget;
    auto *analyticLayout = new QVBoxLayout(analytic);
    WorkflowUi::compact(analyticLayout);
    auto *analyticForm = new QFormLayout;
    analyticForm->setContentsMargins(0, 0, 0, 0);
    analyticLayout->addLayout(analyticForm);
    m_magnification = field(analyticForm, "BondMagnification", tr("放大率 M"));
    m_magnification->setToolTip(tr("分析器到探测器的距离 ÷ 样品到分析器的距离"));
    m_trajectoryAngle = field(analyticForm, "BondTrajectoryAngle", tr("方向角 α / °"));
    m_trajectoryAngle->setToolTip(tr("0° 沿行向下，90° 沿列向右，180° 沿行向上"));
    m_geometryModeStack->addWidget(analytic);

    // 薄膜自身的采集参数只在几何参考扫描分支出现。
    auto *reference = new QWidget;
    auto *referenceLayout = new QVBoxLayout(reference);
    WorkflowUi::compact(referenceLayout);
    auto *referenceForm = new QFormLayout;
    referenceForm->setContentsMargins(0, 0, 0, 0);
    referenceLayout->addLayout(referenceForm);
    const auto acquisition = [this](QFormLayout *form, const QString &name, const QString &label) {
        auto *edit = new QLineEdit;
        edit->setObjectName(name);
        edit->setProperty("fieldKind", 1);
        form->addRow(label, edit);
        m_inputs[name] = edit;
        connect(edit, &QLineEdit::textChanged, this, &BondWorkspace::invalidateInputs);
        return edit;
    };
    acquisition(referenceForm, "acquisition.calibration_exposure_s", tr("薄膜曝光 / s"));
    acquisition(referenceForm, "acquisition.foil_thickness_mm", tr("薄膜厚度 / mm"));
    m_geometryModeStack->addWidget(reference);

    auto *tableHint = infoLabel();
    tableHint->setText(tr("参数表须包含逐晶体的行、列位移斜率。"));
    m_geometryModeStack->addWidget(tableHint);
    m_qGeometry = new QLineEdit;
    m_qGeometry->setObjectName("BondQGeometry");
    connect(m_qGeometry, &QLineEdit::textChanged, this, &BondWorkspace::invalidateGeometry);
    chooser(sourceForm, new QLabel(tr("晶体几何 TSV")), m_qGeometry,
            tr("选择晶体几何 TSV"), "TSV (*.tsv *.txt)");

    // 深度原点只对相对深度的两种来源有意义。
    m_depthOrigin = new QWidget;
    auto *depthLayout = new QVBoxLayout(m_depthOrigin);
    WorkflowUi::compact(depthLayout);
    m_geometryForm = new QFormLayout;
    m_geometryForm->setContentsMargins(0, 0, 0, 0);
    depthLayout->addLayout(m_geometryForm);
    m_geometryAnchor = new QComboBox;
    m_geometryAnchor->setObjectName("BondGeometryAnchor");
    m_geometryAnchor->addItem(tr("ROI 计数质心"), "roi_centroid");
    m_geometryAnchor->addItem(tr("探测器中心"), "detector_center");
    m_geometryAnchor->addItem(tr("指定像素"), "explicit");
    m_geometryForm->addRow(tr("深度原点"), m_geometryAnchor);
    m_anchorRow = field(m_geometryForm, "BondAnchorRow", tr("锚点行 / px"));
    m_anchorColumn = field(m_geometryForm, "BondAnchorColumn", tr("锚点列 / px"));
    m_xOrigin = field(m_geometryForm, "BondXOrigin", tr("显示偏移 / mm"));
    m_xOrigin->setToolTip(tr("只平移显示坐标，不改变分箱边界。"));
    sourceLayout->addWidget(m_depthOrigin);
    right->addWidget(sourceCard);

    // 卡片 C：能量零点。
    auto *energyCard = new QGroupBox(tr("能量零点（必填）"));
    auto *energyLayout = new QVBoxLayout(energyCard);
    WorkflowUi::compact(energyLayout);
    auto *priority = infoLabel();
    priority->setText(tr("优先使用通过拟合的弹性峰。没有合格峰时，依次使用晶体几何 TSV 中的 analyzer_kev 和备用值。"));
    energyLayout->addWidget(priority);
    auto *energyForm = new QFormLayout;
    energyForm->setContentsMargins(0, 0, 0, 0);
    energyLayout->addLayout(energyForm);
    m_elasticScan = new QLineEdit;
    m_elasticScan->setObjectName("BondElasticScan");
    m_elasticScan->setPlaceholderText(tr("选择弹性峰扫描"));
    connect(m_elasticScan, &QLineEdit::textChanged, this, &BondWorkspace::invalidateGeometry);
    chooser(energyForm, new QLabel(tr("弹性峰扫描")), m_elasticScan, tr("选择弹性峰扫描"), {});
    m_defaultAnalyzer = field(energyForm, "BondDefaultAnalyzer", tr("备用分析器能量 / keV"));
    m_defaultAnalyzer->setPlaceholderText(tr("可选"));
    left->addWidget(energyCard);

    // 卡片 D：参考扫描的用途，用一个三态取代两个互斥复选框。
    m_referenceCard = new QGroupBox(tr("参考扫描校验"));
    m_referenceCard->setObjectName("BondReferenceCard");
    auto *referenceCardLayout = new QVBoxLayout(m_referenceCard);
    WorkflowUi::compact(referenceCardLayout);
    auto *referenceUseForm = new QFormLayout;
    referenceUseForm->setContentsMargins(0, 0, 0, 0);
    referenceCardLayout->addLayout(referenceUseForm);
    m_referenceUse = new QComboBox;
    m_referenceUse->setObjectName("BondReferenceUse");
    m_referenceUse->addItem(tr("不校验"), "none");
    m_referenceUse->addItem(tr("只比对"), "compare");
    m_referenceUse->addItem(tr("比对并标定 M"), "calibrate");
    referenceUseForm->addRow(tr("用途"), m_referenceUse);
    right->addWidget(m_referenceCard);

    auto *scattering = new QGroupBox(tr("散射几何"));
    auto *scatteringLayout = new QVBoxLayout(scattering);
    WorkflowUi::compact(scatteringLayout);
    auto *scatteringForm = new QFormLayout;
    scatteringForm->setContentsMargins(0, 0, 0, 0);
    scatteringLayout->addLayout(scatteringForm);
    m_modulePitch = new QLineEdit;
    m_modulePitch->setObjectName("BondModulePitch");
    scatteringForm->addRow(tr("晶体间隔 / °"), m_modulePitch);
    connect(m_modulePitch, &QLineEdit::textChanged, this, &BondWorkspace::invalidateGeometry);
    m_fwhmPixels = field(scatteringForm, "BondFwhmPixels", tr("FWHM / px"));
    m_fwhmPixels->setToolTip(tr("分析器斑点宽度；缺省时结果中的分辨率显示为未知。"));
    m_moduleTable = new QTableWidget(0, 3);
    m_moduleTable->setObjectName("BondModuleAngles");
    m_moduleTable->setHorizontalHeaderLabels({tr("模组"), tr("读回 / °"), tr("覆盖 / °")});
    m_moduleTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_moduleTable->verticalHeader()->hide();
    m_moduleTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    const auto modules = AnalyzerGeometry::modules();
    m_moduleTable->setRowCount(int(modules.size()));
    for (int row = 0; row < int(modules.size()); ++row) {
        const auto &module = modules[row];
        m_moduleTable->setItem(row, 0, new QTableWidgetItem(module));
        m_moduleTable->setItem(row, 1, new QTableWidgetItem(QStringLiteral("—")));
        auto *override = new QLineEdit;
        override->setObjectName("BondModuleAngle" + module);
        override->setPlaceholderText(tr("留空 = 用读回值"));
        m_moduleTable->setCellWidget(row, 2, override);
        m_moduleAngles[module] = override;
        connect(override, &QLineEdit::textChanged, this, &BondWorkspace::invalidateGeometry);
    }
    scatteringLayout->addWidget(m_moduleTable);
    right->addWidget(scattering);

    connect(m_geometrySource, &QComboBox::currentIndexChanged, this, [this] {
        refreshGeometryControls();
        invalidateGeometry();
    });
    connect(m_geometryAnchor, &QComboBox::currentIndexChanged, this, [this] {
        refreshGeometryControls();
        invalidateGeometry();
    });
    connect(m_referenceUse, &QComboBox::currentIndexChanged, this, [this] {
        refreshGeometryControls();
        invalidateGeometry();
    });
}

QWidget *BondWorkspace::createCalibrationPage() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    WorkflowUi::compact(layout);
    auto *settings = new QWidget;
    auto *sidebar = new QVBoxLayout(settings);
    WorkflowUi::compact(sidebar);
    m_quality = infoLabel();
    m_quality->hide();
    sidebar->addWidget(m_quality);
    auto *geometry = new QGroupBox(tr("几何标定"));
    auto *details = new QVBoxLayout(geometry);
    WorkflowUi::compact(details);

    m_geometrySummary = infoLabel();
    m_geometrySummary->setObjectName("BondGeometrySummary");
    m_geometrySummary->setText(tr("尚未标定。"));
    details->addWidget(m_geometrySummary);
    m_referenceStatus = infoLabel();
    m_referenceStatus->setObjectName("BondReferenceStatus");
    details->addWidget(m_referenceStatus);
    sidebar->addWidget(geometry);
    m_energySource = infoLabel();
    m_energySource->setObjectName("BondEnergySource");
    sidebar->addWidget(m_energySource);
    auto *monitor = new QGroupBox(tr("I0 标定"));
    auto *monitorLayout = new QVBoxLayout(monitor);
    WorkflowUi::compact(monitorLayout);
    m_monitorNormalized = new QCheckBox(tr("样品分箱使用 I0 归一"));
    m_monitorNormalized->setObjectName("BondMonitorNormalized");
    monitorLayout->addWidget(m_monitorNormalized);
    m_monitorSummary = infoLabel();
    m_monitorSummary->setObjectName("BondMonitorSummary");
    monitorLayout->addWidget(m_monitorSummary);
    sidebar->addWidget(monitor);
    sidebar->addStretch();

    auto *preview = new QWidget;
    auto *previewLayout = new QVBoxLayout(preview);
    WorkflowUi::compact(previewLayout);
    auto *split = new QSplitter(Qt::Vertical);
    split->setChildrenCollapsible(false);
    m_spatialTable = new QTableWidget(0, 13);
    m_spatialTable->setObjectName("BondSpatialCrystals");
    m_spatialTable->setHorizontalHeaderLabels({tr("晶体编号"), tr("2θ / °"), tr("零点 / keV"),
                                               tr("q / Å⁻¹"), tr("位移 / px/mm"), tr("分辨率 / mm"),
                                               tr("采用"), tr("校验"), tr("零点来源"), tr("峰位 / keV"),
                                               tr("拟合"), tr("FWHM / eV"), QStringLiteral("R²")});
    m_spatialTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_spatialTable->horizontalHeader()->moveSection(crystalChoiceColumn, 1);
    m_spatialTable->horizontalHeader()->moveSection(8, 4);
    m_spatialTable->horizontalHeader()->moveSection(10, 5);
    m_spatialTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_spatialTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_spatialTable->setAlternatingRowColors(true);
    m_spatialTable->setColumnHidden(comparisonColumn, true);
    m_spatialTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    split->addWidget(m_spatialTable);
    m_calibrationPlots = new QTabWidget;
    m_calibrationPlots->setObjectName("BondCalibrationPlots");
    const auto plot = [](const char *name) {
        auto *widget = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
        widget->setObjectName(name);
        widget->setFineGrid(true);
        return widget;
    };
    auto *fit = new QWidget;
    auto *fitLayout = new QVBoxLayout(fit);
    WorkflowUi::compact(fitLayout);
    m_fitInfo = infoLabel();
    m_fitInfo->setObjectName("BondElasticFitInfo");
    fitLayout->addWidget(m_fitInfo);
    m_elasticPeak = plot("BondElasticPeakPlot");
    fitLayout->addWidget(m_elasticPeak, 1);
    m_calibrationPlots->addTab(fit, tr("弹性峰拟合"));
    auto *i0 = new QSplitter(Qt::Horizontal);
    m_sampleI0 = plot("BondSampleI0Plot");
    m_elasticI0 = plot("BondElasticI0Plot");
    i0->addWidget(m_sampleI0);
    i0->addWidget(m_elasticI0);
    m_calibrationPlots->addTab(i0, tr("I0 监测"));
    m_diagnostics = new QPlainTextEdit;
    m_diagnostics->setObjectName("BondDiagnostics");
    m_diagnostics->setReadOnly(true);
    m_calibrationPlots->addTab(m_diagnostics, tr("输入校验"));
    split->addWidget(m_calibrationPlots);
    split->setSizes({310, 370});
    previewLayout->addWidget(split, 1);
    connect(m_spatialTable, &QTableWidget::currentCellChanged, this, &BondWorkspace::showElasticFit);
    m_spatialStatus = infoLabel();
    m_spatialStatus->hide();
    previewLayout->addWidget(m_spatialStatus);
    auto *splitter = WorkflowUi::analysisSplit("BondGeometrySplitter", settings, preview);
    splitter->setSizes({320, 860});
    layout->addWidget(splitter, 1);

    m_nextAfterSpatial = WorkflowUi::button("chevron-right", tr("下一步"));
    m_nextAfterSpatial->setObjectName("ContinueBondGeometry");
    connect(m_nextAfterSpatial, &QPushButton::clicked, this, [this] { selectStage(Bin); });
    return page;
}

void BondWorkspace::refreshGeometryControls() {
    const auto source = m_geometrySource->currentData().toString();
    const bool reference = source == "reference";
    m_geometryModeStack->setCurrentIndex(reference ? 1 : source == "analytic" ? 0 : 2);
    const bool analytic = source == "analytic";
    if (!analytic && m_referenceUse->currentData() == "calibrate") {
        const QSignalBlocker block(m_referenceUse);
        m_referenceUse->setCurrentIndex(m_referenceUse->findData("compare"));
    }
    const bool needsFile = reference || m_referenceUse->currentData() == "calibrate";
    m_referenceFileLabel->setText(needsFile ? tr("几何参考扫描（必填）") : tr("几何参考扫描（可选）"));
    m_qGeometry->setPlaceholderText(source == "table" ? tr("必填") : tr("可选"));
    m_depthOrigin->setVisible(!reference);
    const bool explicitAnchor = !reference && m_geometryAnchor->currentData().toString() == "explicit";
    m_geometryForm->setRowVisible(m_anchorRow, explicitAnchor);
    m_geometryForm->setRowVisible(m_anchorColumn, explicitAnchor);
    m_referenceCard->setTitle(reference ? tr("解析几何比对") : tr("参考扫描校验"));
    if (auto *items = qobject_cast<QStandardItemModel *>(m_referenceUse->model()))
        if (auto *item = items->item(2))
            item->setEnabled(analytic);
}

QWidget *BondWorkspace::createBinPage() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    WorkflowUi::compact(layout);
    auto *settings = new QWidget;
    auto *sidebar = new QVBoxLayout(settings);
    WorkflowUi::compact(sidebar);
    auto *form = controlForm();
    form->setHorizontalSpacing(6);
    form->setVerticalSpacing(4);
    m_xStep = new QLineEdit;
    m_xStep->setObjectName("BondXStep");
    m_xStep->setPlaceholderText(tr("自动"));
    form->addRow(tr("X 分箱间距 / mm"), m_xStep);
    connect(m_xStep, &QLineEdit::editingFinished, this, &BondWorkspace::updateBinEstimate);
    auto *normalize = new QCheckBox(tr("I0 归一"));
    normalize->setObjectName("BondBinMonitorNormalized");
    connect(m_monitorNormalized, &QCheckBox::toggled, normalize, &QCheckBox::setChecked);
    connect(normalize, &QCheckBox::toggled, m_monitorNormalized, &QCheckBox::setChecked);
    form->addRow(normalize);
    sidebar->addLayout(form);
    auto *advanced = new QWidget;
    auto *advancedForm = controlForm(advanced);
    m_threads = ImagingInputUi::computeThreads();
    advancedForm->addRow(tr("计算线程"), m_threads);
    sidebar->addWidget(WorkflowUi::disclosure(tr("高级"), advanced));
    m_channelStatus = infoLabel();
    m_channelStatus->setObjectName("BondBinMemory");
    m_channelStatus->hide();
    sidebar->addWidget(m_channelStatus);
    sidebar->addStretch();
    m_channelTable = new QTableWidget(0, 4);
    m_channelTable->setObjectName("BondChannelInputs");
    m_channelTable->setHorizontalHeaderLabels({tr("能量通道 / keV"), tr("计数"), tr("采集时间 / s"), tr("覆盖")});
    m_channelTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_channelTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(WorkflowUi::analysisSplit("BondBinSplitter", settings, m_channelTable), 1);
    m_run = WorkflowUi::button("play", tr("开始分箱"), UiTheme::Tone::Ready);
    m_run->setObjectName("BinBondCrystals");
    return page;
}

BondWorkspace::~BondWorkspace() {
    m_stop.store(true);
    m_watcher.waitForFinished();
    m_ioThread.quit();
    m_ioThread.wait();
}

bool BondWorkspace::isBusy() const {
    return m_busy || m_concentrationTimer.isActive();
}

QString BondWorkspace::statusText() const {
    return m_status->text();
}

void BondWorkspace::useGlobalStatus() {
    m_status->hide();
}

void BondWorkspace::selectStage(Stage stage) {
    m_tabs->setCurrentIndex(stage);
}

void BondWorkspace::refreshWorkflow() {
    const int step = m_tabs->currentIndex();
    const bool zeroSupplied = !m_elasticScan->text().trimmed().isEmpty() || !m_qGeometry->text().trimmed().isEmpty() ||
                              m_defaultAnalyzer->text().toDouble() > 0.;
    const bool geometryReady = bool(m_spatial) && !selectedGeometry().isEmpty();
    m_previous->setVisible(step > Inputs);
    m_previous->setEnabled(!m_busy && step > Inputs);
    m_checkInputs->setVisible(step == Inputs);
    m_checkInputs->setEnabled(!m_busy && zeroSupplied);
    m_nextAfterSpatial->setVisible(step == Calibrate && geometryReady);
    m_nextAfterSpatial->setEnabled(!m_busy && geometryReady);
    m_toFigures->setVisible(step == Volume);
    m_toFigures->setEnabled(!m_busy && hasVolume());
    m_run->setVisible(step == Bin);
    m_run->setEnabled(!m_busy && geometryReady);
    m_applyProcessing->setEnabled(!m_busy && hasVolume() &&
                                 (!m_spectralMean || !m_spectralMean->energyEv().isEmpty()));
    m_crystalControls->setEnabled(!m_busy);
    const bool mapReady = m_mode->currentIndex() != Concentration ||
                          m_volume.diagnostics.value("concentration").toObject().value("valid_voxels").toInteger() > 0;
    m_buildSurface->setEnabled(hasVolume() && !m_field.isEmpty() && mapReady);
    m_fitReference->setEnabled(hasVolume() && !m_spectralMean && (!m_direct || m_referenceAnalyzer->value() > 0.));

    QString hint;
    if (step == Inputs && !zeroSupplied)
        hint = tr("请设置能量零点。选择弹性峰扫描、提供含能量的晶体几何 TSV，或填写备用分析器能量。");
    else if (step == Inputs && m_referenceUse->currentData() == "calibrate" && m_referenceFile->text().trimmed().isEmpty())
        hint = tr("标定 M 需要选择几何参考扫描。");
    else if ((step == Calibrate || step == Bin) && !m_spatial)
        hint = tr("请先在第 1 步校验数据并完成标定。");
    else if ((step == Calibrate || step == Bin) && !geometryReady)
        hint = tr("请至少采用一个具有有效能量零点的晶体。");
    else if (step >= Volume && !hasVolume())
        hint = tr("请先完成逐晶体分箱，或打开已有结果。");
    m_stepHint->setText(hint);
    m_stepHint->setVisible(!hint.isEmpty());
}

void BondWorkspace::syncViewControls() {
    const int step = m_tabs->currentIndex();
    const bool voxel = m_plots->currentIndex() == 0;
    const int mode = m_mode->currentIndex();
    const auto referenceIndex = m_figures->indexOf(m_referencePage);
    m_figures->setTabEnabled(referenceIndex, !m_spectralMean);
    m_figures->setTabToolTip(referenceIndex, m_spectralMean ? tr("请先选择单晶体。") : QString{});
    if (auto *items = qobject_cast<QStandardItemModel *>(m_mode->model())) {
        items->item(Concentration)->setEnabled(!m_spectralMean);
        items->item(CarbonContrast)->setEnabled(bool(m_direct));
    }
    const bool referenceMaps = m_figures->currentWidget() == m_referencePage;
    m_mapControls->setVisible(!referenceMaps);
    const bool showViewTools = hasVolume() && (step == Volume || (step == Results && !referenceMaps));
    m_configTools->setVisible(step == Inputs || step == Volume);
    auto viewLayout = step == Volume ? m_voxelControlsLayout : step == Results ? m_resultControlsLayout : nullptr;
    if (viewLayout && viewLayout->indexOf(m_viewBar) < 0)
        viewLayout->insertWidget(0, m_viewBar);
    m_channelControls->setVisible(step == Volume && voxel);
    m_singleEnergy->setVisible(mode == SingleEnergy);
    m_viewBar->setVisible(showViewTools);
    const bool carbon = mode == CarbonContrast;
    const bool energyMode = mode != Concentration && !carbon;
    m_viewFields->setRowVisible(m_crystalControls, bool(m_direct));
    m_viewFields->setRowVisible(m_dataSource, step == Volume || energyMode);
    m_energyControls->setVisible(!m_spectralMean && (step == Volume || energyMode));
    m_energyRange->setVisible(hasVolume() && energyMode);
    m_carbonControls->setVisible(carbon);
    m_carbonLevels->setVisible(carbon);
    m_standardLevels->setVisible(!carbon);
    m_dualEnergy->setVisible(mode == EnergyDifference);
    m_integralBounds->setVisible(mode == IntervalIntegral);
    m_concentrationControls->setVisible(mode == Concentration);
    m_xControl->setVisible(voxel);
    m_voxelInfo->setVisible(voxel && hasVolume());
    m_volumeQuality->setVisible(hasVolume() && (voxel || !m_spectralMean));
    m_spectralStyleControl->setVisible(!voxel);
    m_waterfallRange->setVisible(!voxel && hasVolume() && m_spectralStyle->currentIndex() == 1);
    m_diamondFill->setVisible(bool(m_direct));
    m_volumeSaveTools->setVisible(step == Volume && m_volumePendingSave);
    m_volumeFileStatus->setVisible((step == Volume || step == Results) && !m_volumeFileStatus->text().isEmpty());
    if (hasVolume() && m_channel->value() < m_volume.axes[0].size()) {
        const double incident = m_volume.axes[0][m_channel->value()];
        m_selectedEnergy->setText(
            tr("%1 %2").arg(compact(displayedEnergy(incident)),
                            m_transfer ? QStringLiteral("eV") : QStringLiteral("keV")));
    }
}

void BondWorkspace::invalidateInputs() {
    QFile roi(m_roi->text().trimmed());
    m_roiBytes = !roi.fileName().isEmpty() && roi.open(QIODevice::ReadOnly) ? roi.readAll() : QByteArray{};
    const int step = m_tabs->currentIndex();
    if (step >= Calibrate && step <= Bin)
        selectStage(Inputs);
    m_checkedInputs.reset();
    for (int row = 0; row < m_moduleTable->rowCount(); ++row) {
        m_moduleTable->item(row, 1)->setText(QStringLiteral("—"));
        m_moduleTable->item(row, 1)->setToolTip({});
    }
    invalidateGeometry();
    m_quality->hide();
    m_diagnostics->clear();
}

void BondWorkspace::invalidateGeometry() {
    m_spatial.reset();
    showGeometry();
    showChannelSummary();
    refreshWorkflow();
}

void BondWorkspace::useRoiDraft(const QString &file, const QString &path) {
    if (QFileInfo(m_sample->text().trimmed()).canonicalFilePath() != file)
        return;
    if (isBusy()) {
        m_pendingRoi = {file, path};
        return;
    }
    QFile roi(path);
    if (!roi.open(QIODevice::ReadOnly))
        return;
    if (m_roi->text() != path)
        m_roi->setText(path);
    else if (roi.readAll() != m_roiBytes)
        invalidateInputs();
}

void BondWorkspace::status(const QString &text, bool error) {
    const auto tone = error ? UiTheme::Tone::Error
                      : !m_busy ? UiTheme::Tone::Neutral
                      : m_stop.load() ? UiTheme::Tone::Stop : UiTheme::Tone::Ready;
    UiTheme::setStatus(m_status, text, tone);
    emit statusChanged(text);
    if (error && !m_stop.load())
        showAlert(this, QMessageBox::Critical, tr("IXS 衬度分析失败"), text);
}

void BondWorkspace::launch(const QString &message, std::function<Work()> fn, bool io) {
    m_stop.store(false);
    setBusy(true);
    m_cancel->show();
    m_progress->setRange(0, 0);
    m_progress->show();
    status(message);
    auto work = [fn = std::move(fn)] {
        try {
            return fn();
        } catch (const std::bad_alloc &) {
            Work result;
            result.error = tr("可用内存不足，计算已停止。");
            return result;
        } catch (const std::exception &error) {
            Work result;
            result.error = QString::fromUtf8(error.what());
            return result;
        }
    };
    if (io) {
        auto promise = std::make_shared<QPromise<Work>>();
        promise->start();
        m_watcher.setFuture(promise->future());
        QMetaObject::invokeMethod(m_ioWorker, [promise, work = std::move(work)] {
            promise->addResult(work());
            promise->finish();
        }, Qt::QueuedConnection);
    } else {
        m_watcher.setFuture(QtConcurrent::run(std::move(work)));
    }
}

void BondWorkspace::setBusy(bool busy) {
    m_busy = busy;
    for (int i = 0; i < m_tabs->count(); ++i)
        m_tabs->widget(i)->setEnabled(!busy);
    m_configTools->setEnabled(!busy);
    m_viewBar->setEnabled(!busy);
    m_volumeSaveTools->setEnabled(!busy);
    refreshWorkflow();
}

bool BondWorkspace::importConfiguration(const QString &path) {
    if (isBusy())
        return false;
    try {
        QString output;
        const auto config = Imaging::loadConfig(path, &output);
        applyConfiguration(config);
        m_lastSavedResults = ConfigDoc::resultPaths(config, QFileInfo(path).absolutePath());
        // TODO(v0.7): remove the pre-v1 manual output field fallback after old IXS configurations are migrated.
        if (!m_lastSavedResults.contains("volume") && QFileInfo(output).isFile())
            m_lastSavedResults["volume"] = output;
        status(tr("已载入方案，请核对文件和曝光。"));
        return true;
    } catch (const std::exception &error) {
        status(QString::fromUtf8(error.what()), true);
        return false;
    }
}

QJsonObject BondWorkspace::savedConfiguration(bool validate) const {
        auto config = configuration(validate);
        if (m_spatial) {
            const auto selected = selectedGeometry();
            auto roi = config["roi"].toObject();
            auto excluded = roi["excluded_ids"].toArray();
            for (const auto &item : m_spatial->inputs.validation.rois) {
                const auto hasKey = [&](const auto &crystals) {
                    return std::any_of(crystals.cbegin(), crystals.cend(),
                                       [&](const auto &crystal) { return crystal.key == item.key; });
                };
                if (hasKey(m_spatial->crystals) && !hasKey(selected) && !excluded.contains(item.id))
                    excluded.append(item.id);
            }
            roi["excluded_ids"] = excluded;
            config["roi"] = roi;
        }
        config["last_saved_results"] = m_lastSavedResults;
        return config;
}

QJsonObject BondWorkspace::sampleState() const { return savedConfiguration(false); }

bool BondWorkspace::saveConfiguration(const QString &path) {
    try {
        ConfigDoc::save(path, ConfigDoc::Type::IxsConfig, savedConfiguration(true));
        status(tr("配置已保存到 %1").arg(path));
        return true;
    } catch (const std::exception &error) {
        status(QString::fromUtf8(error.what()), true);
        return false;
    }
}

void BondWorkspace::refreshOutputDestination() {
    const auto folder = WorkspacePaths::directory(Workflow::Ixs, Kind::Result);
    m_output->setVisible(folder.isEmpty());
    m_chooseOutput->setVisible(folder.isEmpty());
    m_saveVolume->setToolTip(QDir::toNativeSeparators(folder));
}

void BondWorkspace::applyConfiguration(const QJsonObject &config) {
    if (isBusy())
        return;
    m_base = config;
    m_lastSavedResults = config.value("last_saved_results").toObject();
    for (auto it = m_inputs.cbegin(); it != m_inputs.cend(); ++it) {
        const auto keys = it.key().split('.');
        const QSignalBlocker block(it.value());
        ImagingInputUi::write(it.value(), config.value(keys[0]).toObject().value(keys[1]));
    }
    const auto direct = config.value("direct").toObject();
    const auto analytic = direct.value("analytic").toObject();
    const auto setNumber = [](QLineEdit *edit, const QJsonValue &value, const QString &fallback = {}) {
        const QSignalBlocker block(edit);
        edit->setText(value.isDouble() ? QString::number(value.toDouble(), 'g', 17) : fallback);
    };
    const auto select = [](QComboBox *combo, const QJsonValue &value) {
        const QSignalBlocker block(combo);
        combo->setCurrentIndex(std::max(0, combo->findData(value.toString())));
    };
    setNumber(m_xStep, config.value("grid").toObject().value("x_step_mm"));
    ImagingInputUi::write(m_threads, config["runtime"].toObject().value("threads"));
    setNumber(m_defaultAnalyzer, direct["analyzer_kev"]);
    setNumber(m_modulePitch, direct["module_pitch_degrees"],
              QString::number(AnalyzerGeometry::defaultPitchDegrees));
    const auto moduleAngles = direct["module_angles_deg"].toObject();
    for (auto it = m_moduleAngles.cbegin(); it != m_moduleAngles.cend(); ++it)
        setNumber(it.value(), moduleAngles[it.key()]);
    setNumber(m_magnification, analytic["magnification"], "1");
    setNumber(m_trajectoryAngle, analytic["trajectory_angle_deg"], "0");
    setNumber(m_anchorRow, analytic["row_at_x0"]);
    setNumber(m_anchorColumn, analytic["col_at_x0"]);
    setNumber(m_xOrigin, analytic["x_origin_mm"], "0");
    setNumber(m_fwhmPixels, analytic["fwhm_px"]);
    select(m_geometrySource, direct["geometry_source"]);
    select(m_geometryAnchor, analytic["anchor"]);
    {
        const QSignalBlocker table(m_qGeometry), elastic(m_elasticScan), use(m_referenceUse);
        m_qGeometry->setText(direct["geometry_table"].toString(direct["q_geometry"].toString()));
        m_elasticScan->setText(direct["elastic_scan_nxs"].toString());
        m_monitorNormalized->setChecked(direct["monitor_normalized"].toBool(true));
        const bool fitMagnification = analytic["fit_magnification"].toBool();
        const bool validateReference = direct["validate_against_reference"].toBool(true);
        select(m_referenceUse, fitMagnification ? "calibrate" : validateReference ? "compare" : "none");
    }
    refreshGeometryControls();
    const auto folder = config.value("runtime").toObject().value("output_dir").toString();
    const auto sample = QFileInfo(m_sample->text()).completeBaseName();
    m_output->setText(folder.isEmpty() ? QString{} : QDir(folder).filePath(sample + "_bond.h5"));
    invalidateInputs();
}

QJsonObject BondWorkspace::configuration(bool validate) const {
    auto c = m_base;
    if (hasVolume() && m_mode->currentIndex() == Concentration)
        c["concentration"] = QJsonObject{{"off_channel", m_offChannel->value()}, {"on_channel", m_onChannel->value()},
                                          {"floor", m_concentrationFloor->value() > 0.
                                                      ? QJsonValue(m_concentrationFloor->value()) : QJsonValue{}}};
    for (auto it = m_inputs.cbegin(); it != m_inputs.cend(); ++it) {
        const auto keys = it.key().split('.');
        auto group = c.value(keys[0]).toObject();
        group[keys[1]] = ImagingInputUi::read(it.value(), it.key());
        c[keys[0]] = group;
    }
    const auto number = [this](const QLineEdit *edit, const QString &field, const QJsonValue &fallback = {}) -> QJsonValue {
        const auto raw = edit->text().trimmed();
        if (raw.isEmpty())
            return fallback;
        bool ok = false;
        const double value = raw.toDouble(&ok);
        if (!ok || !std::isfinite(value))
            ImageUtil::fail(tr("请输入有效数值（%1）。").arg(field));
        return value;
    };
    auto direct = c["direct"].toObject();
    const auto source = m_geometrySource->currentData().toString();
    direct["analyzer_kev"] = number(m_defaultAnalyzer, tr("分析器能量"));
    direct["module_pitch_degrees"] = number(m_modulePitch, tr("晶体间隔 / °"), AnalyzerGeometry::defaultPitchDegrees);
    QJsonObject moduleAngles;
    for (auto it = m_moduleAngles.cbegin(); it != m_moduleAngles.cend(); ++it) {
        const auto value = number(it.value(), it.key());
        if (!value.isNull())
            moduleAngles[it.key()] = value;
    }
    direct["module_angles_deg"] = moduleAngles;
    direct.remove("q_geometry");
    direct["geometry_source"] = source;
    direct["geometry_table"] = m_qGeometry->text().trimmed();
    direct["elastic_scan_nxs"] = m_elasticScan->text().trimmed();
    const auto use = m_referenceUse->currentData().toString();
    direct["validate_against_reference"] = use == "compare" || use == "calibrate";
    const auto anchor = m_geometryAnchor->currentData().toString();
    auto analytic = direct["analytic"].toObject();
    analytic["fit_magnification"] = source == "analytic" && use == "calibrate";
    if (source == "analytic" || (source == "reference" && use != "none")) {
        analytic["magnification"] = number(m_magnification, tr("放大率 M"), 1.);
        analytic["trajectory_angle_deg"] = number(m_trajectoryAngle, tr("方向角 α"), 0.);
    }
    if (source != "reference") {
        analytic["anchor"] = anchor;
        analytic["row_at_x0"] = anchor == "explicit" ? number(m_anchorRow, tr("锚点行 / px")) : QJsonValue{};
        analytic["col_at_x0"] = anchor == "explicit" ? number(m_anchorColumn, tr("锚点列 / px")) : QJsonValue{};
        analytic["x_origin_mm"] = number(m_xOrigin, tr("相对深度原点 / mm"), 0.);
        analytic["fwhm_px"] = number(m_fwhmPixels, tr("FWHM / px"));
    }
    direct["analytic"] = analytic;
    c["direct"] = direct;
    auto runtime = c["runtime"].toObject();
    runtime.remove("output_dir");
    c["runtime"] = runtime;
    if (!validate)
        return binConfiguration(c);
    ImagingInputUi::withSharedCalibrationCache(c);
    return BondDirect::configuration(binConfiguration(c), QDir::currentPath());
}

QJsonObject BondWorkspace::binConfiguration(QJsonObject config) const {
    auto grid = config["grid"].toObject();
    const auto text = m_xStep->text().trimmed();
    bool ok = false;
    const double step = text.toDouble(&ok);
    if (!text.isEmpty() && (!ok || !std::isfinite(step) || step <= 0.))
        ImageUtil::fail(tr("X 分箱间距须为正数。"));
    grid["x_step_mm"] = text.isEmpty() ? QJsonValue{} : QJsonValue(step);
    config["grid"] = grid;
    auto runtime = config["runtime"].toObject();
    runtime["threads"] = ImagingInputUi::read(m_threads, "runtime.threads");
    config["runtime"] = runtime;
    auto direct = config["direct"].toObject();
    direct["monitor_normalized"] = m_monitorNormalized->isChecked();
    config["direct"] = direct;
    return config;
}

void BondWorkspace::validateInputs() {
    if (isBusy() || !m_checkInputs->isEnabled())
        return;
    invalidateInputs();
    try {
        const auto config = configuration();
        launch(tr("正在校验扫描、标定晶体几何与能量零点…"), [this, config] {
            Work out;
            out.inputs = BondImaging::prepareInputs(config, m_stop);
            try {
                out.spatial = BondImaging::prepareGeometry(*out.inputs, config, m_stop,
                    [this](const QString &text, int percent) { reportProgress(text, percent); });
                out.message = tr("标定完成。请核对能量零点、I0 和采用的晶体。");
            } catch (const std::runtime_error &error) {
                // Keep the validated module readbacks available for correcting geometry inputs.
                out.error = QString::fromUtf8(error.what());
            }
            return out;
        }, true);
    } catch (const std::exception &error) {
        status(QString::fromUtf8(error.what()), true);
    }
}

QString BondWorkspace::outputPath() const {
    const auto input = m_volume.diagnostics.value("config").toObject().value("input").toObject();
    const auto source = QFileInfo(input.value("sample_nxs").toString()).completeBaseName();
    const auto automatic = SavePaths::uniqueFile(Workflow::Ixs, Kind::Result, source, "voxels", "h5");
    if (!automatic.isEmpty())
        return QDir(SavePaths::outputRoot()).filePath(automatic);
    auto path = m_output->text().trimmed();
    if (path.isEmpty())
        return {};
    if (QFileInfo(path).suffix().isEmpty())
        path += ".h5";
    if (QFileInfo::exists(path))
        ImageUtil::fail(tr("无法写入结果，请选择尚未使用的文件名。"));
    return path;
}

void BondWorkspace::binCrystals() {
    if (isBusy() || !m_spatial || selectedGeometry().isEmpty())
        return;
    try {
        auto geometry = std::make_shared<DirectSpatial>(*m_spatial);
        geometry->config = binConfiguration(geometry->config);
        BondDirect::setGrid(*geometry, selectedGeometry());
        if (geometry->diagnostics["memory_warning"].toBool()) {
            const double gib = geometry->diagnostics["estimated_peak_bytes"].toDouble() / (1ULL << 30);
            QMessageBox warning(QMessageBox::Warning, tr("内存警告"),
                                tr("预计峰值内存约 %1 GiB。可用内存不足时，分箱可能失败。")
                                    .arg(QString::number(gib, 'f', 2)),
                                QMessageBox::NoButton, this);
            auto *back = warning.addButton(tr("返回"), QMessageBox::RejectRole);
            auto *proceed = warning.addButton(tr("继续分箱"), QMessageBox::AcceptRole);
            warning.setDefaultButton(back);
            warning.setEscapeButton(back);
            warning.exec();
            if (warning.clickedButton() != proceed)
                return;
        }
        m_direct.reset();
        m_allCarbon.reset();
        m_spectralMean.reset();
        m_volume = {};
        m_processed.clear();
        m_field.clear();
        m_volumePendingSave = false;
        m_volumeFileStatus->clear();
        launch(tr("正在逐晶体分箱…"), [this, geometry = std::move(geometry)] {
            Work out;
            const auto progress = [this](const QString &text, int percent) { reportProgress(text, percent); };
            auto counts = BondImaging::prepareCounts(geometry, m_stop, progress);
            out.direct = std::make_shared<DirectVolume>(BondImaging::build(*counts, {}, m_stop, progress));
            out.message = tr("逐晶体分箱完成。");
            return out;
        }, true);
    } catch (const std::exception &error) {
        status(QString::fromUtf8(error.what()), true);
    }
}

void BondWorkspace::saveResult() {
    if (isBusy() || !m_volumePendingSave || !m_direct)
        return;
    try {
        auto path = outputPath();
        if (path.isEmpty()) {
            const QFileInfo sample(m_sample->text());
            path = SavePaths::saveResultPath(this, Workflow::Ixs, m_sample->text(), tr("保存四维结果"), "bond.h5",
                                            volumes, sample.dir().filePath(sample.completeBaseName() + "_bond.h5"));
        }
        if (path.isEmpty())
            return;
        launch(tr("正在写入 HDF5 结果…"), [this, path] {
            Work out;
            BondImaging::saveV2(path, *m_direct, m_stop);
            out.savedVolume = true;
            out.resultPath = path;
            out.message = tr("四维结果已保存。");
            return out;
        }, true);
    } catch (const std::exception &error) {
        status(QString::fromUtf8(error.what()), true);
    }
}

void BondWorkspace::reportProgress(const QString &text, int percent) {
    QMetaObject::invokeMethod(
        this,
        [this, text, percent] {
            if (isBusy() && !m_stop.load()) {
                m_progress->setRange(0, 100);
                m_progress->setValue(percent);
                status(text);
            }
        },
        Qt::QueuedConnection);
}

void BondWorkspace::openVolume(const QString &path, bool carbonModel, const QString &waterfall) {
    if (isBusy())
        return;
    launch(tr("正在打开四维体素结果…"), [this, path, carbonModel, waterfall] {
        Work out;
        if (auto direct = BondImaging::tryLoadV2(path, m_stop)) {
            out.direct = std::make_shared<DirectVolume>(std::move(*direct));
            out.carbonModel = carbonModel;
            out.waterfall = waterfall;
            out.message = tr("已载入四维结果。");
        } else {
            out.volume = BondImaging::loadLegacyV1(path);
            out.message = tr("旧格式（联合反演）");
        }
        ImageUtil::cancel(m_stop);
        out.resultPath = path;
        return out;
    }, true);
}

void BondWorkspace::showValidation(const ImagingValidation &validation) {
    m_diagnostics->setPlainText(QString::fromUtf8(QJsonDocument(validation.report).toJson()));
    const auto &incident = validation.sample.axes[2];
    m_quality->setText(tr("样品帧 %1 · 独立能量点 %2")
                           .arg(validation.sample.monitor.size())
                           .arg(incident.size()));
    m_quality->show();
    const auto angles = QFileInfo(validation.sample.file).isFile() ? AnalyzerGeometry::readAngles(validation.sample.file)
                                                                  : QMap<QString, double>{};
    for (int row = 0; row < m_moduleTable->rowCount(); ++row) {
        auto *readback = m_moduleTable->item(row, 1);
        const auto key = m_moduleTable->item(row, 0)->text();
        readback->setText(angles.contains(key) ? QString::number(angles.value(key), 'g', 6)
                                               : QStringLiteral("—"));
        readback->setToolTip(angles.contains(key) ? tr("从样品文件读取")
                                                  : tr("样品文件没有该模组的读回值，请填写覆盖值"));
    }
    showChannelSummary();
}

void BondWorkspace::showGeometry() {
    const QSignalBlocker block(m_spatialTable);
    m_spatialTable->setRowCount(0);
    m_spatialStatus->clear();
    m_spatialStatus->hide();
    m_spatialTable->setColumnHidden(comparisonColumn, true);
    m_channelStatus->clear();
    m_channelStatus->hide();
    if (!m_spatial) {
        m_geometrySummary->setText(tr("尚未标定。"));
        m_energySource->setText(tr("能量零点：未标定"));
        m_referenceStatus->clear();
        m_fitInfo->clear();
        m_monitorSummary->clear();
        for (auto *plot : {m_elasticPeak, m_sampleI0, m_elasticI0})
            plot->setCurves({}, {});
        return;
    }
    const auto &crystals = m_spatial->crystals;
    const auto &diagnostics = m_spatial->diagnostics;
    const auto source = diagnostics["geometry_source"].toString();
    const bool absolute = source == "reference";
    const auto comparison = diagnostics["geometry_reference_comparison"].toObject();
    const auto rows = comparison["crystals"].toObject();
    const auto rejected = diagnostics["geometry_rejected"].toObject();
    const auto elasticPeaks = diagnostics["elastic_calibration"].toObject()["crystals"].toObject();
    const auto origins = diagnostics["energy_zero_source"].toObject();
    const auto display = [](double value) { return std::isfinite(value) ? compact(value) : QStringLiteral("—"); };
    const auto median = [](QVector<double> values) {
        if (values.isEmpty())
            return double(NAN);
        const auto middle = values.size() / 2;
        std::nth_element(values.begin(), values.begin() + middle, values.end());
        return values[middle];
    };
    m_spatialTable->setColumnHidden(comparisonColumn, rows.isEmpty());
    m_spatialTable->setRowCount(int(crystals.size() + rejected.size()));
    const auto checkHint = tr("检查 M、2θ 和方向角 α 的符号。");
    QVector<double> speeds, resolutions;
    for (int row = 0; row < crystals.size(); ++row) {
        const auto &g = crystals[row];
        const double speed = std::hypot(g.rowSlope, g.columnSlope);
        speeds.append(speed);
        if (std::isfinite(g.fwhmMm))
            resolutions.append(g.fwhmMm);
        const auto origin = origins[g.key].toString();
        const auto sourceName = origin == "elastic" ? tr("弹性峰") : origin == "table" ? tr("参数表")
                                : origin == "fallback" ? tr("备用值") : tr("缺失");
        const auto fit = m_spatial->elasticFits.value(g.key);
        const bool attempted = m_spatial->elasticFits.contains(g.key);
        const auto fitStatus = !attempted ? tr("未拟合") : fit.accepted ? tr("通过") : tr("未通过");
        const QStringList columns{g.key, display(g.angleDeg), display(g.analyzerKev), display(g.qInvAngstrom),
                                  display(speed), display(g.fwhmMm), {}, {}, sourceName, display(fit.centerKev),
                                  fitStatus, display(fit.fwhmEv), display(fit.rSquared)};
        for (int col = 0; col < columns.size(); ++col)
            if (col != crystalChoiceColumn && col != comparisonColumn)
                m_spatialTable->setItem(row, col, new QTableWidgetItem(columns[col]));
        m_spatialTable->item(row, 4)->setToolTip(tr("尺度 %1 mm/px").arg(display(g.mmPerPixel)));
        if (attempted && !fit.accepted) {
            auto *state = m_spatialTable->item(row, 10);
            state->setToolTip(fit.reason);
            state->setBackground(QColor("#ffe9ad"));
            state->setForeground(QColor("#472d00"));
        }
        auto *choice = new QTableWidgetItem;
        choice->setCheckState(hasEnergyZero(g) ? Qt::Checked : Qt::Unchecked);
        if (!hasEnergyZero(g)) {
            choice->setFlags(choice->flags() & ~(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled));
            choice->setToolTip(tr("缺少有效能量零点，不能参与分箱。"));
        } else if (std::isfinite(g.trajectoryRms))
            choice->setToolTip(tr("轨迹 RMS %1 像素").arg(compact(g.trajectoryRms)));
        m_spatialTable->setItem(row, crystalChoiceColumn, choice);
        if (!rows.isEmpty()) {
            const auto result = rows[g.key].toObject();
            const auto status = result["status"].toString();
            const bool available = status == "ok" || status == "mismatch";
            const auto percent = 100. * (result["ratio"].toDouble() - 1.);
            const auto deviation = (percent > 0. ? QStringLiteral("+") : QString{}) + QString::number(percent, 'f', 1);
            auto *badge = new QTableWidgetItem(available
                ? QStringLiteral("%1 (%2%)").arg(status == "ok" ? tr("一致") : tr("不一致"), deviation)
                : tr("未比对"));
            if (status == "mismatch") {
                badge->setBackground(QColor("#ffe9ad"));
                badge->setForeground(QColor("#472d00"));
                badge->setToolTip(checkHint);
            }
            m_spatialTable->setItem(row, comparisonColumn, badge);
        }
    }
    int row = int(crystals.size());
    for (auto i = rejected.constBegin(); i != rejected.constEnd(); ++i) {
        auto *name = new QTableWidgetItem(i.key());
        name->setToolTip(i.value().toString());
        m_spatialTable->setItem(row++, 0, name);
    }

    // 几何摘要取代原先每次标定都弹出的警告框。
    const auto anchor = diagnostics["anchor"].toString();
    const auto anchorIndex = m_geometryAnchor->findData(anchor);
    const auto anchorLabel = anchor == "reference_intercept" ? tr("参考扫描截距")
                             : anchorIndex >= 0 ? m_geometryAnchor->itemText(anchorIndex)
                                                : anchor;
    QStringList summary;
    summary << (absolute ? tr("x 语义：绝对（参考扫描）") : tr("x 语义：相对（锚点 %1）").arg(anchorLabel));
    const double speed = median(speeds);
    const double resolution = median(resolutions);
    if (speed > 0. && std::isfinite(speed))
        summary << tr("标尺 %1 px/mm / %2 mm/px · 分辨率 %3")
                       .arg(compact(speed), compact(1. / speed),
                            std::isfinite(resolution) ? tr("%1 mm").arg(compact(resolution))
                                                      : tr("未知（未提供 fwhm_px）"));
    else
        summary << tr("标尺：不可用");
    if (diagnostics["x_outside_reference"].toBool())
        summary << tr("⚠ ROI 投影的深度范围超出参考扫描实测范围。");
    if (comparison["status"] == "mismatch")
        summary << tr("⚠ 部分晶体的几何与参考扫描不一致。") + checkHint;
    if (comparison["status"] == "unavailable") {
        const auto detail = comparison["message"].toString();
        summary << tr("⚠ 参考比对没有可比对的晶体。") + detail;
    }
    const auto sourceLabel = diagnostics.contains("magnification_fit")
                                 ? tr("混合模式 M=%1").arg(compact(diagnostics["magnification_fit"].toObject()["median"].toDouble()))
                             : source == "analytic"
                                 ? tr("解析几何 M=%1 α=%2°")
                                       .arg(compact(diagnostics["magnification"].toDouble()),
                                            compact(diagnostics["trajectory_angle_deg"].toDouble()))
                                 : source == "reference" ? tr("几何参考扫描")
                                                         : tr("参数表");
    summary << tr("几何来源：%1").arg(sourceLabel);
    m_geometrySummary->setText(summary.join('\n'));

    int elastic = 0;
    for (auto i = elasticPeaks.constBegin(); i != elasticPeaks.constEnd(); ++i)
        elastic += i.value().toObject()["accepted"].toBool() ? 1 : 0;
    const auto analyzers = std::count_if(crystals.cbegin(), crystals.cend(), hasEnergyZero);
    QString zeros = tr("有效能量零点 %1 / %2").arg(analyzers).arg(crystals.size());
    if (!elasticPeaks.isEmpty())
        zeros += tr("\n弹性峰拟合通过 %1 / %2").arg(elastic).arg(elasticPeaks.size());
    if (analyzers < crystals.size())
        zeros += tr("\n已排除 %1 个缺少零点的晶体。").arg(crystals.size() - analyzers);
    m_energySource->setText(zeros);

    QString check = tr("校验：未进行");
    if (!rows.isEmpty()) {
        const auto status = comparison["status"].toString();
        int ok = 0;
        double low = std::numeric_limits<double>::infinity(), high = -low;
        bool signs = true;
        for (auto i = rows.constBegin(); i != rows.constEnd(); ++i) {
            const auto item = i.value().toObject();
            const auto ratio = item["ratio"].toDouble();
            ok += item["status"].toString() == "ok" ? 1 : 0;
            if (std::isfinite(ratio) && ratio > 0.) {
                low = std::min(low, ratio);
                high = std::max(high, ratio);
            }
            signs = signs && item["sign_consistent"].toBool();
        }
        check = tr("校验：%1 · %2 晶体 · 比值 %3–%4 · %5")
                    .arg(status == "ok" ? tr("一致") : status == "mismatch" ? tr("不一致") : tr("未比对"))
                    .arg(rows.size())
                    .arg(std::isfinite(low) ? compact(low) : QStringLiteral("—"),
                         std::isfinite(high) ? compact(high) : QStringLiteral("—"),
                         signs ? tr("符号一致") : tr("符号不一致"));
    }
    m_referenceStatus->setText(check);
    showMonitorCalibration();
    m_calibrationPlots->setTabVisible(0, !elasticPeaks.isEmpty());
    m_calibrationPlots->setCurrentIndex(elasticPeaks.isEmpty() ? 1 : 0);
    m_spatialTable->setCurrentCell(0, 0);
    showElasticFit(0);
    updateBinEstimate();
}

void BondWorkspace::showElasticFit(int row) {
    m_elasticPeak->setCurves({}, {});
    m_fitInfo->clear();
    if (!m_spatial || row < 0)
        return;
    if (row >= m_spatial->crystals.size()) {
        m_fitInfo->setText(m_spatialTable->item(row, 0)->toolTip());
        return;
    }
    const auto &crystal = m_spatial->crystals[row];
    const auto &scan = m_spatial->elasticScan;
    if (row >= scan.raw.size())
        return;
    const auto fit = m_spatial->elasticFits.value(crystal.key);
    const auto &signal = scan.raw[row];
    const auto used = hasEnergyZero(crystal)
        ? tr("采用零点 %1 keV（%2）").arg(compact(crystal.analyzerKev), m_spatialTable->item(row, 8)->text())
        : tr("缺少有效能量零点，不能参与分箱。");
    m_fitInfo->setText(used + QStringLiteral(" · ") +
                       (fit.accepted ? tr("拟合通过") : tr("拟合未通过 · %1").arg(fit.reason)));
    QVector<SpectrumCurve> curves{{tr("实测"), scan.energyKev, signal, QColor("#1768aa"), false,
                                   SpectrumCurve::Draw::Circles}};
    if (!fit.fitted.isEmpty())
        curves.append({tr("拟合"), scan.energyKev, fit.fitted, QColor("#cb4d20"), false, SpectrumCurve::Draw::Line});
    if (std::isfinite(fit.centerKev) && fit.centerKev >= std::min(scan.energyKev.first(), scan.energyKev.last()) &&
        fit.centerKev <= std::max(scan.energyKev.first(), scan.energyKev.last())) {
        const auto bounds = std::minmax_element(signal.cbegin(), signal.cend());
        curves.append({tr("拟合峰位"), {fit.centerKev, fit.centerKev}, {*bounds.first, *bounds.second},
                       QColor("#40546a"), true, SpectrumCurve::Draw::Line});
    }
    m_elasticPeak->setCurves(curves, tr("%1 · 弹性峰").arg(crystal.label), tr("入射能量 (keV)"),
                              scan.i0Path.isEmpty() ? tr("计数") : tr("计数 / I0"));
}

void BondWorkspace::showMonitorCalibration() {
    const auto &sample = m_spatial->inputs.validation.sample;
    const auto &scan = m_spatial->elasticScan;
    const auto reference = m_spatial->diagnostics["I0_ref"].toDouble();
    const auto range = [](const QVector<double> &readings) {
        const auto bounds = std::minmax_element(readings.cbegin(), readings.cend());
        return compact(*bounds.first) + QStringLiteral(" – ") + compact(*bounds.second);
    };
    QVector<double> frames(sample.monitor.size());
    std::iota(frames.begin(), frames.end(), 1.);
    m_sampleI0->setCurves({{tr("样品 I0"), frames, sample.monitor, QColor("#1768aa"), false, SpectrumCurve::Draw::Line},
                           {QStringLiteral("I0_ref"), {frames.first(), frames.last()}, {reference, reference},
                            QColor("#cb4d20"), true, SpectrumCurve::Draw::Line}},
                          tr("样品逐帧 I0"), tr("帧号"), QStringLiteral("I0"));
    QStringList lines{m_spatial->config["acquisition"].toObject()["monitor"].toString(),
                      tr("样品 I0 %1").arg(range(sample.monitor)),
                      tr("中位数 I0_ref = %1").arg(compact(reference))};
    const bool measured = !scan.i0Path.isEmpty();
    m_elasticI0->setVisible(measured);
    if (measured) {
        m_elasticI0->setCurves({{tr("弹性扫描 I0"), scan.energyKev, scan.i0After, QColor("#1768aa")}},
                              tr("弹性扫描 I0"), tr("入射能量 (keV)"), QStringLiteral("I0"));
        lines << tr("弹性扫描 I0 %1").arg(range(scan.i0After)) << tr("弹性峰已按逐帧 I0 归一。");
    } else if (!scan.energyKev.isEmpty()) {
        lines << tr("弹性扫描无 I0 通道，按原始计数拟合。");
    }
    m_monitorSummary->setText(lines.join('\n'));
}

QVector<CrystalGeometry> BondWorkspace::selectedGeometry() const {
    QVector<CrystalGeometry> crystals;
    if (m_spatial)
        for (qsizetype row = 0; row < m_spatial->crystals.size(); ++row) {
            const auto *choice = m_spatialTable->item(int(row), crystalChoiceColumn);
            if (choice && choice->checkState() == Qt::Checked && hasEnergyZero(m_spatial->crystals[row]))
                crystals.append(m_spatial->crystals[row]);
        }
    return crystals;
}

void BondWorkspace::updateBinEstimate() {
    const auto crystals = selectedGeometry();
    m_channelStatus->hide();
    m_spatialStatus->hide();
    if (!crystals.isEmpty())
        try {
            DirectSpatial geometry = *m_spatial;
            geometry.config = binConfiguration(geometry.config);
            BondDirect::setGrid(geometry, crystals);
            const auto peakBytes = geometry.diagnostics["estimated_peak_bytes"].toDouble();
            const auto formatSize = [](double bytes) {
                const double mib = bytes / (1ULL << 20);
                return mib >= 1024. ? QString::number(mib / 1024., 'f', 2) + QStringLiteral(" GiB")
                                    : QString::number(mib, 'f', 1) + QStringLiteral(" MiB");
            };
            m_channelStatus->setText(tr("nx=%1 · 覆盖 %2…%3 mm · 结果 %4 · 预计峰值 %5")
                                         .arg(geometry.x.size())
                                         .arg(compact(geometry.x.first()), compact(geometry.x.last()),
                                              formatSize(geometry.rateBytes), formatSize(peakBytes)));
            m_channelStatus->show();
            const auto fwhm = geometry.diagnostics["resolution_fwhm_mm_median"];
            const auto resolution = fwhm.isDouble() ? tr("分辨率 %1 mm").arg(compact(fwhm.toDouble()))
                                                   : tr("分辨率未知（未提供 fwhm_px）");
            QVector<double> pitches;
            for (const auto &crystal : crystals)
                pitches.append(crystal.mmPerPixel);
            const auto middle = pitches.size() / 2;
            std::nth_element(pitches.begin(), pitches.begin() + middle, pitches.end());
            m_spatialStatus->setText(tr("采用 %1/%2 · 中位 %3 mm/px · %4")
                                         .arg(crystals.size())
                                         .arg(m_spatial->crystals.size())
                                         .arg(compact(pitches.value(middle)), resolution));
            m_spatialStatus->show();
        } catch (const std::exception &error) {
            m_channelStatus->setText(QString::fromUtf8(error.what()));
            m_channelStatus->show();
        }
    refreshWorkflow();
}

void BondWorkspace::showChannelSummary(const DirectVolume *result) {
    m_channelTable->setRowCount(0);
    if (!result && !m_checkedInputs)
        return;
    const auto &energy = result ? result->axes[0] : m_checkedInputs->validation.sample.axes[2];
    QVector<double> seconds(energy.size(), 0.);
    QVector<bool> covered(energy.size(), true);
    QJsonArray counts;
    if (result) {
        counts = result->diagnostics["channel_counts"].toArray();
        covered = result->channelCovered;
        const auto sites = result->axes[2].size() * result->axes[3].size();
        for (qsizetype e = 0; e < energy.size(); ++e) {
            const auto start = result->dwell.cbegin() + e * sites;
            seconds[e] = std::accumulate(start, start + sites, 0.);
        }
    } else {
        const auto &dwell = m_checkedInputs->validation.sample.dwell;
        for (qsizetype i = 0; i < dwell.size(); ++i) {
            const auto e = i % energy.size();
            seconds[e] += dwell[i];
            covered[e] = covered[e] && dwell[i] > 0.;
        }
    }
    m_channelTable->setRowCount(int(energy.size()));
    for (qsizetype e = 0; e < energy.size(); ++e) {
        const QStringList values{compact(energy[e]), e < counts.size() ? compact(counts[e].toDouble()) : QString(),
                                 compact(seconds[e]), covered[e] ? tr("是") : tr("否")};
        for (int column = 0; column < values.size(); ++column)
            m_channelTable->setItem(int(e), column, new QTableWidgetItem(values[column]));
    }
}

void BondWorkspace::installDirect(std::shared_ptr<DirectVolume> volume) {
    m_direct = std::move(volume);
    m_spectralMean.reset();
    m_activeCrystal = 0;
    {
        const QSignalBlocker block(m_crystalChoice);
        QSet<QString> modules;
        m_crystalChoice->clear();
        for (const auto &crystal : m_direct->crystals) {
            m_crystalChoice->addItem(crystal.label, crystal.key);
            modules.insert(AnalyzerGeometry::moduleForCrystal(crystal.label));
        }
        for (const auto &module : AnalyzerGeometry::modules())
            if (modules.contains(module))
                m_crystalChoice->addItem(tr("%1 平均").arg(module), module);
        m_crystalChoice->addItem(tr("全晶体平均"), "all");
    }
    showChannelSummary(m_direct.get());
    try {
        installVolume(m_direct->select(0));
    } catch (const std::bad_alloc &) {
        m_volume = {};
        m_refreshing = false;
        selectStage(Volume);
        status(tr("可用内存不足，无法显示晶体预览。"), true);
    }
}

void BondWorkspace::selectCrystal(int index) {
    if (!m_direct || index < 0 || m_busy)
        return;
    m_concentrationTimer.stop();
    try {
        if (index < m_direct->crystals.size() && index != m_activeCrystal) {
            m_activeCrystal = index;
            installVolume(m_direct->select(index), true);
            return;
        }
        const auto previous = mapAxis();
        const auto reference = m_referenceKev > 0. ? std::optional<double>(m_referenceKev) : std::nullopt;
        const bool mean = index >= m_direct->crystals.size();
        if (mean != bool(m_spectralMean) && !m_transfer) {
            if (reference) {
                if (mean)
                    convertSpectralWindows({}, reference);
                else
                    convertSpectralWindows(reference, {});
            } else {
                m_background->clear();
                m_normalization->clear();
            }
        }
        if (mean) {
            const auto group = m_crystalChoice->itemData(index).toString();
            m_spectralMean.emplace(*m_direct, group == "all" ? QString{} : group);
            if (m_mode->currentIndex() == Concentration) {
                const QSignalBlocker block(m_mode);
                m_mode->setCurrentIndex(SingleEnergy);
            }
            if (m_figures->currentWidget() == m_referencePage)
                m_figures->setCurrentWidget(m_montage);
        } else {
            m_spectralMean.reset();
        }
        resetProcessing();
        configureMapEnergies(previous);
        updateSpectralWindowLabels();
        syncViewControls();
        refreshWorkflow();
        refreshVoxel();
        refreshMap();
    } catch (const std::bad_alloc &) {
        m_volume = {};
        m_refreshing = false;
        syncViewControls();
        refreshWorkflow();
        status(tr("可用内存不足，无法显示晶体预览。"), true);
        return;
    }
}

QString BondWorkspace::spectralMeanTitle() const {
    const auto label = m_crystalChoice->currentText();
    if (!m_spectralMean->includedCrystals())
        return tr("%1 · 缺少能量零点标定").arg(label);
    if (m_spectralMean->energyEv().isEmpty())
        return tr("%1 · 没有共有能损区间").arg(label);
    return tr("%1 · %2 / %3 个晶体").arg(label).arg(m_spectralMean->includedCrystals())
                                              .arg(m_spectralMean->totalCrystals());
}

QVector<double> BondWorkspace::meanSpectrumAt(qsizetype voxel, const QVector<qsizetype> &indices) const {
    if (!m_meanProcessing || m_dataSource->currentIndex() != 1)
        return m_spectralMean->spectrum(*m_direct, voxel, indices);
    auto row = m_spectralMean->spectrum(*m_direct, voxel, {}, m_meanProcessing->crystals);
    if (m_meanProcessing->mean && !m_meanProcessing->mean->apply(row))
        row.fill(NAN);
    if (indices.isEmpty())
        return row;
    QVector<double> sampled;
    sampled.reserve(indices.size());
    for (const auto index : indices)
        sampled.append(row[index]);
    return sampled;
}

QString BondWorkspace::meanIntensityLabel() const {
    if (m_meanProcessing && m_dataSource->currentIndex() == 1 && m_normalized)
        return tr("面积归一强度 (1/eV)");
    return m_volume.diagnostics["units"].toString();
}

void BondWorkspace::resetProcessing() {
    m_processed.clear();
    m_meanProcessing.reset();
    m_normalized = false;
    m_subtracted = false;
    const QSignalBlocker block(m_dataSource);
    if (m_dataSource->count() > 1)
        m_dataSource->removeItem(1);
    m_dataSource->setCurrentIndex(0);
}

void BondWorkspace::installVolume(BondVolume volume, bool keepWaterfallRange) {
    const bool keepSelection = keepWaterfallRange && hasVolume();
    const auto previous = keepSelection ? std::optional<MapAxis>(mapAxis()) : std::nullopt;
    m_refreshing = true;
    if (!keepSelection) {
        m_allCarbon.reset();
        m_diamondFill->setChecked(false);
    }
    m_spectralMean.reset();
    m_volume = std::move(volume);
    m_surface->setMeshDepthAxis(m_volume.axes[1]);
    if (!keepWaterfallRange)
        resetWaterfallRange();
    resetProcessing();
    m_background->clear();
    m_normalization->clear();
    {
        const QSignalBlocker block(m_analyzer), refBlock(m_referenceAnalyzer), lossBlock(m_loss);
        const double analyzer = m_volume.diagnostics["analyzer_kev"].toDouble();
        m_analyzer->setReadOnly(bool(m_direct));
        m_referenceAnalyzer->setReadOnly(bool(m_direct));
        m_analyzer->setValue(analyzer);
        m_referenceAnalyzer->setValue(analyzer);
        const bool missingCalibration = m_direct && !(analyzer > 0.);
        m_loss->setEnabled(!missingCalibration);
        if (missingCalibration)
            m_loss->setChecked(false);
        const auto hint = missingCalibration ? tr("当前晶体尚未标定能量零点。") : QString{};
        m_loss->setToolTip(hint);
        m_fitReference->setToolTip(hint);
        m_referenceKev = analyzer;
        m_transfer = m_loss->isChecked() && analyzer > 0.;
    }
    updateSpectralWindowLabels();
    const auto e = energy();
    auto setIndex = [](QSpinBox *box, qsizetype count, int start) {
        box->setMaximum(int(count) - 1);
        box->setValue(start);
    };
    int channel = keepSelection ? std::min(m_channel->value(), int(e.size() - 1)) : int(e.size() / 2);
    if (!keepSelection && !m_volume.converged[channel]) {
        auto first = std::find(m_volume.converged.cbegin(), m_volume.converged.cend(), true);
        if (first != m_volume.converged.cend())
            channel = int(first - m_volume.converged.cbegin());
    }
    setIndex(m_channel, e.size(), channel);
    if (!keepSelection) {
        const auto n = m_volume.voxelCount(), ny = m_volume.axes[2].size(), nz = m_volume.axes[3].size();
        auto begin = m_volume.intensity.cbegin() + channel * n;
        qsizetype brightest = m_volume.voxel(int(m_volume.axes[1].size() / 2), int(ny / 2), int(nz / 2));
        double maximum = 0;
        for (qsizetype i = 0; i < n; ++i)
            if (std::isfinite(begin[i]) && begin[i] > maximum) {
                maximum = begin[i];
                brightest = i;
            }
        setIndex(m_x, m_volume.axes[1].size(), int(brightest / (ny * nz)));
        setIndex(m_y, ny, int((brightest / nz) % ny));
        setIndex(m_z, nz, int(brightest % nz));
    }
    if (!keepSelection) {
        setIndex(m_firstZ, m_volume.axes[3].size(), 0);
        m_strideZ->setMaximum(std::max(1, int(m_volume.axes[3].size() - 1)));
        m_strideZ->setValue(std::max(1, int(m_volume.axes[3].size() / 6)));
        m_mode->setCurrentIndex(SingleEnergy);
    }
    configureMapEnergies(previous);
    const auto [a, b] = channelPair(m_volume.converged, channel);
    auto ratio = m_volume.diagnostics.value("concentration").toObject();
    if (ratio.isEmpty())
        ratio = m_base["concentration"].toObject();
    setIndex(m_offChannel, e.size(), ratio["off_channel"].toInt(a));
    setIndex(m_onChannel, e.size(), ratio["on_channel"].toInt(b));
    m_concentrationFloor->setValue(ratio["automatic_floor"].toBool() ? 0. : ratio["floor"].toDouble());
    const auto converged = std::count(m_volume.converged.cbegin(), m_volume.converged.cend(), true);
    if (m_direct) {
        auto summary = tr("%1 · %2 · X 分箱 %3 mm · 覆盖 %4 / %5")
            .arg(m_volume.diagnostics["crystal_label"].toString(), m_volume.diagnostics["units"].toString(),
                 compact(m_volume.diagnostics["x_bin_mm"].toDouble())).arg(converged).arg(e.size());
        const auto discarded = m_direct->diagnostics["out_of_range_counts_by_crystal"].toArray()
                                   .at(m_crystalChoice->currentIndex()).toDouble();
        if (discarded > 0.)
            summary += tr(" · 越界丢弃 %1 计数").arg(compact(discarded));
        const auto source = m_volume.diagnostics["geometry_source"].toString("legacy");
        const auto sourceIndex = m_geometrySource->findData(source);
        summary += tr(" · 几何来源 %1").arg(sourceIndex < 0 ? source : m_geometrySource->itemText(sourceIndex));
        if (source == "analytic") {
            const auto &info = m_volume.diagnostics;
            if (info.contains("magnification_fit"))
                summary += tr(" · 混合模式");
            summary += tr(" · M %1 · α %2°").arg(compact(info["magnification"].toDouble()),
                                               compact(info["trajectory_angle_deg"].toDouble()));
        }
        if (source == "analytic" || source == "table") {
            const auto &info = m_volume.diagnostics;
            const auto anchor = m_geometryAnchor->findData(info["anchor"].toString());
            const auto fwhm = m_direct->crystals[m_crystalChoice->currentIndex()].fwhmMm;
            summary += tr(" · 锚点 %1 · 原点 %2 mm").arg(m_geometryAnchor->itemText(anchor),
                                                        compact(info["x_origin_mm"].toDouble()));
            summary += QStringLiteral(" · ") + (std::isfinite(fwhm) ? tr("FWHM %1 mm").arg(compact(fwhm))
                                                                     : tr("分辨率：未知（未提供 fwhm_px）"));
        }
        m_volumeQuality->setText(summary);
    } else {
        m_volumeQuality->setText(tr("legacy · 旧格式（联合反演）"));
    }
    const auto xLabel = depthAxisLabel();
    m_xPositionLabel->setText(xLabel);
    m_slice->setAxisLabels(tr("Y (mm)"), xLabel);
    for (auto *figure : {m_spectralFigure, m_montage, m_surface})
        figure->setDepthAxisLabel(xLabel);
    m_referenceZ->setRange(0, int(m_volume.axes[3].size()) - 1);
    m_referenceZ->setValue(m_z->value());
    for (auto *map : m_referenceMaps) {
        map->setAxisLabels(xLabel, tr("Y / mm"));
        map->setData({});
    }
    m_projectReference.reset();
    m_referenceSpectra->setCurves({}, tr("D · 分区平均谱与参考谱"));
    refreshWorkflow();
    if (!keepSelection)
        selectStage(Volume);
    m_refreshing = false;
    syncViewControls();
    refreshVoxel();
    refreshMap();
}

QString BondWorkspace::depthAxisLabel() const {
    return m_volume.diagnostics["x_coordinate"] == "relative" ? tr("相对深度 (mm)") : tr("X (mm)");
}

QVector<QVector<double>> BondWorkspace::spatialAxes() const {
    return hasVolume() ? m_volume.axes.sliced(1) : QVector<QVector<double>>{};
}

QVector<double> BondWorkspace::energy() const {
    if (!hasVolume())
        return {};
    auto out = m_volume.axes[0];
    if (m_transfer)
        for (auto &e : out)
            e = displayedEnergy(e);
    return out;
}

QString BondWorkspace::energyLabel() const {
    return m_transfer ? tr("能量转移 (eV)") : tr("入射能量 (keV)");
}

double BondWorkspace::incidentEnergy(double displayedEnergy) const {
    return m_transfer ? m_referenceKev + displayedEnergy / 1000 : displayedEnergy;
}

double BondWorkspace::displayedEnergy(double incidentKev) const {
    return m_transfer ? 1000. * (incidentKev - m_referenceKev) : incidentKev;
}

void BondWorkspace::updateSpectralWindowLabels() {
    const auto unit = m_transfer || m_spectralMean ? QStringLiteral("eV") : QStringLiteral("keV");
    m_linearWindowLabel->setText(m_backgroundMode->currentIndex() == 1 ? tr("低 q 拟合 / %1").arg(unit)
                                                                      : tr("线性拟合 / %1").arg(unit));
    m_normalizationWindowLabel->setText(tr("面积归一化 / %1").arg(unit));
}

void BondWorkspace::convertSpectralWindows(std::optional<double> from, std::optional<double> to) {
    if (from == to)
        return;
    const auto text = [to](double incident) {
        return QString::number(to ? 1000. * (incident - *to) : incident, 'g', 12);
    };
    for (auto *edit : {m_background, m_normalization}) {
        try {
            QStringList formatted;
            for (const auto &range : windows(edit->text(), from))
                formatted.append(QStringLiteral("%1:%2").arg(text(range.first), text(range.second)));
            edit->setText(formatted.join(QStringLiteral(", ")));
        } catch (const std::runtime_error &) {
            // Preserve an unfinished entry so it can still be edited.
        }
    }
}

QString BondWorkspace::intensityLabel() const {
    if (showingProcessed() && m_normalized)
        return tr("面积归一强度 (1/keV)");
    if (m_direct)
        return m_volume.diagnostics["units"].toString();
    return showingProcessed() ? tr("扣背底后的相对强度") : tr("相对强度");
}

QString BondWorkspace::mapIntensityLabel() const {
    if (m_mode->currentIndex() == CarbonContrast)
        return tr("302 eV 谱谷深度 (%)");
    if (m_mode->currentIndex() == Concentration)
        return tr("相对浓度（无量纲）");
    const auto intensity = m_spectralMean ? meanIntensityLabel() : intensityLabel();
    if (m_mode->currentIndex() != IntervalIntegral)
        return intensity;
    if (m_dataSource->currentIndex() == 1 && m_normalized)
        return tr("积分面积（无量纲）");
    return intensity + (mapAxis().loss ? QStringLiteral(" × eV") : QStringLiteral(" × keV"));
}

bool BondWorkspace::showingProcessed() const {
    return m_dataSource->currentIndex() == 1 && !m_processed.isEmpty();
}

const QVector<double> &BondWorkspace::values() const {
    return showingProcessed() ? m_processed : m_volume.intensity;
}

BondWorkspace::MapAxis BondWorkspace::mapAxis() const {
    return {m_transfer || bool(m_spectralMean), m_referenceKev};
}

void BondWorkspace::configureMapEnergies(std::optional<MapAxis> previous) {
    // The locator slice in step 4 always uses the selected crystal's native channels.
    // Only the contrast controls switch to the shared grid of a spectral mean.
    const auto e = m_spectralMean ? m_spectralMean->energyEv() : energy();
    const auto axis = mapAxis();
    const std::array spins{m_point, m_ea, m_eb, m_integralLo, m_integralHi};
    const bool available = e.size() >= 2;
    if (!m_point->specialValueText().isEmpty())
        previous.reset();
    for (auto *spin : spins) {
        const QSignalBlocker block(spin);
        spin->setEnabled(available);
        spin->setSpecialValueText(available ? QString{} : QStringLiteral("—"));
        if (!available)
            spin->setRange(0., 0.);
        spin->setSuffix(axis.loss ? QStringLiteral(" eV") : QStringLiteral(" keV"));
    }
    if (!available) {
        m_energyRange->clear();
        return;
    }
    m_energyRange->setText(tr("%1 · %2 至 %3").arg(axis.loss ? tr("能量损失 (eV)") : energyLabel(),
                                                  compact(e.first()), compact(e.last())));
    const auto covered = m_spectralMean ? m_spectralMean->coverage() : m_volume.converged;
    int channel = m_spectralMean ? int(e.size() / 2) : m_channel->value();
    if (!covered[channel] && covered.contains(true))
        channel = int(covered.indexOf(true));
    const auto [a, b] = channelPair(covered, channel);
    int start = 0, lo = 0, hi = 1;
    double widest = 0.;
    for (int i = 0; i < e.size(); ++i) {
        if (!covered[i]) {
            start = i + 1;
            continue;
        }
        if (const double width = e[i] - e[start]; width > widest) {
            widest = width;
            lo = start;
            hi = i;
        }
    }
    const std::array defaults{e[channel], e[a], e[b], e[lo], e[hi]};
    auto points = defaults;
    if (previous) {
        std::array<bool, 5> retained{};
        for (size_t i = 0; i < spins.size(); ++i) {
            double value = spins[i]->value();
            // Keep the same energy loss when comparing calibrated crystals.
            if (previous->loss != axis.loss) {
                const double ref = axis.loss ? previous->referenceKev : axis.referenceKev;
                if (!(ref > 0.))
                    continue;
                value = axis.loss ? (value - ref) * 1000. : value / 1000. + ref;
            } else if (axis.loss && !m_direct) {
                value += (previous->referenceKev - axis.referenceKev) * 1000.;
            }
            if (value >= e.first() - 1e-9 && value <= e.last() + 1e-9) {
                points[i] = value;
                retained[i] = true;
            }
        }
        const bool resetPair = !retained[1] || !retained[2] || points[1] == points[2];
        const bool resetInterval = !retained[3] || !retained[4] || points[3] >= points[4];
        if (resetPair) {
            points[1] = defaults[1];
            points[2] = defaults[2];
        }
        if (resetInterval) {
            points[3] = defaults[3];
            points[4] = defaults[4];
        }
        const int mode = m_mode->currentIndex();
        if ((mode == SingleEnergy && !retained[0]) || (mode == EnergyDifference && resetPair) ||
            (mode == IntervalIntegral && resetInterval))
            m_energyRange->setText(m_energyRange->text() + '\n' + tr("原能量设置不适用，已重置为当前能区的默认值。"));
    }
    for (size_t i = 0; i < spins.size(); ++i) {
        const QSignalBlocker block(spins[i]);
        spins[i]->setRange(e.first(), e.last());
        spins[i]->setSingleStep(e[1] - e[0]);
        spins[i]->setValue(points[i]);
    }
}

void BondWorkspace::changeEnergyUnits() {
    // The read-only display rounds the calibrated reference to eight decimals.
    const double reference = m_direct ? m_referenceKev : m_analyzer->value();
    const bool transfer = m_loss->isChecked() && reference > 0.;
    if (m_loss->isChecked() && !transfer) {
        const QSignalBlocker block(m_loss);
        m_loss->setChecked(false);
        status(tr("请先填写适用于所选晶体的分析器参考能量。"), true);
    }
    const auto previous = mapAxis();
    m_referenceKev = reference;
    if (transfer == m_transfer && (!transfer || previous.referenceKev == reference))
        return;
    m_transfer = transfer;
    updateSpectralWindowLabels();
    if (!hasVolume() || m_spectralMean)
        return;
    convertSpectralWindows(previous.loss ? std::optional<double>(previous.referenceKev) : std::nullopt,
                           m_transfer ? std::optional<double>(m_referenceKev) : std::nullopt);
    configureMapEnergies(previous);
    syncViewControls();
    refreshVoxel();
    refreshMap();
}

void BondWorkspace::refreshVoxel(bool refreshSection, bool refreshSlice) {
    if (m_refreshing || !hasVolume())
        return;
    const auto e = energy();
    const auto &x = m_volume.axes[1], &y = m_volume.axes[2], &z = m_volume.axes[3];
    const int ix = m_x->value(), iy = m_y->value(), iz = m_z->value(), channel = m_channel->value();
    const auto n = m_volume.voxelCount();
    const auto &samples = values();
    const bool provisional = !m_volume.converged[channel];
    if (refreshSlice) {
        auto title = tr("XY · Z %1 mm · %2%3")
                         .arg(compact(z[iz]), compact(e[channel]), provisional ? tr(" · 未收敛") : QString{});
        if (m_spectralMean)
            title += tr(" · 定位晶体 %1").arg(m_direct->crystals[m_activeCrystal].label);
        auto slice =
            image(int(y.size()), int(x.size()), title,
                  [&](int col, int row) { return samples[channel * n + m_volume.voxel(row, col, iz)]; });
        m_slice->setImageCoordinates(y.first(), y[1] - y[0], x.first(), x[1] - x[0]);
        m_slice->setData(slice);
    }
    m_slice->setProfilePosition({iy, ix});
    const auto voxel = m_volume.voxel(ix, iy, iz);
    const auto position = tr("%1 %2 · Y %3 · Z %4 mm")
                              .arg(depthAxisLabel(), compact(x[ix]), compact(y[iy]), compact(z[iz]));
    if (m_spectralMean) {
        const auto name = spectralMeanTitle();
        const auto &loss = m_spectralMean->energyEv();
        QVector<SpectrumCurve> curves;
        if (!loss.isEmpty()) {
            const bool processed = m_meanProcessing && m_dataSource->currentIndex() == 1;
            if (processed && !m_normalized)
                curves.append({tr("原始平均谱"), loss, m_spectralMean->spectrum(*m_direct, voxel),
                               QColor("#929292"), true});
            curves.append({processed ? tr("处理后") : m_crystalChoice->currentText(), loss,
                           meanSpectrumAt(voxel), QColor("#0072b2")});
        }
        m_spectrum->setCurves(curves, name, tr("能量转移 (eV)"), meanIntensityLabel());
        m_voxelInfo->setText(position + QStringLiteral(" · ") + name);
        if (refreshSection)
            refreshSpectralSection();
        return;
    }
    QVector<double> current, raw;
    for (int i = 0; i < e.size(); ++i) {
        const auto offset = i * n + voxel;
        current.append(samples[offset]);
        raw.append(m_volume.intensity[offset]);
    }
    QVector<SpectrumCurve> curves;
    if (showingProcessed() && !m_normalized)
        curves.append({tr("重建原始谱"), e, raw, QColor("#929292"), true});
    if (showingProcessed() && !m_normalized && m_subtracted) {
        QVector<double> removed(e.size());
        for (qsizetype i = 0; i < e.size(); ++i)
            removed[i] = raw[i] - current[i];
        curves.append({tr("扣除项"), e, removed, QColor("#b04a00"), true});
    }
    if (!showingProcessed() && std::any_of(m_volume.converged.cbegin(), m_volume.converged.cend(),
                                           [](bool valid) { return !valid; }))
        m_voxelInfo->setText(position + tr(" · 原始谱含未收敛通道"));
    else
        m_voxelInfo->setText(position);
    curves.append({showingProcessed() ? tr("处理后") : tr("原始谱"), e, current, QColor("#0072b2")});
    m_spectrum->setCurves(curves, tr("体素谱"), energyLabel(), intensityLabel());
    if (refreshSection)
        refreshSpectralSection();
}

void BondWorkspace::resetWaterfallRange() {
    if (!hasVolume())
        return;
    WorkflowUi::resetDepthBounds(m_waterfallFrom, m_waterfallTo, m_volume.axes[1]);
    refreshSpectralSection();
}

void BondWorkspace::openDiamondWaterfall(const QString &settings) {
    const auto fields = settings.split(',');
    bool yOk, zOk, fromOk, toOk;
    const int iy = fields.value(0).toInt(&yOk), iz = fields.value(1).toInt(&zOk);
    const auto from = fields.value(2).toDouble(&fromOk), to = fields.value(3).toDouble(&toOk);
    if (fields.size() < 4 || fields.size() > 6 || !yOk || !zOk || !fromOk || !toOk ||
        iy < 0 || iy > m_y->maximum() || iz < 0 || iz > m_z->maximum() ||
        !(from >= m_waterfallFrom->minimum() && from <= to && to <= m_waterfallTo->maximum())) {
        status(tr("请检查瀑布图的 Y、Z 索引和 X 范围。"), true);
        return;
    }
    m_crystalChoice->setCurrentIndex(m_crystalChoice->findData("all"));
    m_y->setValue(iy);
    m_z->setValue(iz);
    m_waterfallFrom->setValue(from);
    m_waterfallTo->setValue(to);
    m_mode->setCurrentIndex(CarbonContrast);
    m_spectralStyle->setCurrentIndex(1);
    m_diamondFill->setChecked(true);
    m_spectralFigure->setWaterfallView();
    m_plots->setCurrentWidget(m_spectralFigure);
    m_backgroundMode->setCurrentIndex(0);
    m_background->setText(fields.value(4));
    m_normalization->setText(fields.value(5));
    if (!m_background->text().isEmpty() || !m_normalization->text().isEmpty())
        applySpectralProcessing();
}

void BondWorkspace::refreshSpectralSection() {
    if (m_refreshing || !hasVolume() || m_tabs->currentIndex() != Volume ||
        m_plots->currentWidget() != m_spectralFigure)
        return;
    const bool waterfall = m_spectralStyle->currentIndex() == 1;
    m_diamondInfo->clear();
    const auto style = waterfall ? BondFigures::SpectralStyle::Waterfall : BondFigures::SpectralStyle::Surface;
    const auto e = m_spectralMean ? m_spectralMean->energyEv() : energy();
    const auto axisLabel = m_spectralMean ? tr("能量转移 (eV)") : energyLabel();
    const auto units = m_spectralMean ? meanIntensityLabel() : intensityLabel();
    if (e.size() < 2) {
        m_spectralFigure->setSpectralSection(style, {}, {}, {}, axisLabel, units, spectralMeanTitle(), std::nullopt);
        return;
    }
    const auto &x = m_volume.axes[1];
    const int iy = m_y->value(), iz = m_z->value();
    const double y = m_volume.axes[2][iy], z = m_volume.axes[3][iz];
    qsizetype first = 0, last = x.size();
    std::optional<std::pair<double, double>> depthRange;
    if (waterfall) {
        const double from = m_waterfallFrom->value(), to = m_waterfallTo->value();
        // Include a layer when a displayed bound rounded from its center.
        const double rounding = .5001 * std::pow(10., -m_waterfallFrom->decimals());
        first = std::lower_bound(x.cbegin(), x.cend(), from - rounding) - x.cbegin();
        last = std::upper_bound(x.cbegin(), x.cend(), to + rounding) - x.cbegin();
        depthRange = std::pair{from, to};
        if (first >= last) {
            m_spectralFigure->setSpectralSection(style, {}, {}, {}, axisLabel, units,
                                                  tr("所选 X 范围内没有分箱层。"), depthRange);
            return;
        }
    }

    const qsizetype energyCount = std::min<qsizetype>(256, e.size());
    const qsizetype positionCount = waterfall ? last - first : std::min<qsizetype>(256, x.size());
    QVector<double> energySamples, positions;
    QVector<QVector<double>> lines;
    QVector<qsizetype> indices;
    for (qsizetype i = 0; i < energyCount; ++i) {
        const auto index = i * (e.size() - 1) / (energyCount - 1);
        energySamples.append(e[index]);
        indices.append(index);
    }
    positions.reserve(positionCount);
    lines.reserve(positionCount);
    const auto n = m_volume.voxelCount();
    const auto &samples = values();
    for (qsizetype j = 0; j < positionCount; ++j) {
        const auto k = waterfall ? first + j : j * (x.size() - 1) / (positionCount - 1);
        positions.append(x[k]);
        const auto offset = m_volume.voxel(int(k), iy, iz);
        if (m_spectralMean) {
            lines.append(meanSpectrumAt(offset, indices));
            continue;
        }
        QVector<double> row;
        row.reserve(energyCount);
        for (const auto index : indices)
            row.append(samples[index * n + offset]);
        lines.append(std::move(row));
    }
    auto title = tr("Y %1 mm · Z %2 mm").arg(compact(y), compact(z));
    if (m_spectralMean)
        title = spectralMeanTitle() + QStringLiteral(" · ") + title;
    if (waterfall) {
        title += tr(" · %1 / %2 层").arg(positionCount).arg(x.size());
        if (energyCount < e.size())
            title += tr(" · 能量抽样");
    } else if (energyCount < e.size() || positionCount < x.size()) {
        title += tr(" · 显示抽样");
    }
    QVector<bool> filled;
    QString fillLabel;
    if (waterfall && m_direct && m_diamondFill->isChecked()) {
        try {
            const auto &carbon = allCrystalCarbon();
            const auto threshold = m_dipLevel->value();
            filled.fill(false, positionCount);
            qsizetype count = 0, begin = -1, end = -1;
            for (qsizetype j = 0; j < positionCount; ++j) {
                const double dip = carbon.dipPercent[m_volume.voxel(int(first + j), iy, iz)];
                if (!std::isfinite(dip) || dip < threshold)
                    continue;
                const auto &row = std::as_const(lines)[j];
                const auto pair = std::adjacent_find(row.cbegin(), row.cend(), [](double a, double b) {
                    return std::isfinite(a) && std::isfinite(b);
                });
                if (pair == row.cend())
                    continue;
                filled[j] = true;
                if (count == 0)
                    begin = j;
                ++count;
                end = j;
            }
            fillLabel = tr("金刚石样 · 谷深 ≥ %1% · %2 层").arg(compact(threshold)).arg(count);
            if (count && end - begin + 1 == count)
                fillLabel += count == 1 ? tr(" · X = %1 mm").arg(compact(positions[begin]))
                                        : tr(" · X = %1–%2 mm").arg(compact(positions[begin]), compact(positions[end]));
            m_diamondInfo->setText(tr("定位用 %1 个晶体的原始谱\n已填灰 %2 / %3 层")
                                       .arg(carbon.labels.size()).arg(count).arg(positionCount));
            m_diamondInfo->setToolTip(carbon.labels.join(", "));
        } catch (const std::exception &error) {
            m_diamondInfo->setToolTip({});
            m_diamondInfo->setText(QString::fromUtf8(error.what()));
        }
    }
    m_spectralFigure->setSpectralSection(style, energySamples, positions, lines, axisLabel, units,
                                         title, depthRange, filled, fillLabel);
}

void BondWorkspace::showCarbonModel() {
    m_diamondFill->setChecked(true);
    m_crystalChoice->setCurrentIndex(m_crystalChoice->findData("all"));
    m_mode->setCurrentIndex(CarbonContrast);
    m_figures->setCurrentWidget(m_surface);
    selectStage(Results);
    if (m_field.isEmpty())
        return;
    focusCarbonDip();
    buildSurfaces();
}

void BondWorkspace::focusCarbonDip() {
    if (m_field.isEmpty() || m_mode->currentIndex() != CarbonContrast)
        return;
    // Frame all points above the dip threshold, leaving room for the surrounding spectrum.
    const auto &x = m_volume.axes[1];
    const auto yz = m_volume.axes[2].size() * m_volume.axes[3].size();
    double first = INFINITY, last = -INFINITY;
    for (qsizetype i = 0; i < m_field.size(); ++i) {
        if (std::as_const(m_field)[i] >= m_dipLevel->value()) {
            first = std::min(first, x[i / yz]);
            last = std::max(last, x[i / yz]);
        }
    }
    if (first <= last) {
        const double margin = std::max({x[1] - x[0], 3. * m_carbonSigma->value(), .4 * (last - first)});
        m_surface->setMeshDepthRange(first - margin, last + margin);
    } else {
        status(tr("没有达到谷深阈值的体素，X 范围保持不变。"));
    }
}

const BondCarbonContrast &BondWorkspace::allCrystalCarbon() {
    // A spatial mask follows the specimen even when the displayed spectrum changes.
    if (!m_allCarbon) {
        QVector<qsizetype> candidates(m_direct->crystals.size());
        std::iota(candidates.begin(), candidates.end(), qsizetype{0});
        m_allCarbon = BondImaging::carbonContrast(*m_direct, candidates, m_carbonFwhm->value(),
                                                 m_carbonRate->value(), m_carbonSigma->value(), m_carbonSupport->value());
    }
    return *m_allCarbon;
}

void BondWorkspace::calculateCarbonMap() {
    BondCarbonContrast contrast;
    if (m_spectralMean && m_crystalChoice->currentData() == "all")
        contrast = allCrystalCarbon();
    else {
        const auto candidates = m_spectralMean ? m_spectralMean->crystals() : QVector<qsizetype>{m_activeCrystal};
        contrast = BondImaging::carbonContrast(*m_direct, candidates, m_carbonFwhm->value(),
                                              m_carbonRate->value(), m_carbonSigma->value(), m_carbonSupport->value());
    }
    m_field = std::move(contrast.dipPercent);
    m_piField = std::move(contrast.piPercent);
    m_fieldLabel = tr("原始谱 · 筛选后 %1 个晶体").arg(contrast.labels.size()) + '\n' + mapIntensityLabel();
    m_mapInfo->setToolTip(contrast.labels.join(", "));
}

void BondWorkspace::refreshMap() {
    if (m_refreshing || !hasVolume())
        return;
    // Do not evaluate every voxel of a mean while browsing spectra in step 4.
    m_mapPending = m_tabs->currentIndex() != Results;
    if (m_mapPending)
        return;
    const int mode = m_mode->currentIndex();
    m_concentrationTimer.stop();
    const bool dual = mode == EnergyDifference;
    m_field.clear();
    m_piField.clear();
    m_mapInfo->setToolTip({});
    m_surface->setMesh({}, {}, {}, {});
    if (mode == Concentration) {
        m_mapInfo->clear();
        refreshWorkflow();
        refreshMontage();
        if (!m_busy)
            m_concentrationTimer.start();
        return;
    }
    try {
        if (mode == CarbonContrast && m_direct)
            calculateCarbonMap();
        else
            calculateEnergyMap();
        m_lo = INFINITY;
        m_hi = -INFINITY;
        qsizetype valid = 0;
        for (double value : std::as_const(m_field))
            if (std::isfinite(value)) {
                m_lo = std::min(m_lo, value);
                m_hi = std::max(m_hi, value);
                ++valid;
            }
        if (!valid)
            ImageUtil::fail(tr("当前设置下没有有效体素。"));
        const auto limits = tr("范围 %1 至 %2").arg(compact(m_lo), compact(m_hi));
        const double range = m_hi - m_lo;
        m_level->setValue(m_lo + .65 * range);
        m_level2->setValue(m_lo + .35 * range);
        if (dual || m_lo < 0.) {
            m_hi = std::max({std::abs(m_lo), std::abs(m_hi), 1e-12});
            m_lo = -m_hi;
        } else if (m_lo == m_hi) {
            m_hi = m_lo + std::max(1e-10, std::abs(m_lo) * .001);
        }
        m_mapInfo->setText(m_fieldLabel + '\n' + limits + '\n' +
                           tr("有效体素 %1 / %2").arg(valid).arg(m_field.size()) +
                           (valid < m_field.size() ? tr("    灰色为无效") : QString{}));
    } catch (const std::exception &error) {
        m_field.clear();
        m_mapInfo->setText(QString::fromUtf8(error.what()));
    }
    refreshMontage();
    refreshWorkflow();
}

void BondWorkspace::calculateEnergyMap() {
    const bool dual = m_mode->currentIndex() == EnergyDifference;
    const bool integral = m_mode->currentIndex() == IntervalIntegral;
    const double first = integral ? m_integralLo->value() : dual ? m_ea->value() : m_point->value();
    const double second = integral ? m_integralHi->value() : m_eb->value();
    if (m_spectralMean && m_spectralMean->energyEv().isEmpty())
        ImageUtil::fail(spectralMeanTitle());
    if (dual && first == second)
        ImageUtil::fail(tr("请选择两个不同的能量。"));
    if (m_spectralMean) {
        const auto end = dual || integral ? std::optional<double>(second) : std::nullopt;
        if (m_meanProcessing && m_dataSource->currentIndex() == 1)
            m_field = m_spectralMean->field(*m_direct, first, end, integral, m_meanProcessing->crystals,
                                            m_meanProcessing->mean);
        else
            m_field = m_spectralMean->field(*m_direct, first, end, integral);
    } else if (integral) {
        m_field = BondImaging::energyIntegral(m_volume, values(), {incidentEnergy(first), incidentEnergy(second)});
        // Single-crystal area normalization was performed on the keV axis.
        if (m_transfer && !(showingProcessed() && m_normalized))
            for (auto &value : m_field)
                value *= 1000.;
    } else {
        const auto e = energy();
        m_field = BondImaging::energySlice(m_volume, values(), e, first, true);
        if (dual) {
            const auto b = BondImaging::energySlice(m_volume, values(), e, second, true);
            for (qsizetype i = 0; i < b.size(); ++i)
                m_field[i] = b[i] - m_field[i];
        }
    }
    const auto unit = mapAxis().loss ? QStringLiteral(" eV") : QStringLiteral(" keV");
    if (integral)
        m_fieldLabel = tr("区间积分强度 · %1 至 %2 · %3").arg(compact(first), compact(second) + unit, mapIntensityLabel());
    else if (dual)
        m_fieldLabel = tr("双能量衬度 · S(%1) − S(%2) · %3")
                           .arg(compact(second) + unit, compact(first) + unit, mapIntensityLabel());
    else
        m_fieldLabel = tr("单能量 %1 · %2").arg(compact(first) + unit, mapIntensityLabel());
    if (m_spectralMean)
        m_fieldLabel.prepend(spectralMeanTitle() + '\n');
    else if (m_direct)
        m_fieldLabel.prepend(m_volume.diagnostics["crystal_label"].toString() + QStringLiteral(" · "));
}

void BondWorkspace::calculateConcentration() {
    if (m_busy || !hasVolume() || m_spectralMean || m_mode->currentIndex() != Concentration)
        return;
    const int off = m_offChannel->value(), on = m_onChannel->value();
    const double floor = m_concentrationFloor->value() > 0. ? m_concentrationFloor->value() : NAN;
    const auto volume = m_volume;
    launch(tr("正在计算浓度比…"), [this, volume, off, on, floor] {
        Work work;
        work.concentrationJob = true;
        try {
            QElapsedTimer timer;
            timer.start();
            work.concentration = BondImaging::concentration(volume, off, on, floor, m_stop);
            work.concentrationMs = double(timer.nsecsElapsed()) / 1e6;
        } catch (const std::exception &error) {
            work.error = QString::fromUtf8(error.what());
        }
        return work;
    });
}

void BondWorkspace::showConcentration(BondConcentration ratio, double milliseconds) {
    const auto &incident = m_volume.axes[0];
    m_volume.diagnostics["concentration"] = QJsonObject{
        {"method", "reconstructed-channel-ratio"}, {"off_channel", ratio.offChannel}, {"on_channel", ratio.onChannel},
        {"off_incident_kev", incident[ratio.offChannel]}, {"on_incident_kev", incident[ratio.onChannel]},
        {"automatic_floor", m_concentrationFloor->value() == 0.}, {"floor", ratio.floor},
        {"valid_voxels", ratio.valid}, {"compute_ms", milliseconds}};
    if (m_direct) {
        auto stored = m_direct->diagnostics["concentration_by_crystal"].toObject();
        stored[m_volume.diagnostics["crystal_key"].toString()] = m_volume.diagnostics["concentration"];
        m_direct->diagnostics["concentration_by_crystal"] = stored;
    }
    m_field = std::move(ratio.fraction);
    m_fieldLabel = tr("边前 %1 keV · 边上 %2 keV · 分母下限 %3")
        .arg(compact(incident[ratio.offChannel]), compact(incident[ratio.onChannel]), compact(ratio.floor));
    if (m_direct)
        m_fieldLabel.prepend(m_volume.diagnostics["crystal_label"].toString() + QStringLiteral(" · "));
    m_lo = -std::max(1e-12, ratio.maxAbsolute);
    m_hi = -m_lo;
    m_level->setValue(.3 * m_hi);
    m_level2->setValue(-.3 * m_hi);
    m_mapInfo->setText(tr("%1 · 有效体素 %2 / %3").arg(m_fieldLabel).arg(ratio.valid).arg(m_field.size()) +
                       (ratio.valid < m_field.size() ? tr("    灰色为无效") : QString{}));
    refreshMontage();
    refreshWorkflow();
}

void BondWorkspace::refreshMontage() {
    if (m_refreshing || !hasVolume())
        return;
    const auto axes = spatialAxes();
    QVector<int> slices;
    for (int z = m_firstZ->value(); axes.size() == 3 && z < axes[2].size() && slices.size() < m_countZ->value();
         z += m_strideZ->value())
        slices.append(z);
    m_montage->setMontage(axes, m_field, slices, m_lo, m_hi,
                          m_mode->currentIndex() == EnergyDifference || m_lo < 0., mapIntensityLabel());
}

QWidget *BondWorkspace::createReferenceMaps(QWidget *controls) {
    auto page = new QWidget;
    page->setObjectName("BondReferenceMaps");
    auto layout = new QVBoxLayout(page);
    WorkflowUi::compact(layout);
    auto controlsLayout = new QVBoxLayout(controls);
    controlsLayout->setContentsMargins(0, 0, 0, 0);
    for (int i = 0; i < 2; ++i) {
        const auto label = i == 0 ? tr("基体参考谱") : tr("目标参考谱");
        auto edit = new QLineEdit;
        edit->setObjectName(i == 0 ? "BondMatrixReference" : "BondTargetReference");
        edit->setPlaceholderText(tr("单条谱，能量转移以 eV 表示"));
        m_referenceFiles[i] = edit;
        auto browse = WorkflowUi::button("folder-open", tr("浏览…"));
        controlsLayout->addWidget(new QLabel(label));
        auto source = new QHBoxLayout;
        source->addWidget(edit, 1);
        source->addWidget(browse);
        controlsLayout->addLayout(source);
        connect(browse, &QPushButton::clicked, page, [this, edit, label] {
            const auto path = QFileDialog::getOpenFileName(
                this, label, edit->text(), tr("参考谱 (*.h5 *.hdf5 *.tsv *.txt)"));
            if (!path.isEmpty())
                edit->setText(path);
        });
    }
    auto fields = controlForm();
    m_referenceZ = index("BondReferenceZ");
    m_referenceAnalyzer = number(8, 0., 100., 0.);
    m_referenceAnalyzer->setObjectName("BondReferenceAnalyzer");
    m_referenceWindow = new QLineEdit;
    m_referenceWindow->setPlaceholderText(tr("自动取共同能区"));
    m_referenceWindow->setObjectName("BondReferenceWindow");
    m_referenceThreshold = number(8, 0., 1e9, 0.);
    m_referenceThreshold->setObjectName("BondReferenceThreshold");
    fields->addRow(tr("Z 索引"), m_referenceZ);
    fields->addRow(tr("分析器能量 / keV"), m_referenceAnalyzer);
    fields->addRow(tr("拟合能区 / eV"), m_referenceWindow);
    fields->addRow(tr("系数阈值 ±"), m_referenceThreshold);
    m_fitReference = WorkflowUi::button("play", tr("拟合当前切片"), UiTheme::Tone::Ready);
    m_fitReference->setObjectName("FitBondReferenceMaps");
    controlsLayout->addLayout(fields);
    controlsLayout->addWidget(m_fitReference);
    m_referenceWindow->setToolTip(tr("两条参考谱均须覆盖拟合能区，且该能区至少有五个已收敛通道。"));
    controlsLayout->addStretch();
    auto charts = new QGridLayout;
    const QStringList titles{tr("A · 总强度"), tr("B · 基体拟合残差平方和"), tr("C · 目标谱有符号系数")};
    for (int i = 0; i < 3; ++i) {
        auto plot = new ScientificPlot;
        plot->setNavigationEnabled(true);
        plot->setMinimumSize(300, 225);
        plot->setAxisLabels(tr("X / mm"), tr("Y / mm"));
        plot->setObjectName(QStringLiteral("BondReferenceMap%1").arg(i));
        auto blank = DataSlice{};
        blank.path = titles[i];
        plot->setData(blank);
        m_referenceMaps[i] = plot;
        charts->addWidget(plot, i / 2, i % 2);
    }
    m_referenceMaps[1]->setPalette(1);
    m_referenceMaps[2]->setPalette(3);
    m_referenceSpectra = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    m_referenceSpectra->setObjectName("BondReferenceSpectra");
    m_referenceSpectra->setCurves({}, tr("D · 分区平均谱与参考谱"));
    charts->addWidget(m_referenceSpectra, 1, 1);
    for (int i = 0; i < 2; ++i) {
        charts->setRowStretch(i, 1);
        charts->setColumnStretch(i, 1);
    }
    layout->addLayout(charts, 1);
    connect(m_fitReference, &QPushButton::clicked, this, &BondWorkspace::fitReferenceMaps);
    const auto clear = [this, titles] {
        for (int i = 0; i < 3; ++i) {
            DataSlice blank;
            blank.path = titles[i];
            m_referenceMaps[i]->setData(blank);
        }
        m_projectReference.reset();
        m_referenceSpectra->setCurves({}, tr("D · 分区平均谱与参考谱"));
    };
    for (auto *edit : {m_referenceFiles[0], m_referenceFiles[1], m_referenceWindow})
        connect(edit, &QLineEdit::textChanged, page, clear);
    for (auto *spin : {m_referenceAnalyzer, m_referenceThreshold})
        connect(spin, &QDoubleSpinBox::valueChanged, page, clear);
    connect(m_referenceZ, &QSpinBox::valueChanged, page, clear);
    return page;
}

void BondWorkspace::fitReferenceMaps() {
    if (!hasVolume() || isBusy() || m_spectralMean)
        return;
    try {
        const auto matrix = m_referenceFiles[0]->text().trimmed(), target = m_referenceFiles[1]->text().trimmed();
        if (matrix.isEmpty() || target.isEmpty())
            ImageUtil::fail(tr("请选择基体和目标的两条参考谱。"));
        const auto ranges = windows(m_referenceWindow->text());
        if (ranges.size() > 1)
            ImageUtil::fail(tr("参考谱拟合使用一段连续能区。"));
        const auto window = ranges.isEmpty() ? std::optional<QPair<double, double>>{} : std::make_optional(ranges.first());
        const auto analyzer = m_referenceAnalyzer->value(), threshold = m_referenceThreshold->value();
        if (analyzer <= 0.)
            ImageUtil::fail(tr("请填写与四维样品谱匹配的分析器能量。"));
        const int z = m_referenceZ->value();
        const auto volume = m_volume;
        launch(tr("正在拟合当前切片的体素谱…"), [this, volume, z, analyzer, threshold, matrix, target, window] {
            const auto read = [](const QString &path) {
                const auto data = SpectrumProcessing::load(path, {});
                if (data.crystals.size() != 1)
                    ImageUtil::fail(tr("每个参考文件必须恰好包含一条强度谱：%1").arg(path));
                return BondReferenceSpectrum{data.energyEv, data.crystals.first()};
            };
            Work out;
            const auto base = read(matrix);
            const auto component = read(target);
            out.referenceSlice = BondImaging::fitReferenceSlice(volume, z, analyzer, base, component, window,
                                                               threshold, m_stop);
            out.message = tr("切片拟合完成 · %1 个能量通道 · 正系数 %2 · 负系数 %3")
                              .arg(out.referenceSlice->energyEv.size())
                              .arg(out.referenceSlice->positiveCount)
                              .arg(out.referenceSlice->negativeCount);
            return out;
        }, true);
    } catch (const std::exception &error) {
        status(QString::fromUtf8(error.what()), true);
    }
}

void BondWorkspace::showReferenceMaps(const BondReferenceSlice &result) {
    m_projectReference = result;
    const auto &x = m_volume.axes[1], &y = m_volume.axes[2];
    const auto z = compact(m_volume.axes[3][result.z]);
    const QStringList titles{tr("A · 拟合通道总强度"), tr("B · 基体拟合残差平方和"),
                             tr("C · 目标谱系数（阈值 ±%1）").arg(compact(result.threshold))};
    const std::array fields{&result.total, &result.residual, &result.coefficient};
    for (int i = 0; i < 3; ++i) {
        auto slice = image(int(x.size()), int(y.size()), tr("%1 · Z %2 mm").arg(titles[i], z),
                          [&](int col, int row) {
            const double value = (*fields[i])[row * x.size() + col];
            return i == 2 && std::abs(value) <= result.threshold ? 0. : value;
        });
        if (i == 2 && slice.finiteCount) {
            const double span = std::max({std::abs(slice.minimum), std::abs(slice.maximum), result.threshold, 1e-15});
            slice.minimum = -span;
            slice.maximum = span;
        }
        m_referenceMaps[i]->setImageCoordinates(x.first(), x[1] - x[0], y.first(), y[1] - y[0]);
        m_referenceMaps[i]->setData(slice);
    }
    QVector<SpectrumCurve> curves;
    if (result.positiveCount)
        curves.append({tr("正系数区（%1）").arg(result.positiveCount), result.energyEv, result.positiveMean, QColor("#b22032")});
    if (result.negativeCount)
        curves.append({tr("负系数区（%1）").arg(result.negativeCount), result.energyEv, result.negativeMean, QColor("#285598")});
    curves.append({tr("基体参考"), result.energyEv, result.matrixReference, QColor("#a15b06"), true});
    curves.append({tr("目标参考"), result.energyEv, result.targetReference, QColor("#168264"), true});
    m_referenceSpectra->setCurves(curves, tr("D · 分区平均谱与参考谱"), tr("能量转移 / eV"), tr("归一化强度"));
}

void BondWorkspace::createComptonOptions() {
    m_comptonOptions = new QDialog(this);
    m_comptonOptions->setObjectName("BondComptonOptions");
    m_comptonOptions->setWindowFlags(Qt::Widget);
    m_comptonOptions->hide();
    m_comptonOptions->setWindowTitle(tr("按 q 分流的参考与参数"));
    auto *content = new QWidget;
    auto form = new QFormLayout(content);
    auto *page = new QVBoxLayout(m_comptonOptions);
    WorkflowUi::compact(page);
    page->addWidget(WorkflowUi::scrollBody(content), 1);
    auto fileRow = [&](const QString &label, const QString &name, const QString &filter) {
        auto edit = new QLineEdit;
        edit->setObjectName(name);
        auto browse = new QPushButton(tr("浏览…"));
        auto row = new QHBoxLayout;
        row->addWidget(edit, 1);
        row->addWidget(browse);
        form->addRow(label, row);
        connect(browse, &QPushButton::clicked, m_comptonOptions, [this, edit, label, filter] {
            auto path = QFileDialog::getOpenFileName(m_comptonOptions, label, edit->text(), filter);
            if (!path.isEmpty())
                edit->setText(path);
        });
        return edit;
    };
    m_wideSpectrum = fileRow(tr("逐晶体宽谱"), "BondWideSpectrum", tr("逐晶体谱 (*.h5 *.hdf5 *.txt *.tsv)"));
    m_wideSpectrum->setToolTip(tr("使用同一样品、相同晶体标定且已做 I0 归一化的逐晶体宽谱。"));
    m_highQ = number(3, 0, 1000, 9.5);
    form->addRow(tr("高 q 最低值 / Å⁻¹"), m_highQ);
    m_hfTable = fileRow(tr("HF 壳层表"), "BondHFTable", tr("DABAX (*.dat);;所有文件 (*)"));
    m_hfTable->setText(StateStore::value(StateStore::Key::HfTable).toString());
    m_composition = new QLineEdit(StateStore::value(StateStore::Key::HfComposition).toString());
    m_composition->setObjectName("BondHFComposition");
    m_composition->setPlaceholderText("Li:1, Ni:0.9, Co:0.05, Mn:0.05, O:2");
    form->addRow(tr("元素及原子计量"), m_composition);
    m_coreScale = number(4, 0, 100, 1);
    form->addRow(tr("HF 芯谱比例"), m_coreScale);
    m_valenceCutoff = number(3, .01, 10000, 20);
    form->addRow(tr("价电子结合能上限 / eV"), m_valenceCutoff);
    const QStringList labels{tr("宽谱 HF 归一化"), tr("宽谱芯谱尾部直线"), tr("宽谱价电子轮廓拟合"),
                             tr("高 q 残余直线"), tr("参考幅度匹配")};
    const QStringList names{"HFNormalization", "CoreTail", "CleanReference", "HighResidual", "MatchWindow"};
    for (qsizetype i = 0; i < labels.size(); ++i) {
        m_comptonWindows[i] = new QLineEdit;
        m_comptonWindows[i]->setObjectName("BondCompton" + names[i]);
        m_comptonWindows[i]->setPlaceholderText(i == 0 || i == 4 ? tr("起点:终点")
                                                               : tr("起点:终点，可填多段"));
        form->addRow(labels[i] + tr(" / eV"), m_comptonWindows[i]);
    }
    m_comptonWindows.back()->setToolTip(tr("选择与宽谱共有、避开待分析吸收边的能区。"));
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, m_comptonOptions, &QDialog::reject);
    buttons->button(QDialogButtonBox::Close)->setText(tr("返回衬度分析"));
    page->addWidget(buttons);
}

void BondWorkspace::applySpectralProcessing() {
    if (!hasVolume() || isBusy())
        return;
    try {
        const auto mean = m_spectralMean;
        const auto direct = m_direct;
        if (mean && mean->energyEv().isEmpty())
            return;
        BondSpectralSettings settings;
        const auto linear = m_background->text();
        const auto lossReference = m_transfer && !mean ? std::optional<double>(m_referenceKev) : std::nullopt;
        const auto norm = windows(m_normalization->text(), lossReference);
        if (norm.size() > 1)
            ImageUtil::fail(tr("面积归一化请使用一段连续能区。"));
        if (!norm.isEmpty())
            settings.normalization = norm.first();
        const bool split = m_backgroundMode->currentIndex() == 1;
        if (!split)
            settings.background = windows(linear, lossReference);
        if (!split && settings.background.isEmpty() && !settings.normalization)
            ImageUtil::fail(tr("请填写线性背底或面积归一化能区。"));
        const auto path = m_wideSpectrum->text().trimmed();
        if (split && path.isEmpty())
            ImageUtil::fail(tr("请先选择含晶体 q 的逐晶体宽谱。"));
        ComptonSettings parameters;
        parameters.highQMin = m_highQ->value();
        parameters.coreScale = m_coreScale->value();
        parameters.valenceCutoffEv = m_valenceCutoff->value();
        parameters.hfTable = m_hfTable->text().trimmed();
        parameters.composition = m_composition->text().trimmed();
        QStringList ranges;
        for (auto edit : m_comptonWindows)
            ranges.append(edit->text());
        const auto volume = m_volume;
        auto process = [this, volume, mean, direct, settings, split, path, parameters, ranges, linear,
                        lossReference]() mutable {
            Work out;
            const auto &e = volume.axes[0];
            QString method = settings.background.isEmpty() ? tr("面积归一化") : tr("线性扣除");
            if (mean) {
                MeanProcessing plan;
                if (split) {
                    const auto wide = wideReference(path);
                    QStringList labels;
                    for (const auto crystal : mean->crystals())
                        labels.append(direct->crystals[crystal].label);
                    const auto high = highMomentum(wide, labels, parameters.highQMin);
                    const auto match = high.isEmpty() ? QPair<double, double>{}
                                                     : readComptonWindows(parameters, ranges);
                    for (const auto crystal : mean->crystals()) {
                        ImageUtil::cancel(m_stop);
                        const auto &metadata = direct->crystals[crystal];
                        BondSpectralSettings member;
                        if (high.contains(metadata.label)) {
                            member = comptonSettings(transferCompton(wide, metadata.label, e, parameters, m_stop),
                                                     parameters, match);
                        } else {
                            member.background = windows(linear, metadata.analyzerKev);
                            if (member.background.isEmpty())
                                ImageUtil::fail(tr("请填写低 q 线性拟合区间。"));
                        }
                        plan.crystals.emplaceBack(e, direct->channelCovered, std::move(member));
                    }
                    method = high.isEmpty() ? tr("低 q 线性扣除") : tr("按 q 分流扣除");
                }
                const auto coverage = mean->coverage(plan.crystals);
                if (std::none_of(coverage.cbegin(), coverage.cend(), [](bool valid) { return valid; }))
                    ImageUtil::fail(tr("所选平均谱没有可处理的能量点。"));
                plan.mean.emplace(mean->energyEv(), coverage, settings);
                out.meanProcessing = std::move(plan);
            } else if (split) {
                const auto wide = wideReference(path);
                const auto labels = contributingCrystals(volume);
                const auto high = highMomentum(wide, labels, parameters.highQMin);
                if (high.isEmpty()) {
                    settings.background = windows(linear, lossReference);
                    if (settings.background.isEmpty())
                        ImageUtil::fail(tr("请填写低 q 线性拟合区间。"));
                    method = tr("低 q 线性扣除");
                } else {
                    if (labels.size() != 1)
                        ImageUtil::fail(tr("旧结果含多个晶体。请重新分箱并选择目标晶体，再应用高 q 康普顿扣除。"));
                    const auto match = readComptonWindows(parameters, ranges);
                    const auto &label = high.first();
                    const auto normalization = settings.normalization;
                    settings = comptonSettings(transferCompton(wide, label, e, parameters, m_stop),
                                               parameters, match);
                    settings.normalization = normalization;
                    method = tr("高 q 康普顿扣除 · %1").arg(label);
                }
            }
            if (!mean)
                out.processed = BondImaging::process(volume, e, settings, m_stop);
            out.normalized = settings.normalization.has_value();
            out.subtracted = split || !settings.background.isEmpty();
            out.processingMethod = out.subtracted && out.normalized ? tr("%1 + 面积归一化").arg(method) : method;
            out.message = mean ? tr("%1已应用于平均谱。").arg(out.processingMethod)
                               : tr("%1已应用于四维结果。无有效处理值的位置以灰色显示。").arg(out.processingMethod);
            return out;
        };
        launch(split ? tr("正在校验晶体 q、准备参考并处理体素谱…") : tr("正在逐体素处理谱…"),
               std::move(process), split);
    } catch (const std::exception &error) {
        status(QString::fromUtf8(error.what()), true);
    }
}

void BondWorkspace::buildSurfaces() {
    if (m_field.isEmpty() || isBusy()) {
        status(tr("请先选择有有效体素的强度或衬度场。"), true);
        return;
    }
    const auto axes = spatialAxes();
    const auto field = m_field;
    const bool carbon = m_mode->currentIndex() == CarbonContrast;
    const auto secondField = carbon ? m_piField : field;
    const double level = carbon ? m_dipLevel->value() : m_level->value();
    const double second = carbon ? m_piLevel->value() : m_level2->value();
    const bool includeSecond = carbon ? m_showPi->isChecked() : m_secondSurface->isChecked();
    const bool diverging = m_mode->currentIndex() == EnergyDifference || m_lo < 0.;
    const auto color = [&](double value) {
        return BondFigures::fieldColor((value - m_lo) / (m_hi - m_lo), diverging);
    };
    const std::array colors = carbon ? std::array{QColor("#e57918"), QColor(19, 110, 173, 65)}
                                     : std::array{color(level), color(second)};
    launch(tr("正在提取三维等值面…"), [this, axes, field, secondField, level, second, includeSecond, colors, carbon] {
        Work out;
        out.surfaceColors = colors;
        out.surfaces.emplace();
        (*out.surfaces)[0] = Isosurface::extract(axes, field.constData(), field.size(), level, m_stop);
        if (includeSecond)
            (*out.surfaces)[1] = Isosurface::extract(axes, secondField.constData(), secondField.size(), second, m_stop);
        if (carbon) {
            if (!(*out.surfaces)[0].isEmpty())
                out.meshCaption = tr("橙 · 金刚石样谱谷 %1%").arg(compact(level));
            if (!(*out.surfaces)[1].isEmpty())
                out.meshCaption += tr("    蓝 · 石墨样 285/292 比值 %1%").arg(compact(second));
        } else {
            out.meshCaption = tr("阈值 %1%2")
                .arg(compact(level), includeSecond ? tr("    /    %1").arg(compact(second)) : QString{});
        }
        const auto triangles = (*out.surfaces)[0].size() + (*out.surfaces)[1].size();
        out.message = triangles ? tr("等值面已生成，共 %1 个三角形。").arg(triangles)
                                : tr("当前阈值没有等值面，请调整阈值。");
        return out;
    });
}
