#include "AirBackgroundPanel.h"
#include "Spectroscopy.h"
#include "SpectrumPlot.h"
#include "WorkflowUi.h"
#include <QtWidgets>
#include <algorithm>
#include <cmath>
#include <numeric>

// Preserve detector pixel aspect ratio when resizing the inline reference check.
class AirRegionImage final : public QWidget {
  public:
    void setImage(QImage image) {
        m_image = std::move(image);
        update();
    }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.fillRect(rect(), QColor("#f5f8fb"));
        if (m_image.isNull())
            return;
        const auto target = m_image.size().scaled(size(), Qt::KeepAspectRatio);
        painter.drawImage(QRect(QPoint((width() - target.width()) / 2, (height() - target.height()) / 2), target), m_image);
    }

  private:
    QImage m_image;
};

namespace {
QLabel *note(const QString &text = {}) {
    auto *label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setProperty("muted", true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}
QComboBox *sharedChoice(const char *name, QComboBox *source, int width) {
    auto *choice = new QComboBox;
    choice->setObjectName(name);
    choice->setModel(source->model());
    choice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    choice->setMinimumContentsLength(width);
    choice->setCurrentIndex(source->currentIndex());
    return choice;
}
} // namespace

AirBackgroundPanel::AirBackgroundPanel(QComboBox *measurement, QComboBox *scan, QComboBox *crystal, QWidget *parent)
    : QWidget(parent) {
    setObjectName("AirBackgroundWorkspace");
    setWindowTitle(tr("逐晶体谱本底"));
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    hide(); // Hosted by the main workspace stack when this tool is opened.
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 6, 8, 6);
    root->setSpacing(6);
    auto *header = new QFrame;
    header->setObjectName("AirToolHeader");
    auto *top = new QHBoxLayout(header);
    top->setContentsMargins(10, 6, 8, 6);
    auto *title = new QLabel(windowTitle());
    title->setProperty("sectionTitle", true);
    top->addWidget(title);
    top->addSpacing(12);
    top->addWidget(new QLabel(tr("当前测量")));
    m_measurement = sharedChoice("AirMeasurement", measurement, 9);
    m_measurement->setPlaceholderText(tr("选择测量"));
    m_measurement->setMaximumWidth(280);
    top->addWidget(m_measurement, 2);
    connect(m_measurement, &QComboBox::activated, this, &AirBackgroundPanel::measurementSelected);
    m_context = new QLabel;
    m_context->setObjectName("AirMeasurementInfo");
    m_context->setProperty("muted", true);
    m_context->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    top->addWidget(m_context, 3);
    m_inputs = WorkflowUi::button("sliders-horizontal", tr("谱学设置"));
    m_inputs->setObjectName("AirSpectrumInputs");
    m_inputs->setToolTip(tr("在谱学中选择弹性参考、ROI 和样品扫描。"));
    connect(m_inputs, &QPushButton::clicked, this, [this] {
        // Resume an unfinished spectroscopy editor without changing its step.
        emit spectroscopyRequested(m_state.editing ? -1 : 0);
    });
    top->addWidget(m_inputs);
    root->addWidget(header);

