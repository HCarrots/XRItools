#include "AirImageWorkspace.h"
#include "AirImageView.h"
#include "Save.h"
#include "WorkflowUi.h"
#include <QtConcurrentRun>
#include <algorithm>
#include <limits>
#include <utility>

AirImageWorkspace::AirImageWorkspace(QWidget *parent, AirImage::Method initialMethod, const QString &training)
    : QWidget(parent), m_training(training) {
    setObjectName("AirImageWorkspace");
    setWindowTitle(tr("去空气散射"));
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 6, 8, 6);
    root->setSpacing(6);
    auto *header = new QFrame;
    header->setObjectName("AirToolHeader");
    root->addWidget(header);
    auto *top = new QHBoxLayout(header);
    top->setContentsMargins(9, 5, 8, 5);
    top->setSpacing(5);
    auto *heading = new QLabel(windowTitle());
    heading->setProperty("sectionTitle", true);
    top->addWidget(heading);
    top->addSpacing(7);
    m_import = WorkflowUi::button("folder-open", tr("打开扫描"));
    m_import->setObjectName("AirImageBrowse");
    m_import->setToolTip(tr("打开一个或多个 NeXus / HDF5 扫描文件（Ctrl+I）"));
    connect(m_import, &QPushButton::clicked, this, &AirImageWorkspace::importRequested);
    auto *open = new QShortcut(QKeySequence("Ctrl+I"), this);
    open->setContext(Qt::WidgetWithChildrenShortcut);
    connect(open, &QShortcut::activated, m_import, &QPushButton::click);
    top->addWidget(m_import);
    m_previous = WorkflowUi::tool("chevron-left", tr("上一个扫描"));
    m_next = WorkflowUi::tool("chevron-right", tr("下一个扫描"));
    m_previous->setObjectName("AirImagePrevious");
    m_next->setObjectName("AirImageNext");
    top->addWidget(m_previous);
    m_source = new QComboBox;
    m_source->setObjectName("AirImageSource");
    m_source->setAccessibleName(tr("扫描文件"));
    m_source->setPlaceholderText(tr("选择扫描"));
    m_source->setMinimumContentsLength(6);
    m_source->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    top->addWidget(m_source, 1);
    top->addWidget(m_next);
    m_detector = new QComboBox;
    m_detector->setObjectName("AirImageDetector");
    m_detector->setAccessibleName(tr("探测器"));
    m_detector->addItems({"MINIPIX", "LAMBDA"});
    top->addWidget(m_detector);
    m_method = new QComboBox;
    m_method->setObjectName("AirImageMethod");
    m_method->setAccessibleName(tr("本底扣除方法"));
    for (auto method : {AirImage::Method::SumPlane, AirImage::Method::FrameDark,
                        AirImage::Method::FrameRateDark, AirImage::Method::FrameLearned})
        m_method->addItem(AirImageView::methodName(method), AirImageData::methodId(method));
    m_method->setCurrentIndex(m_method->findData(AirImageData::methodId(initialMethod)));
    m_method->setToolTip(tr("局部平面先求和再拟合。暗通道和机器学习逐帧估计并扣除本底，保留负值后叠加。"));
    top->addWidget(m_method);
    top->addSpacing(6);
    m_export = WorkflowUi::button("download", tr("导出结果"));
    m_export->setObjectName("AirImageExport");
    m_export->setToolTip(tr("将原图、本底、未平滑净图和掩膜写入 HDF5，同时保存对照图和光斑坐标。"));
    top->addWidget(m_export);
    connect(m_export, &QPushButton::clicked, this, &AirImageWorkspace::exportImage);

    auto *settings = new QHBoxLayout;
    settings->setContentsMargins(4, 0, 4, 0);
    settings->setSpacing(5);
    root->addLayout(settings);
    m_all = new QCheckBox(tr("全部帧"));
    m_all->setObjectName("AirImageAllFrames");
    m_all->setChecked(true);
    settings->addWidget(m_all);
    const auto spin = [&](const char *id, int minimum, int maximum, int value, const QString &help,
                          int width) {
        auto *input = new QSpinBox;
        input->setObjectName(id);
        input->setRange(minimum, maximum);
        input->setValue(value);
        input->setToolTip(help);
        input->setAccessibleName(help);
        input->setKeyboardTracking(false);
        input->setFixedWidth(width);
        settings->addWidget(input);
        return input;
    };
    m_first = spin("AirImageFirst", 0, std::numeric_limits<int>::max(), 0, tr("首帧编号，从 0 开始"), 81);
    settings->addWidget(new QLabel("–"));
    m_last = spin("AirImageLast", -1, std::numeric_limits<int>::max(), -1, tr("末帧编号，包含该帧"), 81);
    m_last->setSpecialValueText(tr("末帧"));
    settings->addStretch();
    const auto defaults = AirImage::Parameters{};
    m_recipe = new QLabel;
    m_recipe->setObjectName("AirImageRecipe");
    m_recipe->setProperty("muted", true);
    m_recipe->setContentsMargins(0, 0, 18, 0);
    m_recipe->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    settings->addWidget(m_recipe);
    m_radiusLabel = new QLabel(tr("半径 (px)"));
    settings->addWidget(m_radiusLabel);
    m_radius = spin("AirImageRadius", 4, 128, defaults.radius, tr("局部平面拟合窗口的半宽，单位为像素"), 65);
    m_guardLabel = new QLabel(tr("保护 (px)"));
    settings->addWidget(m_guardLabel);
    m_guard = spin("AirImageGuard", 0, 32, defaults.guard, tr("光斑周围额外排除的像素宽度"), 57);
    settings->addWidget(new QLabel(tr("光斑阈值")));
    m_threshold = new QDoubleSpinBox;
    m_threshold->setObjectName("AirImageThreshold");
    m_threshold->setAccessibleName(tr("局部对比度阈值"));
    m_threshold->setDecimals(1);
    m_threshold->setRange(2., 30.);
    m_threshold->setSingleStep(.5);
    m_threshold->setValue(defaults.threshold);
    m_threshold->setKeyboardTracking(false);
    m_threshold->setFixedWidth(73);
    settings->addWidget(m_threshold);
    settings->addStretch();
    m_run = WorkflowUi::button("play", tr("估计并扣除"), UiTheme::Tone::Ready);
    m_run->setObjectName("AirImageRun");
    settings->addWidget(m_run);
    m_cancel = WorkflowUi::button("square", tr("取消"), UiTheme::Tone::Stop);
    m_cancel->setObjectName("AirImageCancel");
    settings->addWidget(m_cancel);
    connect(m_run, &QPushButton::clicked, this, &AirImageWorkspace::calculate);
    connect(m_cancel, &QPushButton::clicked, this, &AirImageWorkspace::cancel);

    m_learningRow = new QWidget;
    auto *learning = new QHBoxLayout(m_learningRow);
    learning->setContentsMargins(4, 0, 4, 0);
    m_chooseGrid = WorkflowUi::button("folder-open", tr("训练扫描…"));
    m_chooseGrid->setObjectName("AirImageTraining");
    m_chooseGrid->setToolTip(tr("可选。选择相同探测器几何的移动样品网格扫描，从不同样品位置学习固定条纹。"));
    m_gridName = new QLabel;
    m_gridName->setTextFormat(Qt::PlainText);
    m_gridName->setObjectName("AirImageTrainingName");
    m_gridName->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_clearGrid = new QPushButton(tr("仅用当前扫描"));
    m_clearGrid->setObjectName("AirImageTrainingClear");
    learning->addWidget(m_chooseGrid);
    learning->addWidget(m_gridName, 1);
    learning->addWidget(m_clearGrid);
    root->addWidget(m_learningRow);
    connect(m_chooseGrid, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(
            this, tr("选择移动样品训练扫描"),
            QFileInfo(m_training.isEmpty() ? source() : m_training).absolutePath(),
            tr("扫描文件 (*.nxs *.h5 *.hdf5)"));
        if (!path.isEmpty()) {
            m_training = path;
            emit edited();
            calculate();
        }
    });
    connect(m_clearGrid, &QPushButton::clicked, this, [this] {
        m_training.clear();
        emit edited();
        calculate();
    });

    auto *controls = new QHBoxLayout;
    controls->setContentsMargins(4, 0, 4, 0);
    controls->setSpacing(9);
    root->addLayout(controls);
    m_mode = new QComboBox;
    m_mode->setObjectName("AirImageMode");
    m_mode->setAccessibleName(tr("显示内容"));
    m_mode->addItems(
        {tr("三图对照"), tr("原始求和"), tr("弥散本底"), tr("净计数"), tr("光斑增强"), tr("拟合区域")});
    controls->addWidget(m_mode);
    m_enhance = new QCheckBox(tr("增强预览"));
    m_enhance->setObjectName("AirImageEnhanced");
    m_enhance->setChecked(true);
    m_enhance->setToolTip(tr("切换第三幅图。关闭增强后显示带负值的原始净计数。"));
    controls->addWidget(m_enhance);
    m_markers = new QCheckBox(tr("标出候选"));
    m_markers->setObjectName("AirImageMarkers");
    m_markers->setToolTip(tr("编号对应当前扫描的 candidates.csv 排名，仅标示候选光斑，不更改 ROI。"));
    controls->addWidget(m_markers);
    m_reset = WorkflowUi::tool("rotate-ccw", tr("恢复全图（双击）"));
    m_reset->setObjectName("AirImageReset");
    controls->addWidget(m_reset);
    m_summary = new QLabel;
    m_summary->setObjectName("AirImageSummary");
    m_summary->setAlignment(Qt::AlignVCenter | Qt::AlignRight);
    m_summary->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    controls->addWidget(m_summary, 1);

    m_stack = new QStackedWidget;
    root->addWidget(m_stack, 1);
    auto *empty = new QFrame;
    empty->setObjectName("AirEmpty");
    auto *center = new QVBoxLayout(empty);
    center->addStretch(2);
    auto *icon = new QLabel;
    icon->setPixmap(QIcon(":/assets/air-scattering.svg").pixmap(54, 54));
    center->addWidget(icon, 0, Qt::AlignHCenter);
    m_message = new QLabel;
    m_message->setObjectName("AirImageMessage");
    m_message->setProperty("sectionTitle", true);
    m_message->setTextFormat(Qt::PlainText);
    m_message->setAlignment(Qt::AlignCenter);
    m_message->setWordWrap(true);
    m_message->setTextInteractionFlags(Qt::TextSelectableByMouse);
    center->addWidget(m_message);
    m_hint = new QLabel(
        tr("直接读取探测器图像。可在每帧内扣除后叠加，也可先叠加再拟合。无需 ROI、弹性标定或 I0。"));
    m_hint->setProperty("muted", true);
    m_hint->setAlignment(Qt::AlignCenter);
    m_hint->setWordWrap(true);
    center->addWidget(m_hint);
    m_progress = new QProgressBar;
    m_progress->setMaximumWidth(350);
    m_progress->setMinimumWidth(250);
    center->addWidget(m_progress, 0, Qt::AlignCenter);
    center->addStretch(3);
    m_stack->addWidget(empty);
    m_view = new AirImageView;
    m_stack->addWidget(m_view);
    m_footer = new QLabel;
    m_footer->setTextFormat(Qt::PlainText);
    m_footer->setObjectName("AirImageFooter");
    m_footer->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_footer->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_footer->setProperty("muted", true);
    root->addWidget(m_footer);
    connect(m_view, &AirImageView::inspected, this, &AirImageWorkspace::updateFooter);
    connect(m_reset, &QToolButton::clicked, m_view, &AirImageView::resetView);
    connect(m_mode, &QComboBox::currentIndexChanged, m_view, &AirImageView::setMode);
    connect(m_enhance, &QCheckBox::toggled, m_view, &AirImageView::setEnhanced);
    connect(m_markers, &QCheckBox::toggled, m_view, &AirImageView::setMarkers);
    const auto displayChanged = [this] {
        if (!m_configuring) {
            refresh();
            emit edited();
        }
    };
    connect(m_mode, &QComboBox::currentIndexChanged, this, displayChanged);
    connect(m_enhance, &QCheckBox::toggled, this, displayChanged);
    connect(m_markers, &QCheckBox::toggled, this, displayChanged);
    connect(m_previous, &QToolButton::clicked, this,
            [this] { m_source->setCurrentIndex(m_source->currentIndex() - 1); });
    connect(m_next, &QToolButton::clicked, this,
            [this] { m_source->setCurrentIndex(m_source->currentIndex() + 1); });
    const auto changed = [this] {
        if (!m_configuring) {
            emit edited();
            calculate();
        }
    };
    connect(m_source, &QComboBox::currentIndexChanged, this, changed);
    connect(m_detector, &QComboBox::currentIndexChanged, this, changed);
    connect(m_method, &QComboBox::currentIndexChanged, this, changed);
    connect(m_all, &QCheckBox::toggled, this, &AirImageWorkspace::markChanged);
    for (auto *edit : {m_first, m_last, m_radius, m_guard})
        connect(edit, &QSpinBox::valueChanged, this, &AirImageWorkspace::markChanged);
    connect(m_threshold, &QDoubleSpinBox::valueChanged, this, &AirImageWorkspace::markChanged);
    connect(&m_watcher, &QFutureWatcher<Job>::finished, this, &AirImageWorkspace::finish);
    m_timer = new QTimer(this);
    m_timer->setInterval(80);
    connect(m_timer, &QTimer::timeout, this, [this] {
        if (m_stop.load())
            return;
        const int n = m_percent.load();
        if (n >= 100) {
            m_progress->setRange(0, 0);
            message(parameters().method == AirImage::Method::SumPlane ? tr("正在保护光斑并拟合二维本底…")
                                                                      : tr("正在生成叠加图和候选光斑…"));
        } else {
            m_progress->setValue(n);
        }
    });
    message(tr("打开扫描文件，查看全场光斑"));
    refresh();
}

