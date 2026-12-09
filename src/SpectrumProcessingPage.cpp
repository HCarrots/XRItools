#include "SpectrumProcessingPage.h"
#include "SpectrumPlot.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include <QJsonArray>
#include <QtConcurrent/QtConcurrentRun>
#include <QtWidgets>
#include <cmath>
#include <utility>

namespace {
using WorkspacePaths::Kind;
using WorkspacePaths::Workflow;

const QString inputFilter = QStringLiteral("Spectra (*.h5 *.hdf5 *.nxs *.txt *.tsv);;All files (*)");
constexpr auto defaultPolynomialWindows = "460:510";
constexpr int defaultSmoothingWindow = 7, defaultSmoothingOrder = 2;
constexpr auto totalTarget = "total";
constexpr int resultDisplayRole = Qt::UserRole + 1;
const std::array<QColor, backgroundComponentCount> backgroundColors{
    QColor("#d55e00"), QColor("#996025"), QColor("#8e5ab5"), QColor("#b83e78")};
QDoubleSpinBox *numberBox(double min, double max, double value, int precision = 4) {
    auto box = new QDoubleSpinBox;
    box->setDecimals(precision);
    box->setRange(min, max);
    box->setValue(value);
    box->setKeyboardTracking(false);
    return box;
}
QSpinBox *integerBox(const QString &name, int min, int max, int value) {
    auto box = new QSpinBox;
    box->setObjectName(name);
    box->setRange(min, max);
    box->setValue(value);
    box->setKeyboardTracking(false);
    return box;
}
SpectrumPlot *spectroscopyPlot(const QString &name) {
    auto plot = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    plot->setObjectName(name);
    return plot;
}
QLabel *textLabel() {
    auto label = new QLabel;
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setTextFormat(Qt::PlainText);
    return label;
}
QString formatNumber(double value) {
    return std::isfinite(value) ? QString::number(value, 'g', 7) : QStringLiteral("—");
}
struct MeasuredRange {
    double lo = NAN, hi = NAN, maxSpacing = 0., maximum = -INFINITY, peakEnergy = NAN;
    qsizetype count = 0;
};
MeasuredRange measuredRange(const QVector<double> &axis, const QVector<double> &values) {
    MeasuredRange result;
    for (qsizetype i = 0; i < std::min(axis.size(), values.size()); ++i) {
        if (!std::isfinite(values[i]))
            continue;
        if (result.count == 0)
            result.lo = axis[i];
        else
            result.maxSpacing = std::max(result.maxSpacing, axis[i] - result.hi);
        result.hi = axis[i];
        ++result.count;
        if (values[i] > result.maximum) {
            result.maximum = values[i];
            result.peakEnergy = axis[i];
        }
    }
    return result;
}
SpectrumWindows parseWindows(const QString &text, const QString &label) {
    SpectrumWindows result;
    for (const auto &part : text.split(QRegularExpression("[,，;；]+"), Qt::SkipEmptyParts)) {
        auto pair = part.split(QRegularExpression("[:：]"));
        bool loOk, hiOk;
        double lo = pair.value(0).trimmed().toDouble(&loOk), hi = pair.value(1).trimmed().toDouble(&hiOk);
        if (pair.size() != 2 || !loOk || !hiOk || !std::isfinite(lo) || !std::isfinite(hi) || hi <= lo)
            throw std::runtime_error(
                QObject::tr("%1的格式应为 起点:终点，可用逗号分隔多段。").arg(label).toUtf8().constData());
        result.append({lo, hi});
    }
    return result;
}
} // namespace