    auto *body = new QSplitter(Qt::Horizontal);
    body->setObjectName("AirToolSplitter");
    body->setChildrenCollapsible(false);
    root->addWidget(body, 1);
    const auto defaults = AirSettings{};
    auto *left = new QWidget;
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 4, 0);
    m_settings = new QGroupBox(tr("空气散射扣除"));
    auto *form = new QVBoxLayout(m_settings);
    form->setSpacing(9);
    m_mode = new QComboBox;
    m_mode->setObjectName("AirMode");
    m_mode->setAccessibleName(tr("扣除方法"));
    m_mode->addItems({tr("关闭"), tr("暗区先验 + NMF"), tr("实测空白")});
    form->addWidget(m_mode);
    m_help = note();
    form->addWidget(m_help);
    m_localFields = new QWidget;
    auto *boxes = new QFormLayout(m_localFields);
    boxes->setContentsMargins(0, 0, 0, 0);
    boxes->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    const auto addBox = [&](const QString &label, const QString &name, int lo, int hi, int value) {
        auto *box = new QSpinBox;
        box->setObjectName(name);
        box->setRange(lo, hi);
        box->setValue(value);
        if (hi > 3)
            box->setSuffix(" px");
        box->setKeyboardTracking(false);
        boxes->addRow(label, box);
        connect(box, &QSpinBox::valueChanged, this, &AirBackgroundPanel::changed);
        return box;
    };
    m_gap = addBox(tr("保护间距"), "AirGuard", 0, 32, defaults.gap);
    m_width = addBox(tr("参照带宽"), "AirWidth", 3, 64, defaults.width);
    m_rank = addBox(tr("组分数"), "AirRank", 1, 3, defaults.rank);
    m_gap->setToolTip(tr("从所有晶体积分区域边缘向外避开的像素数。"));
    m_width->setToolTip(tr("保护区外用于选择暗区的搜索宽度。"));
    m_rank->setToolTip(tr("只在参照区拟合非负谱形。未收敛时重试单组分。"));
    form->addWidget(m_localFields);
    m_blankFields = new QWidget;
    auto *blankLayout = new QVBoxLayout(m_blankFields);
    blankLayout->setContentsMargins(0, 0, 0, 0);
    m_blank = new QLineEdit;
    m_blank->setObjectName("AirBlankFile");
    m_blank->setPlaceholderText(tr("空白扫描文件"));
    blankLayout->addWidget(m_blank);
    auto *browse = WorkflowUi::button("folder-open", tr("选择空白…"));
    browse->setObjectName("AirBrowseBlank");
    blankLayout->addWidget(browse);
    connect(browse, &QPushButton::clicked, this, [this] {
        const auto start = m_blank->text().isEmpty() ? m_state.reference : m_blank->text();
        const auto file = QFileDialog::getOpenFileName(this, tr("选择独立空气空白扫描"),
            QFileInfo(start).absolutePath(), tr("扫描文件 (*.nxs *.h5 *.hdf5);;所有文件 (*)"));
        if (!file.isEmpty())
            m_blank->setText(file);
    });
    connect(m_blank, &QLineEdit::textChanged, this, [this] {
        m_blank->setToolTip(m_blank->text());
        emit changed();
    });
    form->addWidget(m_blankFields);
    m_scaleFields = new QWidget;
    auto *scaleLayout = new QHBoxLayout(m_scaleFields);
    scaleLayout->setContentsMargins(0, 0, 0, 0);
    scaleLayout->addWidget(new QLabel(tr("扣除系数")));
    m_scale = new QDoubleSpinBox;
    m_scale->setObjectName("AirScale");
    m_scale->setDecimals(3);
    m_scale->setRange(.001, 100.);
    m_scale->setValue(defaults.scale);
    m_scale->setSingleStep(.05);
    m_scale->setKeyboardTracking(false);
    m_scale->setToolTip(tr("本底乘以该系数后再扣除。默认 1，请依据独立校准设置。"));
    scaleLayout->addWidget(m_scale, 1);
    connect(m_scale, &QDoubleSpinBox::valueChanged, this, &AirBackgroundPanel::changed);
    form->addWidget(m_scaleFields);
    leftLayout->addWidget(m_settings);
    leftLayout->addWidget(note(tr("设置随当前测量保存。修改参数后需重新提取并叠加。")));
    leftLayout->addStretch();
    m_sidebar = new QWidget;
    auto *side = new QVBoxLayout(m_sidebar);
    side->setContentsMargins(0, 0, 4, 0);
    side->addWidget(WorkflowUi::scrollBody(left), 1);
    m_apply = WorkflowUi::button("play", tr("提取并扣除"), UiTheme::Tone::Ready);
    m_apply->setObjectName("ApplyAirBackground");
    m_cancel = WorkflowUi::button("square", tr("取消计算"), UiTheme::Tone::Stop);
    m_cancel->setObjectName("CancelAirCalculation");
    m_next = WorkflowUi::button("chevron-right", tr("前往叠加"), UiTheme::Tone::Active);
    m_next->setObjectName("AirOpenCombination");
    side->addWidget(m_apply);
    side->addWidget(m_cancel);
    side->addWidget(m_next);
    connect(m_apply, &QPushButton::clicked, this, [this] {
        if (m_state.next == Step::Masks)
            emit spectroscopyRequested(1);
        else if (m_state.next != Step::Inputs)
            emit calculateRequested(m_state.next == Step::Calibration);
    });
    connect(m_cancel, &QPushButton::clicked, this, &AirBackgroundPanel::cancelRequested);
    connect(m_next, &QPushButton::clicked, this, [this] { emit spectroscopyRequested(4); });
    m_sidebar->setMinimumWidth(226);
    body->addWidget(m_sidebar);

    auto *right = new QWidget;
    auto *view = new QVBoxLayout(right);
    view->setContentsMargins(4, 0, 0, 0);
    m_selectors = new QWidget;
    auto *row = new QHBoxLayout(m_selectors);
    row->setContentsMargins(0, 0, 0, 0);
    m_scan = sharedChoice("AirScan", scan, 10);
    m_crystal = sharedChoice("AirCrystal", crystal, 6);
    row->addWidget(new QLabel(tr("扫描")));
    row->addWidget(m_scan, 1);
    row->addWidget(new QLabel(tr("晶体")));
    row->addWidget(WorkflowUi::spectrumChooser(m_crystal, "AirCrystal", tr("上一晶体"), tr("下一晶体")));
    connect(m_scan, &QComboBox::activated, scan, &QComboBox::setCurrentIndex);
    connect(m_crystal, &QComboBox::currentIndexChanged, crystal, &QComboBox::setCurrentIndex);
    m_preview = WorkflowUi::button("image", tr("查看参照区"));
    m_preview->setObjectName("AirReferences");
    m_preview->setCheckable(true);
    connect(m_preview, &QPushButton::toggled, this, &AirBackgroundPanel::showReferences);
    row->addWidget(m_preview);
    m_plot = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    m_plot->setObjectName("AirSpectrum");
    auto *reset = WorkflowUi::tool("rotate-ccw", tr("重置视图"));
    reset->setObjectName("ResetAirPlot");
    connect(reset, &QToolButton::clicked, m_plot, &SpectrumPlot::resetView);
    row->addWidget(reset);
    view->addWidget(m_selectors);
    m_views = new QStackedWidget;
    m_views->setObjectName("AirPreview");
    m_empty = new QFrame;
    m_empty->setObjectName("AirEmpty");
    auto *emptyLayout = new QVBoxLayout(m_empty);
    emptyLayout->setContentsMargins(18, 12, 18, 12);
    emptyLayout->setSpacing(12);
    emptyLayout->addStretch(2);
    auto *icon = new QLabel;
    icon->setPixmap(QIcon(":/assets/air-scattering.svg").pixmap(48, 48));
    emptyLayout->addWidget(icon, 0, Qt::AlignHCenter);
    m_hint = note();
    m_hint->setAlignment(Qt::AlignCenter);
    m_hint->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_hint->setMinimumHeight(3 * m_hint->fontMetrics().height() + 16);
    m_hint->setObjectName("AirGuidance");
    emptyLayout->addWidget(m_hint);
    m_setup = WorkflowUi::button("sliders-horizontal", tr("前往谱学设置"), UiTheme::Tone::Ready);
    m_setup->setObjectName("AirSetupMeasurement");
    connect(m_setup, &QPushButton::clicked, m_inputs, &QPushButton::click);
    emptyLayout->addWidget(m_setup, 0, Qt::AlignHCenter);
    emptyLayout->addStretch(3);
    m_views->addWidget(m_empty);
    m_views->addWidget(m_plot);
    m_regions = new QFrame;
    m_regions->setObjectName("AirReferenceView");
    auto *images = new QGridLayout(m_regions);
    m_caption = new QLabel;
    m_caption->setProperty("sectionTitle", true);
    images->addWidget(m_caption, 0, 0, 1, 2);
    m_counts = new AirRegionImage;
    m_overlay = new AirRegionImage;
    images->addWidget(m_counts, 1, 0);
    images->addWidget(m_overlay, 1, 1);
    images->setRowStretch(1, 1);
    images->setColumnStretch(0, 1);
    images->setColumnStretch(1, 1);
    images->addWidget(note(tr("扫描积分图 · 对数显示")), 2, 0);
    images->addWidget(note(tr("橙色为积分区，青色为暗区参照")), 2, 1);
    images->addWidget(note(tr("若青色区域覆盖其他光斑或亮尾，请调整保护间距与参照带宽，再重新提取。")), 3, 0, 1, 2);
    m_views->addWidget(m_regions);
    view->addWidget(m_views, 1);
    m_status = note();
    m_status->setObjectName("AirStatus");
    view->addWidget(m_status);
    body->addWidget(right);
    body->setStretchFactor(0, 0);
    body->setStretchFactor(1, 1);
    body->setSizes({300, 860});

    auto *footer = new QHBoxLayout;
    m_message = note();
    m_message->setObjectName("AirMessage");
    footer->addWidget(m_message, 2);
    m_cursor = new QLabel;
    m_cursor->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_cursor->setProperty("muted", true);
    footer->addWidget(m_cursor, 1);
    connect(m_plot, &SpectrumPlot::cursorChanged, m_cursor, &QLabel::setText);
    m_progress = new QProgressBar;
    m_progress->setObjectName("AirProgress");
    m_progress->setRange(0, 100);
    m_progress->setMaximumWidth(210);
    footer->addWidget(m_progress);
    root->addLayout(footer);
    connect(m_mode, &QComboBox::currentIndexChanged, this, &AirBackgroundPanel::updateMode);
    connect(m_mode, &QComboBox::currentIndexChanged, this, &AirBackgroundPanel::changed);
    updateMode();
    resetPreview();
}