AirImageWorkspace::~AirImageWorkspace() {
    m_stop.store(true);
    m_watcher.waitForFinished();
}

QString AirImageWorkspace::source() const {
    return m_source->currentData().toString();
}

AirImage::Parameters AirImageWorkspace::parameters() const {
    return {m_radius->value(), m_guard->value(), m_threshold->value(),
            static_cast<AirImage::Method>(m_method->currentIndex())};
}

FrameRange AirImageWorkspace::range() const {
    return m_all->isChecked() ? FrameRange{} : FrameRange{m_first->value(), m_last->value()};
}

void AirImageWorkspace::setRange(FrameRange frames) {
    m_all->setChecked(frames.first == 0 && frames.last == -1);
    m_first->setValue(frames.first);
    m_last->setValue(frames.last);
}

void AirImageWorkspace::setSources(const QStringList &files, const QString &preferred,
                                   const QString &detector, std::optional<FrameRange> frames) {
    const auto previous = source();
    const auto selected = files.contains(preferred)  ? preferred
                          : files.contains(previous) ? previous
                                                     : files.value(0);
    const auto before = range();
    const bool change = selected != previous ||
                        (!detector.isEmpty() && detector != m_detector->currentText()) ||
                        (frames && (frames->first != before.first || frames->last != before.last));
    if (m_busy && (change || m_queued)) {
        m_queued = [this, files, preferred, detector, frames] {
            setSources(files, preferred, detector, frames);
            if (!m_busy && !m_frame && !source().isEmpty())
                calculate();
        };
        cancel();
        return;
    }
    {
        QScopedValueRollback<bool> configuring(m_configuring, true);
        m_source->clear();
        for (const auto &file : files) {
            m_source->addItem(QFileInfo(file).fileName(), file);
            m_source->setItemData(m_source->count() - 1, QDir::toNativeSeparators(file), Qt::ToolTipRole);
        }
        m_source->setCurrentIndex(m_source->findData(selected));
        if (!detector.isEmpty())
            m_detector->setCurrentText(detector);
        if (frames)
            setRange(*frames);
    }
    if (change && !m_configuring)
        calculate();
    else
        refresh();
}