SpectrumProcessingPage::SpectrumProcessingPage(QCheckBox &measureCompton, QLineEdit &hfTable, QLineEdit &composition,
                                               QLineEdit &hfShells, QWidget *parent)
    : QWidget(parent), m_measureCompton(&measureCompton), m_hfTable(&hfTable), m_composition(&composition),
      m_hfShells(&hfShells) {
    auto input = new QVBoxLayout(this);
    WorkflowUi::compact(input);
    m_inputControls = new QWidget;
    auto controls = new QVBoxLayout(m_inputControls);
    controls->setContentsMargins(0, 0, 0, 0);
    auto acquisitionBox = new QGroupBox(tr("数据源"));
    auto acquisitionLayout = new QVBoxLayout(acquisitionBox);
    WorkflowUi::compact(acquisitionLayout);
    auto commands = new QFormLayout;
    m_acquisition = new QComboBox;
    m_acquisition->setObjectName("ComptonAcquisition");
    m_acquisition->addItems({QStringLiteral("Full Scan"), tr("独立测量")});
    m_loadWide = WorkflowUi::button("folder-open", tr("选择宽谱文件…"));
    m_loadWide->setObjectName("LoadComptonWideSpectrum");
    m_loadWide->hide();
    commands->addRow(tr("测量方式"), m_acquisition);
    commands->addRow(m_loadWide);
    acquisitionLayout->addLayout(commands);
    controls->addWidget(acquisitionBox);
    const SpectrumHdfLayout defaults;
    auto mapping = new QWidget;
    auto form = new QFormLayout(mapping);
    m_energyPath = new QLineEdit(defaults.energy);
    m_labelsPath = new QLineEdit(defaults.labels);
    m_intensityPath = new QLineEdit(defaults.intensity);
    m_unit = new QLineEdit(defaults.externalIntensityUnit);
    m_kev = new QCheckBox(tr("能量以 keV 存储"));
    m_energyFirst = new QCheckBox(tr("矩阵按 [能量, 晶体] 排列"));
    form->addRow(tr("能量转移数据集"), m_energyPath);
    form->addRow(tr("晶体标签数据集"), m_labelsPath);
    form->addRow(tr("强度数据集"), m_intensityPath);
    form->addRow(tr("外部文件强度单位"), m_unit);
    form->addRow(m_kev);
    form->addRow(m_energyFirst);
    acquisitionLayout->addWidget(WorkflowUi::disclosure(tr("外部 HDF5 数据集映射"), mapping));
    auto previewBox = new QGroupBox(tr("谱线与能区"));
    auto previewLayout = new QVBoxLayout(previewBox);
    WorkflowUi::compact(previewLayout);
    auto selection = new QFormLayout;
    m_inputCrystal = new QComboBox;
    m_inputCrystal->setObjectName("ComptonPeakCrystal");
    m_inputCrystal->setMinimumContentsLength(12);
    m_normalizeNear = new QCheckBox(tr("近边谱按扫描次数归一化"));
    m_normalizeNear->setObjectName("NormalizeComptonNearEdge");
    m_normalizeNear->setToolTip(tr("用第 5 步的叠加强度除以参与叠加的扫描数，并将平均强度用于拼接。"));
    m_limitPeak = new QCheckBox(tr("限定预览能区"));
    m_limitPeak->setObjectName("LimitComptonPeakRange");
    m_peakLo = numberBox(-1e8, 1e8, 0., 6);
    m_peakHi = numberBox(-1e8, 1e8, 0., 6);
    m_peakLo->setObjectName("ComptonPeakMinimum");
    m_peakHi->setObjectName("ComptonPeakMaximum");
    for (auto bound : {m_peakLo, m_peakHi})
        bound->setSuffix(" eV");
    m_splice = WorkflowUi::button("layers", tr("Compton 峰拼接"));
    m_splice->setObjectName("SpliceComptonPeak");
    m_applyFullScan = WorkflowUi::button("layers", tr("使用 Full Scan"));
    m_applyFullScan->setObjectName("ApplyComptonFullScan");
    selection->addRow(tr("预览谱"), m_inputCrystal);
    selection->addRow(m_normalizeNear);
    selection->addRow(m_limitPeak);
    selection->addRow(tr("能区下限"), m_peakLo);
    selection->addRow(tr("能区上限"), m_peakHi);
    previewLayout->addLayout(selection);
    controls->addWidget(previewBox);
    controls->addWidget(m_splice);
    controls->addWidget(m_applyFullScan);
    controls->addStretch();

    auto inputSplit = new QSplitter(Qt::Horizontal);
    inputSplit->setObjectName("ComptonPeakSplitter");
    inputSplit->setChildrenCollapsible(false);
    auto inputScroll = new QScrollArea;
    inputScroll->setWidget(m_inputControls);
    inputScroll->setWidgetResizable(true);
    inputScroll->setFrameShape(QFrame::NoFrame);
    inputScroll->setMinimumWidth(300);
    inputSplit->addWidget(inputScroll);

    auto inputReview = new QWidget;
    auto inputReviewLayout = new QVBoxLayout(inputReview);
    inputReviewLayout->setContentsMargins(4, 0, 0, 0);
    m_inputInfo = textLabel();
    m_inputInfo->setObjectName("ComptonPeakCoverage");
    inputReviewLayout->addWidget(m_inputInfo);
    m_inputPlot = spectroscopyPlot("ComptonPeakSpectrum");
    inputReviewLayout->addWidget(m_inputPlot, 1);
    m_spliceInfo = textLabel();
    m_spliceInfo->setObjectName("ComptonSpliceInfo");
    inputReviewLayout->addWidget(m_spliceInfo);
    inputSplit->addWidget(inputReview);
    inputSplit->setStretchFactor(1, 1);
    inputSplit->setSizes({330, 720});
    input->addWidget(inputSplit, 1);
    m_status[0] = textLabel();
    m_status[0]->setObjectName("ComptonPeakStatus");
    input->addWidget(m_status[0]);

    m_analysisPage = new QWidget;
    auto analysis = new QVBoxLayout(m_analysisPage);
    WorkflowUi::compact(analysis);
    m_fitControls = new QWidget;
    auto fitLayout = new QVBoxLayout(m_fitControls);
    fitLayout->setContentsMargins(0, 0, 0, 0);
    auto sourceBox = new QGroupBox(tr("背景分析输入"));
    auto sourceFields = new QFormLayout(sourceBox);
    m_analysisInputInfo = textLabel();
    m_analysisInputInfo->setObjectName("BackgroundInputInfo");
    sourceFields->addRow(m_analysisInputInfo);
    m_scope = new QComboBox;
    m_scope->setObjectName("BackgroundScope");
    m_scope->addItems({tr("分晶体"), tr("模组谱"), tr("总谱")});
    sourceFields->addRow(tr("处理对象"), m_scope);
    m_fitCrystal = new QComboBox;
    m_fitCrystal->setObjectName("BackgroundDiagnosticCrystal");
    auto previewChoice = new QHBoxLayout;
    previewChoice->addWidget(m_fitCrystal, 1);
    auto previewArrow = [this, previewChoice](const QString &name, int offset, const QString &icon,
                                               const QString &label) {
        auto button = new QToolButton;
        button->setObjectName(name);
        button->setIcon(WorkflowUi::icon(icon));
        button->setIconSize({16, 16});
        button->setToolTip(label);
        button->setAccessibleName(label);
        connect(button, &QToolButton::clicked, this, [this, offset] {
            const int next = m_fitCrystal->currentIndex() + offset;
            if (next >= 0 && next < m_fitCrystal->count())
                m_fitCrystal->setCurrentIndex(next);
        });
        previewChoice->addWidget(button);
        return button;
    };
    m_previousPreview = previewArrow("PreviousBackgroundPreview", -1, "chevron-left", tr("上一条谱"));
    m_nextPreview = previewArrow("NextBackgroundPreview", 1, "chevron-right", tr("下一条谱"));
    sourceFields->addRow(tr("预览谱"), previewChoice);
    m_protected = new QLineEdit;
    m_protected->setObjectName("BackgroundProtectedWindows");
    m_protected->setPlaceholderText(tr("可选，例如 280:310"));
    m_protected->setToolTip(tr("拟合各项时跳过这里的采样点。多段用逗号分隔。"));
    sourceFields->addRow(tr("保护能区 / eV"), m_protected);
    fitLayout->addWidget(sourceBox);

    m_asymmetryRise = numberBox(.01, 100, 1., 3);
    m_asymmetryDecay = numberBox(.01, 100, 1., 3);
    m_asymmetryRise->setKeyboardTracking(true);
    m_asymmetryDecay->setKeyboardTracking(true);

    for (int i = 0; i < backgroundComponentCount; ++i) {
        const auto component = BackgroundComponent(i);
        const auto key = backgroundComponentKey(component);
        auto group = new QGroupBox(componentName(component));
        auto groupLayout = new QVBoxLayout(group);
        WorkflowUi::compact(groupLayout);
        auto command = new QHBoxLayout;
        m_enabledTerms[i] = new QCheckBox(tr("启用"));
        m_enabledTerms[i]->setObjectName("EnableBackground_" + key);
        m_enabledTerms[i]->setChecked(component == BackgroundComponent::Polynomial);
        m_termStatus[i] = textLabel();
        m_fitTerms[i] = WorkflowUi::button("chart-line", tr("拟合"));
        m_fitTerms[i]->setObjectName("FitBackground_" + key);
        command->addWidget(m_enabledTerms[i]);
        command->addWidget(m_termStatus[i], 1);
        command->addWidget(m_fitTerms[i]);
        groupLayout->addLayout(command);

        m_termControls[i] = new QWidget;
        auto fields = new QFormLayout(m_termControls[i]);
        WorkflowUi::compact(fields);
        m_windows[i] = new QLineEdit;
        m_windows[i]->setObjectName("BackgroundWindows_" + key);
        m_windows[i]->setPlaceholderText(tr("起点:终点，多段用逗号分隔"));
        fields->addRow(tr("拟合能区 / eV"), m_windows[i]);
        m_windowErrors[i] = textLabel();
        m_windowErrors[i]->setObjectName("BackgroundWindowError_" + key);
        fields->addRow(m_windowErrors[i]);
        if (component == BackgroundComponent::Polynomial) {
            m_windows[i]->setText(defaultPolynomialWindows);
            m_polynomialOrder = integerBox("BackgroundPolynomialOrder", 0, maxBackgroundPolynomialOrder, 1);
            fields->addRow(tr("多项式阶数"), m_polynomialOrder);
        } else if (component == BackgroundComponent::HfCore) {
            group->setToolTip(tr("HF 壳层与组分在「数据与 ROI」中设置。"));
        } else if (component == BackgroundComponent::Asymmetry) {
            fields->addRow(tr("上升宽度 / a.u."), m_asymmetryRise);
            fields->addRow(tr("衰减宽度 / a.u."), m_asymmetryDecay);
        }
        groupLayout->addWidget(m_termControls[i]);
        fitLayout->addWidget(group);
        auto changed = [this, i] {
            resetAnalysis(i);
            emit analysisParametersEdited();
        };
        connect(m_enabledTerms[i], &QCheckBox::toggled, this, changed);
        connect(m_windows[i], &QLineEdit::textChanged, this, changed);
        if (component == BackgroundComponent::Polynomial)
            connect(m_polynomialOrder, &QSpinBox::valueChanged, this, changed);
        connect(m_fitTerms[i], &QPushButton::clicked, this, [this, component] { fitOne(component); });
    }
    m_statusButton = WorkflowUi::button("layers", tr("背景拟合状态"));
    m_statusButton->setObjectName("OpenBackgroundFitStatus");
    m_statusButton->setAutoDefault(false);
    fitLayout->addWidget(m_statusButton);
    connect(m_statusButton, &QPushButton::clicked, this, &SpectrumProcessingPage::openBackgroundStatus);
    m_subtract = WorkflowUi::button("filter", tr("扣除"), UiTheme::Tone::Ready);
    m_subtract->setObjectName("SubtractCurrentBackground");
    m_subtract->setAutoDefault(false);
    connect(m_subtract, &QPushButton::clicked, this, &SpectrumProcessingPage::subtractCurrent);
    fitLayout->addStretch();
    auto scroll = new QScrollArea;
    scroll->setWidget(m_fitControls);
    scroll->setWidgetResizable(true);
    scroll->setMinimumWidth(340);
    scroll->setFrameShape(QFrame::NoFrame);
    auto fitSidebar = new QWidget;
    fitSidebar->setObjectName("BackgroundParameters");
    auto sidebarLayout = new QVBoxLayout(fitSidebar);
    sidebarLayout->setContentsMargins(0, 0, 0, 0);
    sidebarLayout->addWidget(scroll, 1);
    auto backgroundSplit = new QSplitter(Qt::Horizontal);
    backgroundSplit->setChildrenCollapsible(false);
    backgroundSplit->addWidget(fitSidebar);
    auto preview = new QWidget;
    auto backgroundPreviewLayout = new QHBoxLayout(preview);
    backgroundPreviewLayout->setContentsMargins(0, 0, 0, 0);
    backgroundPreviewLayout->setSpacing(4);
    auto toggle = WorkflowUi::sidePanelToggle(fitSidebar, tr("收起参数面板"), tr("展开参数面板"));
    toggle->setObjectName("ToggleBackgroundParameters");
    backgroundPreviewLayout->addWidget(toggle, 0, Qt::AlignTop);
    auto review = new QVBoxLayout;
    backgroundPreviewLayout->addLayout(review, 1);
    m_fitPlot = spectroscopyPlot("MomentumBackgroundDiagnostics");
    review->addWidget(m_fitPlot, 1);
    m_fitInfo = textLabel();
    review->addWidget(m_fitInfo);
    backgroundSplit->addWidget(preview);
    backgroundSplit->setStretchFactor(1, 1);
    backgroundSplit->setSizes({360, 700});
    analysis->addWidget(backgroundSplit, 1);
    auto runStatus = new QHBoxLayout;
    runStatus->addWidget(m_status[1] = textLabel(), 1);
    m_cancelButton = WorkflowUi::button("square", tr("取消分析"), UiTheme::Tone::Stop);
    m_cancelButton->hide();
    runStatus->addWidget(m_cancelButton);
    analysis->addLayout(runStatus);

    m_resultPage = new QWidget;
    auto results = new QVBoxLayout(m_resultPage);
    WorkflowUi::compact(results);
    m_resultControls = new QWidget;
    auto resultControls = new QVBoxLayout(m_resultControls);
    resultControls->setContentsMargins(0, 0, 0, 0);
    auto resultOptions = new QGroupBox(tr("谱图设置"));
    m_resultFields = new QFormLayout(resultOptions);
    WorkflowUi::compact(m_resultFields);
    m_resultChoice = new QComboBox;
    m_resultChoice->setObjectName("BackgroundResultSpectrum");
    m_resultView = new QComboBox;
    m_resultView->setObjectName("BackgroundResultView");
    m_resultView->addItems({tr("扣除后"), tr("原谱与背景分量")});
    m_resultLo = numberBox(-1e8, 1e8, 520, 6);
    m_resultHi = numberBox(-1e8, 1e8, 600, 6);
    m_resultLo->setObjectName("CorrectedEnergyMinimum");
    m_resultHi->setObjectName("CorrectedEnergyMaximum");
    for (auto bound : {m_resultLo, m_resultHi})
        bound->setSuffix(" eV");
    m_resultFields->addRow(tr("结果谱"), WorkflowUi::spectrumChooser(
        m_resultChoice, "NearEdgeSpectrum", tr("上一条谱"), tr("下一条谱")));
    m_resultFields->addRow(tr("显示内容"), m_resultView);
    m_resultFields->addRow(tr("能区下限"), m_resultLo);
    m_resultFields->addRow(tr("能区上限"), m_resultHi);
    resultControls->addWidget(resultOptions);

    auto smoothingOptions = new QGroupBox(tr("谱平滑"));
    auto smoothingFields = new QFormLayout(smoothingOptions);
    WorkflowUi::compact(smoothingFields);
    m_smoothSpectrum = new QCheckBox(tr("Savitzky–Golay 平滑"));
    m_smoothSpectrum->setObjectName("CompareSmoothedSpectrum");
    m_smoothingWindow = integerBox("SpectrumSmoothingWindow", 5, 51, defaultSmoothingWindow);
    m_smoothingWindow->setSingleStep(2);
    m_smoothingOrder = integerBox("SpectrumSmoothingOrder", 1, 3, defaultSmoothingOrder);
    m_smoothingWindow->setEnabled(false);
    m_smoothingOrder->setEnabled(false);
    smoothingFields->addRow(m_smoothSpectrum);
    smoothingFields->addRow(tr("窗口点数（奇数）"), m_smoothingWindow);
    smoothingFields->addRow(tr("多项式阶数"), m_smoothingOrder);
    resultControls->addWidget(smoothingOptions);

    auto exportOptions = new QGroupBox(tr("保存当前能区"));
    auto exportLayout = new QVBoxLayout(exportOptions);
    WorkflowUi::compact(exportLayout);
    m_saveResult = WorkflowUi::button("save", tr("保存为 HDF5…"));
    m_saveResult->setObjectName("SaveNearEdgeHdf5");
    m_saveText = WorkflowUi::button("save", tr("保存为文本…"));
    m_saveText->setObjectName("SaveNearEdgeText");
    exportLayout->addWidget(m_saveResult);
    exportLayout->addWidget(m_saveText);
    resultControls->addWidget(exportOptions);
    resultControls->addStretch();

    auto resultSplit = new QSplitter(Qt::Horizontal);
    resultSplit->setObjectName("NearEdgeResultSplitter");
    resultSplit->setChildrenCollapsible(false);
    m_resultControls->setMinimumWidth(280);
    resultSplit->addWidget(m_resultControls);
    auto resultPreview = new QWidget;
    auto resultPreviewLayout = new QVBoxLayout(resultPreview);
    resultPreviewLayout->setContentsMargins(4, 0, 0, 0);
    m_resultPlot = spectroscopyPlot("CorrectedCrystalSpectrum");
    resultPreviewLayout->addWidget(m_resultPlot, 1);
    resultPreviewLayout->addWidget(m_resultInfo = textLabel());
    resultSplit->addWidget(resultPreview);
    resultSplit->setStretchFactor(1, 1);
    resultSplit->setSizes({300, 760});
    results->addWidget(resultSplit, 1);
    results->addWidget(m_status[2] = textLabel());

    auto spliceSettingsChanged = [this] {
        resetSplice();
        emit comptonParametersEdited();
    };
    connect(m_acquisition, &QComboBox::currentIndexChanged, this, spliceSettingsChanged);
    auto wideMappingChanged = [this] {
        ++m_wideRevision;
        m_wide = {};
        if (separateAcquisition()) {
            resetSplice();
            emit comptonParametersEdited();
        }
    };
    for (auto edit : {m_energyPath, m_labelsPath, m_intensityPath, m_unit})
        connect(edit, &QLineEdit::textChanged, this, wideMappingChanged);
    for (auto option : {m_kev, m_energyFirst})
        connect(option, &QCheckBox::toggled, this, wideMappingChanged);
    connect(m_loadWide, &QPushButton::clicked, this, [this] {
        auto suggestion = m_wideFile;
        if (suggestion.isEmpty())
            suggestion = QDir(WorkspacePaths::directory(Workflow::Spectroscopy, Kind::Result)).filePath("spectra.h5");
        const auto path = WorkflowUi::selectSource(this, m_availableFiles, suggestion,
                                                   tr("选择 Compton 宽谱文件"), inputFilter);
        if (!path.isEmpty()) {
            ++m_wideRevision;
            m_wide = {};
            m_wideFile.clear();
            resetSplice();
            emit comptonParametersEdited();
            loadWide(QFileInfo(path).absoluteFilePath());
        }
    });
    connect(m_limitPeak, &QCheckBox::toggled, this, &SpectrumProcessingPage::refreshInput);
    connect(m_normalizeNear, &QCheckBox::toggled, this, [this, spliceSettingsChanged] {
        if (separateAcquisition())
            spliceSettingsChanged();
    });
    for (auto bound : {m_peakLo, m_peakHi})
        connect(bound, &QDoubleSpinBox::valueChanged, this, &SpectrumProcessingPage::refreshInput);
    connect(m_splice, &QPushButton::clicked, this, [this] { startSplice(); });
    connect(m_applyFullScan, &QPushButton::clicked, this, [this] {
        if (!separateAcquisition() && prepareAnalysisInput(false)) {
            emit comptonInputApplied();
            message(tr("已使用 Full Scan 作为背景分析输入。"));
        }
    });
    connect(m_scope, &QComboBox::currentIndexChanged, this, [this] {
        m_scopeIndex = m_scope->currentIndex();
        refreshAnalysisInput();
        if (hasAnalysisResults())
            emit analysisCompleted(background().results.size() == m_targets.size());
        else
            emit analysisParametersEdited();
    });
    connect(m_cancelButton, &QPushButton::clicked, this, [this] {
        m_cancel.store(true);
        message(tr("正在取消…"));
    });
    connect(m_inputCrystal, &QComboBox::currentIndexChanged, this, &SpectrumProcessingPage::refreshInput);
    connect(m_fitCrystal, &QComboBox::currentIndexChanged, this, [this] {
        refreshAnalysis();
        refreshButtons();
    });
    connect(m_protected, &QLineEdit::textChanged, this, [this] {
        resetAnalysis();
        emit analysisParametersEdited();
    });
    for (auto edit : {m_hfTable, m_composition, m_hfShells})
        connect(edit, &QLineEdit::textChanged, this, [this] {
            resetAnalysis(int(BackgroundComponent::HfCore));
            emit analysisParametersEdited();
        });
    for (auto spin : {m_asymmetryRise, m_asymmetryDecay})
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this] {
            resetAnalysis(int(BackgroundComponent::Asymmetry));
            emit analysisParametersEdited();
        });
    connect(m_resultChoice, &QComboBox::currentIndexChanged, this, &SpectrumProcessingPage::refreshResult);
    connect(m_resultView, &QComboBox::currentIndexChanged, this, &SpectrumProcessingPage::refreshResult);
    for (auto spin : {m_resultLo, m_resultHi})
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this] { refreshResult(); });
    connect(m_smoothSpectrum, &QCheckBox::toggled, this, [this](bool enabled) {
        m_smoothingWindow->setEnabled(enabled);
        m_smoothingOrder->setEnabled(enabled);
        refreshResult();
    });
    connect(m_smoothingWindow, &QSpinBox::valueChanged, this, [this](int points) {
        if (points % 2 == 0) {
            const QSignalBlocker block(m_smoothingWindow);
            m_smoothingWindow->setValue(points + 1);
        }
        refreshResult();
    });
    connect(m_smoothingOrder, &QSpinBox::valueChanged, this, &SpectrumProcessingPage::refreshResult);
    connect(m_saveResult, &QPushButton::clicked, this, [this] { saveResult(ResultFormat::Hdf5); });
    connect(m_saveText, &QPushButton::clicked, this, [this] { saveResult(ResultFormat::Text); });
    connect(&m_watcher, &QFutureWatcher<Work>::finished, this, [this] {
        auto result = m_watcher.result();
        m_busy = false;
        if (result.wide && !result.wide->crystalEnergyEv.isEmpty() && result.wideRevision != m_wideRevision) {
            result.wide.reset();
            result.error = true;
            result.message = tr("ROI 或谱学配置已更新，请重新读取原始宽谱。");
        }
        if (result.wide) {
            m_wideFile = result.wideFile;
            m_wide = std::move(*result.wide);
            if (!m_wide.wideCrystals.isEmpty()) {
                m_wide.crystals = std::move(m_wide.wideCrystals);
                m_wide.pointSources.clear();
                m_wide.sources = {m_wide.sources.value(0)};
            }
            resetSplice();
        }
        bool inputReady = false;
        bool stitched = false;
        if (result.stitched) {
            if (!m_cancel.load() && result.stitchRevision == m_stitchRevision) {
                m_stitched = std::move(*result.stitched);
                stitched = true;
                refreshInput();
                if (result.enterAnalysis)
                    inputReady = prepareAnalysisInput();
            } else {
                result.message = tr("输入谱已改变，请重新拼接。");
            }
        }
        if (m_cancel.load() || ((result.term || result.backgroundTransfer) &&
                               result.analysisRevision != m_analysisRevision)) {
            result.term.reset();
            result.transferredFits.clear();
            result.message = m_cancel.load() ? tr("已取消。") : tr("输入谱已更新，请重新拟合。");
            result.error = false;
        }
        if (result.term) {
            auto &preview = background().previews[result.target];
            result.term->corrected.clear();
            preview.terms.insert(result.component, std::move(*result.term));
            preview.total = sumBackground(m_targets.constFind(result.target).value(), preview.terms);
            background().savedFits.insert(result.target, preview);
            background().previewEdited.insert(result.target);
            refreshAnalysis();
            refreshBackgroundStatus();
        }
        if (result.backgroundTransfer) {
            for (auto scope = result.transferredFits.begin(); scope != result.transferredFits.end(); ++scope) {
                auto &state = m_backgrounds.at(scope.key());
                for (auto fit = scope->begin(); fit != scope->end(); ++fit) {
                    state.previewEdited.remove(fit.key());
                    state.results.insert(fit.key(), std::move(fit.value()));
                }
            }
            if (!result.transferredFits.isEmpty())
                refreshSubtractionResults(result.transferredFits.contains(m_scopeIndex));
            UiTheme::setStatus(m_transferStatus, result.message,
                               result.error ? UiTheme::Tone::Error : UiTheme::Tone::Neutral);
        }
        message(result.message.isEmpty() ? tr("已取消。") : result.message, result.error);
        m_inputControls->setEnabled(true);
        m_fitControls->setEnabled(true);
        m_resultControls->setEnabled(true);
        m_cancelButton->hide();
        refreshButtons();
        emit busyChanged();
        if (stitched)
            emit comptonInputApplied();
        if (inputReady)
            emit analysisInputReady();
        if (!result.exportPath.isEmpty())
            emit resultSaved(result.exportFormat, result.exportPath);
    });
    refreshInput();
    refreshAnalysisInput();
}

