#include "SpectroscopyDialog.h"
#include "SpectroscopySession.h"
#include "AirBackgroundPanel.h"
#include "ImagingIO.h"
#include "ScientificPlot.h"
#include "ScanEnergy.h"
#include "SpectralMaskDialog.h"
#include "SpectrumPlot.h"
#include "SpectrumProcessingPage.h"
#include "WorkflowUi.h"
#include "WorkspacePaths.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaProperty>
#include <QUuid>
#include <QtConcurrent/QtConcurrentRun>
#include <QtWidgets>
#include <algorithm>

namespace {
using WorkspacePaths::Kind;
using WorkspacePaths::Workflow;

constexpr int prepareMaskStep = -1;
constexpr double defaultEnergyStepEv = .2;
enum WorkflowPage { InputsPage, MasksPage, ElasticPage, XrsPage, RawPage, ComptonPage, BackgroundPage, NearEdgePage };
constexpr auto manualCalculationKey = "manual_calculation_pending";
const QStringList manualCalculationSteps{"masks", "elastic", "xrs", "combine", "compton", "background"};
constexpr int pageForJob(int job) { return job + ElasticPage; }
enum RawSpectrumView { TotalAndModules = -1, AllCrystals = -2, AllModules = -3, AirComparison = -4, TotalOnly = -5 };
QVector<SpectrumCurve> measuredCurves(const SpectrumScan &scan, int row, bool omitZeroFirst) {
    const int raw = omitZeroFirst && scan.startsWithZero(row, false) ? 1 : 0;
    const int mask = omitZeroFirst && scan.startsWithZero(row, true) ? 1 : 0;
    return {{SpectroscopyDialog::tr("原 ROI"), scan.energyKev.mid(raw), scan.raw.value(row).mid(raw), {}, false,
             SpectrumCurve::Draw::Samples, SpectrumCurve::Role::Original},
            {SpectroscopyDialog::tr("像素掩膜"), scan.energyKev.mid(mask), scan.filtered.value(row).mid(mask), {}, false,
             SpectrumCurve::Draw::Samples, SpectrumCurve::Role::Input}};
}

QString number(double v) {
    return std::isfinite(v) ? QString::number(v, 'g', 9) : QStringLiteral("—");
}
QDoubleSpinBox *realBox(double value, double lo, double hi, int decimals = 4) {
    auto b = new QDoubleSpinBox;
    b->setDecimals(decimals);
    b->setRange(lo, hi);
    b->setValue(value);
    return b;
}
QComboBox *channelBox() {
    auto b = new QComboBox;
    b->setEditable(true);
    b->addItems({"auto", "/entry/instrument/M_DCM_B5Energy", "/entry/instrument/M_DCM_B5Energy_readback"});
    return b;
}
QTableWidgetItem *cell(const QString &text) {
    auto item = new QTableWidgetItem(text);
    item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
    return item;
}
void configureTable(QTableWidget *t, const QStringList &headers) {
    t->setColumnCount(headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->setAlternatingRowColors(true);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::ExtendedSelection);
    t->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    WorkflowUi::enableTableCopy(t);
    t->verticalHeader()->hide();
    t->horizontalHeader()->setStretchLastSection(true);
}
QGroupBox *editorBody(QDialog *editor, const QString &title) {
    editor->setWindowTitle(title);
    auto *frame = new QGroupBox(title);
    auto *layout = new QVBoxLayout(editor);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(frame);
    return frame;
}

QWidget *scrollPanel(QWidget *body) {
    auto s = new QScrollArea;
    s->setWidgetResizable(true);
    s->setFrameShape(QFrame::NoFrame);
    s->setWidget(body);
    return s;
}
QVector<QSize> detectorSizes(const QString &elasticFile) {
    QVector<QSize> sizes;
    for (auto detector : {"D_LAMBDA", "D_MINIPIX"}) {
        auto node = HdfFile::inspect(elasticFile, QString("/entry/data/") + detector);
        if (node.dims.size() != 3)
            throw std::runtime_error("Detector must be a 3D stack");
        sizes.append({int(node.dims[2]), int(node.dims[1])});
    }
    return sizes;
}
bool containsPixels(const CrystalRoi &roi, const QVector<QPoint> &pixels) {
    if (roi.state != RoiState::Valid)
        return false;
    if (roi.mask.isEmpty())
        return std::all_of(pixels.cbegin(), pixels.cend(), [&](const QPoint &p) { return roi.rect.contains(p); });
    const QSet<QPoint> allowed(roi.mask.cbegin(), roi.mask.cend());
    return std::all_of(pixels.cbegin(), pixels.cend(), [&](const QPoint &p) { return allowed.contains(p); });
}
QString absolutePath(const QDir &base, const QString &path) {
    return path.isEmpty() ? QString{} : QDir::cleanPath(base.absoluteFilePath(path));
}
QString fileToken(QString text, const QString &fallback) {
    const auto token = WorkspacePaths::fileToken(std::move(text), 40);
    return token.isEmpty() ? fallback : token;
}
QStringList edgeElements() {
    QFile table(effectiveHfTable({}));
    if (!table.open(QIODevice::ReadOnly))
        return {};
    QTextStream stream(&table);
    QStringList elements;
    while (!stream.atEnd()) {
        const auto line = stream.readLine().simplified();
        if (line.startsWith("#S "))
            elements.append(line.section(' ', -1));
    }
    elements.sort(Qt::CaseInsensitive);
    return elements;
}

QString edgeGroupName(const QString &element, const QString &shell) {
    return element + '_' + shell;
}
QMetaProperty configProperty(QWidget *editor) {
    if (auto combo = qobject_cast<QComboBox *>(editor)) {
        auto meta = combo->metaObject();
        return meta->property(meta->indexOfProperty(combo->isEditable() ? "currentText" : "currentIndex"));
    }
    return editor->metaObject()->userProperty();
}
bool validConfigValue(QWidget *editor, const QJsonValue &value) {
    if (value.type() != QJsonValue::fromVariant(configProperty(editor).read(editor)).type())
        return false;
    if (auto spin = qobject_cast<QDoubleSpinBox *>(editor))
        return value.toDouble() >= spin->minimum() && value.toDouble() <= spin->maximum();
    if (auto spin = qobject_cast<QSpinBox *>(editor))
        return value.toInt(-1) >= spin->minimum() && value.toInt(-1) <= spin->maximum();
    if (auto combo = qobject_cast<QComboBox *>(editor); combo && !combo->isEditable())
        return value.toInt(-1) >= 0 && value.toInt(-1) < combo->count();
    return true;
}
QString scanPathKey(const QString &path) {
    const QFileInfo file(path);
    const auto canonical = file.canonicalFilePath();
    return canonical.isEmpty() ? file.absoluteFilePath() : canonical;
}
void appendScan(QListWidget *list, const QString &path, bool enabled) {
    auto item = new QListWidgetItem(QFileInfo(path).fileName());
    item->setToolTip(path);
    item->setData(Qt::UserRole, path);
    item->setData(Qt::UserRole + 1, scanPathKey(path));
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    item->setCheckState(enabled ? Qt::Checked : Qt::Unchecked);
    list->addItem(item);
}
} // namespace

SpectroscopyDialog::SpectroscopyDialog(const QString &initialFile, QWidget *parent, const QString &sampleId)
    : AnalysisPage(parent), m_sampleId(sampleId) {
    setObjectName("SpectroscopyWorkbench");
    setWindowTitle(tr("谱学处理 — XRI"));
    if (isWindow()) {
        resize(1280, 860);
        setMinimumSize(960, 610);
    }
    buildUi();
    connect(this, &AnalysisPage::detailChanged, this, &SpectroscopyDialog::refreshContext);
    connect(&m_watcher, &QFutureWatcher<Work>::finished, this, [this] {
        auto work = m_watcher.result();
        m_busy = false;
        m_tabs->setEnabled(true);
        m_progress->hide();
        m_air->showMessage({}, false);
        if (!work.error.isEmpty() || m_cancel.load()) {
            m_nextPage = -1;
            message(work.error.isEmpty() ? tr("已取消。") : work.error, !work.error.isEmpty());
            if (work.error.isEmpty())
                m_air->showMessage(statusText(), false);
            refreshState();
            return;
        }
        if (m_job != 0)
            m_manualPages.remove(pageForJob(m_job));
        const bool replaceMasks = work.maskSource == MaskSource::Parameters || work.maskSource == MaskSource::Original;
        if (replaceMasks) {
            m_useOriginalRoi = work.maskSource == MaskSource::Original;
            m_spectralMasks.clear();
            refreshSpectralMaskLabels();
        }
        if (m_job <= 0)
            setPreparedMasks(std::move(work.masks));
        if (m_job == prepareMaskStep) {
            if (replaceMasks)
                invalidate(0);
            m_imageSource->setCurrentIndex(1);
            refreshImages();
            selectStep(MasksPage);
            message(m_useOriginalRoi ? tr("已重置掩膜，当前使用原始 ROI。可点击下一步计算弹性标定。")
                    : m_spectralMasks.isEmpty() ? tr("已应用参数掩膜。可点击下一步计算弹性标定。")
                                                : tr("当前使用谱分解掩膜。"));
        }
        if (m_job == 0) {
            m_calibration = std::move(work.calibration);
            m_haveCalibration = true;
            refreshCalibration();
            selectStep(ElasticPage);
            int accepted = 0;
            for (auto &fit : m_calibration.fits)
                if (fit.accepted)
                    ++accepted;
            if (accepted > 0)
                m_manualPages.remove(ElasticPage);
            message(tr("弹性标定完成：%1 / %2 个有效 ROI 通过拟合，重叠像素 %3。可在拟合表中查看未通过原因。")
                        .arg(accepted)
                        .arg(m_rois.count(RoiState::Valid))
                        .arg(m_calibration.overlapPixels));
        }
        if (m_job == 1) {
            m_scans = std::move(work.scans);
            m_haveScans = true;
            {
                QSignalBlocker block(m_scanChoice);
                m_scanChoice->clear();
                for (const auto &scan : m_scans)
                    m_scanChoice->addItem(QFileInfo(scan.file).fileName());
            }
            const auto &first = m_scans.first();
            if (!m_manualCrystalPreview) {
                // A crystal can pass the elastic fit and still have no inelastic signal.
                // This selects only the initial display, never the integration mask.
                const QSignalBlocker block(m_crystalChoice);
                int candidate = -1;
                for (int r = 0; r < m_calibration.fits.size(); ++r) {
                    if (!m_calibration.fits.at(r).accepted)
                        continue;
                    const auto signal = first.intensity(r, m_extractionSettings.useFilter);
                    if (!std::any_of(signal.cbegin(), signal.cend(), [](double v) { return std::isfinite(v) && v != 0.; }))
                        continue;
                    if (candidate < 0)
                        candidate = r;
                    if (first.air.isEmpty() || first.air.at(r).applied()) {
                        m_crystalChoice->setCurrentIndex(r);
                        candidate = -1;
                        break;
                    }
                }
                if (candidate >= 0)
                    m_crystalChoice->setCurrentIndex(candidate);
            }
            refreshScanCurves();
            refreshImages();
            selectStep(XrsPage);
            int count = 0;
            for (const auto &scan : m_scans)
                count += scan.glitches.size();
            message(tr("提取完成：%1 个扫描，修复 %2 个 I0 异常点及对应探测器帧。")
                        .arg(m_scans.size())
                        .arg(count));
        }
        if (m_job == 2) {
            m_result = std::move(work.result);
            m_haveResult = true;
            setEdgeStatus(isXrsGroup() ? EdgeStatus::Combined : EdgeStatus::Completed);
            refreshResult();
            selectStep(RawPage);
            int count = 0;
            for (bool v : m_result.included)
                count += v;
            auto summary =
                tr("叠加完成：%1 个晶体，%2 个能量点，范围 %3 至 %4 eV。多扫描与晶体均求和。")
                    .arg(count)
                    .arg(m_result.total.size())
                    .arg(number(m_result.energyTransferEv.first()), number(m_result.energyTransferEv.last()));
            if (!m_result.airProcessing.isEmpty())
                summary += tr(" 空气本底已扣 %1 个，保留原谱 %2 个。")
                               .arg(m_result.airProcessing["applied_crystals"].toArray().size())
                               .arg(m_result.airProcessing["skipped_crystals"].toArray().size());
            const auto negative = m_result.airProcessing.value("negative_mean_crystals").toArray();
            if (!negative.isEmpty())
                summary += tr(" %1 个晶体扣后均值为负，请检查纳入表。").arg(negative.size());
            message(summary);
        }
        refreshState();
        if (m_nextPage >= 0)
            advanceToPage(m_nextPage);
    });
    if (!initialFile.isEmpty() && HdfFile::formatFromFileName(initialFile) != ScanFormat::GridScan) {
        m_elasticFile->setText(QFileInfo(initialFile).absoluteFilePath());
        loadDraft();
    }
    refreshState();
}
bool SpectroscopyDialog::isBusy() const {
    return m_busy || (m_processing && m_processing->isBusy());
}