QJsonObject AirImageWorkspace::state() const {
    QJsonArray files;
    for (int i = 0; i < m_source->count(); ++i)
        files.append(QJsonObject{{"path", m_source->itemData(i).toString()}});
    const auto p = parameters();
    QJsonObject saved{{"files", files},
                      {"source_path", source()},
                      {"detector", m_detector->currentText()},
                      {"method", m_method->currentData().toString()},
                      {"all_frames", m_all->isChecked()},
                      {"first", m_first->value()},
                      {"last", m_last->value()},
                      {"radius", p.radius},
                      {"guard", p.guard},
                      {"threshold", p.threshold},
                      {"view", m_mode->currentIndex()},
                      {"enhanced", m_enhance->isChecked()},
                      {"markers", m_markers->isChecked()}};
    if (!m_training.isEmpty())
        saved["training"] = QJsonObject{{"source_path", m_training}};
    return saved;
}

void AirImageWorkspace::restoreState(const QJsonObject &saved, const QStringList &files) {
    {
        QScopedValueRollback<bool> configuring(m_configuring, true);
        QStringList scans = files;
        for (const auto &item : saved["files"].toArray()) {
            const auto path = item.toObject()["path"].toString();
            if (!path.isEmpty() && !scans.contains(path))
                scans.append(path);
        }
        const auto path = saved["source_path"].toString();
        if (!path.isEmpty() && !scans.contains(path))
            scans.append(path);
        setSources(scans, path, saved["detector"].toString("MINIPIX"));
        const auto p = AirImage::Parameters{};
        m_training = saved["training"].toObject()["source_path"].toString();
        m_method->setCurrentIndex(std::max(0, m_method->findData(saved["method"].toString())));
        m_all->setChecked(saved["all_frames"].toBool(true));
        m_first->setValue(saved["first"].toInt());
        m_last->setValue(saved["last"].toInt(-1));
        m_radius->setValue(saved["radius"].toInt(p.radius));
        m_guard->setValue(saved["guard"].toInt(p.guard));
        m_threshold->setValue(saved["threshold"].toDouble(p.threshold));
        m_mode->setCurrentIndex(std::clamp(saved["view"].toInt(), 0, m_mode->count() - 1));
        m_enhance->setChecked(saved["enhanced"].toBool(true));
        m_markers->setChecked(saved["markers"].toBool());
    }
    calculate();
    m_replaying = m_busy;
}

