#include "MainWindow.h"
#include "ScientificPlot.h"
#include "WorkflowUi.h"
#include <algorithm>
#include <limits>

void MainWindow::buildFrameBar() {
    // The progress view covers both plot and value table, so that a previous
    // frame cannot be mistaken for a partially accumulated image.
    m_previewStack = new QStackedWidget;
    m_previewStack->addWidget(m_tabs);
    auto busy = new QWidget;
    busy->setObjectName("BrowserSumBusy");
    auto busyLayout = new QVBoxLayout(busy);
    busyLayout->addStretch();
    m_sumMessage = new QLabel;
    m_sumMessage->setAlignment(Qt::AlignCenter);
    m_sumMessage->setTextFormat(Qt::PlainText);
    m_sumMessage->setWordWrap(true);
    busyLayout->addWidget(m_sumMessage);
    m_sumProgress = new QProgressBar;
    m_sumProgress->setObjectName("BrowserSumProgress");
    m_sumProgress->setRange(0, 100);
    m_sumProgress->setAlignment(Qt::AlignCenter);
    m_sumProgress->setMaximumWidth(390);
    m_sumProgress->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto barRow = new QHBoxLayout;
    barRow->addStretch(1);
    barRow->addWidget(m_sumProgress, 3);
    barRow->addStretch(1);
    busyLayout->addLayout(barRow);
    auto stop = WorkflowUi::button("square", tr("取消并返回单帧"), UiTheme::Tone::Stop);
    stop->setObjectName("CancelBrowserSum");
    busyLayout->addWidget(stop, 0, Qt::AlignHCenter);
    busyLayout->addStretch();
    m_previewStack->addWidget(busy);
    m_sumTimer.setInterval(80);
    connect(&m_sumTimer, &QTimer::timeout, this, [this] {
        if (m_readGeneration == m_generation)
            m_sumProgress->setValue(m_sumPercent.load(std::memory_order_relaxed));
    });

    m_frameControls = new QFrame;
    m_frameControls->setObjectName("BrowserFrameBar");
    auto bar = new QHBoxLayout(m_frameControls);
    bar->setContentsMargins(6, 3, 6, 3);
    bar->setSpacing(7);
    m_frameModes = new QWidget;
    auto modes = new QHBoxLayout(m_frameModes);
    modes->setContentsMargins(0, 0, 0, 0);
    modes->setSpacing(2);
    auto group = new QButtonGroup(m_frameModes);
    m_singleMode = new QToolButton;
    m_singleMode->setObjectName("BrowserSingleFrame");
    m_singleMode->setText(tr("单帧"));
    m_singleMode->setToolTip(tr("返回上次查看的单帧。"));
    m_sumMode = new QToolButton;
    m_sumMode->setObjectName("BrowserFrameSum");
    m_sumMode->setText(tr("Σ 帧求和"));
    m_sumMode->setToolTip(tr("沿第 0 维逐像素累加原始计数。默认使用全部帧，也可指定首帧和末帧。"));
    for (auto *button : {m_singleMode, m_sumMode}) {
        button->setCheckable(true);
        group->addButton(button);
        modes->addWidget(button);
    }
    m_singleMode->setChecked(true);
    bar->addWidget(m_frameModes);
    m_scrubber = new QWidget;
    auto frames = new QHBoxLayout(m_scrubber);
    frames->setContentsMargins(0, 0, 0, 0);
    frames->setSpacing(5);
    m_play = new QToolButton;
    m_play->setText(tr("播放"));
    const auto playIcon = WorkflowUi::icon("play");
    const auto pauseIcon = WorkflowUi::icon("pause");
    m_play->setIcon(playIcon);
    m_play->setIconSize(QSize(16, 16));
    m_play->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_play->setCheckable(true);
    UiTheme::setTone(m_play, UiTheme::Tone::Ready);
    frames->addWidget(m_play);
    m_fixedAxis = new QComboBox;
    m_fixedAxis->setObjectName("BrowserFixedDimension");
    m_fixedAxis->setAccessibleName(tr("切片维度"));
    m_fixedAxis->setToolTip(tr("选择滑块控制的维度，其他索引保持不变"));
    frames->addWidget(m_fixedAxis);
    connect(m_fixedAxis, &QComboBox::activated, this, [this](int i) {
        m_frameDimension = m_fixedAxis->itemData(i).toInt();
        buildSliceControls();
    });
    m_previousFrame = WorkflowUi::tool("chevron-left", tr("上一帧") + "  (Alt+←)");
    m_previousFrame->setObjectName("PreviousBrowserFrame");
    frames->addWidget(m_previousFrame);
    m_slider = new QSlider(Qt::Horizontal);
    m_slider->setObjectName("FrameSlider");
    frames->addWidget(m_slider, 1);
    m_nextFrame = WorkflowUi::tool("chevron-right", tr("下一帧") + "  (Alt+→)");
    m_nextFrame->setObjectName("NextBrowserFrame");
    frames->addWidget(m_nextFrame);
    connect(m_previousFrame, &QToolButton::clicked, this, [this] { stepFrame(-1); });
    connect(m_nextFrame, &QToolButton::clicked, this, [this] { stepFrame(1); });
    frames->addWidget(new QLabel(tr("帧")));
    m_frame = new QSpinBox;
    m_frame->setObjectName("FrameIndex");
    m_frame->setMinimumWidth(68);
    m_frame->setKeyboardTracking(false);
    frames->addWidget(m_frame);
    m_frameLimit = new QLabel;
    m_frameLimit->setObjectName("BrowserLastFrame");
    m_frameLimit->setToolTip(tr("最大索引，从 0 开始"));
    frames->addWidget(m_frameLimit);
    bar->addWidget(m_scrubber, 1);

    m_sumBounds = new QWidget;
    auto bounds = new QHBoxLayout(m_sumBounds);
    bounds->setContentsMargins(0, 0, 0, 0);
    bounds->setSpacing(5);
    const auto endpoint = [bounds](const char *name, const QString &label) {
        auto spin = new QSpinBox;
        spin->setObjectName(name);
        spin->setKeyboardTracking(false);
        spin->setAccessibleName(label);
        spin->setToolTip(tr("从第 0 帧开始编号，含首帧和末帧。"));
        spin->setMinimumWidth(62);
        bounds->addWidget(new QLabel(label));
        bounds->addWidget(spin);
        return spin;
    };
    m_sumFirst = endpoint("BrowserSumFirst", tr("首帧"));
    m_sumLast = endpoint("BrowserSumLast", tr("末帧"));
    m_allFrames = new QToolButton;
    m_allFrames->setObjectName("BrowserSumAll");
    m_allFrames->setText(tr("全部帧"));
    m_allFrames->setToolTip(tr("将求和范围恢复为整个扫描。"));
    bounds->addWidget(m_allFrames);
    m_sumCount = new QLabel;
    m_sumCount->setObjectName("BrowserSumCount");
    bounds->addWidget(m_sumCount);
    bounds->addStretch();
    bar->addWidget(m_sumBounds, 1);
    m_sumBounds->hide();
    m_scaleLock = new QCheckBox(tr("固定色标"));
    m_scaleLock->setObjectName("BrowserLockColorScale");
    m_scaleLock->setToolTip(tr("用当前帧的最小值和最大值对比后续帧。超出范围的颜色饱和，原始数值不变。"));
    bar->addWidget(m_scaleLock);
    connect(m_scaleLock, &QCheckBox::toggled, m_plot, &ScientificPlot::setColorScaleLocked);
    m_frameControls->hide();

    connect(stop, &QPushButton::clicked, m_singleMode, &QToolButton::click);
    connect(m_sumMode, &QToolButton::toggled, this, [this] {
        m_play->setChecked(false);
        m_scaleLock->setChecked(false);
        updateFrameMode();
        scheduleRead();
    });
    const auto changeRange = [this](QSpinBox *edited, QSpinBox *other) {
        if (m_sumFirst->value() > m_sumLast->value()) {
            const QSignalBlocker block(other);
            other->setValue(edited->value());
        }
        updateFrameMode();
        if (m_sumMode->isChecked())
            scheduleRead();
    };
    connect(m_sumFirst, &QSpinBox::valueChanged, this, [this, changeRange] { changeRange(m_sumFirst, m_sumLast); });
    connect(m_sumLast, &QSpinBox::valueChanged, this, [this, changeRange] { changeRange(m_sumLast, m_sumFirst); });
    connect(m_allFrames, &QToolButton::clicked, this, [this] { setFrameSum(); });
    connect(m_slider, &QSlider::valueChanged, m_frame, &QSpinBox::setValue);
    connect(m_frame, &QSpinBox::valueChanged, m_slider, &QSlider::setValue);
    connect(m_frame, &QSpinBox::valueChanged, this, [this](int v) {
        if (m_frameDimension >= 0 && !m_sumMode->isChecked()) {
            m_indices[m_frameDimension] = quint64(v);
            updateFrameTools();
            scheduleRead();
        }
    });
    connect(m_play, &QToolButton::toggled, this, [this, playIcon, pauseIcon](bool play) {
        m_play->setText(play ? tr("暂停") : tr("播放"));
        m_play->setIcon(play ? pauseIcon : playIcon);
        UiTheme::setTone(m_play, play ? UiTheme::Tone::Active : UiTheme::Tone::Ready);
        if (play)
            m_playTimer.start();
        else
            m_playTimer.stop();
    });
}