SpectrumProcessingPage::~SpectrumProcessingPage() {
    m_cancel.store(true);
    m_watcher.waitForFinished();
}

QJsonObject SpectrumProcessingPage::backgroundConfigurationDefaults() {
    QJsonObject defaults{{"background_scope", int(PerCrystal)}, {"background_protected_ev", ""},
                         {"hf_table", ""}, {"hf_composition", ""},
                         {"background_hf_shells", ""}, {"background_asymmetry_rise", 1.},
                         {"background_asymmetry_decay", 1.}, {"compton_acquisition", int(Continuous)},
                         {"compton_limit_preview", false}, {"compton_preview_min_ev", 0.},
                         {"compton_preview_max_ev", 0.}, {"background_result_view", 0},
                         {"background_polynomial_order", 1}, {"result_smoothing_enabled", false},
                         {"result_smoothing_window_points", defaultSmoothingWindow},
                         {"result_smoothing_order", defaultSmoothingOrder}};
    // Plans created before this option always exposed step 6 and all background terms.
    defaults["compton_measured"] = true;
    for (int i = 0; i < backgroundComponentCount; ++i) {
        const auto component = BackgroundComponent(i);
        const auto key = backgroundComponentKey(component);
        const bool polynomial = component == BackgroundComponent::Polynomial;
        defaults["background_enable_" + key] = polynomial;
        defaults["background_windows_" + key] = polynomial ? defaultPolynomialWindows : "";
    }
    return defaults;
}

QMap<QString, QWidget *> SpectrumProcessingPage::configurationFields() const {
    QMap<QString, QWidget *> fields{{"external_energy_dataset", m_energyPath},
                                  {"external_labels_dataset", m_labelsPath},
                                  {"external_intensity_dataset", m_intensityPath},
                                  {"external_intensity_unit", m_unit},
                                  {"external_energy_kev", m_kev},
                                  {"external_energy_first", m_energyFirst},
                                  {"normalize_near_edge_by_scan_count", m_normalizeNear},
                                  {"compton_measured", m_measureCompton},
                                  {"compton_acquisition", m_acquisition},
                                  {"compton_limit_preview", m_limitPeak},
                                  {"compton_preview_min_ev", m_peakLo},
                                  {"compton_preview_max_ev", m_peakHi},
                                  {"background_scope", m_scope},
                                  {"background_polynomial_order", m_polynomialOrder},
                                  {"background_protected_ev", m_protected},
                                  {"background_hf_shells", m_hfShells},
                                  {"background_asymmetry_rise", m_asymmetryRise},
                                  {"background_asymmetry_decay", m_asymmetryDecay},
                                  {"hf_table", m_hfTable},
                                  {"hf_composition", m_composition},
                                  {"background_result_view", m_resultView},
                                  {"result_smoothing_enabled", m_smoothSpectrum},
                                  {"result_smoothing_window_points", m_smoothingWindow},
                                  {"result_smoothing_order", m_smoothingOrder},
                                  {"result_energy_min_ev", m_resultLo},
                                  {"result_energy_max_ev", m_resultHi}};
    for (int i = 0; i < backgroundComponentCount; ++i) {
        const auto component = BackgroundComponent(i);
        const auto key = backgroundComponentKey(component);
        fields["background_enable_" + key] = m_enabledTerms[i];
        fields["background_windows_" + key] = m_windows[i];
    }
    return fields;
}

void SpectrumProcessingPage::restoreWideFile(const QString &wideFile) {
    m_wideFile = wideFile;
    refreshInput();
}

void SpectrumProcessingPage::resetInputs() {
    ++m_wideRevision;
    m_current = {};
    m_wide = {};
    m_wideFile.clear();
    m_acquisition->setCurrentIndex(Continuous);
    m_limitPeak->setChecked(false);
    m_normalizeNear->setChecked(false);
    resetSplice();
    message({});
}

void SpectrumProcessingPage::restoreWideIfNeeded() {
    if (!m_busy && separateAcquisition() && m_wide.crystals.isEmpty() &&
        !m_wideFile.isEmpty() && !m_current.crystals.isEmpty())
        loadWide(m_wideFile);
}

void SpectrumProcessingPage::updateComptonMeasurement(bool applyDefaults) {
    if (applyDefaults) {
        for (int i = int(BackgroundComponent::HfCore); i < backgroundComponentCount; ++i) {
            const QSignalBlocker block(m_enabledTerms[i]);
            m_enabledTerms[i]->setChecked(m_measureCompton->isChecked());
        }
    }
    resetSplice();
    emit analysisParametersEdited();
}

void SpectrumProcessingPage::loadWide(const QString &path) {
    const auto mapping = hdfLayout();
    std::optional<WideScanCalibration> calibration;
    try {
        if (m_getWideCalibration)
            calibration = m_getWideCalibration();
    } catch (const std::exception &error) {
        message(QString::fromUtf8(error.what()), true);
        return;
    }
    start(tr("正在载入宽谱…"),
          [this, path, mapping, calibration, revision = m_wideRevision] {
              Work result;
              result.wide = SpectrumProcessing::loadWideReference(
                  path, mapping, calibration ? &*calibration : nullptr, m_cancel);
              result.wideRevision = revision;
              result.wideFile = path;
              result.message = tr("已载入宽谱 %1。").arg(QFileInfo(path).fileName());
              return result;
          }, false);
}