void AirImageWorkspace::message(const QString &text, bool error) {
    UiTheme::setStatus(m_message, text, error ? UiTheme::Tone::Error : UiTheme::Tone::Neutral);
    m_message->setToolTip(m_message->text());
}

void AirImageWorkspace::updateFooter(const QString &values) {
    const auto mode = m_mode->currentIndex();
    QString footer = values;
    if (footer.isEmpty()) {
        if (!m_frame)
            footer = tr("估计的是图像中缓慢变化的弥散本底，不能单独确定空气散射的贡献。");
        else if (mode == AirImageView::Mask)
            footer = m_frame->field.frames.empty() || m_frame->learning
                         ? tr("蓝色参与拟合，橙色保护光斑，红色标示异常像素。")
                         : tr("红色为叠加图中的异常像素。单帧的零计数参与暗通道计算。");
        else if (m_frame->learning) {
            const auto &info = *m_frame->learning;
            footer = tr("保护 %1 个局部峰，半径 %2 px。净计数保留负值，估计本底可能包含样品信号。")
                         .arg(info.protectedPeaks)
                         .arg(info.radius);
            if (info.clippedReadings)
                footer += tr("  疑似截顶 %1 次，未恢复峰高。").arg(info.clippedReadings);
            if (info.interpolationFrames)
                footer += tr("  %1 帧训练像素不足，使用方向插值。").arg(info.interpolationFrames);
            if (info.netFrames.empty())
                footer += tr("  大扫描仅导出求和图、模型和逐帧统计。");
        } else if (m_frame->unchanged())
            footer = m_frame->parameters.method == AirImage::Method::FrameDark
                         ? tr("每帧的暗通道均为零，未扣除本底。可切换到「逐帧 · 暗通道（低计数）」。")
                         : tr("局部平均后每帧的暗通道仍为零，未扣除本底。可试用先叠加再拟合。");
        else if (!m_frame->field.frames.empty())
            footer = tr("每帧独立扣除后叠加，保留负值。%1 帧暗通道全零，原样累加。弥散本底可能包含样品信号。")
                         .arg(m_frame->flatFrames());
        else if (mode == AirImageView::Enhanced || (mode == AirImageView::Compare && m_enhance->isChecked()))
            footer = tr(
                "滚轮缩放 · 拖动平移 · 双击复位    增强仅供预览，净计数保留负值。弥散本底可能包含样品信号。");
        else
            footer = tr("滚轮缩放 · 拖动平移 · 双击复位    原图与本底采用线性色标，净图采用 asinh "
                        "色标，灰点为异常像素。");
    }
    m_footer->setText(footer);
    m_footer->setToolTip(footer);
}