AirSettings AirBackgroundPanel::settings() const {
    AirSettings s;
    s.mode = AirMode(m_mode->currentIndex());
    s.gap = m_gap->value();
    s.width = m_width->value();
    s.rank = m_rank->value();
    s.scale = m_scale->value();
    s.blankFile = m_blank->text().trimmed();
    return s;
}

QMap<QString, QWidget *> AirBackgroundPanel::fields() const {
    return {{"air_mode", m_mode}, {"air_guard_px", m_gap}, {"air_width_px", m_width},
            {"air_rank", m_rank}, {"air_scale", m_scale},  {"air_blank_file", m_blank}};
}

QJsonObject AirBackgroundPanel::defaults() {
    const AirSettings s;
    return {{"air_mode", int(s.mode)}, {"air_guard_px", s.gap}, {"air_width_px", s.width},
            {"air_rank", s.rank},      {"air_scale", s.scale},  {"air_blank_file", s.blankFile}};
}

void AirBackgroundPanel::setContext(const Context &context) {
    m_state = context;
    m_measurement->setCurrentIndex(context.measurement);
    m_measurement->setToolTip(m_measurement->currentText());
    m_measurement->setEnabled(!context.busy && !context.editing && m_measurement->count() > 0);
    m_context->setText(context.measurement < 0 ? QString()
                                               : tr("已选 %1 个扫描 · 有效 ROI %2 / 75").arg(context.scans).arg(context.rois));
    m_context->setToolTip(tr("弹性参考 %1").arg(QDir::toNativeSeparators(context.reference)));
    updateActions();
}