void SpectrumProcessingPage::setCurrentResult(ProcessedSpectrum result) {
    if (result.crystals.isEmpty()) {
        ++m_wideRevision;
        if (!m_wide.crystalEnergyEv.isEmpty())
            m_wide = {};
    }
    m_current = std::move(result);
    resetSplice();
}

bool SpectrumProcessingPage::prepareAnalysisInput(bool allowSplice) {
    if (m_busy)
        return false;
    if (!m_analysisInput.crystals.isEmpty())
        return true;
    if (m_current.crystals.isEmpty()) {
        message(tr("请先在第 5 步生成原始谱。"), true);
        return false;
    }
    const bool separate = separateAcquisition();
    if (separate && m_stitched.crystals.isEmpty()) {
        if (!allowSplice)
            return false;
        if (m_wide.crystals.isEmpty()) {
            if (m_wideFile.isEmpty())
                message(tr("请选择 Compton 宽谱文件。"), true);
            else
                restoreWideIfNeeded();
        } else {
            startSplice(true);
        }
        return false;
    }
    m_analysisInput = separate ? m_stitched : m_current;
    refreshAnalysisInput();
    return true;
}

bool SpectrumProcessingPage::ensureAnalysis() {
    if (m_busy)
        return false;
    if (!background().results.isEmpty()) {
        refreshResult();
        return true;
    }
    message(tr("请先完成当前谱的扣除，或在「背景拟合状态」应用已有背景。"));
    return false;
}

bool SpectrumProcessingPage::separateAcquisition() const {
    return m_measureCompton->isChecked() && m_acquisition->currentIndex() == Separate;
}

const ProcessedSpectrum &SpectrumProcessingPage::peakInput() const {
    return separateAcquisition() ? m_wide : m_current;
}

QStringList SpectrumProcessingPage::previewCrystals(QStringList labels) const {
    const auto choice = m_inputCrystal->currentData().toString();
    if (choice.startsWith("crystal:"))
        return {choice.mid(8)};
    if (choice.startsWith("module:")) {
        const auto prefix = choice.mid(7) + '-';
        labels.removeIf([&](const QString &label) { return !label.startsWith(prefix); });
    }
    return labels;
}

void SpectrumProcessingPage::refreshPreviewChoices(const QStringList &labels) {
    QList<QPair<QString, QString>> entries;
    if (!labels.isEmpty()) {
        entries.append(qMakePair(tr("总谱"), QStringLiteral("total")));
        for (const auto *module : {"VB", "HL", "VU", "HB", "VD"}) {
            const auto name = QString::fromLatin1(module);
            const auto prefix = name + '-';
            if (std::any_of(labels.cbegin(), labels.cend(),
                            [&](const QString &label) { return label.startsWith(prefix); }))
                entries.append(qMakePair(tr("%1 模组谱").arg(name), "module:" + name));
        }
        for (const auto &label : labels)
            entries.append(qMakePair(label, "crystal:" + label));
    }
    QStringList shown, wanted;
    for (int i = 0; i < m_inputCrystal->count(); ++i)
        shown.append(m_inputCrystal->itemData(i).toString());
    for (const auto &entry : entries)
        wanted.append(entry.second);
    if (shown == wanted)
        return;
    const auto choice = m_inputCrystal->currentData();
    const QSignalBlocker block(m_inputCrystal);
    m_inputCrystal->clear();
    for (const auto &entry : entries)
        m_inputCrystal->addItem(entry.first, entry.second);
    if (const auto i = m_inputCrystal->findData(choice); i >= 0)
        m_inputCrystal->setCurrentIndex(i);
}

void SpectrumProcessingPage::resetSplice() {
    ++m_stitchRevision;
    ++m_analysisRevision;
    m_backgrounds = {};
    m_stitched = {};
    m_analysisInput = {};
    m_status[0]->clear();
    refreshInput();
    refreshAnalysisInput();
}

void SpectrumProcessingPage::startSplice(bool enterAnalysis) {
    if (m_busy || m_wide.crystals.isEmpty() || m_current.crystals.isEmpty())
        return;
    start(tr("正在拼接 Compton 宽谱与近边谱…"),
          [this, wide = m_wide, near = m_current, average = m_normalizeNear->isChecked(),
           revision = m_stitchRevision, enterAnalysis] {
              Work result;
              result.stitched = SpectrumProcessing::spliceCompton(wide, near, average, m_cancel);
              result.stitchRevision = revision;
              result.enterAnalysis = enterAnalysis;
              result.message = tr("已完成 Compton 峰拼接。");
              return result;
          }, false);
}

SpectrumHdfLayout SpectrumProcessingPage::hdfLayout() const {
    return {m_energyPath->text().trimmed(),
            m_labelsPath->text().trimmed(),
            m_intensityPath->text().trimmed(),
            m_unit->text().trimmed(),
            m_kev->isChecked(),
            m_energyFirst->isChecked()};
}

QString SpectrumProcessingPage::componentName(BackgroundComponent component) const {
    switch (component) {
    case BackgroundComponent::Polynomial: return tr("多项式背景");
    case BackgroundComponent::HfCore: return tr("HF-core 拟合");
    case BackgroundComponent::ComptonPeak: return tr("Compton 峰拟合背景");
    case BackgroundComponent::Asymmetry: return tr("非对称函数修正");
    case BackgroundComponent::Count: return {};
    }
    return {};
}

QString SpectrumProcessingPage::targetName(const QString &key) const {
    return targetName(m_scopeIndex, key);
}

QString SpectrumProcessingPage::targetName(int scope, const QString &key) const {
    if (scope == TotalSpectrum)
        return tr("总谱");
    if (scope == ByModule)
        return tr("%1 模组谱").arg(key);
    return key;
}

QString SpectrumProcessingPage::scopeName(int scope) const {
    return m_scope->itemText(scope);
}

bool SpectrumProcessingPage::componentAvailable(BackgroundComponent component) const {
    return component == BackgroundComponent::Polynomial ||
           (m_measureCompton->isChecked() &&
            (m_scope->currentIndex() == PerCrystal || component == BackgroundComponent::ComptonPeak));
}

bool SpectrumProcessingPage::componentEnabled(BackgroundComponent component) const {
    return componentAvailable(component) && m_enabledTerms[int(component)]->isChecked();
}

bool SpectrumProcessingPage::hasEnabledBackground() const {
    for (int i = 0; i < backgroundComponentCount; ++i)
        if (componentEnabled(BackgroundComponent(i)))
            return true;
    return false;
}

bool SpectrumProcessingPage::canFit(BackgroundComponent component) const {
    const int index = int(component);
    if (m_busy || m_fitCrystal->currentIndex() < 0 || !componentEnabled(component))
        return false;
    const auto preview = background().previews.constFind(m_fitCrystal->currentData().toString());
    if (preview != background().previews.cend() && preview->terms.contains(component))
        return false;
    for (int i = 0; i < index; ++i)
        if (componentEnabled(BackgroundComponent(i)) &&
            (preview == background().previews.cend() || !preview->terms.contains(BackgroundComponent(i))))
            return false;
    return true;
}

bool SpectrumProcessingPage::previewComplete() const {
    if (m_fitCrystal->currentIndex() < 0)
        return false;
    const auto preview = background().previews.constFind(m_fitCrystal->currentData().toString());
    for (int i = 0; i < backgroundComponentCount; ++i)
        if (componentEnabled(BackgroundComponent(i)) &&
            (preview == background().previews.cend() || !preview->terms.contains(BackgroundComponent(i))))
            return false;
    return true;
}

QString SpectrumProcessingPage::fitWindowError(BackgroundComponent component) const {
    const auto target = m_targets.constFind(m_fitCrystal->currentData().toString());
    if (target == m_targets.cend() || !componentEnabled(component))
        return {};
    try {
        StagedBackgroundSettings options;
        options.windows[int(component)] = parseWindows(m_windows[int(component)]->text(), componentName(component));
        options.protectedWindows = parseWindows(m_protected->text(), tr("保护能区"));
        const auto windows = backgroundFitWindows(component, options);
        const auto &energy = m_analysisInput.energyEv;
        const auto geometry = m_analysisInput.geometry.value(target.key());
        std::optional<ComptonProfile::Scattering> scattering;
        if (component == BackgroundComponent::Asymmetry)
            scattering.emplace(geometry);
        const int minimum = component == BackgroundComponent::Polynomial ? m_polynomialOrder->value() + 1
                            : component == BackgroundComponent::ComptonPeak ? 8 : 2;
        int points = 0;
        bool negativePz = false, positivePz = false;
        double measuredMinimum = NAN, measuredMaximum = NAN;
        for (qsizetype i = 0; i < energy.size(); ++i) {
            if (!std::isfinite(target.value()[i]))
                continue;
            if (!std::isfinite(measuredMinimum))
                measuredMinimum = energy[i];
            measuredMaximum = energy[i];
            if (!std::any_of(windows.cbegin(), windows.cend(), [&](const auto &window) {
                    return window.first <= energy[i] && energy[i] <= window.second;
                }))
                continue;
            ++points;
            if (scattering) {
                const double pz = scattering->pz(geometry.analyzerKev + energy[i] / 1000.);
                negativePz |= pz < 0.;
                positivePz |= pz > 0.;
            }
            if (points >= minimum && (!scattering || (negativePz && positivePz)))
                return {};
        }
        if (!std::isfinite(measuredMinimum))
            return tr("当前谱没有有效采样点。");
        if (scattering && points >= minimum)
            return tr("非对称修正的拟合能区须覆盖 pz = 0 两侧。");
        return tr("拟合能区内有 %1 个有效点，至少需要 %2 个。实测范围 %3–%4 eV。")
            .arg(points).arg(minimum).arg(formatNumber(measuredMinimum), formatNumber(measuredMaximum));
    } catch (const std::exception &error) {
        return QString::fromUtf8(error.what());
    }
}

StagedBackgroundSettings SpectrumProcessingPage::settings(int last) const {
    StagedBackgroundSettings out;
    out.polynomialOrder = m_polynomialOrder->value();
    for (int i = 0; i <= last; ++i) {
        const auto component = BackgroundComponent(i);
        if (!componentEnabled(component))
            continue;
        out.windows[i] = parseWindows(m_windows[i]->text(), componentName(component));
        if (out.windows[i].isEmpty())
            throw std::runtime_error(tr("请填写「%1」的拟合能区。").arg(componentName(component)).toUtf8().constData());
    }
    if (hasEnabledBackground())
        out.protectedWindows = parseWindows(m_protected->text(), tr("保护能区"));
    out.hfTable = effectiveHfTable(m_hfTable->text());
    out.composition = m_composition->text().trimmed();
    out.hfShells = backgroundHfShellSelection(m_hfShells->text());
    out.asymmetryRise = m_asymmetryRise->value();
    out.asymmetryDecay = m_asymmetryDecay->value();
    return out;
}

void SpectrumProcessingPage::fitOne(BackgroundComponent component) {
    if (!canFit(component) || !fitWindowError(component).isEmpty())
        return;
    try {
        const auto parameters = settings(int(component));
        const auto target = m_fitCrystal->currentData().toString();
        const auto preview = background().previews.constFind(target);
        const auto residual = preview == background().previews.cend() ? m_targets.value(target) : preview->total.corrected;
        const auto geometry = m_analysisInput.geometry.value(target);
        const auto name = componentName(component);
        start(tr("正在拟合 %1…").arg(name),
              [this, parameters, target, residual, geometry, name, component, energy = m_analysisInput.energyEv,
               revision = m_analysisRevision] {
                  Work result;
                  result.term = fitBackgroundComponent(component, parameters, energy, residual, geometry, m_cancel);
                  result.target = target;
                  result.component = component;
                  result.analysisRevision = revision;
                  result.message = tr("已拟合 %1。").arg(name);
                  return result;
              });
    } catch (const std::exception &ex) {
        message(QString::fromUtf8(ex.what()), true);
    }
}