void SpectroscopyDialog::keyPressEvent(QKeyEvent *event) {
    auto *field = focusWidget();
    if (field == m_scanFilter && event->key() == Qt::Key_Escape) {
        m_scanFilter->clear();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

SpectroscopyDialog::~SpectroscopyDialog() {
    m_cancel.store(true);
    m_watcher.waitForFinished();
    // The tool may have been reparented to the main workspace stack.
    delete m_air.data();
}
AirBackgroundPanel *SpectroscopyDialog::airBackground() const {
    return m_air.data();
}
void SpectroscopyDialog::selectStep(int step) {
    if (step == ComptonPage && !m_measureCompton->isChecked())
        step = RawPage;
    m_tabs->setCurrentIndex(std::clamp(step, int(InputsPage), firstManualPage()));
}
QString SpectroscopyDialog::statusText() const {
    return m_status->text();
}
void SpectroscopyDialog::useGlobalStatus() {
    m_status->hide();
    m_processing->useGlobalStatus();
}
void SpectroscopyDialog::message(const QString &text, bool error) {
    const auto tone = error ? UiTheme::Tone::Error
                      : !isBusy() ? UiTheme::Tone::Neutral
                      : m_busy && m_cancel.load() ? UiTheme::Tone::Stop : UiTheme::Tone::Ready;
    UiTheme::setStatus(m_status, text, tone);
    if (m_air && (m_busy || (error && m_air->isVisible())))
        m_air->showMessage(text, error);
    emit statusChanged(text);
}

void SpectroscopyDialog::buildUi() {
    auto root = new QVBoxLayout(steps());
    WorkflowUi::compact(root);
    auto *context = new QFrame;
    context->setObjectName("SpectrumContext");
    auto *contextRow = new QHBoxLayout(context);
    WorkflowUi::compact(contextRow);
    auto *groupLabel = new QLabel(tr("当前测量"));
    groupLabel->setProperty("sectionTitle", true);
    contextRow->addWidget(groupLabel);
    m_groupChoice = new QComboBox;
    m_groupChoice->setObjectName("ActiveSpectrumGroup");
    m_groupChoice->setAccessibleName(tr("当前测量"));
    m_groupChoice->setPlaceholderText(tr("选择测量"));
    m_groupChoice->setMinimumContentsLength(10);
    m_groupChoice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_groupChoice->setMinimumWidth(112);
    m_groupChoice->setMaximumWidth(220);
    contextRow->addWidget(m_groupChoice, 1);
    connect(m_groupChoice, &QComboBox::activated, this, &SpectroscopyDialog::switchEdgeGroup);
    m_groupInfo = new QLabel;
    m_groupInfo->setObjectName("ActiveSpectrumSummary");
    m_groupInfo->setTextFormat(Qt::PlainText);
    m_groupInfo->setProperty("muted", true);
    contextRow->addSpacing(4);
    auto *summary = new QVBoxLayout;
    summary->setSpacing(0);
    summary->addWidget(m_groupInfo);
    m_guidance = new QLabel;
    m_guidance->setTextFormat(Qt::PlainText);
    m_guidance->setObjectName("SpectrumNextAction");
    m_guidance->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_guidance->setWordWrap(true);
    summary->addWidget(m_guidance);
    contextRow->addLayout(summary, 3);
    m_linkMonitor = new QToolButton;
    m_linkMonitor->setText(tr("联动 I₀"));
    m_linkMonitor->setObjectName("LinkIncidentEnergy");
    m_linkMonitor->setCheckable(true);
    m_linkMonitor->setChecked(true);
    m_linkMonitor->setToolTip(tr("两图联动显示入射能量光标和横轴范围，各自保留纵轴范围。"));
    contextRow->addWidget(m_linkMonitor);
    m_lockEnergy = WorkflowUi::tool("sliders-horizontal", tr("切换预览谱时保留相同单位的横轴范围"));
    m_lockEnergy->setObjectName("LockSpectrumX");
    m_lockEnergy->setText(tr("固定横轴"));
    m_lockEnergy->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_lockEnergy->setCheckable(true);
    contextRow->addWidget(m_lockEnergy);
    m_resetPlots = WorkflowUi::tool("rotate-ccw", tr("复位当前页的图谱范围"));
    m_resetPlots->setObjectName("ResetSpectrumView");
    m_resetPlots->setText(tr("复位"));
    m_resetPlots->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    contextRow->addWidget(m_resetPlots);
    auto *guide = new QToolButton;
    guide->setObjectName("SpectrumShortcuts");
    guide->setText("?");
    guide->setToolTip(tr("操作与快捷键…") + "  (F1)");
    guide->setAccessibleName(guide->toolTip());
    if (isWindow())
        guide->setShortcut(QKeySequence("F1"));
    connect(guide, &QToolButton::clicked, this, [this] {
        WorkflowUi::showGuide(window(), WorkflowUi::GuidePage::Spectroscopy);
    });
    contextRow->addWidget(guide);
    root->addWidget(context);
    m_scanWarning = new QLabel;
    m_scanWarning->setObjectName("SpectrumScanWarning");
    m_scanWarning->setWordWrap(true);
    m_scanWarning->setTextFormat(Qt::PlainText);
    m_scanWarning->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_scanWarning->hide();
    root->addWidget(m_scanWarning);
    m_tabs = new WorkflowUi::StageTabs({tr("数据与 ROI"), tr("掩膜"), tr("弹性标定"), QString(),
                                        tr("原始谱"), "Compton", tr("背景"), tr("近边结构")});
    m_tabs->setObjectName("SpectroscopySteps");
    m_tabs->setUsesScrollButtons(true);
    auto importConfig = WorkflowUi::button("folder-open", tr("载入已有方案…"));
    importConfig->setObjectName("ImportSpectrumConfig");
    m_saveConfig = WorkflowUi::button("save", tr("保存当前配置…"));
    m_saveConfig->setObjectName("SaveSpectrumConfig");
    m_tabs->setCornerWidget(WorkflowUi::cornerTools({importConfig, m_saveConfig}));
    connect(importConfig, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(
            this, tr("载入已有方案"), WorkspacePaths::directory(Workflow::Spectroscopy, Kind::Config),
            m_sampleSaving ? tr("XRI 项目与配置 (*.xri *.json)") : QStringLiteral("JSON (*.json)"));
        if (!path.isEmpty())
            importConfiguration(path);
    });
    connect(m_saveConfig, &QPushButton::clicked, this, [this] {
        if (m_sampleSaving) {
            emit sampleSaveRequested();
            return;
        }
        const auto name = sampleStem() + "_spectroscopy.config.json";
        const auto path = SavePaths::saveConfigDialog(this, Workflow::Spectroscopy, {},
                                                   tr("保存谱学配置"), name, "JSON (*.json)");
        if (!path.isEmpty())
            saveConfiguration(path);
    });
    root->addWidget(m_tabs, 1);
    auto inputs = new QWidget;
    auto inputLayout = new QHBoxLayout(inputs);
    WorkflowUi::compact(inputLayout);
    auto *inputSplit = new QSplitter(Qt::Horizontal);
    inputSplit->setObjectName("SpectroscopyInputSplit");
    inputSplit->setChildrenCollapsible(false);
    inputLayout->addWidget(inputSplit);
    auto forms = new QWidget;
    auto formLayout = new QVBoxLayout(forms);
    WorkflowUi::compact(formLayout);
    auto filesGroup = new QGroupBox(tr("弹性参考与共用 ROI"));
    auto fileForm = new QFormLayout(filesGroup);
    WorkflowUi::compact(fileForm);
    m_elasticFile = new QLineEdit;
    m_elasticFile->setObjectName("ElasticFile");
    m_elasticFile->setPlaceholderText(tr("选择弹性参考扫描"));
    connect(m_elasticFile, &QLineEdit::textChanged, m_elasticFile, &QWidget::setToolTip);
    auto browse = new QPushButton(tr("选择…"));
    auto fileRow = new QWidget;
    auto fl = new QHBoxLayout(fileRow);
    fl->setContentsMargins(0, 0, 0, 0);
    fl->addWidget(m_elasticFile, 1);
    fl->addWidget(browse);
    fileForm->addRow(tr("弹性扫描"), fileRow);
    connect(browse, &QPushButton::clicked, this, [this] {
        auto path =
            WorkflowUi::selectSource(this, m_availableFiles, m_elasticFile->text(), tr("选择弹性扫描"));
        if (!path.isEmpty()) {
            m_elasticFile->setText(path);
            loadDraft();
        }
    });
    m_roiPath = new QLineEdit;
    m_roiPath->setObjectName("SpectrumRoiScheme");
    m_roiPath->setReadOnly(true);
    m_roiPath->setPlaceholderText(tr("载入方案或选取 ROI"));
    connect(m_roiPath, &QLineEdit::textChanged, m_roiPath, &QWidget::setToolTip);
    auto load = WorkflowUi::button("folder-open", tr("载入 ROI…"));
    auto edit = WorkflowUi::button("scan", tr("选取 ROI…"));
    edit->setObjectName("EditSpectrumRoi");
    auto roiButtons = new QWidget;
    auto rl = new QHBoxLayout(roiButtons);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->addWidget(m_roiPath, 1);
    rl->addWidget(load);
    rl->addWidget(edit);
    fileForm->addRow(tr("ROI 方案"), roiButtons);
    m_roiStatus = new QLabel;
    m_roiStatus->setWordWrap(true);
    fileForm->addRow(m_roiStatus);
    m_comptonInputs = new QWidget;
    auto comptonForm = new QFormLayout(m_comptonInputs);
    WorkflowUi::compact(comptonForm);
    m_measureCompton = new QCheckBox(tr("测量 Compton"));
    m_measureCompton->setObjectName("MeasureCompton");
    comptonForm->addRow(m_measureCompton);
    m_hfComposition = new QLineEdit;
    m_hfComposition->setObjectName("BackgroundHfComposition");
    m_hfComposition->setPlaceholderText(tr("例如 Li:1, Ni:0.8, Co:0.1, Mn:0.1, O:2"));
    comptonForm->addRow(tr("元素与化学比"), m_hfComposition);
    auto hfRow = new QWidget;
    auto hfLayout = new QHBoxLayout(hfRow);
    hfLayout->setContentsMargins(0, 0, 0, 0);
    m_hfTable = new QLineEdit;
    m_hfTable->setObjectName("BackgroundHfTable");
    m_hfTable->setPlaceholderText(tr("内置默认表 · ComptonProfiles.dat"));
    auto chooseTable = WorkflowUi::button("folder-open", tr("选择…"));
    auto defaultTable = new QPushButton(tr("恢复默认"));
    defaultTable->setObjectName("RestoreDefaultHfTable");
    defaultTable->setAutoDefault(false);
    defaultTable->setEnabled(false);
    hfLayout->addWidget(m_hfTable, 1);
    hfLayout->addWidget(chooseTable);
    hfLayout->addWidget(defaultTable);
    comptonForm->addRow(tr("HF 壳层表"), hfRow);
    connect(chooseTable, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("选择 DABAX HF 壳层数据"),
                                                       m_hfTable->text(), "DABAX (*.dat);;All files (*)");
        if (!path.isEmpty())
            m_hfTable->setText(path);
    });
    connect(defaultTable, &QPushButton::clicked, m_hfTable, &QLineEdit::clear);
    connect(m_hfTable, &QLineEdit::textChanged, defaultTable, [defaultTable](const QString &path) {
        defaultTable->setEnabled(!path.trimmed().isEmpty());
    });
    connect(load, &QPushButton::clicked, this, [this] {
        auto path = QFileDialog::getOpenFileName(this, tr("载入共用 ROI 方案"),
                                                 WorkspacePaths::directory(Workflow::Roi, Kind::Config),
                                                 "XRI ROI (*.json)");
        if (!path.isEmpty())
            loadRois(path);
    });
    connect(edit, &QPushButton::clicked, this, [this] {
        if (!QFileInfo::exists(m_elasticFile->text())) {
            message(tr("请先选择弹性扫描。"), true);
            return;
        }
        emit roiRequested(m_elasticFile->text());
    });
    formLayout->addWidget(filesGroup);
    auto channels = new QGroupBox(tr("能量与入射光强"));
    auto cf = new QFormLayout(channels);
    m_elasticEnergy = channelBox();
    m_elasticEnergy->setObjectName("ElasticEnergy");
    m_xrsEnergy = channelBox();
    m_elasticI0 = new QComboBox;
    m_elasticI0->setEditable(true);
    m_elasticI0->addItem("/entry/data/D_SiC_Current1");
    m_xrsI0 = new QComboBox;
    m_xrsI0->setEditable(true);
    m_xrsI0->addItem("/entry/data/D_SiC_Current1");
    cf->addRow(tr("弹性能量 / keV"), m_elasticEnergy);
    cf->addRow(tr("扫描能量 / keV"), m_xrsEnergy);
    cf->addRow(tr("弹性 I0"), m_elasticI0);
    cf->addRow(tr("扫描 I0"), m_xrsI0);
    m_normalizeElastic = new QCheckBox(tr("弹性谱除以 |I0|"));
    m_normalizeElastic->setChecked(true);
    m_normalizeXrs = new QCheckBox(tr("扫描谱除以 |I0|"));
    m_normalizeXrs->setChecked(true);
    m_repair = new QCheckBox(tr("修复 I0 孤立低点及对应帧"));
    m_repair->setChecked(true);
    cf->addRow(m_normalizeElastic);
    cf->addRow(m_normalizeXrs);
    cf->addRow(m_repair);
    for (auto *choice : {m_elasticEnergy, m_xrsEnergy})
        choice->setToolTip(tr("重复、跳步或反向只报警。保留逐帧数据，插值前按能量排序并平均同一扫描的同能量强度。"));
    auto advanced = new QWidget;
    auto advancedLayout = new QVBoxLayout(advanced);
    WorkflowUi::compact(advancedLayout);
    advancedLayout->addWidget(channels);
    advancedLayout->addWidget(m_comptonInputs);
    auto advancedSection = WorkflowUi::disclosure(tr("高级"), advanced);
    advancedSection->setObjectName("SpectroscopyAdvancedInputs");
    formLayout->addWidget(advancedSection);
    auto mask = new QGroupBox(tr("ROI 与像素掩膜"));
    auto mf = new QFormLayout(mask);
    m_filter = new QCheckBox(tr("按参数筛选像素"));
    m_filter->setChecked(true);
    m_fraction = realBox(.15, 0, 1, 3);
    m_fraction->setObjectName("MaskFilterFraction");
    m_fraction->setSingleStep(.01);
    m_auto = new QCheckBox(tr("在原 ROI 内寻找峰值并重定位"));
    m_roiSize = new QSpinBox;
    m_roiSize->setRange(1, 2048);
    m_roiSize->setValue(20);
    m_overlap = new QCheckBox(tr("从所有涉及的 ROI 剔除重叠像素"));
    m_overlap->setChecked(true);
    mf->addRow(m_filter);
    mf->addRow(tr("阈值 / ROI 最大值"), m_fraction);
    mf->addRow(m_auto);
    mf->addRow(tr("自动 ROI 边长 / pixel"), m_roiSize);
    mf->addRow(m_overlap);

    auto fitting = new QGroupBox(tr("弹性峰拟合与质量阈值"));
    auto ff = new QFormLayout(fitting);
    m_model = new QComboBox;
    m_model->setObjectName("ElasticFitModel");
    m_model->addItems({"Lorentzian", "Gaussian"});
    m_centerMin = realBox(9.67, 0, 100, 6);
    m_centerMax = realBox(9.69, 0, 100, 6);
    m_fwhm = realBox(2, .001, 10000, 3);
    m_r2 = realBox(.8, 0, 1, 4);
    m_r2->setObjectName("ElasticMinimumRSquared");
    ff->addRow(tr("峰形 + 常数背景"), m_model);
    ff->addRow(tr("中心下限 / keV"), m_centerMin);
    ff->addRow(tr("中心上限 / keV"), m_centerMax);
    ff->addRow(tr("最大 FWHM / eV"), m_fwhm);
    ff->addRow(tr("最小 R²"), m_r2);

    auto *sourceBox = new QGroupBox(tr("数据浏览器中的扫描"));
    auto *sourceLayout = new QVBoxLayout(sourceBox);
    WorkflowUi::compact(sourceLayout);
    auto *sourceHeader = new QHBoxLayout;
    m_scanFilter = new QLineEdit;
    m_scanFilter->setObjectName("FilterImportedScans");
    m_scanFilter->setPlaceholderText(tr("按文件名筛选扫描"));
    m_scanFilter->setClearButtonEnabled(true);
    sourceHeader->addWidget(m_scanFilter, 1);
    m_importSources = WorkflowUi::button("folder-open", tr("导入扫描…"));
    m_importSources->setObjectName("ImportSpectrumScans");
    connect(m_importSources, &QPushButton::clicked, this, &SpectroscopyDialog::importScansRequested);
    sourceHeader->addWidget(m_importSources);
    sourceLayout->addLayout(sourceHeader);
    m_browserScans = new QListWidget;
    m_browserScans->setObjectName("ImportedScans");
    m_browserScans->setAlternatingRowColors(true);
    m_browserScans->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_browserScans->setMinimumHeight(68);
    m_browserScans->setTextElideMode(Qt::ElideMiddle);
    sourceLayout->addWidget(m_browserScans, 1);
    m_sourceHint = new QLabel;
    m_sourceHint->setObjectName("ImportedScanHint");
    m_sourceHint->setWordWrap(true);
    m_sourceHint->setProperty("muted", true);
    sourceLayout->addWidget(m_sourceHint);
    auto *sourceButtons = new QHBoxLayout;
    m_useReference = WorkflowUi::button("crosshair", tr("设为弹性参考"));
    m_useReference->setObjectName("UseImportedElastic");
    m_addImported = WorkflowUi::button("plus", tr("添加扫描"), UiTheme::Tone::Active);
    m_addImported->setObjectName("AddImportedScans");
    sourceButtons->addWidget(m_useReference);
    sourceButtons->addWidget(m_addImported);
    sourceLayout->addLayout(sourceButtons);
    formLayout->addWidget(sourceBox, 1);
    connect(m_scanFilter, &QLineEdit::textChanged, this, [this](const QString &text) {
        QSignalBlocker blocker(m_browserScans);
        for (int i = 0; i < m_browserScans->count(); ++i) {
            auto *item = m_browserScans->item(i);
            const bool show = item->text().contains(text, Qt::CaseInsensitive);
            if (!show)
                item->setSelected(false);
            item->setHidden(!show);
        }
        updateSourceSelection();
    });
    connect(m_browserScans, &QListWidget::itemSelectionChanged, this, &SpectroscopyDialog::updateSourceSelection);
    connect(m_useReference, &QPushButton::clicked, this, [this] {
        const auto items = m_browserScans->selectedItems();
        if (items.size() != 1 || isBusy() || items.first()->isHidden())
            return;
        const auto path = items.first()->data(Qt::UserRole).toString();
        if (path != m_elasticFile->text()) {
            m_elasticFile->setText(path);
            loadDraft();
        }
    });
    connect(m_addImported, &QPushButton::clicked, this, [this] {
        QStringList paths;
        for (int i = 0; i < m_browserScans->count(); ++i) {
            auto *item = m_browserScans->item(i);
            if (item->isSelected() && !item->isHidden())
                paths.append(item->data(Qt::UserRole).toString());
        }
        addScans(paths);
    });
    connect(m_browserScans, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (!isBusy())
            addScans({item->data(Qt::UserRole).toString()});
    });
    auto scanGroup = new QGroupBox(tr("样品与测量"));
    scanGroup->setObjectName("IxsScanGroups");
    auto sl = new QVBoxLayout(scanGroup);
    WorkflowUi::compact(sl);
    auto sample = new QFormLayout;
    m_sampleName = new QLineEdit;
    m_sampleName->setObjectName("SpectroscopySampleName");
    m_sampleName->setPlaceholderText(tr("留空时使用弹性扫描名"));
    auto *sampleRow = new QHBoxLayout;
    auto *switchSample = new QToolButton;
    switchSample->setObjectName("SpectrumSampleMenu");
    switchSample->setIcon(WorkflowUi::icon("layers"));
    switchSample->setToolTip(tr("切换或添加项目中的样品"));
    switchSample->setPopupMode(QToolButton::InstantPopup);
    switchSample->hide();
    sampleRow->addWidget(m_sampleName, 1);
    sampleRow->addWidget(switchSample);
    sample->addRow(tr("样品名称"), sampleRow);
    sl->addLayout(sample);

    m_edgeTable = new QTableWidget(0, 4);
    m_edgeTable->setObjectName("SpectroscopyEdgeGroups");
    configureTable(m_edgeTable, {tr("测量"), tr("已勾选 / 总数"), tr("状态"), tr("扫描类型")});
    m_edgeTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_edgeTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_edgeTable->horizontalHeader()->setStretchLastSection(false);
    m_edgeTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_edgeTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_edgeTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_edgeTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_edgeTable->setMinimumHeight(92);
    m_edgeTable->setMaximumHeight(165);
    sl->addWidget(m_edgeTable);
    auto groupActions = new QHBoxLayout;
    m_newEdge = WorkflowUi::button("plus", tr("添加测量…"));
    m_newEdge->setObjectName("AddSpectroscopyEdgeGroup");
    m_renameEdge = new QPushButton(tr("重命名…"));
    m_removeEdge = new QPushButton(tr("删除测量…"));
    for (auto action : {m_newEdge, m_renameEdge, m_removeEdge}) {
        action->setAutoDefault(false);
        groupActions->addWidget(action);
    }
    sl->addLayout(groupActions);
    connect(m_sampleName, &QLineEdit::textChanged, this, &SpectroscopyDialog::refreshExportIdentity);
    connect(m_edgeTable, &QTableWidget::currentCellChanged, this, [this](int row, int, int, int) {
        switchEdgeGroup(row);
    });
    connect(m_newEdge, &QPushButton::clicked, this, &SpectroscopyDialog::chooseNewScanGroup);
    m_renameEdge->setObjectName("RenameSpectroscopyMeasurement");
    connect(m_renameEdge, &QPushButton::clicked, this, [this] {
        if (isBusy() || m_activeEdge < 0)
            return;
        auto *editor = new QDialog(this);
        auto *form = new QFormLayout(editorBody(editor, tr("重命名测量")));
        auto *name = new QLineEdit(m_edgeGroups[m_activeEdge].name);
        name->setObjectName("RenameMeasurementText");
        form->addRow(tr("测量名称"), name);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, editor, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, editor, &QDialog::reject);
        connect(name, &QLineEdit::textChanged, editor, [this, buttons](const QString &text) {
            buttons->button(QDialogButtonBox::Ok)->setEnabled(validEdgeName(text.trimmed(), m_activeEdge));
        });
        showInputEditor(editor);
        name->setFocus();
        name->selectAll();
        connect(editor, &QDialog::finished, this, [this, name](int result) {
            if (result == QDialog::Accepted && m_activeEdge >= 0 && validEdgeName(name->text().trimmed(), m_activeEdge)) {
                m_edgeGroups[m_activeEdge].name = name->text().trimmed();
                refreshExportIdentity();
                refreshEdgeGroups();
            }
        });
    });
    connect(m_removeEdge, &QPushButton::clicked, this, [this] {
        if (isBusy() || m_activeEdge < 0)
            return;
        const auto name = m_edgeGroups[m_activeEdge].name;
        if (QMessageBox::question(this, tr("删除测量"),
                                 tr("删除样品中的测量「%1」及其扫描配置？扫描和已保存的结果文件会保留。").arg(name),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        m_edgeGroups.removeAt(m_activeEdge);
        m_activeEdge = -1;
        applyEdgeConfiguration(m_edgeDraft);
    });

    m_hfShellForm = new QFormLayout;
    auto hfShellRow = new QWidget;
    auto hfShellLayout = new QHBoxLayout(hfShellRow);
    hfShellLayout->setContentsMargins(0, 0, 0, 0);
    m_hfShells = new QLineEdit;
    m_hfShells->setObjectName("BackgroundHfShells");
    m_hfShells->setPlaceholderText(tr("例如 O:K 或 C:1"));
    auto chooseShells = new QPushButton(tr("选壳层…"));
    chooseShells->setObjectName("ChooseSpectrumHfShells");
    chooseShells->setAutoDefault(false);
    hfShellLayout->addWidget(m_hfShells, 1);
    hfShellLayout->addWidget(chooseShells);
    m_hfShellForm->addRow(tr("当前测量的扣除壳层"), hfShellRow);
    sl->addLayout(m_hfShellForm);
    connect(chooseShells, &QPushButton::clicked, this, &SpectroscopyDialog::chooseEdgeHfShells);

    auto *checkRow = new QHBoxLayout;
    auto *checkedScans = new QLabel(tr("勾选参与计算的扫描"));
    checkedScans->setProperty("sectionTitle", true);
    checkRow->addWidget(checkedScans);
    checkRow->addStretch();
    m_markAll = new QToolButton;
    m_markAll->setText(tr("全选"));
    m_markAll->setObjectName("CheckAllSpectrumScans");
    m_markNone = new QToolButton;
    m_markNone->setText(tr("全不选"));
    m_markNone->setObjectName("UncheckAllSpectrumScans");
    checkRow->addWidget(m_markAll);
    checkRow->addWidget(m_markNone);
    sl->addLayout(checkRow);
    connect(m_markAll, &QToolButton::clicked, this, [this] { markScans(Qt::Checked, false); });
    connect(m_markNone, &QToolButton::clicked, this, [this] { markScans(Qt::Unchecked, false); });
    m_files = new QListWidget;
    m_files->setAlternatingRowColors(true);
    m_files->setTextElideMode(Qt::ElideMiddle);
    m_files->setObjectName("XrsFiles");
    m_files->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_files->setContextMenuPolicy(Qt::CustomContextMenu);
    sl->addWidget(m_files, 1);
    auto sb = new QHBoxLayout;
    m_addScans = WorkflowUi::button("plus", tr("添加扫描…"));
    m_addScans->setObjectName("AddSpectrumScans");
    m_removeScans = new QPushButton(tr("移除选中"));
    sb->addWidget(m_addScans);
    sb->addWidget(m_removeScans);
    sl->addLayout(sb);
    inputSplit->addWidget(scanGroup);
    m_measurements = scanGroup;
    auto *inputArea = new QWidget;
    m_inputPanels = new QStackedLayout(inputArea);
    m_inputPanels->addWidget(scrollPanel(forms));
    inputSplit->addWidget(inputArea);
    inputSplit->setSizes({435, 605});
    inputSplit->setStretchFactor(1, 1);
    connect(m_files, &QListWidget::itemSelectionChanged, this, [this] {
        m_removeScans->setEnabled(!isBusy() && m_activeEdge >= 0 && !m_files->selectedItems().isEmpty());
    });
    connect(m_addScans, &QPushButton::clicked, this, [this] {
        QMenu menu(this);
        populateScanAddMenu(menu);
        menu.exec(m_addScans->mapToGlobal(m_addScans->rect().bottomLeft()));
    });
    connect(m_files, &QListWidget::customContextMenuRequested, this, [this](const QPoint &position) {
        if (isBusy() || m_activeEdge < 0)
            return;
        if (auto *item = m_files->itemAt(position); item && !item->isSelected())
            m_files->setCurrentItem(item, QItemSelectionModel::ClearAndSelect);
        QMenu menu(this);
        auto add = menu.addMenu(tr("添加扫描"));
        populateScanAddMenu(*add);
        menu.addSeparator();
        const auto selected = m_files->selectedItems();
        auto check = menu.addAction(tr("勾选所选扫描"));
        check->setObjectName("CheckSelectedSpectrumScans");
        auto uncheck = menu.addAction(tr("取消勾选所选扫描"));
        uncheck->setObjectName("UncheckSelectedSpectrumScans");
        check->setEnabled(std::any_of(selected.cbegin(), selected.cend(), [](const auto *item) {
            return item->checkState() != Qt::Checked;
        }));
        uncheck->setEnabled(std::any_of(selected.cbegin(), selected.cend(), [](const auto *item) {
            return item->checkState() != Qt::Unchecked;
        }));
        const auto action = menu.exec(m_files->viewport()->mapToGlobal(position));
        if (action != check && action != uncheck)
            return;
        markScans(action == check ? Qt::Checked : Qt::Unchecked, true);
    });
    connect(m_removeScans, &QPushButton::clicked, this, [this] {
        if (m_files->selectedItems().isEmpty())
            return;
        for (auto item : m_files->selectedItems())
            delete m_files->takeItem(m_files->row(item));
        if (m_haveScans)
            calculationParametersEdited(1);
        else
            invalidate(1);
    });
    connect(m_files, &QListWidget::itemChanged, this, [this] { calculationParametersEdited(1); });
    m_tabs->addTab(inputs, tr("1 数据与 ROI"));

    auto masks = new QWidget;
    auto ml = new QVBoxLayout(masks);
    WorkflowUi::compact(ml);
    auto maskTools = new QHBoxLayout;
    maskTools->addWidget(new QLabel(tr("预览")));
    m_imageSource = new QComboBox;
    m_imageSource->setObjectName("MaskPreviewSource");
    m_imageSource->addItems({tr("弹性叠加图"), tr("最终像素掩膜")});
    maskTools->addWidget(m_imageSource);
    auto log = new QCheckBox(tr("signed log1p 显示"));
    log->setChecked(true);
    maskTools->addWidget(log);
    auto saveRoi = WorkflowUi::button("save", tr("保存调整后 ROI…"));
    auto *unmix = WorkflowUi::button("chart-line", tr("像素谱分解…"));
    unmix->setObjectName("OpenSpectralMask");
    connect(unmix, &QPushButton::clicked, this, &SpectroscopyDialog::editSpectralMask);
    auto *reset = WorkflowUi::button("rotate-ccw", tr("清除此晶体谱掩膜"));
    connect(reset, &QPushButton::clicked, this, [this] {
        if (isBusy())
            return;
        const int r = m_corrections->currentRow();
        auto remaining = m_spectralMasks;
        if (!remaining.remove(r)) {
            message(tr("请在表中选择已经应用谱掩膜的晶体。"));
            return;
        }
        try {
            applySpectralMasks(std::move(remaining));
        } catch (const std::exception &error) {
            message(QString::fromUtf8(error.what()), true);
        }
    });
    maskTools->addStretch();
    maskTools->addWidget(saveRoi);
    ml->addLayout(maskTools);
    auto maskSplit = new QSplitter;
    maskSplit->setObjectName("MaskInspectionSplit");
    maskSplit->setChildrenCollapsible(false);
    auto correctionWidget = new QWidget;
    auto cl = new QVBoxLayout(correctionWidget);
    WorkflowUi::compact(cl);
    cl->addWidget(WorkflowUi::disclosureButton(tr("像素掩膜参数"), mask), 0, Qt::AlignLeft);
    cl->addWidget(mask);
    auto *maskCommands = new QHBoxLayout;
    maskCommands->addWidget(unmix);
    maskCommands->addWidget(reset);
    cl->addLayout(maskCommands);
    m_corrections = new QTableWidget(75, 5);
    m_corrections->setObjectName("RoiCorrections");
    configureTable(m_corrections, {tr("晶体"), tr("ΔX"), tr("ΔY"), tr("扩 X"), tr("扩 Y")});
    for (int r = 0; r < 75; ++r) {
        m_corrections->setItem(r, 0, cell(m_rois.items()[r].label));
        for (int c = 1; c < 5; ++c) {
            auto item = new QTableWidgetItem("0");
            m_corrections->setItem(r, c, item);
        }
    }
    for (int c = 0; c < 5; ++c)
        m_corrections->setColumnWidth(c, c == 0 ? 80 : 52);
    cl->addWidget(m_corrections);
    maskSplit->addWidget(correctionWidget);
    auto detectorTabs = new QTabWidget;
    for (int d = 0; d < 2; ++d) {
        m_images[d] = new ScientificPlot;
        m_images[d]->setObjectName(d == 0 ? "LambdaMaskPreview" : "MiniPixMaskPreview");
        m_images[d]->setNavigationEnabled(true);
        m_images[d]->setToolTip(tr("单击 ROI 定位晶体，拖动放大，双击复位。"));
        connect(m_images[d], &ScientificPlot::roiClicked, this, [this](const QString &label) {
            for (int row = 0; row < m_corrections->rowCount(); ++row)
                if (m_rois.items()[row].label == label) {
                    m_corrections->setCurrentCell(row, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
                    m_corrections->scrollToItem(m_corrections->item(row, 0));
                    break;
                }
        });
        m_images[d]->setLogarithmic(true);
        detectorTabs->addTab(m_images[d], d == 0 ? "LAMBDA" : "MINIPIX");
    }
    maskSplit->addWidget(detectorTabs);
    maskSplit->setStretchFactor(1, 1);
    maskSplit->setSizes({340, 800});
    connect(m_corrections, &QTableWidget::currentCellChanged, this,
            [this, detectorTabs](int row, int, int, int) {
                if (row < 0)
                    return;
                detectorTabs->setCurrentIndex(row < 60 ? 0 : 1);
                for (int d = 0; d < 2; ++d) {
                    QVector<CrystalRoi> overlays;
                    for (const auto &roi : m_masks.adjusted.items())
                        if (roi.detector == (d == 0 ? "D_LAMBDA" : "D_MINIPIX"))
                            overlays.append(roi);
                    m_images[d]->setRoiOverlays(overlays, m_rois.items()[row].label);
                }
            });
    ml->addWidget(maskSplit, 1);
    m_tabs->addTab(masks, tr("2 掩膜与谱分辨"));
    connect(m_imageSource, &QComboBox::currentIndexChanged, this, [this] { refreshImages(); });
    connect(log, &QCheckBox::toggled, this, [this](bool on) {
        for (auto image : m_images)
            image->setLogarithmic(on);
    });
    connect(saveRoi, &QPushButton::clicked, this, [this] {
        if (m_masks.images.isEmpty()) {
            message(tr("请先计算掩膜。"), true);
            return;
        }
        const auto name = SavePaths::saveConfigDialog(this, Workflow::Spectroscopy, m_elasticFile->text(),
                                                   tr("保存调整后 ROI"), "adjusted.roi.json", "XRI ROI (*.json)");
        if (name.isEmpty())
            return;
        try {
            FileCommit::writeBytes(name, m_masks.adjusted.serialize(m_elasticFile->text(), m_masks.sizes));
            message(tr("已保存调整后 ROI：%1").arg(name));
        } catch (const std::exception &) {
            message(tr("ROI 保存失败。"), true);
        }
    });

    auto elastic = new QWidget;
    auto el = new QVBoxLayout(elastic);
    WorkflowUi::compact(el);
    auto elasticTools = new QHBoxLayout;
    m_elasticView = new QComboBox;
    m_elasticView->addItems({tr("所选晶体：原 ROI / 掩膜 / 拟合"), tr("全部合格晶体：弹性零点对齐")});
    elasticTools->addWidget(m_elasticView);
    m_fitSummary = new QLabel;
    m_fitSummary->setObjectName("SelectedFitSummary");
    m_fitSummary->setTextFormat(Qt::PlainText);
    m_fitSummary->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_fitSummary->setWordWrap(true);
    m_fitSummary->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    elasticTools->addWidget(m_fitSummary, 1);
    m_fitFilter = new QComboBox;
    m_fitFilter->setObjectName("ElasticQualityFilter");
    m_fitFilter->addItems({tr("所有晶体"), tr("仅合格"), tr("仅未通过")});
    m_fitFilter->setToolTip(tr("只筛选表中显示的行，不改变晶体的纳入状态。"));
    m_fitFilter->setEnabled(false);
    elasticTools->addWidget(m_fitFilter);
    el->addLayout(elasticTools);
    auto es = new QSplitter(Qt::Horizontal);
    es->setObjectName("ElasticResultsSplitter");
    es->setChildrenCollapsible(false);
    m_elasticPlot = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    m_elasticPlot->setObjectName("ElasticSpectrum");
    es->addWidget(m_elasticPlot);
    m_fits = new QTableWidget(75, 7);
    m_fits->setObjectName("ElasticFits");
    configureTable(m_fits, {tr("晶体"), tr("像素 / 掩膜"), tr("中心 / eV"), tr("FWHM / eV"), "R²", tr("拟合"),
                            tr("原因")});
    auto *fitPanel = new QWidget;
    auto *fitLayout = new QVBoxLayout(fitPanel);
    WorkflowUi::compact(fitLayout);
    m_omitZeroElasticFirst = new QCheckBox(tr("剔除首帧"));
    m_omitZeroElasticFirst->setObjectName("OmitZeroElasticFirstFrame");
    m_omitZeroElasticFirst->setChecked(SpectrumSettings{}.omitZeroElasticFirstFrame);
    m_omitZeroElasticFirst->setToolTip(tr("弹性峰拟合前，逐个晶体判断是否剔除首帧。"));
    fitLayout->addWidget(m_omitZeroElasticFirst);
    fitLayout->addWidget(WorkflowUi::disclosureButton(tr("峰形拟合与质量阈值"), fitting), 0, Qt::AlignLeft);
    fitLayout->addWidget(fitting);
    fitLayout->addWidget(m_fits, 1);
    es->addWidget(fitPanel);
    es->setStretchFactor(0, 3);
    es->setStretchFactor(1, 2);
    es->setSizes({650, 450});
    el->addWidget(es, 1);
    m_tabs->addTab(elastic, tr("3 弹性标定"));
    connect(m_fitFilter, &QComboBox::currentIndexChanged, this, &SpectroscopyDialog::filterFits);
    connect(m_fits, &QTableWidget::currentCellChanged, this, &SpectroscopyDialog::refreshElasticCurve);
    const auto followFit = [this](int row) {
        if (!m_updating && m_haveCalibration && row >= 0 && m_tabs->currentIndex() == ElasticPage &&
            m_calibration.fits.at(row).accepted) {
            m_manualCrystalPreview = true;
            m_crystalChoice->setCurrentIndex(row);
        }
    };
    connect(m_fits, &QTableWidget::currentCellChanged, this, followFit);
    connect(m_fits, &QTableWidget::cellClicked, this, followFit);
    connect(m_elasticView, &QComboBox::currentIndexChanged, this, [this] { refreshElasticCurve(); });

    auto xrs = new QWidget;
    auto xl = new QVBoxLayout(xrs);
    WorkflowUi::compact(xl);
    auto choices = new QHBoxLayout;
    m_scanChoice = new QComboBox;
    m_scanChoice->setObjectName("ExtractedXrsScan");
    m_scanChoice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_scanChoice->setMinimumContentsLength(14);
    m_scanChoice->setMaximumWidth(400);
    m_crystalChoice = new QComboBox;
    m_crystalChoice->setObjectName("XrsCrystal");
    m_crystalChoice->setMinimumContentsLength(5);
    m_crystalChoice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    for (const auto &roi : m_rois.items())
        m_crystalChoice->addItem(roi.label);
    choices->addWidget(new QLabel(tr("扫描")));
    choices->addWidget(m_scanChoice, 1);
    choices->addWidget(new QLabel(tr("晶体")));
    choices->addWidget(WorkflowUi::spectrumChooser(m_crystalChoice, "ExtractedCrystal", tr("上一晶体"), tr("下一晶体")));
    auto *repairHere = new QCheckBox(tr("修复 I0 孤立低点"));
    repairHere->setToolTip(m_repair->text());
    repairHere->setObjectName("RepairXrsGlitches");
    repairHere->setChecked(m_repair->isChecked());
    choices->addWidget(repairHere);
    choices->addWidget(new QLabel(tr("最小跌幅")));
    m_glitchDrop = realBox(100 * SpectrumSettings{}.glitchDropFraction, 0.1, 99.9, 1);
    m_glitchDrop->setObjectName("GlitchDropPercent");
    m_glitchDrop->setSuffix(" %");
    choices->addWidget(m_glitchDrop);
    m_omitZeroFirst = new QCheckBox(tr("剔除首帧"));
    m_omitZeroFirst->setObjectName("OmitZeroFirstFrame");
    m_omitZeroFirst->setChecked(SpectrumSettings{}.omitZeroFirstFrame);
    m_omitZeroFirst->setToolTip(tr("每次扫描逐个晶体判断是否剔除首帧。第 4、5 步共用此设置。"));
    choices->addWidget(m_omitZeroFirst);
    connect(repairHere, &QCheckBox::toggled, m_repair, &QCheckBox::setChecked);
    connect(m_repair, &QCheckBox::toggled, repairHere, &QCheckBox::setChecked);
    auto updateRepairControls = [this, repairHere] {
        const bool normalize = m_normalizeXrs->isChecked();
        m_repair->setEnabled(normalize);
        repairHere->setEnabled(normalize);
        m_glitchDrop->setEnabled(normalize && m_repair->isChecked());
    };
    connect(m_normalizeXrs, &QCheckBox::toggled, this, updateRepairControls);
    connect(m_repair, &QCheckBox::toggled, this, updateRepairControls);
    updateRepairControls();
    choices->addStretch();
    xl->addLayout(choices);
    auto xs = new QSplitter(Qt::Horizontal);
    xs->setChildrenCollapsible(false);
    m_i0Plot = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    m_i0Plot->setObjectName("I0Spectrum");
    m_scanPlot = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    m_scanPlot->setObjectName("XrsSpectrum");
    connect(m_linkMonitor, &QToolButton::toggled, this, [this](bool link) {
        m_i0Plot->linkXAxis(link ? m_scanPlot : nullptr);
        refreshContext();
    });
    xs->addWidget(m_i0Plot);
    xs->addWidget(m_scanPlot);
    xl->addWidget(xs, 1);
    m_tabs->addTab(xrs, tr("4 XRS 与 I0"));
    connect(m_scanChoice, &QComboBox::currentIndexChanged, this, [this] {
        refreshScanCurves();
        refreshImages();
    });
    connect(m_crystalChoice, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_updating)
            m_manualCrystalPreview = true;
        refreshScanCurves();
    });

    // The separate tool uses this measurement's actual controls and worker.
    // It does not maintain a second copy of extracted or corrected spectra.
    m_air = new AirBackgroundPanel(m_groupChoice, m_scanChoice, m_crystalChoice, this);
    connect(m_air, &AirBackgroundPanel::changed, this, [this] { calculationParametersEdited(1); });
    connect(m_air, &AirBackgroundPanel::measurementSelected, this, &SpectroscopyDialog::switchEdgeGroup);
    connect(m_air, &AirBackgroundPanel::calculateRequested, this,
            [this](bool calibration) { runStep(calibration ? 0 : 1); });

    auto resultPage = new QWidget;
    auto resLayout = new QHBoxLayout(resultPage);
    WorkflowUi::compact(resLayout);
    auto options = new QWidget;
    auto ol = new QVBoxLayout(options);
    WorkflowUi::compact(ol);
    auto geometry = new QGroupBox(tr("散射几何"));
    auto gf = new QFormLayout(geometry);
    m_angleSource = new QComboBox;
    m_angleSource->addItems({tr("从弹性参考读取"), tr("从首个扫描读取"), tr("手动角度（degree）")});
    gf->addRow(tr("模组角度"), m_angleSource);
    for (const auto &module : {"VB", "HL", "VU", "HB", "VD"}) {
        auto b = realBox(90, -360, 360, 4);
        m_angles[module] = b;
        b->setEnabled(false);
        gf->addRow(module, b);
    }
    m_diameter = realBox(100, .001, 10000, 3);
    m_distance = realBox(1070, .001, 100000, 3);
    m_pitch = realBox(AnalyzerGeometry::defaultPitchDegrees, 0, 90, 4);
    gf->addRow(tr("晶体口径 / mm"), m_diameter);
    gf->addRow(tr("样品距离 / mm"), m_distance);
    gf->addRow(tr("晶体间隔 / degree"), m_pitch);
    auto selection = new QGroupBox(tr("筛选与插值"));
    auto sf = new QFormLayout(selection);
    auto moduleRow = new QWidget;
    auto mr = new QHBoxLayout(moduleRow);
    mr->setContentsMargins(0, 0, 0, 0);
    for (const auto &module : {"VB", "HL", "VU", "HB", "VD"}) {
        auto c = new QCheckBox(module);
        c->setChecked(true);
        m_modules.append(c);
        mr->addWidget(c);
    }
    sf->addRow(moduleRow);
    auto *omitAtSum = new QCheckBox(m_omitZeroFirst->text());
    omitAtSum->setObjectName("OmitZeroFirstFrameAtSum");
    omitAtSum->setToolTip(m_omitZeroFirst->toolTip());
    omitAtSum->setChecked(m_omitZeroFirst->isChecked());
    connect(omitAtSum, &QCheckBox::toggled, m_omitZeroFirst, &QCheckBox::setChecked);
    connect(m_omitZeroFirst, &QCheckBox::toggled, omitAtSum, &QCheckBox::setChecked);
    sf->addRow(omitAtSum);
    m_firstFrameSummary = new QLabel;
    m_firstFrameSummary->setObjectName("FirstFrameSummary");
    m_firstFrameSummary->setProperty("muted", true);
    m_firstFrameSummary->setWordWrap(true);
    m_firstFrameSummary->hide();
    sf->addRow(m_firstFrameSummary);
    m_qMin = realBox(0, 0, 100, 5);
    m_qMax = realBox(10, 0, 100, 5);
    m_qMax->setObjectName("SpectrumQMaximum");
    m_step = realBox(defaultEnergyStepEv, .000001, 10000, 6);
    m_step->setObjectName("SpectrumEnergyStep");
    sf->addRow(tr("Q 下限 / Å⁻¹"), m_qMin);
    sf->addRow(tr("Q 上限 / Å⁻¹"), m_qMax);
    sf->addRow(tr("能量步长 / eV"), m_step);
    ol->addWidget(selection);
    ol->addWidget(geometry);
    ol->addStretch();
    auto optionScroll = scrollPanel(options);
    optionScroll->setObjectName("SpectrumResultParameters");
    optionScroll->setMinimumWidth(275);
    optionScroll->setMaximumWidth(335);
    resLayout->addWidget(optionScroll);
    auto *toggle = WorkflowUi::sidePanelToggle(optionScroll, tr("收起参数面板"), tr("展开参数面板"));
    toggle->setObjectName("ToggleSpectrumParameters");
    resLayout->addWidget(toggle, 0, Qt::AlignTop);
    auto rs = new QSplitter(Qt::Horizontal);
    rs->setObjectName("SpectrumResultsSplitter");
    rs->setChildrenCollapsible(false);
    resLayout->addWidget(rs, 1);
    auto plotPane = new QWidget;
    auto rb = new QVBoxLayout(plotPane);
    rb->setContentsMargins(0, 0, 0, 0);
    m_resultChoice = new QComboBox;
    m_resultChoice->setObjectName("RawResultSpectrum");
    m_resultChoice->setMinimumContentsLength(16);
    auto *resultBar = new QHBoxLayout;
    auto *resultModes = new QStackedWidget;
    resultModes->addWidget(WorkflowUi::spectrumChooser(m_resultChoice, "RawResultSpectrum", tr("上一条谱"), tr("下一条谱")));
    auto *endOverlay = WorkflowUi::button("chevron-left", tr("结束叠看，返回原谱"));
    endOverlay->setObjectName("StopCrystalOverlay");
    resultModes->addWidget(endOverlay);
    resultModes->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    resultBar->addWidget(resultModes, 1);
    auto *showCrystals = new QToolButton;
    showCrystals->setObjectName("ToggleSpectrumTable");
    showCrystals->setText(tr("晶体表"));
    showCrystals->setCheckable(true);
    showCrystals->setChecked(true);
    resultBar->addWidget(showCrystals);
    rb->addLayout(resultBar);
    m_airSummary = new QLabel;
    m_airSummary->setObjectName("AirResultStatus");
    m_airSummary->setWordWrap(true);
    m_airSummary->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_airSummary->hide();
    rb->addWidget(m_airSummary);
    m_resultPlot = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    m_resultPlot->setObjectName("CombinedSpectrum");
    rb->addWidget(m_resultPlot, 1);
    rs->addWidget(plotPane);
    auto inclusionBody = new QWidget;
    connect(showCrystals, &QToolButton::toggled, inclusionBody, &QWidget::setVisible);
    auto il = new QVBoxLayout(inclusionBody);
    auto batch = new QHBoxLayout;
    il->setContentsMargins(0, 0, 0, 0);
    auto include = new QPushButton(tr("纳入选中"));
    auto exclude = new QPushButton(tr("排除选中"));
    batch->addWidget(include);
    batch->addWidget(exclude);
    batch->addStretch();
    il->addLayout(batch);
    m_compareSelected = WorkflowUi::button("chart-line", tr("叠看所选晶体"));
    m_compareSelected->setObjectName("PreviewSelectedCrystals");
    m_compareSelected->setCheckable(true);
    m_compareSelected->setEnabled(false);
    m_compareSelected->setToolTip(tr("按 Ctrl 或 Shift 选择多行。只叠画已纳入的晶体，不改变计算。"));
    il->addWidget(m_compareSelected);
    connect(endOverlay, &QPushButton::clicked, m_compareSelected, [this] { m_compareSelected->setChecked(false); });
    connect(m_compareSelected, &QPushButton::toggled, resultModes, [resultModes](bool overlay) {
        resultModes->setCurrentIndex(overlay ? 1 : 0);
    });
    m_inclusion = new QTableWidget(75, 7);
    m_inclusion->setObjectName("SpectrumInclusion");
    configureTable(m_inclusion, {tr("晶体"), tr("Q 均值 / Å⁻¹"), tr("dQ 均值 / Å⁻¹"), tr("Q 变化"),
                                 tr("dQ 变化"), tr("叠加"), tr("原因")});
    il->addWidget(m_inclusion);
    connect(m_compareSelected, &QPushButton::toggled, this, &SpectroscopyDialog::refreshResultCurve);
    connect(m_inclusion, &QTableWidget::itemSelectionChanged, this, &SpectroscopyDialog::previewSelectedCrystals);
    connect(m_inclusion, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        const int index = m_resultChoice->findData(row);
        if (index >= 0) {
            m_compareSelected->setChecked(false);
            m_resultChoice->setCurrentIndex(index);
        }
    });
    rs->addWidget(inclusionBody);
    rs->setStretchFactor(0, 3);
    rs->setStretchFactor(1, 2);
    rs->setSizes({570, 335});
    m_tabs->addTab(resultPage, tr("5 原始谱结果"));
    m_processing = new SpectrumProcessingPage(*m_measureCompton, *m_hfTable, *m_hfComposition, *m_hfShells);
    connect(m_processing, &SpectrumProcessingPage::batchEditorRequested, this,
            [this](QDialog *panel, QStackedLayout *area) { showPanel(panel, area); });
    m_processing->useGlobalStatus();
    m_processing->setWideCalibration([this]() -> std::optional<WideScanCalibration> {
        if (!m_haveCalibration)
            return std::nullopt;
        WideScanCalibration context{m_haveResult ? m_resultSettings : settings(), m_calibration, {}, m_result.angles};
        context.settings.omitZeroElasticFirstFrame = m_calibrationSettings.omitZeroElasticFirstFrame;
        for (qsizetype i = 0; i < m_result.included.size(); ++i)
            if (m_result.included[i])
                context.labels.append(m_calibration.adjusted.items()[i].label);
        return context;
    });
    m_tabs->addTab(m_processing, tr("6 Compton 峰分析"));
    m_tabs->setTabEnabled(5, false);
    m_tabs->addTab(m_processing->analysisPage(), tr("7 背景分析"));
    m_tabs->addTab(m_processing->resultPage(), tr("8 近边结构结果分析"));
    auto batchSet = [this](Qt::CheckState state) {
        bool changed = false;
        for (const auto &index : m_inclusion->selectionModel()->selectedRows()) {
            auto item = m_inclusion->item(index.row(), 0);
            if (item && (item->flags() & Qt::ItemIsUserCheckable) && item->checkState() != state) {
                QSignalBlocker b(m_inclusion);
                item->setCheckState(state);
                if (state == Qt::Checked)
                    m_configExclusions.remove(item->row());
                else
                    m_configExclusions.insert(item->row());
                changed = true;
            }
        }
        if (changed)
            calculationParametersEdited(2);
    };
    connect(include, &QPushButton::clicked, this, [batchSet] { batchSet(Qt::Checked); });
    connect(exclude, &QPushButton::clicked, this, [batchSet] { batchSet(Qt::Unchecked); });
    connect(m_inclusion, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        if (item->column() == 0 && (item->flags() & Qt::ItemIsUserCheckable)) {
            if (item->checkState() == Qt::Checked)
                m_configExclusions.remove(item->row());
            else
                m_configExclusions.insert(item->row());
            calculationParametersEdited(2);
        }
    });
    connect(m_resultChoice, &QComboBox::currentIndexChanged, this, [this, resultModes] {
        QSignalBlocker block(m_compareSelected);
        m_compareSelected->setChecked(false);
        resultModes->setCurrentIndex(0);
        refreshResultCurve();
    });
    m_status = new QLabel;
    m_status->setObjectName("SpectrumStatus");
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_progress = new QProgressBar;
    m_progress->setMaximumWidth(140);
    m_progress->hide();
    auto *actionPanel = new QFrame;
    actionPanel->setObjectName("SpectrumActions");
    auto actions = new QHBoxLayout(actionPanel);
    WorkflowUi::compact(actions);
    m_extractButton = WorkflowUi::button("chart-line", tr("提取 XRS"), UiTheme::Tone::Ready);
    m_extractButton->setObjectName("ExtractSpectrum");
    m_combineButton = WorkflowUi::button("layers", tr("计算 Q 并叠加"), UiTheme::Tone::Ready);
    m_combineButton->setObjectName("CombineSpectrum");
    m_saveButton = WorkflowUi::button("save", tr("保存谱学结果…"));
    m_saveButton->setObjectName("SaveSpectrum");
    m_saveIndividualSpectra = new QCheckBox(tr("各晶体另存文本"));
    m_saveIndividualSpectra->setObjectName("SaveIndividualCrystalSpectra");
    m_cancelButton = WorkflowUi::button("square", tr("取消计算"), UiTheme::Tone::Stop);
    m_cancelButton->setObjectName("CancelSpectrumCalculation");
    connect(m_air, &AirBackgroundPanel::cancelRequested, m_cancelButton, &QPushButton::click);
    connect(m_progress, &QProgressBar::valueChanged, m_air, &AirBackgroundPanel::setProgress);
    m_previousButton = WorkflowUi::button("chevron-left", tr("上一步"));
    m_previousButton->setObjectName("PreviousSpectrumStep");
    m_nextButton = new QPushButton(tr("下一步"));
    m_nextButton->setObjectName("NextSpectrumStep");
    m_nextButton->setToolTip(tr("下一步") + "  (Ctrl+Enter)");
    auto *nextStep = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), steps());
    nextStep->setKeys({QKeySequence(Qt::CTRL | Qt::Key_Return), QKeySequence(Qt::CTRL | Qt::Key_Enter)});
    nextStep->setAutoRepeat(false);
    connect(nextStep, &QShortcut::activated, this, [this] {
        if (m_nextButton->isVisible() && m_nextButton->isEnabled()) {
            m_nextButton->setFocus(Qt::ShortcutFocusReason);
            m_nextButton->click();
        }
    });
    m_calculateMaskButton = WorkflowUi::button("filter", tr("计算掩膜"), UiTheme::Tone::Ready);
    m_calculateMaskButton->setObjectName("CalculateSpectrumMask");
    m_calculateMaskButton->setToolTip(tr("使用当前像素掩膜参数重新计算，替换谱分解掩膜。"));
    m_resetMaskButton = WorkflowUi::button("rotate-ccw", tr("重置掩膜"));
    m_resetMaskButton->setObjectName("ResetSpectrumMask");
    m_resetMaskButton->setToolTip(tr("清除当前掩膜并恢复载入的原始 ROI 区域。"));
    m_fitElasticButton = WorkflowUi::button("crosshair", tr("计算弹性峰"), UiTheme::Tone::Ready);
    m_fitElasticButton->setObjectName("FitElasticPeaks");
    actions->addWidget(m_previousButton);
    m_cursor = new QLabel;
    m_cursor->setProperty("muted", true);
    m_cursor->setObjectName("SpectrumCursorReadout");
    m_cursor->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    actions->addWidget(m_cursor, 1);
    for (auto *plot : m_tabs->findChildren<SpectrumPlot *>()) {
        connect(plot, &SpectrumPlot::cursorChanged, m_cursor, &QLabel::setText);
        connect(m_lockEnergy, &QToolButton::toggled, plot, &SpectrumPlot::setXLocked);
        connect(m_resetPlots, &QToolButton::clicked, plot, [plot] {
            if (plot->isVisible())
                plot->resetView();
        });
    }
    for (auto *image : m_images) {
        connect(m_resetPlots, &QToolButton::clicked, image, &ScientificPlot::resetView);
        connect(image, &ScientificPlot::cursorChanged, m_cursor, &QLabel::setText);
    }
    for (int step = 0; step < m_tabs->count(); ++step) {
        auto *shortcut = new QShortcut(QKeySequence(QString("Alt+%1").arg(step + 1)), steps());
        connect(shortcut, &QShortcut::activated, this, [this, step] {
            if (!isBusy() && m_tabs->isTabVisible(step) && m_tabs->isTabEnabled(step))
                selectStep(step);
        });
    }
    actions->addWidget(m_progress);
    actions->addWidget(m_extractButton);
    actions->addWidget(m_combineButton);
    actions->addWidget(m_saveIndividualSpectra);
    actions->addWidget(m_saveButton);
    m_saveAndCompare = WorkflowUi::button("chart-line", tr("保存并比较"));
    m_saveAndCompare->setObjectName("SaveSpectrumAndCompare");
    m_saveAndCompare->setToolTip(tr("保存当前总谱，在数据比较中确认要导入的列。"));
    m_saveAndCompare->hide();
    actions->addWidget(m_saveAndCompare);
    connect(m_saveAndCompare, &QPushButton::clicked, this, [this] { saveRaw(true); });
    actions->addWidget(m_fitElasticButton);
    actions->addWidget(m_resetMaskButton);
    actions->addWidget(m_calculateMaskButton);
    actions->addWidget(m_processing->backgroundRunButton());
    actions->addWidget(m_nextButton);
    actions->addWidget(m_cancelButton);
    root->addWidget(actionPanel);
    root->addWidget(m_status);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int step) {
        if (currentDetail() && steps()->isAncestorOf(currentDetail()))
            returnToSteps();
        m_cursor->clear();
        if (m_processing->isBusy())
            m_nextPage = -1;
        if (step == ComptonPage && !m_updating && m_activeEdge >= 0 && m_haveResult)
            m_processing->restoreWideIfNeeded();
        if (step == BackgroundPage && !m_updating && m_haveResult && firstManualPage() >= BackgroundPage)
            m_processing->prepareAnalysisInput(false);
        refreshActions();
        if (!m_updating && !isBusy() && m_manualPages.contains(step))
            message(manualCalculationHint(step));
    });
    connect(m_processing, &SpectrumProcessingPage::busyChanged, this, &SpectroscopyDialog::refreshState);
    connect(m_processing, &SpectrumProcessingPage::statusChanged, this, &SpectroscopyDialog::message);
    connect(m_processing, &SpectrumProcessingPage::analysisInputReady, this, [this] {
        if (m_tabs->currentIndex() == ComptonPage)
            selectStep(BackgroundPage);
    });
    connect(m_processing, &SpectrumProcessingPage::analysisFinished, this, [this](bool usable, bool openResult) {
        if (usable && (openResult || m_nextPage == NearEdgePage))
            selectStep(NearEdgePage);
        m_nextPage = -1;
    });
    connect(m_processing, &SpectrumProcessingPage::comptonParametersEdited, this,
            [this] { processingParametersEdited(ComptonPage); });
    connect(m_processing, &SpectrumProcessingPage::comptonInputApplied, this, [this] {
        m_manualPages.remove(ComptonPage);
        refreshActions();
    });
    connect(m_processing, &SpectrumProcessingPage::analysisParametersEdited, this,
            [this] { processingParametersEdited(BackgroundPage); });
    connect(m_processing, &SpectrumProcessingPage::analysisBatchCompleted, this, [this](bool usable, bool partial) {
        if (usable)
            m_manualPages.remove(BackgroundPage);
        setEdgeStatus(!usable ? EdgeStatus::Combined : partial ? EdgeStatus::Partial : EdgeStatus::Completed);
        refreshActions();
    });
    connect(m_processing, &SpectrumProcessingPage::resultSaved, this, [this](const QString &format, const QString &path) {
        if (m_activeEdge >= 0) {
            m_edgeGroups[m_activeEdge].lastSaved[format] = QFileInfo(path).absoluteFilePath();
            m_processing->setLastSavedResults(m_edgeGroups[m_activeEdge].lastSaved);
        }
    });
    connect(m_nextButton, &QPushButton::clicked, this, [this] {
        advanceToPage(m_tabs->currentIndex() + 1);
    });
    connect(m_calculateMaskButton, &QPushButton::clicked, this, [this] {
        runStep(prepareMaskStep, MaskSource::Parameters);
    });
    connect(m_resetMaskButton, &QPushButton::clicked, this, [this] {
        runStep(prepareMaskStep, MaskSource::Original);
    });
    connect(m_measureCompton, &QCheckBox::toggled, this, [this] {
        m_processing->updateComptonMeasurement(!m_updating);
        if (!m_updating) {
            if (m_measureCompton->isChecked())
                processingParametersEdited(ComptonPage);
            else
                m_manualPages.remove(ComptonPage);
            refreshState();
        }
    });
    connect(m_previousButton, &QPushButton::clicked, this,
            [this] { selectStep(m_tabs->currentIndex() - 1); });
    connect(m_extractButton, &QPushButton::clicked, this, [this] { runStep(1); });
    connect(m_fitElasticButton, &QPushButton::clicked, this, [this] { runStep(0); });
    connect(m_combineButton, &QPushButton::clicked, this, [this] { runStep(2); });
    connect(m_saveButton, &QPushButton::clicked, this, &SpectroscopyDialog::save);
    connect(m_cancelButton, &QPushButton::clicked, this, [this] {
        m_cancel.store(true);
        message(tr("正在取消，等待当前帧读取结束…"));
    });
    // Invalidate only the affected stage. No stale calibration or result may be saved.
    connect(m_elasticFile, &QLineEdit::textChanged, this, [this] {
        if (m_updating)
            return;
        m_useOriginalRoi = false;
        m_spectralMasks.clear();
        m_roiSizes.clear();
        m_configExclusions.clear();
        m_rois = CrystalRois();
        refreshSpectralMaskLabels();
        m_roiPath->clear();
        m_projection.clear();
        refreshExportIdentity();
        if (!m_masks.images.isEmpty())
            calculationParametersEdited(prepareMaskStep);
        else
            invalidate(prepareMaskStep);
    });
    auto projectionChanged = [this] {
        m_projection.clear();
        calculationParametersEdited(prepareMaskStep);
    };
    for (auto c : {m_elasticEnergy, m_elasticI0})
        connect(c, &QComboBox::currentTextChanged, this, projectionChanged);
    connect(m_normalizeElastic, &QCheckBox::toggled, this, projectionChanged);
    connect(m_omitZeroElasticFirst, &QCheckBox::toggled, this, [this] { calculationParametersEdited(0); });
    connect(m_omitZeroFirst, &QCheckBox::toggled, this, [this] {
        if (m_updating || m_busy)
            return;
        // Integrated detector arrays are unchanged, so toggling only needs a new sum.
        if (m_haveScans) {
            refreshScanCurves();
            calculationParametersEdited(2);
        }
    });
    connect(m_model, &QComboBox::currentTextChanged, this, [this] { calculationParametersEdited(0); });
    for (auto c : {m_xrsEnergy, m_xrsI0})
        connect(c, &QComboBox::currentTextChanged, this, [this] { calculationParametersEdited(1); });
    for (auto c : {m_filter, m_auto, m_overlap})
        connect(c, &QCheckBox::toggled, this, &SpectroscopyDialog::maskParametersEdited);
    for (auto c : {m_normalizeXrs, m_repair})
        connect(c, &QCheckBox::toggled, this, [this] { calculationParametersEdited(1); });
    connect(m_glitchDrop, &QDoubleSpinBox::valueChanged, this, [this] { calculationParametersEdited(1); });
    for (auto b : {m_centerMin, m_centerMax, m_fwhm, m_r2})
        connect(b, &QDoubleSpinBox::valueChanged, this, [this] { calculationParametersEdited(0); });
    connect(m_fraction, &QDoubleSpinBox::valueChanged, this, &SpectroscopyDialog::maskParametersEdited);
    connect(m_roiSize, &QSpinBox::valueChanged, this, &SpectroscopyDialog::maskParametersEdited);
    connect(m_corrections, &QTableWidget::itemChanged, this, &SpectroscopyDialog::maskParametersEdited);
    connect(m_angleSource, &QComboBox::currentIndexChanged, this, [this] {
        for (auto b : m_angles)
            b->setEnabled(m_angleSource->currentIndex() == 2);
        calculationParametersEdited(2);
    });
    for (auto b : m_angles)
        connect(b, &QDoubleSpinBox::valueChanged, this, [this] { calculationParametersEdited(2); });
    for (auto b : {m_diameter, m_distance, m_pitch, m_qMin, m_qMax, m_step})
        connect(b, &QDoubleSpinBox::valueChanged, this, [this] { calculationParametersEdited(2); });
    for (auto c : m_modules)
        connect(c, &QCheckBox::toggled, this, [this] { calculationParametersEdited(2); });
}