void AirBackgroundPanel::setProgress(int value) {
    m_progress->setValue(value);
}

void AirBackgroundPanel::showMessage(const QString &text, bool error) {
    UiTheme::setStatus(m_message, text, error ? UiTheme::Tone::Error : UiTheme::Tone::Neutral);
}

void AirBackgroundPanel::updateMode() {
    const auto mode = settings().mode;
    m_localFields->setVisible(mode == AirMode::DarkNmf);
    m_preview->setVisible(mode == AirMode::DarkNmf);
    m_blankFields->setVisible(mode == AirMode::Blank);
    m_scaleFields->setVisible(mode != AirMode::Off);
    if (mode == AirMode::DarkNmf)
        m_help->setText(tr("估计光斑周围的弥散本底。与光斑重合的空气信号需要独立空白。"));
    else if (mode == AirMode::Blank)
        m_help->setText(tr("使用相同掩膜和归一化方式，按入射能量对齐。请核实气路、曝光与样品透射差异。"));
    else
        m_help->setText(tr("保留未扣除空气散射的扫描谱。可选暗区估计或独立空白扫描。"));
    updateActions();
}

void AirBackgroundPanel::updateActions() {
    const bool idle = !m_state.busy && !m_state.editing;
    const bool setup = m_state.next == Step::Inputs && !m_state.extracted;
    const bool blankMissing = settings().mode == AirMode::Blank && m_blank->text().trimmed().isEmpty();
    m_sidebar->setVisible(m_state.measurement >= 0 || m_state.cancellable);
    m_setup->setVisible(setup && !m_state.busy);
    m_inputs->setVisible(!setup);
    m_selectors->setVisible(m_state.measurement >= 0);
    m_settings->setEnabled(idle && m_state.measurement >= 0);
    m_selectors->setEnabled(idle && m_state.extracted);
    m_progress->setVisible(m_state.cancellable);
    m_cancel->setVisible(m_state.cancellable);
    m_apply->setVisible(!m_state.cancellable && m_state.next != Step::Inputs);
    m_apply->setEnabled(!m_state.busy && (m_state.next != Step::Extraction || !blankMissing));
    m_next->setVisible(!setup);
    m_next->setEnabled(idle && m_state.extracted);
    switch (m_state.next) {
    case Step::Inputs:
        m_hint->setText(m_state.editing ? tr("请先在谱学中完成当前编辑。")
                        : m_state.measurement < 0 ? tr("先在谱学中添加测量，选择弹性参考、ROI 和样品扫描。")
                        : tr("请在谱学中检查弹性参考、ROI 和勾选的样品扫描。"));
        break;
    case Step::Masks:
        m_apply->setText(tr("检查像素掩膜"));
        m_hint->setText(tr("像素掩膜已修改。请先在谱学中完成掩膜计算。"));
        break;
    case Step::Calibration:
        m_apply->setText(tr("计算弹性峰"));
        m_hint->setText(tr("先完成弹性标定，再按当前设置提取扫描谱。"));
        break;
    case Step::Extraction:
        m_apply->setText(settings().enabled() ? tr("提取并扣除") : tr("提取未扣谱"));
        m_hint->setText(blankMissing ? tr("请先选择与样品扫描匹配的独立空白文件。")
                        : settings().enabled() ? tr("点击「提取并扣除」查看扣前、空气本底和扣后谱。")
                                               : tr("选择扣除方法，或点击「提取未扣谱」查看原始积分结果。"));
        break;
    }
    if (m_state.busy)
        m_hint->setText(tr("正在处理当前测量…"));
}