void SpectrumProcessingPage::subtractCurrent() {
    if (!m_subtract->isEnabled())
        return;
    const auto label = m_fitCrystal->currentData().toString();
    StagedSpectrumFit fit;
    if (hasEnabledBackground())
        fit = background().previews.value(label);
    fit.total = sumBackground(m_targets.constFind(label).value(), fit.terms);
    const bool raw = fit.terms.isEmpty();
    storeSubtraction(m_scopeIndex, label, std::move(fit));
    message(raw ? tr("已保留 %1 的原谱。").arg(targetName(label))
                : tr("已扣除 %1 的背景。").arg(targetName(label)));
}

void SpectrumProcessingPage::storeSubtraction(int scope, const QString &label, StagedSpectrumFit fit) {
    auto &state = m_backgrounds.at(scope);
    state.results.insert(label, std::move(fit));
    state.previewEdited.remove(label);
    refreshSubtractionResults(scope == m_scopeIndex);
}

void SpectrumProcessingPage::refreshSubtractionResults(bool currentScopeChanged) {
    refreshResultChoices();
    refreshAnalysis();
    refreshButtons();
    refreshBackgroundStatus();
    if (currentScopeChanged)
        emit analysisCompleted(background().results.size() == m_targets.size());
}

QString SpectrumProcessingPage::describeBackground(BackgroundComponent component, const CrystalBackground &fit) const {
    const auto &p = fit.parameters;
    auto value = [&](const char *key) { return formatNumber(p.value(QLatin1String(key)).toDouble(NAN)); };
    QString formula, parameters;
    switch (component) {
    case BackgroundComponent::Polynomial: {
        formula = QStringLiteral("B(E) = Σ cₖ [(E − E₀)/s]ᵏ");
        QStringList coefficients;
        for (const auto &entry : p.value("coefficients_ascending").toArray())
            coefficients.append(formatNumber(entry.toDouble(NAN)));
        parameters = tr("阶数 %1 · E₀ %2 eV · s %3 eV\ncₖ（从常数项起）= %4")
                         .arg(p.value("order").toInt()).arg(value("energy_center_ev"), value("energy_scale_ev"),
                                                           coefficients.join(", "));
        break;
    }
    case BackgroundComponent::ComptonPeak:
        formula = QStringLiteral("B(E) = H [1 + (2^(1/m) − 1) (2(E − E₀)/w)²]^(−m)");
        parameters = tr("H %1 · E₀ %2 eV · w (FWHM) %3 eV · m %4")
                         .arg(formatNumber(fit.peakHeight), formatNumber(fit.centerEv), formatNumber(fit.fwhmEv),
                              formatNumber(fit.exponent));
        break;
    case BackgroundComponent::HfCore:
        formula = QStringLiteral("B(E) = a · S_core(E) / C(E)");
        parameters = tr("a %1 · 壳层 %2\nHF 表 %3 · 组分 %4")
                         .arg(value("scale"), p.value("resolved_shells").toObject().keys().join(", "),
                              p.value("hf_table").toString(), p.value("composition").toString());
        break;
    case BackgroundComponent::Asymmetry:
        formula = QStringLiteral("B(E) = a · tanh(pz/r) · exp[−(pz/d)^4] / [q(E) C(E)]");
        parameters = tr("a %1 · r %2 a.u. · d %3 a.u.").arg(value("scale"), value("rise_au"), value("decay_au"));
        break;
    case BackgroundComponent::Count:
        return {};
    }
    if (component == BackgroundComponent::HfCore || component == BackgroundComponent::Asymmetry)
        parameters += '\n' + tr("分析器能量 %1 keV · 散射角 %2° · C(E) 为截面修正因子")
                                    .arg(value("analyzer_kev"), value("scattering_angle_deg"));
    QStringList ranges;
    for (const auto &[lo, hi] : fit.settings.windows)
        ranges.append(QStringLiteral("%1–%2").arg(formatNumber(lo), formatNumber(hi)));
    parameters += '\n' + tr("有效拟合能区 %1 eV · R² %2").arg(ranges.join(", "), formatNumber(fit.rSquared));
    if (p.contains("background_source"))
        parameters += '\n' + tr("背景来源 %1").arg(p.value("background_source").toString());
    return QStringList{componentName(component), formula, parameters}.join('\n');
}

void SpectrumProcessingPage::openBackgroundStatus() {
    if (!m_fitStatusDialog) {
        m_fitStatusDialog = new QDialog(m_analysisPage);
        m_fitStatusDialog->setObjectName("BackgroundFitStatus");
        m_fitStatusDialog->setWindowTitle(tr("背景拟合状态"));
        m_fitStatusDialog->resize(840, 490);
        auto layout = new QVBoxLayout(m_fitStatusDialog);
        auto split = new QSplitter(Qt::Horizontal);
        m_fitStatusTable = new QTableWidget(0, 3);
        m_fitStatusTable->setObjectName("BackgroundFitStatusTable");
        m_fitStatusTable->setHorizontalHeaderLabels({tr("处理层级"), tr("谱"), tr("扣除状态")});
        m_fitStatusTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_fitStatusTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_fitStatusTable->setSelectionMode(QAbstractItemView::SingleSelection);
        m_fitStatusTable->setMinimumWidth(360);
        m_fitStatusTable->verticalHeader()->hide();
        m_fitStatusTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        m_fitStatusTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        m_fitStatusTable->horizontalHeader()->setStretchLastSection(true);
        split->addWidget(m_fitStatusTable);
        m_fitStatusDetails = new QPlainTextEdit;
        m_fitStatusDetails->setObjectName("BackgroundFitDetails");
        m_fitStatusDetails->setReadOnly(true);
        split->addWidget(m_fitStatusDetails);
        split->setStretchFactor(1, 1);
        layout->addWidget(split, 1);
        auto destinationLabel = new QLabel(tr("应用至尚未扣除的谱（Ctrl 多选，Shift 连选）"));
        layout->addWidget(destinationLabel);
        m_backgroundDestination = new QListWidget;
        m_backgroundDestination->setObjectName("BackgroundTransferTarget");
        m_backgroundDestination->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_backgroundDestination->setAccessibleName(tr("应用至尚未扣除的谱"));
        m_backgroundDestination->setMinimumHeight(90);
        destinationLabel->setBuddy(m_backgroundDestination);
        layout->addWidget(m_backgroundDestination, 1);
        m_transferStatus = textLabel();
        m_transferStatus->setObjectName("BackgroundTransferStatus");
        layout->addWidget(m_transferStatus);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        buttons->button(QDialogButtonBox::Close)->setText(tr("关闭"));
        m_applyBackground = buttons->addButton(tr("应用背景"), QDialogButtonBox::ActionRole);
        m_applyBackground->setObjectName("ApplySavedBackground");
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::rejected, m_fitStatusDialog, &QDialog::close);
        connect(m_fitStatusTable, &QTableWidget::currentCellChanged, this,
                &SpectrumProcessingPage::refreshBackgroundStatusSelection);
        connect(m_backgroundDestination, &QListWidget::itemSelectionChanged, this,
                &SpectrumProcessingPage::refreshBackgroundTransferAction);
        connect(m_applyBackground, &QPushButton::clicked, this, &SpectrumProcessingPage::applySavedBackground);
    }
    refreshBackgroundStatus();
    m_fitStatusDialog->show();
    m_fitStatusDialog->raise();
}

void SpectrumProcessingPage::refreshBackgroundStatus() {
    if (!m_fitStatusDialog)
        return;
    const QSignalBlocker tableSignals(m_fitStatusTable);
    const auto selected = m_fitStatusTable->item(m_fitStatusTable->currentRow(), 0);
    const int sourceScope = selected ? selected->data(Qt::UserRole).toInt() : m_scopeIndex;
    const QString sourceLabel = selected ? selected->data(Qt::UserRole + 1).toString()
                                         : m_fitCrystal->currentData().toString();
    m_fitStatusTable->setRowCount(0);
    int selectedRow = -1;
    for (int scope = PerCrystal; scope <= TotalSpectrum; ++scope) {
        const auto rows = scope == m_scopeIndex ? m_targets : targetsForScope(scope);
        const auto &state = m_backgrounds.at(scope);
        for (auto it = rows.cbegin(); it != rows.cend(); ++it) {
            const auto &label = it.key();
            const auto result = state.results.constFind(label);
            const bool subtracted = result != state.results.cend() && !result->terms.isEmpty();
            const bool saved = state.savedFits.contains(label);
            const int row = m_fitStatusTable->rowCount();
            m_fitStatusTable->insertRow(row);
            auto scopeCell = new QTableWidgetItem(scopeName(scope));
            scopeCell->setData(Qt::UserRole, scope);
            scopeCell->setData(Qt::UserRole + 1, label);
            scopeCell->setData(Qt::UserRole + 2, !subtracted);
            m_fitStatusTable->setItem(row, 0, scopeCell);
            m_fitStatusTable->setItem(row, 1, new QTableWidgetItem(targetName(scope, label)));
            m_fitStatusTable->setItem(row, 2, new QTableWidgetItem(
                subtracted ? tr("已扣除") : saved ? tr("已拟合，未扣除")
                  : result != state.results.cend() ? tr("已保留原谱") : tr("未拟合")));
            if (scope == sourceScope && label == sourceLabel)
                selectedRow = row;
        }
    }
    if (m_fitStatusTable->rowCount() > 0)
        m_fitStatusTable->selectRow(std::max(0, selectedRow));
    refreshBackgroundStatusSelection();
}

void SpectrumProcessingPage::refreshBackgroundStatusSelection() {
    if (!m_fitStatusDialog)
        return;
    const auto source = m_fitStatusTable->item(m_fitStatusTable->currentRow(), 0);
    QList<QVariant> previous;
    for (const auto *item : m_backgroundDestination->selectedItems())
        previous.append(item->data(Qt::UserRole));
    const QSignalBlocker destinationSignals(m_backgroundDestination);
    m_backgroundDestination->clear();
    for (int row = 0; row < m_fitStatusTable->rowCount(); ++row) {
        const auto item = m_fitStatusTable->item(row, 0);
        if (item == source || !item->data(Qt::UserRole + 2).toBool())
            continue;
        const auto text = QStringLiteral("%1 · %2").arg(item->text(), m_fitStatusTable->item(row, 1)->text());
        auto *entry = new QListWidgetItem(text, m_backgroundDestination);
        entry->setData(Qt::UserRole, QVariantList{item->data(Qt::UserRole), item->data(Qt::UserRole + 1)});
        entry->setSelected(previous.contains(entry->data(Qt::UserRole)));
    }
    m_transferSourceReady = false;
    refreshBackgroundTransferAction();
    m_fitStatusDetails->clear();
    if (!source)
        return;
    const int scope = source->data(Qt::UserRole).toInt();
    const QString label = source->data(Qt::UserRole + 1).toString();
    const auto &state = m_backgrounds.at(scope);
    const auto fitted = state.savedFits.constFind(label);
    const auto corrected = state.results.constFind(label);
    const auto fit = fitted != state.savedFits.cend() ? &*fitted
        : corrected != state.results.cend() ? &*corrected : nullptr;
    QStringList details{targetName(scope, label)};
    if (fit && !fit->terms.isEmpty()) {
        for (auto it = fit->terms.cbegin(); it != fit->terms.cend(); ++it)
            details.append(describeBackground(it.key(), it.value()));
        const bool transferred = corrected != state.results.cend() && !corrected->terms.isEmpty() &&
                                 corrected->terms.cbegin()->parameters.contains("background_source");
        if (fitted != state.savedFits.cend() && corrected != state.results.cend() && !corrected->terms.isEmpty() &&
            (state.previewEdited.contains(label) || transferred)) {
            details.append(tr("当前扣除结果采用的背景"));
            for (auto it = corrected->terms.cbegin(); it != corrected->terms.cend(); ++it)
                details.append(describeBackground(it.key(), it.value()));
        }
        m_transferSourceReady = true;
    } else {
        details.append(tr("此谱尚无已保存的背景拟合。"));
    }
    m_fitStatusDetails->setPlainText(details.join(QStringLiteral("\n\n")));
    refreshBackgroundTransferAction();
}