SpectrumSettings SpectroscopyDialog::settings(MaskSource source) const {
    SpectrumSettings s;
    const bool original = source == MaskSource::Original || (source == MaskSource::Current && m_useOriginalRoi);
    const bool spectral = source == MaskSource::Spectral ||
                          (source == MaskSource::Current && !original && !m_spectralMasks.isEmpty());
    const bool parameters = !spectral && !original;
    if (spectral)
        s.spectralMasks = m_spectralMasks;
    s.excludedCrystals = m_configExclusions;
    s.elasticFile = m_elasticFile->text().trimmed();
    s.elasticEnergy = m_elasticEnergy->currentText().trimmed();
    s.xrsEnergy = m_xrsEnergy->currentText().trimmed();
    s.elasticI0 = m_elasticI0->currentText().trimmed();
    s.xrsI0 = m_xrsI0->currentText().trimmed();
    s.normalizeElastic = m_normalizeElastic->isChecked();
    s.normalizeXrs = m_normalizeXrs->isChecked();
    s.omitZeroElasticFirstFrame = m_omitZeroElasticFirst->isChecked();
    s.omitZeroFirstFrame = m_omitZeroFirst->isChecked();
    s.repairGlitches = m_repair->isChecked();
    s.glitchDropFraction = m_glitchDrop->value() / 100.;
    s.air = m_air->settings();
    s.useFilter = spectral || (parameters && m_filter->isChecked());
    s.autoRoi = parameters && m_auto->isChecked();
    s.removeOverlap = parameters && m_overlap->isChecked();
    s.filterFraction = parameters ? m_fraction->value() : 0.;
    if (parameters)
        s.roiSize = m_roiSize->value();
    s.fitModel = m_model->currentIndex();
    s.centerMin = m_centerMin->value();
    s.centerMax = m_centerMax->value();
    s.maxFwhmEv = m_fwhm->value();
    s.minRSquared = m_r2->value();
    for (int r = 0; r < 75; ++r) {
        if (parameters) {
            int values[4];
            for (int c = 1; c < 5; ++c) {
                bool ok = false;
                values[c - 1] = m_corrections->item(r, c)->text().toInt(&ok);
                if (!ok || std::abs(double(values[c - 1])) > 2048 || (c >= 3 && values[c - 1] < 0))
                    throw std::runtime_error(
                        tr("ROI 修正必须为整数，偏移范围 ±2048，扩展范围 0 至 2048。").toUtf8().constData());
            }
            s.shifts[r] = {values[0], values[1]};
            s.expansions[r] = {values[2], values[3]};
        }
        auto item = m_inclusion->item(r, 0);
        if (item && (item->flags() & Qt::ItemIsUserCheckable) && item->checkState() != Qt::Checked)
            s.excludedCrystals.insert(r);
    }
    s.angleSource = m_angleSource->currentIndex();
    for (auto it = m_angles.begin(); it != m_angles.end(); ++it)
        s.angles[it.key()] = it.value()->value();
    s.crystalDiameter = m_diameter->value();
    s.crystalDistance = m_distance->value();
    s.modulePitchDegrees = m_pitch->value();
    s.qMin = m_qMin->value();
    s.qMax = m_qMax->value();
    s.energyStepEv = m_step->value();
    s.modules.clear();
    for (auto c : m_modules)
        if (c->isChecked())
            s.modules.append(c->text());
    return s;
}