bool MainWindow::supportsFrameSum() const {
    const auto &dims = m_node.dims;
    return m_node.numeric && !m_node.type.startsWith("enum") && dims.size() == 3 && m_frameDimension == 0 &&
           m_yAxis->currentData().toInt() > 0 && m_xAxis->currentData().toInt() > 0 &&
           dims[0] > 0 && dims[0] <= quint64(std::numeric_limits<int>::max()) &&
           dims[1] > 0 && dims[1] <= 4096 && dims[2] > 0 && dims[2] <= 4096;
}

std::optional<FrameRange> MainWindow::currentFrameSum() const {
    if (!m_sumMode->isChecked() || !supportsFrameSum())
        return std::nullopt;
    if (m_sumFirst->value() == 0 && m_sumLast->value() == m_sumLast->maximum())
        return FrameRange{};
    return FrameRange{m_sumFirst->value(), m_sumLast->value()};
}

void MainWindow::configureFrameSum(const std::optional<FrameRange> &range) {
    const QSignalBlocker a(m_sumFirst), b(m_sumLast), c(m_sumMode);
    const bool available = supportsFrameSum();
    const int end = available ? int(m_node.dims[0] - 1) : 0;
    const auto selection = range.value_or(FrameRange{});
    m_sumFirst->setRange(0, end);
    m_sumLast->setRange(0, end);
    m_sumFirst->setValue(selection.first);
    m_sumLast->setValue(selection.last == -1 ? end : selection.last);
    const bool valid = available && range && selection.first >= 0 && selection.first <= end &&
                       (selection.last == -1 || (selection.last >= selection.first && selection.last <= end));
    if (available && range && !valid) {
        m_sumFirst->setValue(0);
        m_sumLast->setValue(end);
        statusBar()->showMessage(tr("所选范围超出当前扫描，已返回单帧。"), 5500);
    }
    (valid ? m_sumMode : m_singleMode)->setChecked(true);
    updateFrameMode();
}