void SpectrumProcessingPage::refreshBackgroundTransferAction() {
    if (!m_fitStatusDialog)
        return;
    m_fitStatusTable->setEnabled(!m_busy);
    m_backgroundDestination->setEnabled(!m_busy);
    m_applyBackground->setEnabled(!m_busy && m_transferSourceReady && !m_backgroundDestination->selectedItems().isEmpty());
}

void SpectrumProcessingPage::applySavedBackground() {
    if (!m_applyBackground->isEnabled())
        return;
    const auto source = m_fitStatusTable->item(m_fitStatusTable->currentRow(), 0);
    const int sourceScope = source->data(Qt::UserRole).toInt();
    const QString sourceLabel = source->data(Qt::UserRole + 1).toString();
    const auto &state = m_backgrounds.at(sourceScope);
    const auto saved = state.savedFits.constFind(sourceLabel);
    auto sourceFit = saved != state.savedFits.cend() ? *saved : state.results.value(sourceLabel);
    const auto sourceName = targetName(sourceScope, sourceLabel);
    QMap<int, QMap<QString, QVector<double>>> targets;
    for (const auto *entry : m_backgroundDestination->selectedItems()) {
        const auto target = entry->data(Qt::UserRole).toList();
        targets[target[0].toInt()].insert(target[1].toString(), {});
    }
    for (auto scope = targets.begin(); scope != targets.end(); ++scope) {
        const auto rows = scope.key() == m_scopeIndex ? m_targets : targetsForScope(scope.key());
        for (auto target = scope->begin(); target != scope->end(); ++target)
            target.value() = rows.value(target.key());
    }
    for (auto &term : sourceFit.terms) {
        term.corrected.clear();
        if (!term.parameters.contains("background_source"))
            term.parameters["background_source"] = sourceName;
    }
    const auto progress = tr("正在应用 %1 的背景…").arg(sourceName);
    UiTheme::setStatus(m_transferStatus, progress, UiTheme::Tone::Ready);
    start(progress, [this, targets, sourceFit = std::move(sourceFit), energy = m_analysisInput.energyEv,
                     revision = m_analysisRevision] {
        Work result;
        result.backgroundTransfer = true;
        result.analysisRevision = revision;
        int applied = 0, skipped = 0;
        QString firstFailure;
        for (auto scope = targets.cbegin(); scope != targets.cend(); ++scope) {
            for (auto target = scope->cbegin(); target != scope->cend(); ++target) {
                if (m_cancel.load())
                    return result;
                const auto &input = target.value();
                qsizetype uncovered = -1;
                for (qsizetype i = 0; i < input.size() && uncovered < 0; ++i) {
                    if (!std::isfinite(input[i]))
                        continue;
                    for (const auto &term : sourceFit.terms)
                        if (!std::isfinite(term.background[i])) {
                            uncovered = i;
                            break;
                        }
                }
                if (uncovered >= 0) {
                    if (firstFailure.isEmpty())
                        firstFailure = tr("%1 在 %2 eV 处缺少来源背景。")
                            .arg(target.key(), formatNumber(energy[uncovered]));
                    ++skipped;
                    continue;
                }
                auto fit = sourceFit;
                fit.total = sumBackground(input, fit.terms);
                for (qsizetype i = 0; i < input.size(); ++i) {
                    if (std::isfinite(input[i]))
                        continue;
                    fit.total.background[i] = NAN;
                    for (auto &term : fit.terms)
                        term.background[i] = NAN;
                }
                result.transferredFits[scope.key()].insert(target.key(), std::move(fit));
                ++applied;
            }
        }
        result.message = skipped ? tr("已应用 %1 条谱，%2 条未应用。%3").arg(applied).arg(skipped).arg(firstFailure)
                                 : tr("已将背景应用到 %1 条谱。").arg(applied);
        result.error = skipped > 0;
        return result;
    });
}

void SpectrumProcessingPage::message(const QString &text, bool error) {
    const auto tone = error ? UiTheme::Tone::Error
                      : !m_busy ? UiTheme::Tone::Neutral
                      : m_cancel.load() ? UiTheme::Tone::Stop : UiTheme::Tone::Ready;
    for (auto label : m_status)
        UiTheme::setStatus(label, text, tone);
    emit statusChanged(text, error);
}

void SpectrumProcessingPage::useGlobalStatus() {
    for (auto label : m_status)
        label->hide();
}

void SpectrumProcessingPage::start(const QString &text, std::function<Work()> job, bool cancellable) {
    m_busy = true;
    emit busyChanged();
    for (auto controls : {m_inputControls, m_fitControls, m_resultControls})
        controls->setEnabled(false);
    refreshButtons();
    m_cancel.store(false);
    m_cancelButton->setVisible(cancellable);
    message(text);
    m_watcher.setFuture(QtConcurrent::run([job = std::move(job)] {
        try {
            return job();
        } catch (const std::exception &ex) {
            Work failed;
            failed.error = true;
            failed.message = QString::fromUtf8(ex.what());
            return failed;
        }
    }));
}

void SpectrumProcessingPage::resetAnalysis(int first) {
    ++m_analysisRevision;
    for (int scope = PerCrystal; scope <= TotalSpectrum; ++scope) {
        auto &state = m_backgrounds.at(scope);
        auto &previews = state.previews;
        if (first == 0) {
            previews.clear();
            state.previewEdited.clear();
            continue;
        }
        if (previews.isEmpty())
            continue;
        const auto rows = scope == m_scopeIndex ? m_targets : targetsForScope(scope);
        for (auto it = previews.begin(); it != previews.end(); ++it) {
            for (int i = first; i < backgroundComponentCount; ++i)
                it->terms.remove(BackgroundComponent(i));
            it->total = sumBackground(rows.constFind(it.key()).value(), it->terms);
            if (it->terms.isEmpty())
                state.previewEdited.remove(it.key());
        }
    }
    m_status[1]->clear();
    refreshAnalysis();
    refreshButtons();
}

void SpectrumProcessingPage::refreshInput() {
    const auto &wide = peakInput();
    const bool separate = separateAcquisition();
    const bool stitched = separate && !m_stitched.crystals.isEmpty();
    const auto nearScanCount = m_current.sources.size();
    const auto names = stitched ? m_stitched.crystals.keys() : wide.crystals.keys();
    const bool limited = m_limitPeak->isChecked();
    refreshPreviewChoices(names);
    m_inputCrystal->setEnabled(!names.isEmpty());
    m_loadWide->setVisible(separate);
    m_loadWide->setToolTip(m_wideFile);
    m_splice->setVisible(separate);
    m_applyFullScan->setVisible(!separate);
    m_normalizeNear->setVisible(separate);
    m_normalizeNear->setEnabled(nearScanCount > 1);
    m_limitPeak->setEnabled(!names.isEmpty());
    m_peakLo->setEnabled(limited && !names.isEmpty());
    m_peakHi->setEnabled(limited && !names.isEmpty());
    m_spliceInfo->setVisible(stitched);
    if (stitched)
        m_spliceInfo->setText(tr("拼接结果 · %1 个同名晶体 · %2 个实测能量坐标")
                                  .arg(m_stitched.crystals.size()).arg(m_stitched.energyEv.size()));
    if (names.isEmpty()) {
        m_inputPlot->setCurves({}, {});
        m_inputInfo->clear();
        refreshButtons();
        return;
    }
    const auto label = m_inputCrystal->currentText();
    const auto labels = previewCrystals(names);
    const double lo = limited ? m_peakLo->value() : -INFINITY;
    const double hi = limited ? m_peakHi->value() : INFINITY;
    if (!(lo < hi)) {
        m_inputInfo->setText(tr("能区上限须大于下限。"));
        m_inputPlot->setCurves({}, label);
        refreshButtons();
        return;
    }
    auto wideSamples = SpectrumProcessing::selectSamples(wide, labels, lo, hi);
    const auto &axis = wideSamples.energyEv;
    auto &row = wideSamples.intensity;
    if (!limited && !axis.isEmpty()) {
        const QSignalBlocker low(m_peakLo), high(m_peakHi);
        const auto &edge = m_current.energyEv;
        const auto lower = separate && !edge.isEmpty() ? std::min(axis.first(), edge.first()) : axis.first();
        const auto upper = separate && !edge.isEmpty() ? std::max(axis.last(), edge.last()) : axis.last();
        m_peakLo->setValue(std::floor(lower * 1e6) / 1e6);
        m_peakHi->setValue(std::ceil(upper * 1e6) / 1e6);
    }
    const auto points = measuredRange(axis, row);
    QStringList info;
    if (!m_inputCrystal->currentData().toString().startsWith("crystal:"))
        info.append(tr("汇总 %1 个晶体").arg(labels.size()));
    info.append(points.count ? tr("宽谱 %1 至 %2 eV · %3 个点 · 最大间距 %4 eV · 最大采样点 %5 eV")
                                  .arg(formatNumber(points.lo), formatNumber(points.hi))
                                  .arg(points.count)
                                  .arg(formatNumber(points.maxSpacing), formatNumber(points.peakEnergy))
                             : tr("所选能区没有有效宽谱点。"));
    QVector<SpectrumCurve> curves;
    if (stitched && !m_current.energyEv.isEmpty()) {
        for (qsizetype i = 0; i < axis.size(); ++i)
            if (axis[i] >= m_current.energyEv.first() - 1e-7 && axis[i] <= m_current.energyEv.last() + 1e-7)
                row[i] = NAN;
    }
    if (std::any_of(row.cbegin(), row.cend(), [](double value) { return std::isfinite(value); }))
        curves.append({QStringLiteral("full_scan"), axis, row, QColor("#0072b2"), false, SpectrumCurve::Draw::Circles});
    auto coverage = info.join("    ·    ");
    if (separate) {
        info.clear();
        auto nearSamples = SpectrumProcessing::selectSamples(m_current, labels, lo, hi);
        const auto near = measuredRange(nearSamples.energyEv, nearSamples.intensity);
        if (!near.count) {
            info.append(tr("所选晶体和能区没有对应的近边谱。"));
        } else {
            info.append(tr("近边 %1 至 %2 eV · %3 个点")
                            .arg(formatNumber(near.lo), formatNumber(near.hi)).arg(near.count));
            if (nearScanCount > 1) {
                if (m_normalizeNear->isChecked()) {
                    for (auto &intensity : nearSamples.intensity)
                        intensity /= nearScanCount;
                    info.append(tr("近边谱已按 %1 次扫描取平均").arg(nearScanCount));
                } else {
                    info.append(tr("近边谱由 %1 次扫描叠加").arg(nearScanCount));
                }
            }
            if (points.count) {
                const double overlapLo = std::max(points.lo, near.lo), overlapHi = std::min(points.hi, near.hi);
                info.append(overlapHi >= overlapLo
                                ? tr("能区交集 %1 至 %2 eV").arg(formatNumber(overlapLo), formatNumber(overlapHi))
                                : tr("两段能区相离，间隔 %1 eV").arg(formatNumber(overlapLo - overlapHi)));
            }
            if (m_current.intensityUnit == wide.intensityUnit)
                curves.append({tr("近边谱"), nearSamples.energyEv, nearSamples.intensity, QColor("#d55e00"), false,
                               SpectrumCurve::Draw::Circles});
            else
                info.append(tr("强度单位不同，图中仅显示宽谱。"));
        }
        coverage += '\n' + info.join("    ·    ");
    }
    m_inputInfo->setText(coverage);
    m_inputPlot->setCurves(curves, label, "Energy transfer (eV)", wide.intensityUnit);
    refreshButtons();
}