QMap<QString, QWidget *> SpectroscopyDialog::configurationFields() const {
    auto fields = m_processing->configurationFields();
    fields.insert(m_air->fields());
    fields.insert({{"elastic_energy", m_elasticEnergy},
                   {"xrs_energy", m_xrsEnergy},
                   {"elastic_i0", m_elasticI0},
                   {"xrs_i0", m_xrsI0},
                   {"normalize_elastic", m_normalizeElastic},
                   {"normalize_xrs", m_normalizeXrs},
                   {"omit_zero_elastic_first_frame", m_omitZeroElasticFirst},
                   {"omit_zero_first_frame", m_omitZeroFirst},
                   {"repair_glitches", m_repair},
                   {"glitch_drop_percent", m_glitchDrop},
                   {"use_filter", m_filter},
                   {"auto_roi", m_auto},
                   {"remove_overlap", m_overlap},
                   {"filter_fraction", m_fraction},
                   {"roi_size", m_roiSize},
                   {"fit_model", m_model},
                   {"center_min_kev", m_centerMin},
                   {"center_max_kev", m_centerMax},
                   {"max_fwhm_ev", m_fwhm},
                   {"min_r_squared", m_r2},
                   {"angle_source", m_angleSource},
                   {"crystal_diameter_mm", m_diameter},
                   {"crystal_distance_mm", m_distance},
                   {"module_pitch_degrees", m_pitch},
                   {"q_min", m_qMin},
                   {"q_max", m_qMax},
                   {"energy_step_ev", m_step},
                   {"save_individual_crystal_text", m_saveIndividualSpectra}});
    for (auto it = m_angles.cbegin(); it != m_angles.cend(); ++it)
        fields.insert("angle_" + it.key(), it.value());
    for (auto module : m_modules)
        fields.insert("include_" + module->text(), module);
    return fields;
}

SpectroscopyDialog::EdgeConfiguration SpectroscopyDialog::captureEdgeConfiguration() const {
    const auto spectrum = settings(MaskSource::Parameters);
    const auto base = QDir::current();
    EdgeConfiguration out;
    out.elasticFile = absolutePath(base, spectrum.elasticFile);
    out.roiFile = absolutePath(base, m_roiPath->text().trimmed());
    out.rois = m_rois;
    out.sizes = m_roiSizes;
    out.masks = m_spectralMasks;
    out.originalRoiOnly = m_useOriginalRoi;
    out.exclusions = spectrum.excludedCrystals;
    out.manualPages = m_manualPages;
    out.wideFile = m_processing->wideFile();
    out.batchTargets = m_processing->batchSelection();
    const auto fields = configurationFields();
    for (auto it = fields.cbegin(); it != fields.cend(); ++it)
        out.parameters[it.key()] = QJsonValue::fromVariant(configProperty(it.value()).read(it.value()));
    out.parameters["hf_table"] = absolutePath(base, out.parameters.value("hf_table").toString().trimmed());
    out.parameters["transmission_table"] = absolutePath(base, out.parameters.value("transmission_table").toString().trimmed());
    out.parameters["air_blank_file"] = absolutePath(base, spectrum.air.blankFile);
    for (int i = 0; i < m_files->count(); ++i) {
        const auto item = m_files->item(i);
        out.scans.append({item->data(Qt::UserRole).toString(), item->checkState() == Qt::Checked});
    }
    for (int i = 0; i < spectrum.shifts.size(); ++i) {
        const auto shift = spectrum.shifts[i], expansion = spectrum.expansions[i];
        out.corrections.append(QJsonArray{shift.x(), shift.y(), expansion.x(), expansion.y()});
    }
    return out;
}

QJsonObject SpectroscopyDialog::writeEdgeConfiguration(const EdgeConfiguration &edge) const {
    QJsonArray scans, exclusions, manualSteps;
    for (const auto &[file, enabled] : edge.scans)
        scans.append(QJsonObject{{"file", file}, {"enabled", enabled}});
    for (int row = 0; row < m_corrections->rowCount(); ++row)
        if (edge.exclusions.contains(row))
            exclusions.append(row);
    for (int page = MasksPage; page <= BackgroundPage; ++page)
        if (edge.manualPages.contains(page))
            manualSteps.append(manualCalculationSteps.at(page - MasksPage));
    QJsonObject out{{"elastic_file", edge.elasticFile}, {"roi_file", edge.roiFile},
                    {"wide_file", edge.wideFile}, {"background_batch_targets", edge.batchTargets},
                    {"scans", scans}, {"parameters", edge.parameters},
                    {"roi_corrections", edge.corrections}, {"excluded_crystals", exclusions}};
    if (!manualSteps.isEmpty())
        out[manualCalculationKey] = manualSteps;
    if (edge.originalRoiOnly)
        out["original_roi_only"] = true;
    if (!edge.sizes.isEmpty()) {
        auto snapshot = [&](const CrystalRois &rois) {
            return QJsonDocument::fromJson(rois.serialize(edge.elasticFile, edge.sizes)).object();
        };
        auto selected = edge.rois;
        QJsonObject masks;
        for (auto it = edge.masks.cbegin(); it != edge.masks.cend(); ++it) {
            const int row = it.key();
            if (!selected.assignMask(row, it->pixels, edge.sizes.at(row < 60 ? 0 : 1)))
                ImageUtil::fail(tr("%1 的组分掩膜无效。").arg(edge.rois.items()[row].label));
            masks[QString::number(it.key())] = it->provenance;
        }
        out["roi_snapshot"] = snapshot(selected);
        if (!masks.isEmpty())
            out["base_roi_snapshot"] = snapshot(edge.rois);
        out["spectral_selections"] = masks;
    }
    return out;
}