void AirBackgroundPanel::resetPreview() {
    m_preview->setChecked(false);
    m_preview->setEnabled(false);
    m_status->setToolTip({});
    m_status->clear();
    m_status->hide();
    m_cursor->clear();
    m_message->clear();
    m_counts->setImage({});
    m_overlay->setImage({});
    m_caption->clear();
    m_plot->setCurves({}, {});
    m_views->setCurrentWidget(m_empty);
}

void AirBackgroundPanel::showReferences(bool visible) {
    m_views->setCurrentWidget(visible ? m_regions : static_cast<QWidget *>(m_plot));
    m_preview->setText(visible ? tr("返回谱线") : tr("查看参照区"));
    m_cursor->clear();
}

void AirBackgroundPanel::showScan(const SpectrumScan &scan, const ElasticCalibration &calibration,
                                  int index, int r, bool filtered, bool normalized, bool omitZeroFirstFrame) {
    using Draw = SpectrumCurve::Draw;
    using Role = SpectrumCurve::Role;
    const bool regions = m_preview->isChecked();
    resetPreview();
    m_scan->setCurrentIndex(index);
    m_scan->setToolTip(QDir::toNativeSeparators(scan.file));
    m_crystal->setCurrentIndex(r);
    if (r < 0 || r >= calibration.adjusted.items().size() || r >= scan.raw.size() || r >= scan.filtered.size())
        return;
    const bool attempted = r < scan.air.size();
    const bool applied = attempted && scan.air.at(r).applied();
    if (attempted) {
        filtered = scan.airFiltered;
        normalized = scan.airNormalized;
    }
    const auto label = calibration.adjusted.items().at(r).label;
    const auto before = applied ? tr("扣前") : attempted ? tr("保留原谱") : tr("未扣除");
    const int first = omitZeroFirstFrame && scan.startsWithZero(r, filtered) ? 1 : 0;
    const auto axis = scan.energyKev.mid(first);
    QVector<SpectrumCurve> curves{{before, axis, scan.uncorrected(r, filtered).mid(first), {}, false,
                                    Draw::Line, Role::Input}};
    if (applied) {
        curves.append({tr("空气本底"), axis, scan.air.at(r).background.mid(first), {}, true, Draw::Line, Role::Fit});
        curves.append({tr("扣后"), axis, scan.intensity(r, filtered).mid(first), {}, false, Draw::Line, Role::Corrected});
    }
    m_plot->setCurves(curves, label + " · " + QFileInfo(scan.file).fileName(), "Energy (keV)",
                      normalized ? "Intensity / |I0|" : "Counts");
    m_views->setCurrentWidget(m_plot);
    if (attempted)
        showEstimate(scan, calibration, r, first);
    else
        m_status->setText(tr("空气散射扣除已关闭，显示当前积分谱。"));
    m_status->show();
    if (regions && m_preview->isEnabled())
        m_preview->setChecked(true);
}