void AirImageWorkspace::refresh() {
    const bool have = !source().isEmpty(), ready = bool(m_frame);
    m_source->setEnabled(!m_busy && have);
    m_source->setToolTip(QDir::toNativeSeparators(source()));
    m_previous->setEnabled(!m_busy && m_source->currentIndex() > 0);
    m_next->setEnabled(!m_busy && m_source->currentIndex() + 1 < m_source->count());
    m_detector->setEnabled(!m_busy);
    m_method->setEnabled(!m_busy);
    const auto method = parameters().method;
    const bool plane = method == AirImage::Method::SumPlane;
    const bool ml = method == AirImage::Method::FrameLearned;
    m_learningRow->setVisible(ml);
    m_learningRow->setEnabled(!m_busy);
    m_clearGrid->setVisible(!m_training.isEmpty());
    QString training = m_training.isEmpty() ? tr("当前扫描自监督学习。可选同一几何下的移动样品扫描。")
                                            : QFileInfo(m_training).fileName();
    if (ready && m_frame->library) {
        const auto &info = *m_frame->learning;
        training += tr("  ·  %1 个位置  ·  %2 / %3 帧采用训练扫描")
                        .arg(m_frame->library->positions)
                        .arg(info.matchedFrames)
                        .arg(m_frame->raw.summedFrames);
        if (info.matchedFrames == 0)
            training += tr("  ·  无匹配，仅用当前扫描");
    }
    m_gridName->setText(training);
    m_gridName->setToolTip(m_training.isEmpty() ? m_chooseGrid->toolTip()
                                                : training + "\n" + QDir::toNativeSeparators(m_training));
    m_radiusLabel->setVisible(plane);
    m_radius->setVisible(plane);
    m_guardLabel->setVisible(plane || ml);
    m_guardLabel->setText(ml ? tr("保护扩展 (px)") : tr("保护 (px)"));
    m_guard->setVisible(plane || ml);
    m_guard->setToolTip(ml ? tr("在 4 像素基础半径上增加保护宽度。亮斑中心及保护区不参与回归。")
                           : tr("光斑周围额外排除的像素宽度"));
    m_recipe->setVisible(!plane && !ml);
    const bool rate = method == AirImage::Method::FrameRateDark;
    m_recipe->setText(rate ? tr("9×9 均值 · 15×15 暗通道 · 偏差校正")
                           : tr("15×15 暗通道 · ω = 0.95 · 引导半径 20 px"));
    m_recipe->setToolTip(rate ? tr("仅对本底估计使用帧内局部均值和分块偏差校正。扣除时使用原始像素。")
                              : tr("按何恺明等的暗通道先验估计加性分量。只在单独导出的恢复图中除以透射率。"));
    m_threshold->setToolTip(plane || ml ? tr("局部对比度阈值，越高越保守。它同时影响光斑保护和候选标记。")
                                        : tr("只控制叠加后的候选标记，不改变逐帧本底。"));
    m_mode->setItemText(AirImageView::Mask, plane || ml ? tr("拟合区域") : tr("异常像素"));
    m_mode->setItemText(AirImageView::Enhanced, ml ? tr("定位增强") : tr("光斑增强"));
    m_mode->setItemText(AirImageView::Background, ml ? tr("估计本底") : tr("弥散本底"));
    m_enhance->setToolTip(ml ? tr("定位增强突出紧凑光斑，可能压低弱信号。关闭后查看带符号的积分用净图。")
                             : tr("切换第三幅图。关闭增强后显示带负值的原始净计数。"));
    m_import->setEnabled(!m_busy);
    m_all->setEnabled(!m_busy);
    m_first->setEnabled(!m_busy && !m_all->isChecked());
    m_last->setEnabled(!m_busy && !m_all->isChecked());
    m_radius->setEnabled(!m_busy);
    m_guard->setEnabled(!m_busy);
    m_threshold->setEnabled(!m_busy);
    m_run->setEnabled(have && !m_busy);
    m_run->setVisible(!m_busy);
    m_cancel->setVisible(m_busy);
    m_cancel->setEnabled(m_busy && !m_stop.load());
    m_export->setEnabled(ready);
    m_enhance->setEnabled(ready && m_mode->currentIndex() == AirImageView::Compare);
    m_enhance->setVisible(!ready || !m_frame->unchanged());
    m_view->setEnhanced(m_enhance->isChecked() && (!ready || !m_frame->unchanged()));
    m_markers->setEnabled(ready);
    m_mode->setEnabled(ready);
    m_reset->setEnabled(ready);
    m_progress->setVisible(m_busy);
    m_hint->setVisible(!m_busy && !have);
    m_stack->setCurrentIndex(ready ? 1 : 0);
    QString summary;
    if (m_frame) {
        const auto &f = m_frame->field;
        summary = tr("%1 × %2  ·  %3 帧  ·  %4 个候选光斑  ·  %5 个异常像素")
                      .arg(f.width)
                      .arg(f.height)
                      .arg(m_frame->raw.summedFrames)
                      .arg(f.spots.size())
                      .arg(f.invalidCount);
        if (f.fallbackCount)
            summary += tr("  ·  %1 处扩大窗口").arg(f.fallbackCount);
        if (m_frame->unchanged())
            summary = tr("暗通道全零 · 净计数与原图相同");
        const auto details = plane || ml ? tr("帧 %1–%2。拟合时共排除 %3 个像素。")
                                         : tr("帧 %1–%2。%3 帧暗通道全零，原样累加。");
        m_summary->setToolTip(summary + "\n" +
                              details.arg(m_frame->first())
                                  .arg(m_frame->last())
                                  .arg(plane || ml ? f.excludedCount : m_frame->flatFrames()));
    } else {
        m_summary->setToolTip({});
    }
    m_summary->setText(summary);
    updateFooter();
}