SpectroscopyDialog::EdgeConfiguration SpectroscopyDialog::readEdgeConfiguration(const QJsonObject &config,
                                                                                const QDir &base) const {
    const auto invalid = [this](const QString &key) {
        ImageUtil::fail(tr("谱学配置字段无效：%1").arg(key));
    };
    EdgeConfiguration out;
    for (const auto &key : {"elastic_file", "roi_file"})
        if (!config.value(key).isString())
            invalid(key);
    out.elasticFile = absolutePath(base, config.value("elastic_file").toString());
    out.roiFile = absolutePath(base, config.value("roi_file").toString());
    if (const auto original = config.value("original_roi_only"); !original.isUndefined()) {
        if (!original.isBool())
            invalid("original_roi_only");
        out.originalRoiOnly = original.toBool();
    }
    if (config.contains("wide_file") && !config.value("wide_file").isString())
        invalid("wide_file");
    out.wideFile = absolutePath(base, config.value("wide_file").toString());
    out.batchTargets = config.value("background_batch_targets");
    if (out.batchTargets.isArray()) {
        for (const auto &target : out.batchTargets.toArray())
            if (!target.isString() || target.toString().isEmpty())
                invalid("background_batch_targets");
    } else if (!(out.batchTargets.isNull() || out.batchTargets.isUndefined())) {
        invalid("background_batch_targets");
    }
    if (out.batchTargets.isUndefined())
        out.batchTargets = QJsonValue::Null;
    if (const auto pending = config.value(manualCalculationKey); !pending.isUndefined()) {
        if (!pending.isArray())
            invalid(manualCalculationKey);
        for (const auto &entry : pending.toArray()) {
            const auto index = manualCalculationSteps.indexOf(entry.toString());
            if (index < 0)
                invalid(manualCalculationKey);
            out.manualPages.insert(MasksPage + int(index));
        }
    }
    const auto fields = configurationFields();
    out.parameters = config.value("parameters").toObject();
    const auto linearEnabled = out.parameters.take("background_enable_linear");
    const auto linearWindows = out.parameters.take("low_q_linear_windows");
    if (!out.parameters.contains("background_enable_polynomial") && !linearEnabled.isUndefined())
        out.parameters["background_enable_polynomial"] = linearEnabled;
    if (!out.parameters.contains("background_windows_polynomial") && !linearWindows.isUndefined())
        out.parameters["background_windows_polynomial"] = linearWindows;
    if (!out.parameters.contains("normalize_near_edge_by_scan_count"))
        out.parameters["normalize_near_edge_by_scan_count"] = false;
    auto defaults = SpectrumProcessingPage::backgroundConfigurationDefaults();
    defaults.insert("save_individual_crystal_text", false);
    defaults.insert("omit_zero_elastic_first_frame", SpectrumSettings{}.omitZeroElasticFirstFrame);
    defaults.insert("omit_zero_first_frame", SpectrumSettings{}.omitZeroFirstFrame);
    const auto airDefaults = AirBackgroundPanel::defaults();
    for (auto it = airDefaults.constBegin(); it != airDefaults.constEnd(); ++it)
        defaults.insert(it.key(), it.value());
    for (auto it = defaults.constBegin(); it != defaults.constEnd(); ++it)
        if (!out.parameters.contains(it.key()))
            out.parameters.insert(it.key(), it.value());
    for (auto it = fields.cbegin(); it != fields.cend(); ++it)
        if (!validConfigValue(it.value(), out.parameters.value(it.key())))
            invalid(it.key());
    out.parameters["hf_table"] = absolutePath(base, out.parameters.value("hf_table").toString());
    out.parameters["transmission_table"] = absolutePath(base, out.parameters.value("transmission_table").toString());
    // Calculated profiles are session data, never restored from a plan.
    if (out.parameters.value("compton_measured").toBool() && out.parameters.value("compton_valence_enabled").toBool()) {
        out.manualPages.insert(ComptonPage);
        out.manualPages.insert(BackgroundPage);
    }
    out.parameters["air_blank_file"] = absolutePath(base, out.parameters.value("air_blank_file").toString());

    if (!config.value("scans").isArray())
        invalid("scans");
    for (const auto &entry : config.value("scans").toArray()) {
        const auto scan = entry.toObject();
        const auto scanPath = scan.value("file").toString();
        if (scanPath.isEmpty() || !scan.value("enabled").isBool())
            invalid("scans");
        out.scans.append({absolutePath(base, scanPath), scan.value("enabled").toBool()});
    }
    out.corrections = config.value("roi_corrections").toArray();
    if (out.corrections.size() != m_corrections->rowCount())
        invalid("roi_corrections");
    for (const auto &entry : out.corrections) {
        const auto row = entry.toArray();
        if (row.size() != 4)
            invalid("roi_corrections");
        for (int col = 0; col < row.size(); ++col) {
            const int v = row[col].toInt(-2049);
            if (v < (col < 2 ? -2048 : 0) || v > 2048)
                invalid("roi_corrections");
        }
    }
    if (!config.value("excluded_crystals").isArray())
        invalid("excluded_crystals");
    for (const auto &entry : config.value("excluded_crystals").toArray()) {
        const int row = entry.toInt(-1);
        if (row < 0 || row >= m_corrections->rowCount())
            invalid("excluded_crystals");
        out.exclusions.insert(row);
    }
    if (config.contains("roi_snapshot")) {
        const auto roi = config.value("roi_snapshot").toObject();
        const auto geometry = roi.value("detector_sizes").toArray();
        if (geometry.size() != 2)
            invalid("roi_snapshot");
        for (const auto &entry : geometry) {
            const auto size = entry.toArray();
            if (size.size() != 2 || size[0].toInt() <= 0 || size[1].toInt() <= 0)
                invalid("roi_snapshot");
            out.sizes.append({size[0].toInt(), size[1].toInt()});
        }
        if (QFileInfo(out.elasticFile).isFile())
            out.sizes = detectorSizes(out.elasticFile);
        QString error;
        if (!out.rois.restore(QJsonDocument(roi).toJson(), out.sizes, &error))
            ImageUtil::fail(error);
        const auto records = config.value("spectral_selections").toObject();
        if (out.originalRoiOnly && !records.isEmpty())
            invalid("spectral_selections");
        for (auto it = records.constBegin(); it != records.constEnd(); ++it) {
            bool ok;
            const int row = it.key().toInt(&ok);
            if (!ok || row < 0 || row >= out.rois.items().size() || out.rois.items()[row].mask.isEmpty() ||
                !it.value().isObject())
                invalid("spectral_selections");
            out.masks.insert(row, {out.rois.items()[row].mask, it.value().toObject()});
        }
        if (config.contains("base_roi_snapshot")) {
            if (!out.rois.restore(QJsonDocument(config.value("base_roi_snapshot").toObject()).toJson(),
                                  out.sizes, &error))
                ImageUtil::fail(error);
            for (auto it = out.masks.cbegin(); it != out.masks.cend(); ++it)
                if (!containsPixels(out.rois.items()[it.key()], it->pixels))
                    invalid("base_roi_snapshot");
        } else if (!out.masks.isEmpty()) {
            // Older plans only stored the cropped spectral ROIs in the snapshot.
            CrystalRois original;
            QFile roiFile(out.roiFile);
            const bool haveOriginal = roiFile.open(QIODevice::ReadOnly) &&
                                      original.restore(roiFile.readAll(), out.sizes, &error);
            for (auto it = out.masks.cbegin(); it != out.masks.cend(); ++it) {
                const int row = it.key();
                const auto &baseRoi = original.items()[row];
                const auto size = out.sizes.at(row < 60 ? 0 : 1);
                const bool compatible = haveOriginal && containsPixels(baseRoi, it->pixels);
                const auto &sourceRoi = compatible ? baseRoi : out.rois.items()[row];
                if (compatible && !sourceRoi.mask.isEmpty())
                    out.rois.assignMask(row, sourceRoi.mask, size);
                else
                    out.rois.assign(row, sourceRoi.rect, size);
            }
        }
    }
    return out;
}

void SpectroscopyDialog::applyEdgeConfiguration(const EdgeConfiguration &edge) {
    {
        const QScopedValueRollback updating(m_updating, true);
        const QSignalBlocker blockFiles(m_files), blockCorrections(m_corrections);
        m_processing->resetInputs();
        m_elasticFile->setText(edge.elasticFile);
        m_roiPath->setText(edge.roiFile);
        m_rois = edge.rois;
        m_roiSizes = edge.sizes;
        m_spectralMasks = edge.masks;
        m_useOriginalRoi = edge.originalRoiOnly;
        m_configExclusions = edge.exclusions;
        m_manualPages = edge.manualPages;
        m_files->clear();
        for (const auto &[file, enabled] : edge.scans)
            appendScan(m_files, file, enabled);
        const auto fields = configurationFields();
        for (auto it = fields.cbegin(); it != fields.cend(); ++it)
            configProperty(it.value()).write(it.value(), edge.parameters.value(it.key()).toVariant());
        if (!isXrsGroup())
            m_measureCompton->setChecked(false);
        for (int row = 0; row < edge.corrections.size(); ++row) {
            const auto values = edge.corrections[row].toArray();
            for (int col = 0; col < values.size(); ++col)
                m_corrections->item(row, col + 1)->setText(QString::number(values[col].toInt()));
        }
        refreshSpectralMaskLabels();
        m_processing->restoreEdgeInputs(edge.wideFile, edge.batchTargets);
        if (!m_measureCompton->isChecked())
            m_manualPages.remove(ComptonPage);
    }
    m_projection.clear();
    m_nextPage = -1;
    selectStep(0);
    invalidate(prepareMaskStep, true);
    refreshExportIdentity();
}

QString SpectroscopyDialog::edgeStatusKey(EdgeStatus status) {
    switch (status) {
    case EdgeStatus::Pending: return "pending";
    case EdgeStatus::Combined: return "raw_ready";
    case EdgeStatus::Partial: return "partial";
    case EdgeStatus::Completed: return "completed";
    }
    return {};
}

QJsonObject SpectroscopyDialog::sampleState(bool includeResults) const {
    if (isBusy())
        ImageUtil::fail(tr("请等待谱学处理完成。"));
    QJsonArray groups;
    for (qsizetype index = 0; index < m_edgeGroups.size(); ++index) {
        const auto &group = m_edgeGroups[index];
        auto snapshot = writeEdgeConfiguration(index == m_activeEdge ? captureEdgeConfiguration() : group.config);
        snapshot["id"] = group.id;
        snapshot["name"] = group.name;
        snapshot["status"] = edgeStatusKey(group.status);
        snapshot["last_saved_results"] = group.lastSaved;
        if (includeResults) {
            const auto session = index == m_activeEdge ? SpectroscopySession::capture(*this) : group.session;
            if (!session.isEmpty()) {
                snapshot["session"] = session;
                snapshot["has_raw"] = session["has_raw"];
                snapshot["has_corrected"] = session["has_corrected"];
            }
        }
        snapshot["scan_type"] = scanTypeKey(group.type);
        if (!group.targetElement.isEmpty())
            snapshot["target_edge"] = QJsonObject{{"element", group.targetElement}, {"shell", group.targetShell},
                                                   {"subtraction_initialized", true}};
        groups.append(snapshot);
    }
    QJsonObject sample{{"measurements", groups},
                     {"active_measurement_id", m_activeEdge >= 0 ? m_edgeGroups[m_activeEdge].id : QString{}}};
    if (m_activeEdge < 0)
        sample["setup"] = writeEdgeConfiguration(captureEdgeConfiguration());
    if (includeResults && m_activeEdge < 0)
        sample["setup_session"] = SpectroscopySession::capture(*this);
    return sample;
}

void SpectroscopyDialog::restoreSampleState(const QString &name, const QJsonObject &sample) {
    if (isBusy())
        ImageUtil::fail(tr("请等待谱学处理完成。"));
    const auto list = sample.value("measurements").toArray();
    if (list.isEmpty()) {
        if (!sample["setup"].isObject())
            ImageUtil::fail(tr("样品中的谱学设置无效。"));
        auto setup = readEdgeConfiguration(sample["setup"].toObject(), QDir::current());
        m_sampleName->setText(name);
        m_edgeGroups.clear();
        m_activeEdge = -1;
        m_edgeDraft = std::move(setup);
        applyEdgeConfiguration(m_edgeDraft);
        m_draftSession = sample["setup_session"].toObject();
        SpectroscopySession::restore(*this, m_draftSession);
        return;
    }
    readMeasurements({{"sample_name", name}, {"groups", list},
                      {"active_group_id", sample.value("active_measurement_id")}, {"setup", sample.value("setup")},
                      {"setup_session", sample.value("setup_session")}},
                     QDir::current());
}

bool SpectroscopyDialog::saveConfiguration(const QString &path) {
    if (isBusy() || m_edgeGroups.isEmpty())
        return false;
    try {
        const auto sample = sampleState(false);
        const QJsonObject config{{"sample_name", m_sampleName->text().trimmed()},
                                 {"active_group_id", sample.value("active_measurement_id")},
                                 {"groups", sample.value("measurements")}};
        ConfigDoc::save(path, ConfigDoc::Type::SpectroscopyConfig, config);
        message(tr("配置已保存：%1").arg(path));
        return true;
    } catch (const std::exception &e) {
        message(QString::fromUtf8(e.what()), true);
        return false;
    }
}

bool SpectroscopyDialog::importConfiguration(const QString &path) {
    if (isBusy())
        return false;
    try {
        const auto document = ConfigDoc::load(path);
        if (m_sampleSaving && (document.type == ConfigDoc::Type::Project ||
                               document.type == ConfigDoc::Type::Sample || document.type == ConfigDoc::Type::Workspace)) {
            emit sampleOpenRequested(path);
            return true;
        }
        if (document.type != ConfigDoc::Type::SpectroscopyConfig)
            ImageUtil::fail(tr("请选择有效的 XRI 谱学配置 JSON。"));
        auto settings = document.payload;
        if (m_sampleSaving)
            settings["sample_name"] = m_sampleName->text();
        readMeasurements(settings, QFileInfo(path).absoluteDir());
        message(tr("已载入 %1 项测量：%2。").arg(m_edgeGroups.size()).arg(path));
        return true;
    } catch (const std::exception &e) {
        message(QString::fromUtf8(e.what()), true);
        return false;
    }
}

void SpectroscopyDialog::readMeasurements(const QJsonObject &config, const QDir &base) {
    QList<EdgeGroup> groups;
    int active = -1;
    const auto records = config.value("groups").toArray();
    if (records.isEmpty() || !config.value("active_group_id").isString() || !config.value("sample_name").isString())
        ImageUtil::fail(tr("谱学方案中的测量无效。"));
    const auto selected = config.value("active_group_id").toString();
    QSet<QString> names, ids;
    for (const auto &record : records) {
        const auto snapshot = record.toObject();
        const auto name = snapshot.value("name").toString().trimmed();
        const auto id = snapshot.value("id").toString();
        if (name.isEmpty() || id.isEmpty() || names.contains(name.toCaseFolded()) || ids.contains(id))
            ImageUtil::fail(tr("谱学方案中的测量无效。"));
        names.insert(name.toCaseFolded());
        ids.insert(id);
        EdgeGroup group{id, name, readEdgeConfiguration(snapshot, base)};
        {
            const auto type = snapshot.value("scan_type").toString();
            if (type == scanTypeKey(ScanType::Plasmon))
                group.type = ScanType::Plasmon;
            else if (type == scanTypeKey(ScanType::Phonon))
                group.type = ScanType::Phonon;
            else if (type == scanTypeKey(ScanType::OtherIxs))
                group.type = ScanType::OtherIxs;
            else if (type != scanTypeKey(ScanType::Xrs))
                ImageUtil::fail(tr("谱学方案中的扫描类型无效。"));
        }
        if (snapshot.contains("target_edge")) {
            const auto target = snapshot.value("target_edge").toObject();
            group.targetElement = target.value("element").toString().trimmed();
            group.targetShell = target.value("shell").toString().trimmed();
            if (group.type != ScanType::Xrs || group.targetElement.isEmpty() || group.targetShell.isEmpty())
                ImageUtil::fail(tr("谱学方案中的测量无效。"));
            if (!target.value("subtraction_initialized").toBool() &&
                group.config.parameters.value("background_hf_shells").toString().trimmed().isEmpty())
                group.config.parameters["background_hf_shells"] = group.targetElement + ':' + group.targetShell;
        }
        const auto status = snapshot.value("status").toString();
        for (const auto candidate : {EdgeStatus::Combined, EdgeStatus::Partial, EdgeStatus::Completed})
            if (status == edgeStatusKey(candidate))
                group.status = candidate;
        group.lastSaved = ConfigDoc::resultPaths(snapshot, base.absolutePath());
        if (snapshot.contains("session") && !snapshot["session"].isObject())
            ImageUtil::fail(tr("谱学结果快照无效。"));
        group.session = snapshot.value("session").toObject();
        if (id != selected && !group.session.isEmpty())
            SpectroscopySession::decode(group.session);
        if (id == selected)
            active = groups.size();
        groups.append(std::move(group));
    }
    if (!selected.isEmpty() && active < 0)
        ImageUtil::fail(tr("谱学方案中的测量无效。"));
    const auto xrs = std::find_if(groups.cbegin(), groups.cend(),
                                  [](const EdgeGroup &group) { return group.type == ScanType::Xrs; });
    auto draft = (xrs == groups.cend() ? groups.first() : *xrs).config;
    if (xrs == groups.cend() && groups.first().type == ScanType::Phonon)
        draft.parameters["energy_step_ev"] = defaultEnergyStepEv;
    draft.scans.clear();
    draft.wideFile.clear();
    draft.batchTargets = QJsonValue::Null;
    draft.parameters["background_hf_shells"] = "";
    if (active < 0 && config.contains("setup"))
        draft = readEdgeConfiguration(config.value("setup").toObject(), base);
    m_edgeDraft = std::move(draft);
    m_draftSession = config["setup_session"].toObject();
    m_edgeGroups = std::move(groups);
    m_activeEdge = active;
    m_sampleName->setText(config.value("sample_name").toString());
    applyEdgeConfiguration(m_activeEdge >= 0 ? m_edgeGroups[m_activeEdge].config : m_edgeDraft);
    SpectroscopySession::restore(*this, m_activeEdge >= 0 ? m_edgeGroups[m_activeEdge].session : m_draftSession);
}
bool SpectroscopyDialog::validEdgeName(const QString &name, int except) const {
    if (name.isEmpty())
        return false;
    for (int i = 0; i < m_edgeGroups.size(); ++i)
        if (i != except && m_edgeGroups[i].name.compare(name, Qt::CaseInsensitive) == 0)
            return false;
    return true;
}

QString SpectroscopyDialog::scanTypeName(ScanType type) {
    switch (type) {
    case ScanType::Xrs: return QStringLiteral("XRS");
    case ScanType::Plasmon: return tr("等离激元");
    case ScanType::Phonon: return tr("声子");
    case ScanType::OtherIxs: return tr("其他 IXS");
    }
    return {};
}

QString SpectroscopyDialog::scanTypeKey(ScanType type) {
    switch (type) {
    case ScanType::Xrs: return QStringLiteral("xrs");
    case ScanType::Plasmon: return QStringLiteral("plasmon");
    case ScanType::Phonon: return QStringLiteral("phonon");
    case ScanType::OtherIxs: return QStringLiteral("other_ixs");
    }
    return {};
}

QString SpectroscopyDialog::measurementTypeName(const QString &key) {
    for (const auto type : {ScanType::Xrs, ScanType::Plasmon, ScanType::Phonon, ScanType::OtherIxs})
        if (key == scanTypeKey(type))
            return scanTypeName(type);
    return key;
}

bool SpectroscopyDialog::isXrsGroup() const {
    return m_activeEdge < 0 || m_edgeGroups[m_activeEdge].type == ScanType::Xrs;
}

int SpectroscopyDialog::lastWorkflowPage() const {
    return isXrsGroup() ? NearEdgePage : RawPage;
}

void SpectroscopyDialog::showInputEditor(QDialog *editor) {
    // Keep the sample and its scan list in view while editing the right pane.
    showPanel(editor, m_inputPanels);
    m_measurements->setEnabled(false);
    m_tabs->tabBar()->setEnabled(false);
    refreshActions();
    connect(editor, &QDialog::finished, this, [this] {
        m_measurements->setEnabled(true);
        m_tabs->tabBar()->setEnabled(true);
        refreshActions();
    });
}