void MainWindow::setFrameSum(FrameRange range) {
    if (m_node.path.isEmpty() && (m_inspecting || !m_pendingPath.isEmpty())) {
        m_deferredSum = range;
        return;
    }
    if (!supportsFrameSum())
        return;
    m_play->setChecked(false);
    if (!m_sumMode->isChecked())
        m_scaleLock->setChecked(false);
    configureFrameSum(range);
    scheduleRead();
}

void MainWindow::updateFrameMode() {
    const bool sum = currentFrameSum().has_value();
    m_frameModes->setVisible(supportsFrameSum());
    m_scrubber->setVisible(!sum);
    m_sumBounds->setVisible(sum);
    m_play->setEnabled(!sum && m_frameDimension >= 0);
    if (sum) {
        m_allFrames->setEnabled(m_sumFirst->value() != 0 || m_sumLast->value() != m_sumLast->maximum());
        m_sumCount->setText(tr("共 %1 帧").arg(m_sumLast->value() - m_sumFirst->value() + 1));
    }
}

QString MainWindow::summedFrameLabel() const {
    if (!m_slice.summedFrames)
        return {};
    const auto first = m_slice.starts[0];
    return tr("第 %1–%2 帧求和 · 共 %3 帧").arg(first).arg(first + m_slice.summedFrames - 1).arg(m_slice.summedFrames);
}