void AirImageWorkspace::markChanged() {
    if (m_configuring)
        return;
    m_frame.reset();
    m_view->setFrame({});
    message(source().isEmpty() ? tr("打开扫描文件，查看全场光斑")
                               : tr("参数已更改，点击「估计并扣除」重新计算。"));
    refresh();
    emit edited();
}

void AirImageWorkspace::calculate() {
    if (m_busy)
        return;
    const auto file = source(), detector = m_detector->currentText();
    const auto frames = range();
    const auto settings = parameters();
    m_frame.reset();
    m_view->setFrame({});
    if (file.isEmpty() || (frames.last >= 0 && frames.first > frames.last) || !QFileInfo(file).isFile()) {
        if (file.isEmpty())
            message(tr("打开扫描文件，查看全场光斑"));
        else if (!QFileInfo(file).isFile())
            message(tr("找不到扫描文件，请重新打开。\n%1").arg(QDir::toNativeSeparators(file)), true);
        else
            message(tr("首帧不能大于末帧。"), true);
        refresh();
        return;
    }
    m_busy = true;
    m_stop.store(false);
    m_percent.store(0);
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    message((settings.method == AirImage::Method::FrameLearned ? tr("正在保护 %1 光斑，学习条纹并逐帧扣除…")
             : settings.method == AirImage::Method::SumPlane   ? tr("正在读取并累加 %1 探测器帧…")
                                                               : tr("正在对 %1 逐帧扣除本底并叠加…"))
                .arg(detector));
    m_timer->start();
    refresh();
    m_watcher.setFuture(QtConcurrent::run([file, detector, frames, settings, training = m_training, this] {
        Job result;
        try {
            result.frame = AirImageData::read(file, detector, frames, settings, m_stop, &m_percent, training);
        } catch (const std::exception &e) {
            result.error = QString::fromUtf8(e.what());
        }
        return result;
    }));
}