void SpectroscopyDialog::chooseNewScanGroup() {
    if (isBusy())
        return;
    const auto elements = edgeElements();

    auto *dialog = new QDialog(this);
    auto form = new QFormLayout(editorBody(dialog, tr("添加测量")));
    auto type = new QComboBox;
    type->setObjectName("NewScanGroupType");
    for (const auto kind : {ScanType::Xrs, ScanType::Plasmon, ScanType::Phonon, ScanType::OtherIxs})
        type->addItem(scanTypeName(kind), static_cast<int>(kind));
    form->addRow(tr("扫描类型"), type);
    const auto chosenType = [type] { return static_cast<ScanType>(type->currentData().toInt()); };
    auto element = new QComboBox;
    element->setObjectName("NewEdgeGroupElement");
    element->setPlaceholderText(elements.isEmpty() ? tr("无法从内置表读取元素列表。") : tr("选择元素"));
    element->addItems(elements);
    element->setCurrentIndex(-1);
    auto shell = new QComboBox;
    shell->setObjectName("NewEdgeGroupShell");
    shell->setPlaceholderText(tr("选择目标壳层"));
    // Names for the experimental absorption edge are independent of the HF table's numbered profiles.
    shell->addItems({"K", "L1", "L2", "L3", "L23", "M1", "M2", "M3", "M23", "M4", "M5", "M45",
                     "N1", "N2", "N3", "N23", "N4", "N5", "N45", "N6", "N7", "N67",
                     "O1", "O2", "O3", "O23", "O4", "O5", "O45", "O6", "O7", "O67",
                     "P1", "P2", "P3", "P23", "P4", "P5", "P45"});
    shell->setCurrentIndex(-1);
    auto preview = new QLabel(QStringLiteral("—"));
    preview->setObjectName("NewEdgeGroupName");
    auto nameEdit = new QLineEdit;
    nameEdit->setObjectName("NewScanGroupName");
    form->addRow(tr("元素"), element);
    form->addRow(tr("目标壳层"), shell);
    form->addRow(tr("测量名称"), preview);
    form->addRow(tr("测量名称"), nameEdit);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto create = buttons->button(QDialogButtonBox::Ok);
    create->setText(tr("添加测量"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    create->setEnabled(false);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    const auto updateName = [this, chosenType, element, shell, nameEdit, preview, create] {
        if (chosenType() == ScanType::Xrs) {
            const bool selected = element->currentIndex() >= 0 && shell->currentIndex() >= 0;
            const auto name = selected ? edgeGroupName(element->currentText(), shell->currentText()) : QString{};
            const bool available = selected && validEdgeName(name);
            preview->setText(!selected ? QStringLiteral("—") : available ? name : tr("%1（已存在）").arg(name));
            create->setEnabled(available);
        } else {
            create->setEnabled(validEdgeName(nameEdit->text().trimmed()));
        }
    };
    const auto updateType = [this, form, chosenType, element, shell, nameEdit, preview, updateName] {
        const auto kind = chosenType();
        const bool xrs = kind == ScanType::Xrs;
        form->setRowVisible(element, xrs);
        form->setRowVisible(shell, xrs);
        form->setRowVisible(preview, xrs);
        form->setRowVisible(nameEdit, !xrs);
        if (!xrs) {
            const auto base = scanTypeName(kind);
            auto suggestion = base;
            for (int number = 2; !validEdgeName(suggestion); ++number)
                suggestion = QStringLiteral("%1 %2").arg(base).arg(number);
            nameEdit->setText(suggestion);
        }
        updateName();
    };
    connect(element, &QComboBox::currentIndexChanged, dialog, updateName);
    connect(shell, &QComboBox::currentIndexChanged, dialog, updateName);
    connect(nameEdit, &QLineEdit::textChanged, dialog, updateName);
    connect(type, &QComboBox::currentIndexChanged, dialog, updateType);
    updateType();
    showInputEditor(dialog);
    element->setFocus();
    connect(dialog, &QDialog::finished, this, [this, chosenType, element, shell, nameEdit](int result) {
        if (result != QDialog::Accepted)
            return;
        if (chosenType() == ScanType::Xrs)
            addEdgeGroup(element->currentText(), shell->currentText());
        else
            addScanGroup(chosenType(), nameEdit->text().trimmed());
    });
}

bool SpectroscopyDialog::addEdgeGroup(const QString &element, const QString &shell) {
    if (isBusy())
        return false;
    const auto symbol = element.trimmed(), edgeLabel = shell.trimmed();
    if (symbol.isEmpty() || edgeLabel.isEmpty()) {
        message(tr("请使用非空且未重复的测量名称。"), true);
        return false;
    }
    return addScanGroup(ScanType::Xrs, edgeGroupName(symbol, edgeLabel), symbol, edgeLabel);
}

bool SpectroscopyDialog::addScanGroup(ScanType type, const QString &title, const QString &element,
                                     const QString &shell) {
    if (isBusy())
        return false;
    if (!validEdgeName(title)) {
        message(tr("请使用非空且未重复的测量名称。"), true);
        return false;
    }
    try {
        const auto previous = m_activeEdge < 0 ? ScanType::Xrs : m_edgeGroups[m_activeEdge].type;
        auto edge = captureEdgeConfiguration();
        if (m_activeEdge >= 0) {
            m_edgeGroups[m_activeEdge].session = SpectroscopySession::capture(*this);
            m_edgeGroups[m_activeEdge].config = edge;
        } else {
            m_draftSession = SpectroscopySession::capture(*this);
            m_edgeDraft = edge;
        }
        edge.scans.clear();
        edge.wideFile.clear();
        if (edge.parameters["air_mode"].toInt() == int(AirMode::Blank)) {
            edge.parameters["air_mode"] = int(AirMode::Off);
            edge.parameters["air_scale"] = AirSettings{}.scale;
        }
        edge.parameters["air_blank_file"] = QString{};
        edge.parameters["transmission_table"] = QString{};
        edge.parameters["valence_labels"] = QString{};
        edge.batchTargets = QJsonValue::Null;
        const bool xrs = type == ScanType::Xrs;
        edge.parameters["background_hf_shells"] = xrs && !element.isEmpty() ? element + ':' + shell : QString{};
        if (!xrs) {
            edge.parameters["compton_measured"] = false;
            edge.manualPages.remove(ComptonPage);
            edge.manualPages.remove(BackgroundPage);
        }
        if (type == ScanType::Phonon && previous != ScanType::Phonon)
            edge.parameters["energy_step_ev"] = .001;
        else if (type != ScanType::Phonon && previous == ScanType::Phonon)
            edge.parameters["energy_step_ev"] = defaultEnergyStepEv;
        m_edgeGroups.append(EdgeGroup{QUuid::createUuid().toString(QUuid::Id128), title, std::move(edge),
                                      EdgeStatus::Pending, {}, element, shell, type});
        m_activeEdge = m_edgeGroups.size() - 1;
        applyEdgeConfiguration(m_edgeGroups[m_activeEdge].config);
        message(tr("已添加测量「%1」，请为它添加扫描。").arg(title));
        return true;
    } catch (const std::exception &e) {
        message(QString::fromUtf8(e.what()), true);
        return false;
    }
}

void SpectroscopyDialog::switchEdgeGroup(int index) {
    if (index == m_activeEdge || m_updating)
        return;
    if (isBusy() || index < -1 || index >= m_edgeGroups.size()) {
        refreshEdgeGroups();
        return;
    }
    returnToSteps();
    try {
        auto edge = captureEdgeConfiguration();
        if (m_activeEdge >= 0) {
            m_edgeGroups[m_activeEdge].session = SpectroscopySession::capture(*this);
            m_edgeGroups[m_activeEdge].config = std::move(edge);
        } else {
            m_draftSession = SpectroscopySession::capture(*this);
            m_edgeDraft = std::move(edge);
        }
        m_activeEdge = index;
        applyEdgeConfiguration(index >= 0 ? m_edgeGroups[index].config : m_edgeDraft);
        SpectroscopySession::restore(*this, index >= 0 ? m_edgeGroups[index].session : m_draftSession);
        if (index >= 0)
            message(m_haveResult ? tr("已恢复「%1」的谱线及分析进度。").arg(m_edgeGroups[index].name)
                                 : tr("当前测量「%1」。点击下一步按该测量的方案计算。").arg(m_edgeGroups[index].name));
        else
            message(tr("请先添加扫描或选择测量。"));
    } catch (const std::exception &e) {
        refreshEdgeGroups();
        message(QString::fromUtf8(e.what()), true);
    }
}

void SpectroscopyDialog::refreshEdgeGroups() {
    QSignalBlocker block(m_edgeTable);
    m_edgeTable->setRowCount(m_edgeGroups.size());
    for (int row = 0; row < m_edgeGroups.size(); ++row) {
        const auto &group = m_edgeGroups[row];
        const bool active = row == m_activeEdge;
        qsizetype checked = 0, count = 0;
        if (active) {
            count = m_files->count();
            for (int i = 0; i < m_files->count(); ++i)
                checked += m_files->item(i)->checkState() == Qt::Checked;
        } else {
            count = group.config.scans.size();
            for (const auto &scan : group.config.scans)
                checked += scan.second;
        }
        QString status;
        switch (group.status) {
        case EdgeStatus::Pending: status = tr("未处理"); break;
        case EdgeStatus::Combined: status = tr("已叠加"); break;
        case EdgeStatus::Partial: status = tr("部分完成"); break;
        case EdgeStatus::Completed: status = tr("已完成"); break;
        }
        if (active && isBusy())
            status = tr("处理中");
        const QStringList values{group.name, QString("%1 / %2").arg(checked).arg(count), status,
                                 scanTypeName(group.type)};
        for (int column = 0; column < values.size(); ++column) {
            auto item = m_edgeTable->item(row, column);
            if (!item) {
                item = cell({});
                m_edgeTable->setItem(row, column, item);
            }
            item->setText(values[column]);
            if (column == 0)
                item->setToolTip(group.name);
            if (column == 2 && group.status != EdgeStatus::Pending)
                item->setToolTip(tr("记录上次处理状态。切换测量或重新载入方案后，可按该测量的配置重新计算。"));
            else if (column == 2)
                item->setToolTip({});
        }
    }
    if (m_activeEdge >= 0 && m_edgeTable->currentRow() != m_activeEdge)
        m_edgeTable->setCurrentCell(m_activeEdge, 0);
    else if (m_activeEdge < 0)
        m_edgeTable->setCurrentCell(-1, -1);
    refreshContext();
}

void SpectroscopyDialog::refreshContext() {
    const bool idle = !isBusy();
    const bool active = m_activeEdge >= 0 && m_activeEdge < m_edgeGroups.size();
    const int step = m_tabs->currentIndex();
    int checked = 0;
    for (int i = 0; i < m_files->count(); ++i)
        checked += m_files->item(i)->checkState() == Qt::Checked;
    const int total = m_files->count();
    const bool usingSpectra = step >= ComptonPage && m_processing->hasSpectrumInput();
    {
        QSignalBlocker block(m_groupChoice);
        while (m_groupChoice->count() > m_edgeGroups.size())
            m_groupChoice->removeItem(m_groupChoice->count() - 1);
        for (int i = 0; i < m_edgeGroups.size(); ++i) {
            const auto &group = m_edgeGroups[i];
            const auto caption = m_sampleSaving ? scanTypeName(group.type) + " · " + group.name : group.name;
            if (i == m_groupChoice->count())
                m_groupChoice->addItem(caption);
            else if (m_groupChoice->itemText(i) != caption)
                m_groupChoice->setItemText(i, caption);
        }
        m_groupChoice->setCurrentIndex(m_activeEdge);
    }
    if (m_sampleChoice)
        m_sampleChoice->parentWidget()->setEnabled(idle && !currentDetail());
    m_groupChoice->setEnabled(idle && !m_edgeGroups.isEmpty() && m_inputPanels->currentIndex() == 0);
    if (m_air) {
        using Step = AirBackgroundPanel::Step;
        const int rois = m_rois.count(RoiState::Valid);
        const bool editing = currentDetail() != nullptr;
        const bool ready = active && !editing && checked && rois && !m_rois.count(RoiState::Pending) &&
                           !m_elasticFile->text().trimmed().isEmpty();
        const auto next = !ready ? Step::Inputs
                          : firstManualPage() <= MasksPage ? Step::Masks
                          : !m_haveCalibration || firstManualPage() <= ElasticPage ? Step::Calibration
                                                                                  : Step::Extraction;
        m_air->setContext({m_activeEdge, checked, rois, next, editing, !idle, m_busy, m_haveScans,
                           m_elasticFile->text()});
    }
    m_groupChoice->setToolTip(tr("切换测量将返回第 1 步，保留各项测量的设置。"));
    m_groupInfo->setText(tr("扫描 %1 / %2    有效 ROI %3 / 75")
                             .arg(checked).arg(total).arg(m_rois.count(RoiState::Valid)));
    m_groupInfo->setVisible(!usingSpectra || total > 0);
    m_groupInfo->setToolTip(tr("样品 %1\n弹性参考 %2").arg(sampleStem(), m_elasticFile->text()));
    m_markAll->setEnabled(idle && active && checked < total);
    m_markNone->setEnabled(idle && active && checked > 0);
    updateSourceSelection();
    const bool hasPlot = step >= ElasticPage;
    m_linkMonitor->setVisible(step == XrsPage);
    m_lockEnergy->setVisible(hasPlot);
    m_resetPlots->setVisible(step >= MasksPage);
    m_lockEnergy->setEnabled(idle);
    m_resetPlots->setEnabled(idle);
    const auto first = firstManualPage();
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto hint = m_tabs->tabText(i) + QString("  (Alt+%1)").arg(i + 1);
        if (i == ComptonPage && !m_measureCompton->isChecked())
            hint += "\n" + tr("在「数据与 ROI → 高级」开启测量 Compton。");
        else if (i > first)
            hint += "\n" + tr("先重新计算第 %1 步。").arg(first + 1);
        m_tabs->setTabToolTip(i, hint);
    }
    QString hint;
    if (!idle)
        hint = tr("正在处理当前测量…");
    else if (m_inputPanels->currentIndex() > 0)
        hint = tr("在右侧确认修改，或按 Ctrl+W 取消。");
    else if (!active)
        hint = m_sampleSaving ? tr("先选择样品，再点「添加测量」选择类型和吸收边。")
                              : tr("直接添加扫描，也可以指定吸收边和测量类型。");
    else if (m_manualPages.contains(step))
        hint = tr("参数有变动，请重新计算第 %1 步。").arg(step + 1);
    else if (!usingSpectra && m_elasticFile->text().trimmed().isEmpty())
        hint = tr("请先在第 1 步选择弹性参考。");
    else if (!usingSpectra && (m_rois.count(RoiState::Pending) || !m_rois.count(RoiState::Valid)))
        hint = tr("请载入或补全 ROI 方案。");
    else if (!checked && step <= XrsPage)
        hint = tr("提取前请在第 1 步勾选扫描。");
    else if (step == InputsPage)
        hint = tr("下一步检查像素掩膜。");
    else if (step == MasksPage)
        hint = tr("选择晶体，检查对应的探测器区域。");
    else if (step == ElasticPage)
        hint = tr("选择晶体，对照拟合和质量阈值。");
    else if (step == XrsPage && m_linkMonitor->isChecked())
        hint = tr("移动光标，对照同一能量处的 I₀ 和谱线。");
    else if (step == RawPage)
        hint = tr("多选晶体行可叠看谱线。");
    else if (step == ComptonPage || step == BackgroundPage)
        hint = tr("点击能窗内的十字按钮，在能谱上拖动选区。");
    else if (step == NearEdgePage)
        hint = tr("保存前请核对当前能区。");
    else
        hint = tr("横拖放大，Shift 拖动平移，双击复位。");
    m_guidance->setText(hint);
    m_guidance->setToolTip(hint);
    UiTheme::setTone(m_guidance, !idle ? UiTheme::Tone::Ready : m_manualPages.contains(step)
                                            ? UiTheme::Tone::Warning : UiTheme::Tone::Active);
}

void SpectroscopyDialog::setEdgeStatus(EdgeStatus status) {
    if (m_activeEdge < 0 || m_edgeGroups[m_activeEdge].status == status)
        return;
    m_edgeGroups[m_activeEdge].status = status;
    refreshEdgeGroups();
}

void SpectroscopyDialog::chooseEdgeHfShells() {
    if (isBusy() || m_activeEdge < 0)
        return;
    try {
        const auto bindings = backgroundHfShells(m_hfTable->text(), m_hfComposition->text().trimmed());
        auto selected = resolveHfShellSelection(bindings, backgroundHfShellSelection(m_hfShells->text()));
        selected.identifiers.sort();
        auto *dialog = new QDialog(this);
        const auto title = tr("选择「%1」要扣除的 HF 壳层").arg(m_edgeGroups[m_activeEdge].name);
        auto layout = new QVBoxLayout(editorBody(dialog, title));
        if (!selected.missing.isEmpty()) {
            auto missing = new QLabel(tr("未在当前组分及 HF 表中找到：%1").arg(selected.missing.join(", ")));
            missing->setWordWrap(true);
            layout->addWidget(missing);
        }
        auto list = new QListWidget;
        list->setObjectName("SpectroscopyHfShellChoices");
        for (auto it = bindings.cbegin(); it != bindings.cend(); ++it) {
            const auto label = it->edge.isEmpty() ? it.key() : it.key() + QStringLiteral(" · ") + it->edge;
            auto item = new QListWidgetItem(tr("%1 · 结合能 %2 eV").arg(label, number(it->bindingEv)), list);
            item->setData(Qt::UserRole, it.key());
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(selected.identifiers.contains(it.key()) ? Qt::Checked : Qt::Unchecked);
        }
        layout->addWidget(list);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
        layout->addWidget(buttons);
        showInputEditor(dialog);
        list->setFocus();
        connect(dialog, &QDialog::finished, this, [this, list, selected](int result) {
            if (result != QDialog::Accepted)
                return;
            QStringList shells;
            for (int i = 0; i < list->count(); ++i)
                if (const auto item = list->item(i); item->checkState() == Qt::Checked)
                    shells.append(item->data(Qt::UserRole).toString());
            if (shells != selected.identifiers)
                m_hfShells->setText(shells.join(", "));
        });
    } catch (const std::exception &e) {
        message(QString::fromUtf8(e.what()), true);
    }
}

QString SpectroscopyDialog::sampleStem() const {
    const auto elastic = QFileInfo(m_elasticFile->text().trimmed()).completeBaseName();
    return fileToken(m_sampleName->text().trimmed(), fileToken(elastic, QStringLiteral("sample")));
}

QString SpectroscopyDialog::resultStem() const {
    if (m_activeEdge < 0)
        return {};
    const auto &group = m_edgeGroups[m_activeEdge];
    const auto prefix = isXrsGroup() ? QStringLiteral("edge") : scanTypeKey(group.type);
    auto token = fileToken(group.name, prefix + '_' + fileToken(group.id, "group").left(8));
    for (const auto &other : m_edgeGroups)
        if (other.id != group.id && token.compare(fileToken(other.name, {}), Qt::CaseInsensitive) == 0) {
            token += '_' + fileToken(group.id, "group").left(8);
            break;
        }
    return sampleStem() + '_' + token;
}

QJsonObject SpectroscopyDialog::edgeIdentity() const {
    if (m_activeEdge < 0)
        return {};
    const auto &group = m_edgeGroups[m_activeEdge];
    const auto name = m_sampleName->text().trimmed();
    if (!isXrsGroup())
        return {{"sample_name", name.isEmpty() ? sampleStem() : name},
                {"scan_group", group.name}, {"scan_group_id", group.id}, {"scan_type", scanTypeKey(group.type)}};
    QJsonObject identity{{"sample_name", name.isEmpty() ? sampleStem() : name},
                         {"edge_group", group.name}, {"edge_group_id", group.id}};
    if (!group.targetElement.isEmpty()) {
        identity["target_element"] = group.targetElement;
        identity["target_shell"] = group.targetShell;
    }
    return identity;
}

void SpectroscopyDialog::refreshExportIdentity() {
    m_processing->setExportIdentity(resultStem(), edgeIdentity());
    m_processing->setLastSavedResults(m_activeEdge >= 0 ? m_edgeGroups[m_activeEdge].lastSaved : QJsonObject{});
}

int SpectroscopyDialog::firstManualPage() const {
    int first = lastWorkflowPage();
    for (const int page : m_manualPages)
        if (page != ComptonPage || m_measureCompton->isChecked())
            first = std::min(first, page);
    return first;
}

QString SpectroscopyDialog::manualCalculationHint(int page) const {
    QString action;
    switch (page) {
    case MasksPage: action = m_calculateMaskButton->text(); break;
    case ElasticPage: action = m_fitElasticButton->text(); break;
    case XrsPage: action = m_extractButton->text(); break;
    case RawPage: action = m_combineButton->text(); break;
    case ComptonPage: return tr("Compton 设置已修改。请重新提取参考，或应用 Full Scan / 拼接宽谱。");
    case BackgroundPage: return tr("背景设置已修改。请先执行「批量扣除」或「使用原谱」。");
    default: return {};
    }
    return tr("参数已修改。请先点击「%1」，计算成功后再进入下一步。").arg(action);
}

void SpectroscopyDialog::calculationParametersEdited(int stage) {
    if (m_updating || m_busy)
        return;
    m_manualPages.insert(pageForJob(stage));
    invalidate(stage);
}

void SpectroscopyDialog::processingParametersEdited(int page) {
    if (m_updating || !isXrsGroup() || (page == ComptonPage && !m_measureCompton->isChecked()))
        return;
    m_manualPages.insert(page);
    if (m_activeEdge >= 0 && m_edgeGroups[m_activeEdge].status != EdgeStatus::Pending)
        setEdgeStatus(EdgeStatus::Combined);
    refreshActions();
    if (m_tabs->currentIndex() == page)
        message(manualCalculationHint(page));
}

void SpectroscopyDialog::invalidate(int stage, bool preserveEdgeStatus) {
    if (m_updating || m_busy)
        return;
    if (m_inputPanels->currentIndex() == 0)
        returnToSteps();
    const bool hadScans = m_haveScans;
    if (!preserveEdgeStatus)
        setEdgeStatus(EdgeStatus::Pending);
    if (stage == prepareMaskStep) {
        // A mask edit can invalidate the selected pixels without changing
        // the underlying projection or its acquisition warnings.
        auto scan = m_projection.isEmpty() ? SpectrumScan{} : std::move(m_masks.scan);
        m_masks = {};
        m_masks.scan = std::move(scan);
    }
    if (stage <= 0) {
        m_haveCalibration = false;
        m_calibration = ElasticCalibration();
        m_fitSummary->clear();
        m_fitSummary->setToolTip({});
        m_fitFilter->setEnabled(false);
        m_fitFilter->setCurrentIndex(0);
        m_fits->clearContents();
        m_inclusion->clearContents();
        m_elasticPlot->setCurves({}, {});
    }
    if (stage <= 1) {
        m_haveScans = false;
        m_scans.clear();
        {
            QSignalBlocker b(m_scanChoice);
            m_scanChoice->clear();
        }
        m_i0Plot->setCurves({}, {});
        m_scanPlot->setCurves({}, {});
        m_air->resetPreview();
        refreshImages();
    }
    if (stage == 2 && m_haveResult)
        m_pendingRawView = m_resultChoice->currentData();
    else if (stage < 2)
        m_pendingRawView.clear();
    m_haveResult = false;
    m_result = SpectrumResult();
    m_firstFrameSummary->hide();
    m_processing->setCurrentResult({});
    m_resultPlot->setCurves({}, {});
    m_compareSelected->setChecked(false);
    m_compareSelected->setEnabled(false);
    m_airSummary->hide();
    m_resultChoice->clear();
    if (stage == 1 || stage == 2) {
        QSignalBlocker b(m_inclusion);
        for (int r = 0; r < 75; ++r)
            for (int c = 1; c < 7; ++c)
                if (m_inclusion->item(r, c))
                    m_inclusion->item(r, c)->setText(QStringLiteral("—"));
    }
    refreshState();
    message(m_manualPages.contains(pageForJob(stage)) ? manualCalculationHint(pageForJob(stage))
            : stage == prepareMaskStep ? tr("点击下一步计算掩膜。")
            : stage == 0 ? tr("弹性参数或 ROI 已变更，请重新标定。")
            : stage == 1 && !hadScans ? tr("扫描列表已更新，仅提取勾选的扫描。")
            : stage == 1 ? tr("扫描或归一化参数已变更，请重新提取。")
                         : tr("叠加条件已变更，请重新计算 Q 并叠加。"));
}
void SpectroscopyDialog::refreshState() {
    if (!m_busy && !m_pendingRoi.second.isEmpty()) {
        const auto pending = m_pendingRoi;
        m_pendingRoi = {};
        useRoiDraft(pending.first, pending.second);
    }
    const bool idle = !isBusy(), hasEdge = m_activeEdge >= 0;
    const auto checks = Spectroscopy::scanWarnings(m_haveCalibration ? m_calibration.scan : m_masks.scan, m_scans);
    QString warning = ScanEnergy::warningText(checks);
    if (m_haveCalibration && std::none_of(m_calibration.fits.cbegin(), m_calibration.fits.cend(),
                                          [](const auto &fit) { return fit.accepted; })) {
        if (!warning.isEmpty())
            warning += QStringLiteral("  ·  ");
        warning += tr("没有晶体通过标定，请核对弹性参考与样品扫描是否选反，并检查 ROI 和拟合范围。");
    } else if (!warning.isEmpty())
        warning += QStringLiteral(" · ") + tr("原始帧索引不变");
    if (m_haveCalibration && m_omitZeroElasticFirst->isChecked() && !m_calibrationSettings.omitZeroElasticFirstFrame) {
        const auto &scan = m_calibration.scan;
        for (int r = 0; r < m_calibration.fits.size(); ++r) {
            if (!scan.startsWithZero(r, m_calibrationSettings.useFilter))
                continue;
            if (!warning.isEmpty())
                warning += QStringLiteral(" · ");
            warning += tr("已存弹性标定未剔除首帧。重新拟合后生效。");
            break;
        }
    }
    UiTheme::setStatus(m_scanWarning, warning, UiTheme::Tone::Warning);
    m_scanWarning->setToolTip(ScanEnergy::warningText(checks, true));
    m_scanWarning->setVisible(!warning.isEmpty());
    m_saveButton->setEnabled(idle && hasEdge && m_haveResult);
    refreshActions();
    refreshEdgeGroups();
    const bool xrs = isXrsGroup();
    m_tabs->setTabText(XrsPage, xrs ? tr("4 XRS 与 I0") : tr("4 IXS 与 I0"));
    m_extractButton->setText(xrs ? tr("提取 XRS") : tr("提取 IXS"));
    m_comptonInputs->setVisible(xrs);
    m_hfShellForm->setRowVisible(m_hfShells->parentWidget(), xrs);
    m_edgeTable->setEnabled(idle);
    m_measureCompton->setEnabled(idle && xrs);
    const bool measureCompton = xrs && m_measureCompton->isChecked();
    m_hfComposition->setEnabled(idle && measureCompton);
    m_hfTable->parentWidget()->setEnabled(idle && measureCompton);
    m_hfShells->parentWidget()->setEnabled(idle && hasEdge && measureCompton);
    m_sampleName->setEnabled(idle);
    m_newEdge->setEnabled(idle);
    m_renameEdge->setEnabled(idle && hasEdge);
    m_removeEdge->setEnabled(idle && hasEdge);
    m_files->setEnabled(idle && hasEdge);
    m_addScans->setEnabled(idle);
    m_removeScans->setEnabled(idle && hasEdge && !m_files->selectedItems().isEmpty());
    m_saveConfig->setEnabled(idle && (m_sampleSaving || !m_edgeGroups.isEmpty()));
    m_extractButton->setEnabled(idle && hasEdge && m_haveCalibration && firstManualPage() >= XrsPage);
    m_combineButton->setEnabled(idle && hasEdge && m_haveScans && firstManualPage() >= RawPage);
    m_cancelButton->setEnabled(m_busy);
    m_roiStatus->setText(tr("有效 %1 · 失效 %2 · 待设置 %3 / 75")
                             .arg(m_rois.count(RoiState::Valid))
                             .arg(m_rois.count(RoiState::Invalid))
                             .arg(m_rois.count(RoiState::Pending)));
}
bool SpectroscopyDialog::loadRois(const QString &path) {
    if (m_busy)
        return false;
    try {
        const auto sizes = detectorSizes(m_elasticFile->text());
        QFile file(path);
        QString error;
        CrystalRois rois;
        if (!file.open(QIODevice::ReadOnly))
            throw std::runtime_error(file.errorString().toUtf8().constData());
        const auto bytes = file.readAll();
        if (!rois.restore(bytes, sizes, &error)) {
            if (QJsonDocument::fromJson(bytes).object()["schema"].toString() == ConfigDoc::schema(ConfigDoc::Type::RoiDetection))
                error = tr("这是单台探测器的光斑报告。请在“自动识别 ROI”中载入两台的报告，确认全部晶体后保存通用 ROI。");
            throw std::runtime_error(error.toUtf8().constData());
        }
        bool changed = rois.serialize({}, sizes) != m_rois.serialize({}, sizes);
        if (changed) {
            m_spectralMasks.clear();
            m_configExclusions.clear();
        }
        m_rois = rois;
        refreshSpectralMaskLabels();
        m_roiSizes = sizes;
        m_roiPath->setText(QFileInfo(path).absoluteFilePath());
        if (!changed) {
            refreshState();
            return true;
        }
        if (!m_masks.images.isEmpty())
            calculationParametersEdited(prepareMaskStep);
        else
            invalidate(prepareMaskStep);
        message(m_rois.count(RoiState::Pending)
                    ? tr("已载入 ROI：%1；待设置的晶体须先框选或标记失效。").arg(QFileInfo(path).fileName())
                    : tr("已载入 ROI 方案 %1").arg(QFileInfo(path).fileName()));
        return true;
    } catch (const std::exception &e) {
        message(QString::fromUtf8(e.what()), true);
        return false;
    }
}
void SpectroscopyDialog::loadDraft() {
    auto canonical = QFileInfo(m_elasticFile->text()).canonicalFilePath();
    if (canonical.isEmpty()) {
        message(tr("弹性文件不存在。"), true);
        return;
    }
    const auto path = SavePaths::roiDraftPath(canonical, m_sampleId);
    if (QFileInfo::exists(path))
        loadRois(path);
    else
        message(tr("此弹性文件尚无 ROI 草稿。请载入已有方案，或使用“选取 ROI”。"));
}
void SpectroscopyDialog::setAvailableFiles(const QStringList &files) {
    if (m_availableFiles == files)
        return;
    m_availableFiles = files;
    m_processing->setAvailableFiles(files);
    const auto filter = m_scanFilter->text();
    QSet<QString> selected;
    for (auto *item : m_browserScans->selectedItems())
        selected.insert(item->data(Qt::UserRole).toString());
    QSignalBlocker block(m_browserScans);
    m_browserScans->clear();
    for (const auto &path : files) {
        if (HdfFile::formatFromFileName(path) == ScanFormat::GridScan)
            continue;
        auto *item = new QListWidgetItem(QFileInfo(path).fileName(), m_browserScans);
        item->setData(Qt::UserRole, path);
        item->setData(Qt::UserRole + 1, scanPathKey(path));
        item->setToolTip(QDir::toNativeSeparators(path));
        item->setHidden(!item->text().contains(filter, Qt::CaseInsensitive));
        item->setSelected(!item->isHidden() && selected.contains(path));
    }
    updateSourceSelection();
}

void SpectroscopyDialog::focusImportedScan(const QString &file) {
    if (isBusy())
        return;
    const auto key = scanPathKey(file);
    for (int i = 0; i < m_browserScans->count(); ++i) {
        auto *item = m_browserScans->item(i);
        if (item->data(Qt::UserRole + 1).toString() != key)
            continue;
        selectStep(InputsPage);
        m_scanFilter->clear();
        m_browserScans->setCurrentItem(item, QItemSelectionModel::ClearAndSelect);
        m_browserScans->scrollToItem(item);
        m_browserScans->setFocus();
        return;
    }
}

void SpectroscopyDialog::updateSourceSelection() {
    const bool idle = !isBusy();
    const auto listed = listedScanPaths();
    const QString reference = m_elasticFile->text().isEmpty() ? QString{} : scanPathKey(m_elasticFile->text());
    const QSignalBlocker block(m_browserScans);
    int visible = 0, selected = 0, fresh = 0;
    bool isReference = false;
    for (int i = 0; i < m_browserScans->count(); ++i) {
        auto *item = m_browserScans->item(i);
        const auto key = item->data(Qt::UserRole + 1).toString();
        const bool elastic = key == reference, inGroup = listed.contains(key);
        const int mark = int(elastic) + 2 * int(inGroup);
        if (item->data(Qt::UserRole + 2).toInt() != mark) {
            item->setData(Qt::UserRole + 2, mark);
            item->setIcon(elastic ? WorkflowUi::icon("crosshair") : inGroup ? WorkflowUi::icon("check") : QIcon{});
            auto tip = QDir::toNativeSeparators(item->data(Qt::UserRole).toString());
            if (elastic)
                tip += "\n" + tr("弹性参考");
            if (inGroup)
                tip += "\n" + tr("已在当前测量");
            item->setToolTip(tip);
        }
        if (item->isHidden())
            continue;
        ++visible;
        if (item->isSelected()) {
            ++selected;
            fresh += !inGroup;
            isReference = elastic;
        }
    }
    m_importSources->setEnabled(idle);
    m_useReference->setEnabled(idle && selected == 1 && !isReference);
    m_addImported->setEnabled(idle && fresh > 0);
    if (!m_browserScans->count())
        m_sourceHint->setText(tr("导入扫描后可在此选择。网格扫描用于成像，不列在这里。"));
    else if (!visible)
        m_sourceHint->setText(tr("没有匹配的扫描，清空筛选可查看全部。"));
    else if (selected && m_activeEdge >= 0)
        m_sourceHint->setText(tr("选中 %1 个，已在当前测量 %2 个，可添加 %3 个。")
                                  .arg(selected).arg(selected - fresh).arg(fresh));
    else
        m_sourceHint->setText(tr("单选可设为弹性参考。按 Ctrl 或 Shift 多选后添加。"));
}

void SpectroscopyDialog::markScans(Qt::CheckState state, bool selectionOnly) {
    if (isBusy() || m_activeEdge < 0)
        return;
    bool changed = false;
    {
        QSignalBlocker block(m_files);
        for (int i = 0; i < m_files->count(); ++i) {
            auto *item = m_files->item(i);
            if ((!selectionOnly || item->isSelected()) && item->checkState() != state) {
                item->setCheckState(state);
                changed = true;
            }
        }
    }
    if (changed)
        calculationParametersEdited(1);
}

QSet<QString> SpectroscopyDialog::listedScanPaths() const {
    QSet<QString> paths;
    for (int i = 0; i < m_files->count(); ++i)
        paths.insert(m_files->item(i)->data(Qt::UserRole + 1).toString());
    return paths;
}

void SpectroscopyDialog::populateScanAddMenu(QMenu &menu) {
    QStringList available, scans;
    auto listed = listedScanPaths();
    for (const auto &path : m_availableFiles) {
        const auto format = HdfFile::formatFromFileName(path);
        if (format == ScanFormat::GridScan)
            continue;
        const auto key = scanPathKey(path);
        if (listed.contains(key))
            continue;
        listed.insert(key);
        available.append(path);
        if (format == ScanFormat::Scan)
            scans.append(path);
    }
    auto select = menu.addAction(tr("从数据浏览器多选…"), this, [this, available] {
        chooseBrowserScans(available);
    });
    select->setObjectName("ChooseBrowserSpectrumScans");
    select->setEnabled(!available.isEmpty());
    auto all = menu.addAction(tr("添加全部已导入的 scan 文件"), this, [this, scans] { addScans(scans); });
    all->setEnabled(!scans.isEmpty());
    menu.addSeparator();
    menu.addAction(tr("从磁盘选择扫描…"), this, [this] {
        addScans(QFileDialog::getOpenFileNames(this, tr("添加 IXS 扫描"),
                                               QFileInfo(m_elasticFile->text()).absolutePath(),
                                               "NeXus / HDF5 (*.nxs *.h5 *.hdf5 *.hdf *.nx5)"));
    });
}

void SpectroscopyDialog::chooseBrowserScans(const QStringList &files) {
    auto *dialog = new QDialog(this);
    dialog->setObjectName("SpectrumBrowserScanPicker");
    auto layout = new QVBoxLayout(editorBody(dialog, tr("从数据浏览器添加扫描")));
    auto list = new QListWidget;
    list->setObjectName("BrowserSpectrumScans");
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    for (const auto &path : files) {
        auto item = new QListWidgetItem(QFileInfo(path).fileName(), list);
        item->setToolTip(QDir::toNativeSeparators(path));
        item->setData(Qt::UserRole, path);
    }
    layout->addWidget(list);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    auto add = buttons->addButton(tr("添加所选扫描"), QDialogButtonBox::AcceptRole);
    add->setObjectName("AddSelectedBrowserScans");
    add->setEnabled(false);
    layout->addWidget(buttons);
    connect(list, &QListWidget::itemSelectionChanged, dialog,
            [list, add] { add->setEnabled(list->selectionModel()->hasSelection()); });
    connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    showInputEditor(dialog);
    list->setFocus();
    connect(dialog, &QDialog::finished, this, [this, list](int result) {
        if (result != QDialog::Accepted)
            return;
        QStringList selected;
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->isSelected())
                selected.append(list->item(i)->data(Qt::UserRole).toString());
        addScans(selected);
    });
}