QMap<QString, QVector<double>> SpectrumProcessingPage::targetsForScope(int scope) const {
    const auto &target = m_analysisInput;
    if (scope == PerCrystal)
        return target.crystals;
    QMap<QString, QVector<double>> rows;

    QMap<QString, QStringList> groups;
    for (const auto &label : target.crystals.keys())
        groups[scope == TotalSpectrum ? QString(totalTarget) : label.section('-', 0, 0)].append(label);
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        const auto &labels = it.value();
        auto &result = rows[it.key()];
        result.fill(0., target.energyEv.size());
        for (const auto &label : labels) {
            const auto &row = target.crystals.constFind(label).value();
            for (qsizetype i = 0; i < row.size(); ++i)
                result[i] += row[i];
        }

        if (!separateAcquisition() || m_wide.crystalEnergyEv.isEmpty() ||
            m_current.energyEv.isEmpty() || labels.size() < 2)
            continue;
        // Wide scans have different native grids. Align the two wide flanks independently on
        // their shared measured coverage, without joining across the near edge or a scan gap.
        const double lo = std::nextafter(m_current.energyEv.first() - 1e-7, -INFINITY);
        const double hi = std::nextafter(m_current.energyEv.last() + 1e-7, INFINITY);
        for (const auto &[first, last] : {QPair<double, double>{-INFINITY, lo}, {hi, INFINITY}}) {
            const auto wide = SpectrumProcessing::selectSamples(m_wide, labels, first, last);
            for (qsizetype i = 0; i < wide.energyEv.size(); ++i) {
                const auto point = std::lower_bound(target.energyEv.cbegin(), target.energyEv.cend(), wide.energyEv[i]);
                if (point != target.energyEv.cend() && *point == wide.energyEv[i])
                    result[point - target.energyEv.cbegin()] = wide.intensity[i];
            }
        }
    }
    return rows;
}

void SpectrumProcessingPage::refreshAnalysisInput() {
    const auto label = m_fitCrystal->currentData().toString();
    m_targets = targetsForScope(m_scopeIndex);
    {
        const QSignalBlocker blockCombo(m_fitCrystal);
        m_fitCrystal->clear();
        for (const auto &target : m_targets.keys())
            m_fitCrystal->addItem(targetName(target), target);
        if (const auto index = m_fitCrystal->findData(label); index >= 0)
            m_fitCrystal->setCurrentIndex(index);
    }
    refreshResultChoices();
    refreshAnalysis();
    refreshButtons();
    refreshBackgroundStatus();
    const auto &target = m_analysisInput;
    const auto &e = target.energyEv;
    if (!e.isEmpty() && (m_resultLo->value() < e.first() || m_resultHi->value() > e.last() ||
                         m_resultHi->value() <= e.first() || m_resultLo->value() >= e.last())) {
        m_resultLo->setValue(e.first());
        m_resultHi->setValue(e.last());
    }
    if (!m_measureCompton->isChecked() && target.crystals.isEmpty()) {
        m_analysisInputInfo->setText(tr("请先在第 5 步生成原始谱。"));
    } else if (target.crystals.isEmpty()) {
        m_analysisInputInfo->setText(tr("请在第 6 步点击「下一步」导入谱。"));
    } else {
        const auto source = !m_measureCompton->isChecked() ? tr("第 5 步原始谱")
            : separateAcquisition() ? tr("第 6 步 Compton 拼接谱") : tr("第 6 步 Full Scan");
        m_analysisInputInfo->setText(tr("%1\n%2 个晶体 · %3 个能量点 · %4 至 %5 eV")
                                         .arg(source).arg(target.crystals.size()).arg(e.size())
                                         .arg(formatNumber(e.first()), formatNumber(e.last())));
    }
}

void SpectrumProcessingPage::refreshAnalysis() {
    const auto label = m_fitCrystal->currentData().toString();
    const auto input = m_targets.constFind(label);
    if (input == m_targets.cend()) {
        m_fitPlot->setCurves({}, {});
        m_fitInfo->clear();
        return;
    }
    const auto &energy = m_analysisInput.energyEv;
    const auto draw = separateAcquisition()
        ? SpectrumCurve::Draw::Circles : SpectrumCurve::Draw::Samples;
    const auto backgroundDraw = draw == SpectrumCurve::Draw::Circles ? draw : SpectrumCurve::Draw::Line;
    QVector<SpectrumCurve> curves{{tr("输入谱"), energy, *input, QColor("#0072b2"), false, draw}};
    QStringList info;
    const double q = m_analysisInput.geometry.value(label).qMean;
    if (std::isfinite(q))
        info.append(tr("q %1 Å⁻¹").arg(formatNumber(q)));
    const auto preview = background().previews.constFind(label);
    const auto finished = background().results.constFind(label);
    const bool hasResult = finished != background().results.cend() && !background().previewEdited.contains(label);
    const auto fit = hasResult ? &*finished : preview != background().previews.cend() ? &*preview : nullptr;
    if (fit && !fit->terms.isEmpty()) {
        for (auto it = fit->terms.cbegin(); it != fit->terms.cend(); ++it) {
            const auto name = componentName(it.key());
            curves.append({name, energy, it->background, backgroundColors[int(it.key())], false, backgroundDraw});
            QString details = tr("%1 · R² %2").arg(name, formatNumber(it->rSquared));
            if (std::isfinite(it->centerEv))
                details += tr(" · 峰心 %1 eV · FWHM %2 eV")
                               .arg(formatNumber(it->centerEv), formatNumber(it->fwhmEv));
            if (it->parameters.contains("scale"))
                details += tr(" · 比例 %1").arg(formatNumber(it->parameters.value("scale").toDouble()));
            info.append(details);
        }
        if (fit->terms.size() > 1)
            curves.append({tr("总背景"), energy, fit->total.background, QColor("#555555"), true, backgroundDraw});
    }
    double logScale = 0.;
    if (hasResult && fit && !fit->terms.isEmpty()) {
        const auto magnitude = [](const QVector<double> &values) {
            double largest = 0.;
            for (double value : values)
                if (std::isfinite(value))
                    largest = std::max(largest, std::abs(value));
            return largest;
        };
        const double rawPeak = magnitude(input.value());
        const double correctedPeak = magnitude(fit->total.corrected);
        const double largest = std::max(rawPeak, correctedPeak);
        const double smallest = std::min(rawPeak, correctedPeak);
        if (largest > 0. && (smallest > 0. ? smallest <= largest / 100. : largest >= 100.))
            logScale = std::max(largest * 1e-6, smallest > 0. ? smallest : largest / 100.);
        curves.append({tr("扣除后"), energy, fit->total.corrected, QColor("#009e73"), false, draw});
        const auto source = fit->terms.cbegin()->parameters.value("background_source").toString();
        if (!source.isEmpty())
            info.append(tr("背景来源 %1").arg(source));
    }
    const auto yLabel = logScale > 0. ? tr("%1（有符号对数）").arg(m_analysisInput.intensityUnit)
                                     : m_analysisInput.intensityUnit;
    m_fitPlot->setCurves(curves, targetName(label), "Energy transfer (eV)", yLabel, logScale);
    m_fitInfo->setText(info.join('\n'));
}

QStringList SpectrumProcessingPage::resultLabels() const {
    return m_resultChoice->currentData().toStringList();
}

QMap<QString, QStringList> SpectrumProcessingPage::resultModules(const QStringList &labels) const {
    QMap<QString, QStringList> modules;
    if (m_scope->currentIndex() != TotalSpectrum)
        for (const auto &label : labels)
            modules[label.section('-', 0, 0)].append(label);
    return modules;
}

void SpectrumProcessingPage::refreshResultChoices() {
    {
        const QSignalBlocker block(m_resultChoice);
        m_resultChoice->clear();
        auto labels = background().results.keys();
        const int scope = m_scope->currentIndex();
        if (scope == PerCrystal) {
            const CrystalRois crystals;
            QStringList ordered;
            for (const auto &roi : crystals.items())
                if (labels.removeOne(roi.label))
                    ordered.append(roi.label);
            labels = ordered + labels;
        }
        auto add = [&](const QString &title, const QStringList &members, ResultDisplay display = ResultDisplay::Single) {
            m_resultChoice->addItem(title, members);
            m_resultChoice->setItemData(m_resultChoice->count() - 1, int(display), resultDisplayRole);
        };
        if (labels.size() > 1) {
            add(tr("总谱与各模组"), labels, ResultDisplay::TotalAndModules);
            add(tr("各模组谱"), labels, ResultDisplay::Modules);
            if (scope == PerCrystal)
                add(tr("全部单晶体谱"), labels, ResultDisplay::Crystals);
            add(tr("总谱"), labels);
            if (scope == PerCrystal) {
                const auto modules = resultModules(labels);
                for (auto it = modules.cbegin(); it != modules.cend(); ++it)
                    add(tr("%1 模组谱").arg(it.key()), it.value());
            }
        }
        for (const auto &label : labels)
            add(targetName(label), {label});
        if (scope == PerCrystal && labels.size() > 1) {
            add(tr("全部晶体等权平均"), labels, ResultDisplay::Average);
            QMap<QString, QStringList> groups;
            for (const auto &label : labels) {
                const double q = m_analysisInput.geometry.value(label).qMean;
                if (!std::isfinite(q) || q <= 0)
                    continue;
                const double lower = .5 * std::floor(q * 2);
                groups[tr("%1 · q %2–%3 Å⁻¹").arg(label.section('-', 0, 0))
                           .arg(lower, 0, 'f', 1).arg(lower + .5, 0, 'f', 1)].append(label);
            }
            for (auto it = groups.cbegin(); it != groups.cend(); ++it)
                if (it->size() > 1)
                    add(it.key(), it.value(), ResultDisplay::Average);
        }
    }
    refreshResult();
}