void AirImageWorkspace::cancel() {
    if (!m_busy)
        return;
    m_stop.store(true);
    m_cancel->setEnabled(false);
    message(tr("正在取消…"));
}

void AirImageWorkspace::finish() {
    m_timer->stop();
    m_busy = false;
    const bool replayed = std::exchange(m_replaying, false);
    const auto result = m_watcher.result();
    if (m_queued) {
        auto next = std::exchange(m_queued, {});
        next();
        return;
    }
    if (m_stop.load())
        message(tr("已取消。点击「估计并扣除」可重试。"));
    else if (!result.frame)
        message(tr("无法处理 %1，请检查探测器和帧范围。\n%2").arg(m_detector->currentText(), result.error),
                true);
    else {
        m_frame = result.frame;
        if (m_all->isChecked()) {
            QScopedValueRollback<bool> configuring(m_configuring, true);
            m_first->setValue(0);
            m_last->setValue(m_frame->last());
        }
        m_view->setFrame(m_frame);
        if (!replayed) {
            const auto &p = m_frame->parameters;
            if (m_frame->learning) {
                emit calculated(tr("去空气散射 · %1 · %2 · 帧 %3–%4 · 保护 %5 个峰 · %6 帧采用训练扫描")
                                    .arg(m_method->currentText(), QFileInfo(m_frame->file).fileName())
                                    .arg(m_frame->first())
                                    .arg(m_frame->last())
                                    .arg(m_frame->learning->protectedPeaks)
                                    .arg(m_frame->learning->matchedFrames));
            } else if (p.method != AirImage::Method::SumPlane) {
                emit calculated(tr("%1 · %2 · %3 · 帧 %4–%5 · %6 帧暗通道全零 · %7 个候选光斑")
                                    .arg(m_method->currentText(), QFileInfo(m_frame->file).fileName(),
                                         m_frame->detector())
                                    .arg(m_frame->first())
                                    .arg(m_frame->last())
                                    .arg(m_frame->flatFrames())
                                    .arg(m_frame->field.spots.size()));
            } else
                emit calculated(
                    tr("全场本底 · %1 · %2 · 帧 %3–%4 · 半径 %5 px · 保护 %6 px · 阈值 %7 · %8 个候选光斑")
                        .arg(QFileInfo(m_frame->file).fileName(), m_frame->detector())
                        .arg(m_frame->first())
                        .arg(m_frame->last())
                        .arg(p.radius)
                        .arg(p.guard)
                        .arg(p.threshold)
                        .arg(m_frame->field.spots.size()));
        }
    }
    refresh();
}

void AirImageWorkspace::exportImage() {
    if (!m_frame)
        return;
    const auto frame = m_frame;
    const auto parent =
        SavePaths::manualDirectory(this, tr("选择全场图像结果的保存位置"), SavePaths::outputRoot());
    if (parent.isEmpty())
        return;
    try {
        auto stem = SavePaths::token(QFileInfo(frame->file).completeBaseName(), 72) + "_" +
                    frame->detector() + QString("_%1-%2_air").arg(frame->first()).arg(frame->last());
        if (frame->learning)
            stem += "_ml";
        else if (frame->parameters.method != AirImage::Method::SumPlane)
            stem += frame->parameters.method == AirImage::Method::FrameDark ? "_dcp" : "_dcp_rate";
        const auto dir = SavePaths::newResultDirectory(parent, stem);
        frame->save(dir, AirImageView::report({frame}));
        updateFooter(tr("已导出到 %1").arg(QDir::toNativeSeparators(dir)));
        emit exported(dir);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, tr("导出结果"), QString::fromUtf8(e.what()));
    }
}