void SpectroscopyDialog::addScans(const QStringList &files) {
    if (isBusy() || files.isEmpty())
        return;
    if (m_activeEdge < 0) {
        int number = 1;
        while (!validEdgeName(tr("测量 %1").arg(number)))
            ++number;
        if (!addScanGroup(ScanType::Xrs, tr("测量 %1").arg(number)))
            return;
    }
    const int before = m_files->count();
    {
        auto listed = listedScanPaths();
        const QSignalBlocker block(m_files);
        for (const auto &file : files) {
            const auto path = QFileInfo(file).absoluteFilePath();
            const auto key = scanPathKey(path);
            if (listed.contains(key))
                continue;
            listed.insert(key);
            appendScan(m_files, path, true);
        }
    }
    if (m_files->count() == before)
        return;
    if (m_haveScans)
        calculationParametersEdited(1);
    else
        invalidate(1);
}
void SpectroscopyDialog::runStep(int step) {
    runStep(step, MaskSource::Current);
}

void SpectroscopyDialog::runStep(int step, MaskSource source) {
    if (isBusy() || step < prepareMaskStep || step > 2)
        return;
    if (m_activeEdge < 0) {
        message(tr("请先添加扫描或选择测量。"), true);
        selectStep(0);
        return;
    }
    if (firstManualPage() < pageForJob(step)) {
        selectStep(firstManualPage());
        return;
    }
    if ((step == 1 && !m_haveCalibration) || (step == 2 && !m_haveScans)) {
        message(tr("请按顺序完成前面的处理步骤。"), true);
        return;
    }
    try {
        auto s = settings(source);
        if (step > 0)
            s.omitZeroElasticFirstFrame = m_calibrationSettings.omitZeroElasticFirstFrame;
        const bool replaceMasks = source == MaskSource::Parameters || source == MaskSource::Original;
        QStringList files;
        for (int i = 0; i < m_files->count(); ++i)
            if (m_files->item(i)->checkState() == Qt::Checked)
                files.append(m_files->item(i)->data(Qt::UserRole).toString());
        if (step == 1 && files.isEmpty()) {
            message(tr("请为当前测量添加并勾选扫描。"), true);
            m_tabs->setCurrentIndex(0);
            return;
        }
        if (!replaceMasks)
            invalidate(step);
        m_job = step;
        if (step == 0)
            m_calibrationSettings = s;
        if (step == 1)
            m_extractionSettings = s;
        if (step == 2)
            m_resultSettings = s;
        m_busy = true;
        m_cancel.store(false);
        m_tabs->setEnabled(false);
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
        m_progress->show();
        refreshState();
        message(tr("正在计算，可取消…"));
        auto rois = m_rois;
        auto calibration = m_calibration;
        auto masks = replaceMasks ? ElasticCalibration{} : m_masks;
        auto projection = m_projection;
        auto scans = m_scans;
        auto progress = [this](const QString &text, int value) {
            QMetaObject::invokeMethod(
                this,
                [this, text, value] {
                    if (m_busy) {
                        m_progress->setValue(value);
                        message(text);
                    }
                },
                Qt::QueuedConnection);
        };
        m_watcher.setFuture(QtConcurrent::run([this, step, s, rois, calibration, masks, projection, scans, files,
                                               progress, source] {
            Work out;
            out.maskSource = source;
            try {
                if (step == prepareMaskStep || step == 0) {
                    out.masks = masks.images.isEmpty()
                        ? Spectroscopy::prepareMasks(s, rois, m_cancel, progress, projection) : masks;
                    if (step == 0)
                        out.calibration = Spectroscopy::fitElastic(s, out.masks, m_cancel, progress);
                }
                if (step == 1)
                    out.scans = Spectroscopy::extract(s, calibration, files, m_cancel, progress);
                if (step == 2)
                    out.result = Spectroscopy::combine(s, calibration, scans, m_cancel);
            } catch (const std::exception &e) {
                out.error = QString::fromUtf8(e.what());
            }
            return out;
        }));
    } catch (const std::exception &e) {
        message(QString::fromUtf8(e.what()), true);
    }
}

void SpectroscopyDialog::advanceToPage(int target) {
    if (isBusy())
        return;
    if (m_activeEdge < 0) {
        message(tr("请先添加扫描或选择测量。"), true);
        selectStep(0);
        return;
    }
    m_nextPage = -1;
    if (target == ComptonPage && !m_measureCompton->isChecked())
        target = BackgroundPage;
    const int firstManual = firstManualPage();
    if (target > firstManual)
        return;
    if (target <= BackgroundPage) {
        int job;
        if (m_masks.images.isEmpty())
            job = prepareMaskStep;
        else if (target >= ElasticPage && !m_haveCalibration)
            job = 0;
        else if (target >= XrsPage && !m_haveScans)
            job = 1;
        else if (target >= RawPage && !m_haveResult)
            job = 2;
        else {
            if (target != BackgroundPage || m_processing->prepareAnalysisInput())
                selectStep(target);
            return;
        }
        if (pageForJob(job) == firstManual) {
            selectStep(firstManual);
            return;
        }
        runStep(job);
        if (m_busy)
            m_nextPage = target;
        return;
    }
    if (m_processing->ensureAnalysis()) {
        selectStep(target);
    } else if (m_processing->isBusy()) {
        m_nextPage = target;
    }
}
void SpectroscopyDialog::maskParametersEdited() {
    if (m_busy || m_updating)
        return;
    m_manualPages.insert(MasksPage);
    if (m_spectralMasks.isEmpty() && !m_useOriginalRoi)
        invalidate(prepareMaskStep);
    else
        refreshActions();
    message(m_useOriginalRoi ? tr("当前使用原始 ROI。点击「计算掩膜」应用修改后的参数。")
            : m_spectralMasks.isEmpty() ? tr("像素掩膜参数已修改。点击「计算掩膜」应用。")
                                        : tr("当前使用谱分解掩膜。点击「计算掩膜」应用修改后的参数。"));
}

void SpectroscopyDialog::refreshSpectralMaskLabels() {
    const QSignalBlocker block(m_corrections);
    for (int row = 0; row < m_corrections->rowCount(); ++row) {
        const auto &label = m_rois.items()[row].label;
        m_corrections->item(row, 0)->setText(m_spectralMasks.contains(row) ? label + QStringLiteral(" ✓") : label);
    }
}

void SpectroscopyDialog::setPreparedMasks(ElasticCalibration masks) {
    if (!m_projection.isEmpty() && masks.scan.energyKev.isEmpty())
        masks.scan = std::move(m_masks.scan);
    m_masks = std::move(masks);
    m_projection = m_masks.images;
}

void SpectroscopyDialog::applySpectralMasks(QMap<int, SpectralSelection> selections) {
    ElasticCalibration masks;
    if (!selections.isEmpty()) {
        auto options = settings(MaskSource::Spectral);
        options.spectralMasks = selections;
        const std::atomic_bool cancel{false};
        masks = Spectroscopy::prepareMasks(options, m_rois, cancel, {}, m_projection);
    }
    if (selections.isEmpty())
        m_manualPages.insert(MasksPage);
    else
        m_manualPages.remove(MasksPage);
    invalidate(prepareMaskStep);
    m_spectralMasks = std::move(selections);
    m_useOriginalRoi = false;
    refreshSpectralMaskLabels();
    if (m_spectralMasks.isEmpty()) {
        message(tr("已清除谱分解掩膜。点击「计算掩膜」应用参数掩膜。"));
        return;
    }
    setPreparedMasks(std::move(masks));
    m_imageSource->setCurrentIndex(1);
    refreshImages();
    message(tr("已应用 %1 个晶体的谱分解掩膜。像素掩膜参数暂停生效。").arg(m_spectralMasks.size()));
}

void SpectroscopyDialog::editSpectralMask() {
    if (isBusy())
        return;
    if (!m_rois.count(RoiState::Valid)) {
        message(tr("请先载入初始 ROI。"), true);
        return;
    }
    try {
        const auto s = settings(MaskSource::Spectral);
        QMap<QString, QSize> sizes;
        for (const auto &roi : m_rois.items()) {
            if (roi.state != RoiState::Valid || sizes.contains(roi.detector))
                continue;
            const auto node = HdfFile::inspect(s.elasticFile, "/entry/data/" + roi.detector);
            if (node.dims.size() != 3)
                throw std::runtime_error("Expected a detector frame stack.");
            sizes.insert(roi.detector, {int(node.dims[2]), int(node.dims[1])});
        }
        QStringList files;
        for (int i = 0; i < m_files->count(); ++i)
            files.append(m_files->item(i)->data(Qt::UserRole).toString());
        auto candidates = m_rois;
        for (auto it = m_spectralMasks.cbegin(); it != m_spectralMasks.cend(); ++it)
            candidates.assignMask(it.key(), it->pixels, sizes.value(m_rois.items()[it.key()].detector));
        auto *review = new SpectralMaskDialog(s, candidates.items(), sizes, m_corrections->currentRow(), files, this);
        showDetail(review);
        connect(review, &QDialog::finished, this, [this, review](int result) {
            if (result != QDialog::Accepted)
                return;
            try {
                m_corrections->setCurrentCell(review->currentRow(), 0);
                const auto &accepted = review->acceptedMasks();
                if (accepted.isEmpty()) {
                    message(tr("已完成确认，所有晶体均保留原 ROI。"));
                    return;
                }
                auto selections = m_spectralMasks;
                for (auto it = accepted.cbegin(); it != accepted.cend(); ++it)
                    selections.insert(it.key(), it.value());
                applySpectralMasks(std::move(selections));
            } catch (const std::exception &error) {
                message(QString::fromUtf8(error.what()), true);
            }
        });
    } catch (const std::exception &e) {
        message(QString::fromUtf8(e.what()), true);
    }
}