void SpectrumProcessingPage::refreshResult() {
    const auto labels = resultLabels();
    QSet<BackgroundComponent> terms;
    for (const auto &label : labels)
        for (const auto term : background().results.constFind(label)->terms.keys())
            terms.insert(term);
    m_resultView->setItemText(0, terms.isEmpty() ? tr("原谱") : tr("扣除后"));
    const auto display = ResultDisplay(m_resultChoice->currentData(resultDisplayRole).toInt());
    const bool overview = display != ResultDisplay::Single && display != ResultDisplay::Average;
    m_resultFields->setRowVisible(m_resultView, !overview);
    const double lo = m_resultLo->value(), hi = m_resultHi->value();
    const auto &target = m_analysisInput;
    const auto &axis = target.energyEv;
    const bool smooth = m_smoothSpectrum->isChecked();
    const auto draw = separateAcquisition() ? SpectrumCurve::Draw::Circles : SpectrumCurve::Draw::Samples;
    const auto backgroundDraw = draw == SpectrumCurve::Draw::Circles ? draw : SpectrumCurve::Draw::Line;
    QVector<SpectrumCurve> curves, smoothedCurves;
    qsizetype seriesCount = 0, finite = 0, mostFinite = 0;
    double peakEnergy = NAN, peakIntensity = -INFINITY;
    if (hi > lo && !labels.isEmpty()) {
        const auto first = std::lower_bound(axis.cbegin(), axis.cend(), lo) - axis.cbegin();
        const auto last = std::upper_bound(axis.cbegin(), axis.cend(), hi) - axis.cbegin();
        const auto x = axis.mid(first, last - first);
        QVector<qsizetype> segmentStarts;
        if (smooth && target.processing.contains("compton_splice") && !m_current.energyEv.isEmpty()) {
            const auto nearStart = std::lower_bound(axis.cbegin(), axis.cend(), m_current.energyEv.first());
            const auto nearEnd = std::upper_bound(nearStart, axis.cend(), m_current.energyEv.last());
            segmentStarts = {nearStart - axis.cbegin(), nearEnd - axis.cbegin()};
        }
        auto spectrum = [&](const QString &label) -> const StagedSpectrumFit & {
            return background().results.constFind(label).value();
        };
        auto combine = [&](const QStringList &members, const auto &values, bool fullRange = false) {
            const auto start = fullRange ? 0 : first;
            const auto count = fullRange ? axis.size() : x.size();
            if (members.size() == 1)
                return values(members.first()).mid(start, count);
            QVector<double> y(count, 0.);
            for (const auto &label : members) {
                const auto &row = values(label);
                for (qsizetype i = 0; i < y.size(); ++i)
                    y[i] += row[start + i];
            }
            if (display == ResultDisplay::Average)
                for (auto &value : y)
                    value /= members.size();
            return y;
        };
        auto appendCorrected = [&](const QString &title, const QStringList &members, const QColor &color) {
            auto y = combine(members, [&](const QString &label) -> const QVector<double> & {
                return spectrum(label).total.corrected;
            }, smooth);
            if (smooth && !x.isEmpty()) {
                auto filtered = SpectrumProcessing::savitzkyGolay(axis, y, m_smoothingWindow->value(),
                                                                  m_smoothingOrder->value(), segmentStarts)
                                    .mid(first, x.size());
                auto filteredEnergy = x;
                for (auto split = segmentStarts.crbegin(); split != segmentStarts.crend(); ++split) {
                    if (*split > first && *split < last) {
                        filteredEnergy.insert(*split - first, NAN);
                        filtered.insert(*split - first, NAN);
                    }
                }
                smoothedCurves.append({tr("%1 · 平滑").arg(title), std::move(filteredEnergy),
                                       std::move(filtered), overview ? QColor{} : QColor("#d55e00"), true,
                                       separateAcquisition() ? SpectrumCurve::Draw::Samples : SpectrumCurve::Draw::Line});
            }
            if (smooth)
                y = y.mid(first, x.size());
            qsizetype points = 0;
            for (qsizetype i = 0; i < y.size(); ++i)
                if (std::isfinite(y[i])) {
                    ++points;
                    if (y[i] > peakIntensity) {
                        peakIntensity = y[i];
                        peakEnergy = x[i];
                    }
                }
            finite += points;
            mostFinite = std::max(mostFinite, points);
            ++seriesCount;
            curves.append({title, x, std::move(y), color, false, draw});
        };

        if (overview) {
            if (display == ResultDisplay::TotalAndModules)
                appendCorrected(tr("Total"), labels, Qt::black);
            if (display == ResultDisplay::Crystals) {
                for (const auto &label : labels)
                    appendCorrected(label, {label}, {});
            } else {
                const auto modules = resultModules(labels);
                for (auto it = modules.cbegin(); it != modules.cend(); ++it)
                    appendCorrected(it.key(), it.value(), {});
            }
        } else {
            if (m_resultView->currentIndex() != 0 && !terms.isEmpty()) {
                curves.append({tr("输入谱"), x, combine(labels, [&](const QString &label) -> const QVector<double> & {
                                   return m_targets.constFind(label).value();
                               }), QColor("#0072b2"), false, draw});
                const QVector<double> zero(axis.size(), 0.);
                for (int i = 0; i < backgroundComponentCount; ++i) {
                    const auto term = BackgroundComponent(i);
                    if (!terms.contains(term))
                        continue;
                    curves.append({componentName(term), x,
                                   combine(labels, [&](const QString &label) -> const QVector<double> & {
                                       const auto &components = spectrum(label).terms;
                                       const auto fit = components.constFind(term);
                                       return fit == components.cend() ? zero : fit->background;
                                   }), backgroundColors[int(term)], false, backgroundDraw});
                }
                if (terms.size() > 1)
                    curves.append({tr("总背景"), x, combine(labels, [&](const QString &label) -> const QVector<double> & {
                                       return spectrum(label).total.background;
                                   }), QColor("#555555"), true, backgroundDraw});
            }
            appendCorrected(terms.isEmpty() ? tr("原谱") : tr("扣背底结果"), labels, QColor("#009e73"));
        }
    }
    curves += smoothedCurves;
    m_resultPlot->setCurves(curves, m_resultChoice->currentText(), "Energy transfer (eV)", target.intensityUnit);
    m_resultInfo->setText(finite == 0 ? tr("当前能区没有有效结果，请运行扣背底或调整能量范围。")
                                    : tr("%1 条谱 · %2 个有效能量点 · 最大采样点 %3 eV，强度 %4")
                                          .arg(seriesCount).arg(finite)
                                          .arg(formatNumber(peakEnergy), formatNumber(peakIntensity)));
    for (auto button : {m_saveResult, m_saveText})
        button->setEnabled(!m_busy && mostFinite >= 2);
}

void SpectrumProcessingPage::saveResult(ResultFormat format) {
    const auto labels = resultLabels();
    if (m_busy || labels.isEmpty() || m_resultLo->value() >= m_resultHi->value())
        return;
    const auto &target = m_analysisInput;
    const auto &axis = target.energyEv;
    const auto first = std::lower_bound(axis.cbegin(), axis.cend(), m_resultLo->value()) - axis.cbegin();
    const auto last = std::upper_bound(axis.cbegin(), axis.cend(), m_resultHi->value()) - axis.cbegin();
    if (last - first < 2)
        return;
    const bool plainText = format == ResultFormat::Text;
    const auto exportName = (m_exportStem.isEmpty() ? QStringLiteral("background_corrected") : m_exportStem + "_near_edge") +
                            (plainText ? ".txt" : ".h5");
    const auto lastExport = m_lastSavedResults.value(plainText ? "near_edge_text" : "near_edge_hdf5").toString();
    const auto path = SavePaths::saveResultPath(
        m_resultPage, Workflow::Spectroscopy,
        m_exportStem.isEmpty() ? target.sources.value(0) : QString{},
        tr("保存近边结构结果"), exportName,
        plainText ? tr("制表符分隔文本 (*.txt *.tsv)") : tr("HDF5 (*.h5 *.hdf5)"),
        lastExport.isEmpty() ? QString{} : QFileInfo(lastExport).absoluteDir().filePath(exportName));
    if (path.isEmpty())
        return;

    ProcessedSpectrum spectrum;
    spectrum.energyEv = axis.mid(first, last - first);
    spectrum.sources = target.sources;
    spectrum.processing = target.processing;
    for (auto it = m_exportIdentity.constBegin(); it != m_exportIdentity.constEnd(); ++it)
        spectrum.processing.insert(it.key(), it.value());
    spectrum.processing["background_scope"] = m_scopeIndex;
    spectrum.intensityUnit = target.intensityUnit;
    QMap<QString, CrystalBackground> fits;
    QMap<QString, QMap<QString, QVector<double>>> components;
    QJsonObject fitDetails;
    for (const auto &label : labels) {
        const auto &item = background().results.constFind(label).value();
        spectrum.crystals[label] = m_targets.constFind(label)->mid(first, last - first);
        if (target.geometry.contains(label))
            spectrum.geometry[label] = target.geometry.value(label);
        if (target.pointSources.contains(label))
            spectrum.pointSources[label] = target.pointSources.value(label).mid(first, last - first);
        auto fit = item.total;
        fit.background = fit.background.mid(first, last - first);
        fit.corrected = fit.corrected.mid(first, last - first);
        fits.insert(label, std::move(fit));
        QJsonObject details;
        for (auto it = item.terms.cbegin(); it != item.terms.cend(); ++it) {
            const auto name = backgroundComponentKey(it.key());
            components[name].insert(label, it->background.mid(first, last - first));
            auto parameters = it->parameters;
            QJsonArray windows;
            for (const auto &[lo, hi] : it->settings.windows)
                windows.append(QJsonArray{lo, hi});
            parameters["fit_windows_ev"] = windows;
            if (std::isfinite(it->rSquared))
                parameters["r_squared"] = it->rSquared;
            if (std::isfinite(it->centerEv)) {
                parameters["center_ev"] = it->centerEv;
                parameters["fwhm_ev"] = it->fwhmEv;
                parameters["exponent"] = it->exponent;
                parameters["height"] = it->peakHeight;
            }
            details[name] = parameters;
        }
        fitDetails[label] = details;
    }
    spectrum.processing["background_fits"] = fitDetails;
    start(tr("正在保存扣除结果…"),
          [path, spectrum, fits, components, plainText] {
              if (plainText)
                  SpectrumProcessing::saveText(path, spectrum, fits, components);
              else
                  SpectrumProcessing::save(path, spectrum, fits, components);
              Work result;
              result.exportPath = path;
              result.exportFormat = plainText ? "near_edge_text" : "near_edge_hdf5";
              result.message = tr("已保存扣除结果 %1。").arg(path);
              return result;
          }, false);
}

void SpectrumProcessingPage::refreshButtons() {
    m_splice->setEnabled(!m_busy && m_stitched.crystals.isEmpty() &&
                        !m_wide.crystals.isEmpty() && !m_current.crystals.isEmpty());
    m_applyFullScan->setEnabled(!m_busy && !m_current.crystals.isEmpty());
    const auto label = m_fitCrystal->currentData().toString();
    const int previewIndex = m_fitCrystal->currentIndex();
    m_previousPreview->setEnabled(!m_busy && previewIndex > 0);
    m_nextPreview->setEnabled(!m_busy && previewIndex >= 0 && previewIndex + 1 < m_fitCrystal->count());
    m_statusButton->setEnabled(!m_busy && !m_targets.isEmpty());
    const auto preview = background().previews.constFind(label);
    const auto result = background().results.constFind(label);
    for (int i = 0; i < backgroundComponentCount; ++i) {
        const auto component = BackgroundComponent(i);
        const bool available = componentAvailable(component);
        const bool enabled = m_enabledTerms[i]->isChecked();
        const bool fitted = preview != background().previews.cend() && preview->terms.contains(component);
        m_enabledTerms[i]->setEnabled(available);
        m_termControls[i]->setVisible(available && enabled);
        const auto windowError = fitWindowError(component);
        m_fitTerms[i]->setEnabled(windowError.isEmpty() && canFit(component));
        m_fitTerms[i]->setToolTip(windowError);
        UiTheme::setStatus(m_windowErrors[i], windowError, UiTheme::Tone::Error);
        m_windowErrors[i]->setVisible(!windowError.isEmpty());
        const bool applied = result != background().results.cend() && result->terms.contains(component) &&
                             !background().previewEdited.contains(label);
        m_termStatus[i]->setText(applied ? tr("已扣除")
            : !available ? (m_measureCompton->isChecked() ? tr("仅分晶体可用") : QString())
                         : !enabled ? QString() : fitted ? tr("已拟合") : tr("待拟合"));
    }
    const bool subtractBackground = hasEnabledBackground();
    m_subtract->setText(subtractBackground ? tr("扣除") : tr("使用原谱"));
    m_subtract->setEnabled(!m_busy && previewComplete());
    refreshBackgroundTransferAction();
}