void AirBackgroundPanel::showEstimate(const SpectrumScan &scan, const ElasticCalibration &calibration,
                                      int r, int firstFrame) {
    const auto &estimate = scan.air.at(r);
    const auto &roi = calibration.adjusted.items().at(r);
    if (!estimate.applied()) {
        m_status->setText(roi.label + tr(" · 未扣除 · ") +
                          (estimate.skipped.isEmpty() ? tr("无有效积分区域") : estimate.skipped));
        return;
    }
    const auto net = scan.intensity(r, scan.airFiltered).mid(firstFrame);
    const auto negatives = std::count_if(net.cbegin(), net.cend(), [](double y) { return y < 0.; });
    auto note = tr("扣后负值 %1 / %2 点").arg(negatives).arg(net.size());
    if (std::accumulate(net.cbegin(), net.cend(), 0.) < 0.)
        note += tr(" · 均值为负，请核对本底");
    if (scan.airSettings.mode == AirMode::Blank) {
        const auto module = roi.label.section('-', 0, 0);
        if (!scan.blankChecks["angle_difference_deg"].toObject()[module].isDouble())
            note += tr(" · 缺少角度记录，请人工核对");
        m_status->setText(
            tr("实测空白 · %1 · %2").arg(QFileInfo(scan.airSettings.blankFile).fileName(), note));
        return;
    }

    const auto &signal = (scan.airFiltered ? calibration.filteredPixels : calibration.pixels).at(r);
    auto message = tr("积分 %1 像素 · 参照 %2 像素 · NMF %3 组分 · 拟合相对残差 %4% · %5")
                       .arg(signal.size())
                       .arg(estimate.referenceSize())
                       .arg(estimate.components)
                       .arg(estimate.residual * 100., 0, 'f', 1)
                       .arg(note);
    if (estimate.components < scan.airSettings.rank)
        message += tr(" · 已降低组分数");
    m_status->setText(message);
    m_status->setToolTip(tr("残差为暗区计数矩阵的相对重构误差，不能用它判断空气扣除率。"));

    const int detector = r < 60 ? 0 : 1;
    if (detector >= scan.images.size() || estimate.patches.isEmpty())
        return;
    const auto &image = scan.images.at(detector);
    const int width = image.width;
    if (width <= 0 || image.height <= 0 || image.values.size() != qsizetype(width) * image.height)
        return;
    auto position = [width](int p) { return QPoint(p % width, p / width); };
    QRect bounds;
    for (int p : signal)
        bounds |= QRect(position(p), QSize(1, 1));
    for (const auto &patch : estimate.patches)
        for (int p : patch.pixels)
            bounds |= QRect(position(p), QSize(1, 1));
    bounds = bounds.adjusted(-4, -4, 4, 4).intersected(QRect(0, 0, width, image.height));
    if (bounds.isEmpty())
        return;
    QImage counts(bounds.size(), QImage::Format_RGB32);
    // A shared log display range makes low counts visible next to a focused spot.
    double maximum = 0.;
    for (int y = bounds.top(); y <= bounds.bottom(); ++y)
        for (int x = bounds.left(); x <= bounds.right(); ++x)
            maximum = std::max(maximum, image.values.at(y * width + x));
    for (int y = 0; y < bounds.height(); ++y)
        for (int x = 0; x < bounds.width(); ++x) {
            const double v = image.values.at((y + bounds.top()) * width + x + bounds.left());
            const int gray = maximum > 0.
                                 ? qRound(240. * std::log1p(99. * std::max(0., v) / maximum) / std::log(100.))
                                 : 0;
            counts.setPixel(x, y, qRgb(gray, gray, gray));
        }
    QImage overlay = counts;
    for (int p : signal)
        overlay.setPixel(position(p) - bounds.topLeft(), qRgb(255, 160, 40));
    for (const auto &patch : estimate.patches)
        for (int p : patch.pixels)
            overlay.setPixel(position(p) - bounds.topLeft(), qRgb(0, 179, 198));
    m_counts->setImage(std::move(counts));
    m_overlay->setImage(std::move(overlay));
    m_caption->setText(tr("%1 · %2 · x %3–%4, y %5–%6")
                           .arg(roi.label, r < 60 ? "LAMBDA" : "MINIPIX")
                           .arg(bounds.left())
                           .arg(bounds.right())
                           .arg(bounds.top())
                           .arg(bounds.bottom()));
    m_preview->setEnabled(true);
}