void SpectroscopyDialog::refreshCalibration() {
    m_updating = true;
    {
        QSignalBlocker fitBlock(m_fits), inclusionBlock(m_inclusion);
        for (int r = 0; r < 75; ++r) {
            const auto &roi = m_calibration.adjusted.items()[r];
            const auto &fit = m_calibration.fits[r];
            m_crystalChoice->setItemIcon(r, fit.accepted ? WorkflowUi::icon("check") : QIcon{});
            m_crystalChoice->setItemData(r, fit.accepted ? tr("合格") : fit.reason, Qt::ToolTipRole);
            QStringList values{roi.label,
                               QString("%1 / %2")
                                   .arg(m_calibration.pixels[r].size())
                                   .arg(m_calibration.filteredPixels[r].size()),
                               number(fit.centerKev * 1000),
                               number(fit.fwhmEv),
                               number(fit.rSquared),
                               fit.accepted ? tr("合格") : tr("未通过"),
                               fit.reason};
            for (int c = 0; c < values.size(); ++c) {
                auto *entry = cell(values[c]);
                if (c == 0 || c == 5)
                    entry->setForeground(fit.accepted ? QColor("#11623e") : QColor("#865418"));
                entry->setToolTip(fit.reason.isEmpty() ? values[c] : roi.label + " · " + fit.reason);
                m_fits->setItem(r, c, entry);
            }
            auto item = cell(roi.label);
            if (fit.accepted) {
                item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
                item->setCheckState(m_configExclusions.contains(r) ? Qt::Unchecked : Qt::Checked);
            }
            m_inclusion->setItem(r, 0, item);
            for (int c = 1; c < 7; ++c)
                m_inclusion->setItem(r, c, cell(c == 6 ? fit.reason : QStringLiteral("—")));
        }
        m_fits->resizeColumnsToContents();
        const int minimum[]{60, 86, 96, 102, 78, 68, 200};
        for (int col = 0; col < 7; ++col)
            m_fits->setColumnWidth(col, std::max(minimum[col], m_fits->columnWidth(col)));
        int selected = 0;
        for (int row = 0; row < 75; ++row)
            if (m_calibration.fits[row].accepted) {
                selected = row;
                break;
            }
        m_fits->setCurrentCell(selected, 0);
        // Start on a usable crystal, even if the detector has inactive modules.
        m_manualCrystalPreview = false;
        m_crystalChoice->setCurrentIndex(selected);
    }
    m_updating = false;
    refreshImages();
    m_fitFilter->setEnabled(true);
    filterFits();
}
void SpectroscopyDialog::refreshImages() {
    if (!m_images[0])
        return;
    m_imageSource->setItemText(1, m_useOriginalRoi ? tr("原始 ROI 区域") : tr("最终像素掩膜"));
    if (m_haveScans && m_imageSource->count() == 2)
        m_imageSource->addItem(tr("当前扫描叠加图"));
    if (!m_haveScans && m_imageSource->count() == 3)
        m_imageSource->removeItem(2);
    int choice = m_imageSource->currentIndex();
    if (!m_masks.images.isEmpty()) {
        for (int d = 0; d < 2; ++d) {
            DataSlice preview;
            if (choice == 0)
                preview = m_masks.images[d];
            else if (choice == 1)
                preview = m_masks.maskImages[d];
            else if (m_haveScans && m_scanChoice->currentIndex() >= 0)
                preview = m_scans[m_scanChoice->currentIndex()].images[d];
            m_images[d]->setData(preview);
            QVector<CrystalRoi> overlays;
            for (const auto &roi : m_masks.adjusted.items())
                if (roi.detector == (d == 0 ? "D_LAMBDA" : "D_MINIPIX"))
                    overlays.append(roi);
            const int row = m_corrections->currentRow();
            m_images[d]->setRoiOverlays(overlays, row >= 0 ? m_rois.items()[row].label : QString());
        }
    } else
        for (auto image : m_images) {
            image->setData({});
            image->setRoiOverlays({}, {});
        }
}
void SpectroscopyDialog::filterFits() {
    const int mode = m_fitFilter->currentIndex();
    int first = -1;
    {
        const QSignalBlocker block(m_fits);
        for (int row = 0; row < m_fits->rowCount(); ++row) {
            const bool hide = m_haveCalibration && mode && m_calibration.fits[row].accepted != (mode == 1);
            m_fits->setRowHidden(row, hide);
            if (!hide && first < 0)
                first = row;
        }
        if (!m_haveCalibration)
            return;
        if (m_fits->currentRow() < 0 || m_fits->isRowHidden(m_fits->currentRow()))
            m_fits->setCurrentCell(first, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        if (auto *item = m_fits->currentItem())
            m_fits->scrollToItem(item);
    }
    refreshElasticCurve();
}

void SpectroscopyDialog::refreshElasticCurve() {
    using Draw = SpectrumCurve::Draw;
    using Role = SpectrumCurve::Role;
    if (!m_haveCalibration)
        return;
    QVector<SpectrumCurve> curves;
    const int row = m_fits->currentRow();
    const auto &scan = m_calibration.scan;
    if (m_elasticView->currentIndex() == 0) {
        if (row < 0 || m_fits->isRowHidden(row)) {
            m_fitSummary->setText(tr("没有符合筛选条件的晶体。"));
            m_fitSummary->setToolTip({});
            UiTheme::setTone(m_fitSummary, UiTheme::Tone::Neutral);
            m_elasticPlot->setCurves({}, {});
            return;
        }
        const auto &fit = m_calibration.fits[row];
        auto label = m_rois.items()[row].label;
        auto summary = label + "    " + (fit.accepted ? tr("合格") : tr("未通过"));
        if (fit.accepted || fit.reason.isEmpty())
            summary += tr("    中心 %1 eV    FWHM %2 eV    R² %3")
                           .arg(number(fit.centerKev * 1000), number(fit.fwhmEv), number(fit.rSquared));
        else
            summary += "    " + fit.reason;
        const bool omit = m_calibrationSettings.omitZeroElasticFirstFrame;
        const int first = omit && scan.startsWithZero(row, m_calibrationSettings.useFilter) ? 1 : 0;
        if (first)
            summary += tr(" · 已剔除首帧");
        m_fitSummary->setText(summary);
        m_fitSummary->setToolTip(summary);
        UiTheme::setTone(m_fitSummary, fit.accepted ? UiTheme::Tone::Ready : UiTheme::Tone::Warning);
        curves = measuredCurves(scan, row, omit);
        if (!fit.fitted.isEmpty())
            curves.append({tr("拟合"), scan.energyKev.mid(first), fit.fitted.mid(first), {}, true, Draw::Line, Role::Fit});
        m_elasticPlot->setCurves(curves, label + tr(" · 弹性峰"), "Energy (keV)",
                                 m_calibrationSettings.normalizeElastic ? "Intensity / |I0|" : "Counts");
    } else {
        for (int r = 0; r < 75; ++r)
            if (m_calibration.fits[r].accepted) {
                const auto filtered = m_calibrationSettings.useFilter;
                const int first = m_calibrationSettings.omitZeroElasticFirstFrame && scan.startsWithZero(r, filtered) ? 1 : 0;
                auto x = scan.energyKev.mid(first);
                for (double &energy : x)
                    energy = (energy - m_calibration.fits[r].centerKev) * 1000;
                curves.append({m_rois.items()[r].label, x, scan.uncorrected(r, filtered).mid(first), {}, false});
            }
        m_fitSummary->setText(tr("%1 个合格晶体，按各自弹性零点对齐。").arg(curves.size()));
        m_fitSummary->setToolTip({});
        UiTheme::setTone(m_fitSummary, UiTheme::Tone::Active);
        m_elasticPlot->setCurves(curves, tr("合格晶体 · 弹性零点对齐"), "Energy transfer (eV)",
                                 m_calibrationSettings.normalizeElastic ? "Intensity / |I0|" : "Counts");
    }
}
void SpectroscopyDialog::refreshScanCurves() {
    using Draw = SpectrumCurve::Draw;
    using Role = SpectrumCurve::Role;
    if (!m_haveScans || m_scanChoice->currentIndex() < 0)
        return;
    const auto linkEnergy = qScopeGuard([this] {
        if (m_linkMonitor->isChecked())
            m_i0Plot->linkXAxis(m_scanPlot);
    });
    const auto &scan = m_scans[m_scanChoice->currentIndex()];
    int r = m_crystalChoice->currentIndex();
    QVector<SpectrumCurve> monitor{{tr("修复前 |I0|"), scan.energyKev, scan.i0Before, {}, false, Draw::Samples, Role::Original},
                                   {tr("修复后 |I0|"), scan.energyKev, scan.i0After, {}, true, Draw::Line, Role::Input}};
    if (!scan.glitches.isEmpty()) {
        SpectrumCurve repaired{tr("已修复点"), {}, {}, {}, false, Draw::Circles, Role::Flag};
        for (int i : scan.glitches) {
            repaired.x.append(scan.energyKev[i]);
            repaired.y.append(scan.i0After[i]);
        }
        monitor.append(repaired);
    }
    m_i0Plot->setCurves(monitor, tr("I0 · 已修复 %1 点 · %2")
                            .arg(scan.glitches.size())
                            .arg(scan.i0Path.isEmpty() ? tr("未归一化，I0 = 1") : scan.i0Path),
                        "Energy (keV)", "|I0| (a.u.)");
    const bool omit = m_omitZeroFirst->isChecked();
    m_air->showScan(scan, m_calibration, m_scanChoice->currentIndex(), r,
                    m_extractionSettings.useFilter, m_extractionSettings.normalizeXrs, omit);
    // Step 4 always compares the two measured integrations with the monitor.
    // Only the tool presents the separate before / estimated / net curves.
    auto title = m_rois.items()[r].label;
    if (omit && scan.startsWithZero(r, m_extractionSettings.useFilter))
        title += tr(" · 已剔除首帧");
    m_scanPlot->setCurves(measuredCurves(scan, r, omit), title + " · " + QFileInfo(scan.file).fileName(),
                          "Energy (keV)", m_extractionSettings.normalizeXrs ? "Intensity / |I0|" : "Counts");
}
void SpectroscopyDialog::refreshResult() {
    m_updating = true;
    int omitted = 0;
    for (const auto &scan : std::as_const(m_scans))
        for (int r = 0; r < m_result.included.size(); ++r)
            if (m_result.included.at(r) && scan.startsWithZero(r, m_resultSettings.useFilter))
                ++omitted;
    const bool oldResult = omitted && m_omitZeroFirst->isChecked() && !m_resultSettings.omitZeroFirstFrame;
    m_firstFrameSummary->setText(oldResult ? tr("旧结果未剔除首帧。请重新计算 Q 并叠加。")
                                           : tr("叠加时已剔除 %1 个首帧数据点").arg(omitted));
    UiTheme::setTone(m_firstFrameSummary, oldResult ? UiTheme::Tone::Warning : UiTheme::Tone::Neutral);
    m_firstFrameSummary->setVisible(m_resultSettings.omitZeroFirstFrame || oldResult);
    if (!m_result.airProcessing.isEmpty()) {
        const auto &air = m_result.airProcessing;
        QStringList summary{tr("空气本底已扣 %1 / %2")
                                .arg(air["applied_crystals"].toArray().size())
                                .arg(m_result.included.count(true))};
        auto appendLabels = [&](const QString &key, const QString &title) {
            const auto rows = air[key].toArray();
            if (rows.isEmpty())
                return;
            QStringList labels;
            for (const auto &row : rows)
                labels.append(row.toString());
            QString list = labels.mid(0, 4).join(", ");
            if (labels.size() > 4)
                list += tr(" 等 %1 个").arg(labels.size());
            summary.append(title.arg(list));
        };
        appendLabels("skipped_crystals", tr("保留原谱 %1"));
        appendLabels("negative_mean_crystals", tr("均值为负 %1"));
        m_airSummary->setText(summary.join("  ·  "));
        m_airSummary->show();
    }
    {
        QSignalBlocker block(m_inclusion);
        for (int r = 0; r < 75; ++r) {
            const auto &q = m_result.momentum[r];
            QStringList values{number(q.mean),
                               number(q.dMean),
                               number(q.range),
                               number(q.dRange),
                               m_result.included[r] ? tr("纳入") : tr("排除"),
                               m_result.reasons[r]};
            for (int c = 0; c < 6; ++c)
                m_inclusion->item(r, c + 1)->setText(values[c]);
        }
        m_inclusion->resizeColumnsToContents();
        m_inclusion->setColumnWidth(6, 240);
        const int active = m_crystalChoice->currentIndex();
        const int row = m_result.included.value(active) ? active : int(m_result.included.indexOf(true));
        if (row >= 0 && m_inclusion->selectionModel()->selectedRows().isEmpty()) {
            m_inclusion->selectRow(row);
            m_inclusion->scrollToItem(m_inclusion->item(row, 0), QAbstractItemView::PositionAtCenter);
        }
    }
    {
        QSignalBlocker block(m_resultChoice);
        m_resultChoice->clear();
        m_resultChoice->addItem(tr("总谱与各模组"), TotalAndModules);
        m_resultChoice->addItem(tr("总谱"), TotalOnly);
        if (!m_result.airTotal.isEmpty()) {
            m_resultChoice->addItem(tr("空气扣除对比（总谱）"), AirComparison);
            m_resultChoice->setCurrentIndex(m_resultChoice->findData(AirComparison));
        }
        m_resultChoice->addItem(tr("各模组谱"), AllModules);
        m_resultChoice->addItem(tr("全部单晶体谱"), AllCrystals);
        for (auto it = m_result.modules.cbegin(); it != m_result.modules.cend(); ++it)
            m_resultChoice->addItem(tr("%1 模组谱").arg(it.key()), it.key());
        for (int r = 0; r < 75; ++r)
            if (m_result.included[r])
                m_resultChoice->addItem(m_rois.items()[r].label, r);
    }
    if (m_pendingRawView.isValid()) {
        const auto index = m_resultChoice->findData(m_pendingRawView);
        m_pendingRawView.clear();
        if (index >= 0)
            m_resultChoice->setCurrentIndex(index);
    }
    if (m_angleSource->currentIndex() != 2)
        for (auto it = m_result.angles.begin(); it != m_result.angles.end(); ++it)
            if (m_angles.contains(it.key())) {
                QSignalBlocker block(m_angles[it.key()]);
                m_angles[it.key()]->setValue(it.value());
            }
    m_updating = false;
    refreshResultCurve();
    previewSelectedCrystals();
    if (!isXrsGroup())
        return;
    auto spectrum =
        SpectrumProcessing::fromResult(m_result, m_calibration.adjusted, m_resultSettings.normalizeXrs, m_scans.size());
    const auto firstFrame = Spectroscopy::firstFrameFilter(m_resultSettings, m_calibration, m_scans);
    if (!firstFrame.isEmpty())
        spectrum.processing["first_frame_filter"] = firstFrame;
    const auto warnings = Spectroscopy::scanWarnings(m_calibration.scan, m_scans);
    if (!warnings.isEmpty())
        spectrum.processing["scan_warnings"] = warnings;
    for (const auto &scan : m_scans)
        spectrum.sources.append(scan.file);
    m_processing->setCurrentResult(std::move(spectrum));
}
void SpectroscopyDialog::previewSelectedCrystals() {
    const auto selected = m_inclusion->selectionModel()->selectedRows();
    const bool available = m_haveResult && std::any_of(selected.cbegin(), selected.cend(), [this](const auto &index) {
        return m_result.included.value(index.row());
    });
    m_compareSelected->setEnabled(available);
    if (!available)
        m_compareSelected->setChecked(false);
    else if (m_compareSelected->isChecked())
        refreshResultCurve();
}

void SpectroscopyDialog::refreshResultCurve() {
    using Draw = SpectrumCurve::Draw;
    using Role = SpectrumCurve::Role;
    if (!m_haveResult)
        return;
    QVector<SpectrumCurve> curves;
    const auto selected = m_resultChoice->currentData();
    bool indexOk = false;
    const int choice = selected.toInt(&indexOk);
    if (m_compareSelected->isChecked()) {
        for (int row = 0; row < 75; ++row)
            if (m_result.included.value(row) && m_inclusion->selectionModel()->isRowSelected(row))
                curves.append({m_rois.items()[row].label, m_result.energyTransferEv, m_result.crystals[row], {}, false});
    } else if (!indexOk) {
        const auto module = m_result.modules.constFind(selected.toString());
        if (module != m_result.modules.cend())
            curves.append({module.key(), m_result.energyTransferEv, module.value(), {}, false, Draw::Samples,
                           Role::Series, int(std::distance(m_result.modules.cbegin(), module))});
    } else if (choice == AirComparison && !m_result.airTotal.isEmpty()) {
        auto original = m_result.total;
        for (int i = 0; i < original.size(); ++i)
            original[i] += m_result.airTotal[i];
        curves.append({tr("扣前"), m_result.energyTransferEv, original, {}, false, Draw::Line, Role::Input});
        curves.append({tr("空气本底"), m_result.energyTransferEv, m_result.airTotal, {}, true, Draw::Line, Role::Fit});
        curves.append({tr("扣后"), m_result.energyTransferEv, m_result.total, {}, false, Draw::Line, Role::Corrected});
    } else if (choice == TotalOnly || choice == TotalAndModules || choice == AllModules) {
        if (choice != AllModules)
            curves.append({tr("Total"), m_result.energyTransferEv, m_result.total, {}, false, Draw::Samples, Role::Total});
        if (choice != TotalOnly) {
            int series = 0;
            for (auto it = m_result.modules.cbegin(); it != m_result.modules.cend(); ++it)
                curves.append({it.key(), m_result.energyTransferEv, it.value(), {}, choice == TotalAndModules,
                               Draw::Samples, Role::Series, series++});
        }
    } else if (choice == AllCrystals) {
        for (int r = 0; r < 75; ++r)
            if (m_result.included[r])
                curves.append(
                    {m_rois.items()[r].label, m_result.energyTransferEv, m_result.crystals[r], {}, false});
    } else if (choice >= 0 && choice < 75 && m_result.included[choice]) {
        curves.append(
            {tr("扫描叠加"), m_result.energyTransferEv, m_result.crystals[choice], {}, false, Draw::Samples, Role::Total});
        for (const auto &scan : m_scans) {
            const bool filtered = m_resultSettings.useFilter;
            const int first = m_resultSettings.omitZeroFirstFrame && scan.startsWithZero(choice, filtered) ? 1 : 0;
            auto x = scan.energyKev.mid(first);
            for (double &energy : x)
                energy = (energy - m_calibration.fits[choice].centerKev) * 1000;
            curves.append({QFileInfo(scan.file).fileName(),
                           x,
                           scan.intensity(choice, filtered).mid(first),
                           {},
                           true});
        }
    }
    const auto title = m_compareSelected->isChecked() ? tr("所选晶体 · %1 条谱").arg(curves.size())
                                                     : m_resultChoice->currentText();
    m_resultPlot->setCurves(curves, title, "Energy transfer (eV)",
                            m_resultSettings.normalizeXrs ? "Summed intensity / |I0|" : "Summed counts");
}
void SpectroscopyDialog::selectMeasurement(const QString &id) {
    for (int i = 0; i < m_edgeGroups.size(); ++i)
        if (m_edgeGroups.at(i).id == id) {
            switchEdgeGroup(i);
            return;
        }
}

void SpectroscopyDialog::useSampleSaving(QAbstractItemModel *samples, QAction *addSample) {
    m_sampleSaving = true;
    auto *controls = new QWidget;
    auto *row = new QHBoxLayout(controls);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(4);
    auto *label = new QLabel(tr("样品"));
    label->setProperty("sectionTitle", true);
    row->addWidget(label);
    m_sampleChoice = new QComboBox;
    m_sampleChoice->setObjectName("SpectrumSampleChoice");
    m_sampleChoice->setModel(samples);
    m_sampleChoice->setAccessibleName(label->text());
    m_sampleChoice->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_sampleChoice->setMinimumContentsLength(10);
    m_sampleChoice->setMinimumWidth(100);
    m_sampleChoice->setMaximumWidth(250);
    label->setBuddy(m_sampleChoice);
    row->addWidget(m_sampleChoice, 1);
    connect(m_sampleChoice, &QComboBox::activated, this, &SpectroscopyDialog::sampleSelected);
    auto *create = new QToolButton;
    create->setObjectName("AddSpectrumSample");
    create->setDefaultAction(addSample);
    create->setAutoRaise(true);
    row->addWidget(create);
    auto *context = qobject_cast<QHBoxLayout *>(m_groupChoice->parentWidget()->layout());
    context->insertWidget(0, controls);
    setTabOrder(m_sampleChoice, m_groupChoice);
    m_saveConfig->setText(tr("保存项目"));
    m_saveConfig->setProperty("shortCaption", m_saveConfig->text());
    m_saveConfig->setAccessibleName(m_saveConfig->text());
    m_saveConfig->setToolTip(tr("保存整个项目，包括所有样品、吸收边、原始谱与处理结果。"));
    m_saveConfig->setEnabled(!isBusy());
    findChild<QToolButton *>("SpectrumSampleMenu")->show();
    refreshActions();
}

void SpectroscopyDialog::setProjectSample(int index, const QString &tooltip) {
    m_sampleChoice->setCurrentIndex(index);
    m_sampleChoice->setToolTip(tooltip);
}

void SpectroscopyDialog::showSaveStatus(const QString &text, bool error) { message(text, error); }

void SpectroscopyDialog::save() { saveRaw(false); }

void SpectroscopyDialog::saveRaw(bool compare) {
    if (!m_haveResult || isBusy() || m_activeEdge < 0)
        return;
    const auto previous = m_edgeGroups[m_activeEdge].lastSaved.value("raw").toString();
    QString directory;
    try {
        directory = SavePaths::saveResultDirectory(this, Workflow::Spectroscopy, resultStem() + "_raw",
                                                  tr("选择谱学结果的父目录"),
                                                  QFileInfo(previous.isEmpty() ? m_elasticFile->text() : previous)
                                                      .absolutePath());
    } catch (const std::exception &error) {
        message(QString::fromUtf8(error.what()), true);
        return;
    }
    if (directory.isEmpty())
        return;
    if (saveSpectrumResult(directory) && compare)
        emit compareSpectrumRequested(QDir(directory).filePath("spectrum_data.txt"));
}

bool SpectroscopyDialog::saveSpectrumResult(const QString &directory) {
    if (!m_haveResult || isBusy() || m_activeEdge < 0 || directory.isEmpty())
        return false;
    QString error;
    auto exportSettings = m_resultSettings;
    exportSettings.saveIndividualCrystals = m_saveIndividualSpectra->isChecked();
    if (Spectroscopy::saveResult(directory, exportSettings, m_calibration, m_scans, m_result, &error, edgeIdentity())) {
        m_edgeGroups[m_activeEdge].lastSaved["raw"] = QFileInfo(directory).absoluteFilePath();
        message(tr("已保存谱学结果：%1").arg(directory));
        return true;
    }
    message(error, true);
    return false;
}

void SpectroscopyDialog::refreshActions() {
    const int firstManual = firstManualPage();
    const int lastPage = lastWorkflowPage();
    if (m_tabs->currentIndex() > firstManual)
        selectStep(firstManual);
    for (int page = MasksPage; page < m_tabs->count(); ++page) {
        m_tabs->setTabVisible(page, page <= lastPage);
        m_tabs->setTabEnabled(page, page <= firstManual && (page != ComptonPage || m_measureCompton->isChecked()));
    }
    const int step = m_tabs->currentIndex();
    m_tabs->cornerWidget()->setVisible(step == 0);
    const bool inputReady = m_inputPanels->currentIndex() == 0;
    m_tabs->cornerWidget()->setEnabled(!isBusy() && inputReady);
    m_previousButton->setVisible(step > 0);
    m_previousButton->setEnabled(!isBusy());
    m_processing->backgroundRunButton()->setVisible(step == BackgroundPage);
    m_nextButton->setVisible(step < lastPage);
    const bool needsManualCalculation = m_manualPages.contains(step);
    m_nextButton->setEnabled(inputReady && !isBusy() && m_activeEdge >= 0 && !needsManualCalculation);
    m_calculateMaskButton->setVisible(step == 1);
    m_calculateMaskButton->setEnabled(!isBusy() && m_activeEdge >= 0);
    m_resetMaskButton->setVisible(step == MasksPage);
    m_resetMaskButton->setEnabled(!isBusy() && m_activeEdge >= 0 && m_rois.count(RoiState::Valid) > 0);
    m_extractButton->setVisible(step == 3);
    m_fitElasticButton->setVisible(step == 2);
    m_fitElasticButton->setEnabled(!isBusy() && m_activeEdge >= 0 && firstManual >= ElasticPage);
    m_combineButton->setVisible(step == 4);
    m_saveButton->setVisible(step == 4);
    m_saveAndCompare->setVisible(m_sampleSaving && step == 4);
    m_saveAndCompare->setEnabled(m_saveButton->isEnabled());
    m_saveIndividualSpectra->setVisible(step == 4);
    m_saveIndividualSpectra->setEnabled(m_saveButton->isEnabled());
    m_cancelButton->setVisible(m_busy);
    m_nextButton->setDefault(m_nextButton->isVisibleTo(this) && m_nextButton->isEnabled());
    refreshContext();
}
void SpectroscopyDialog::useRoiDraft(const QString &file, const QString &path) {
    if (m_busy) {
        m_pendingRoi = {file, path};
        return;
    }
    if (QFileInfo(m_elasticFile->text()).canonicalFilePath() == file && QFileInfo::exists(path))
        loadRois(path);
}
