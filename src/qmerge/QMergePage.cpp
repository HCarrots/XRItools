#include "QMergePage.h"
#include "QMergeView.h"
#include "Save.h"
#include "SpectrumPlot.h"
#include "WorkflowUi.h"
#include <QtWidgets>

namespace {
QLabel *note(const QString &text, bool muted = true) {
    auto *label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    label->setProperty("muted", muted);
    return label;
}
QTableWidget *table(const QString &name, const QStringList &columns) {
    auto *view = new QTableWidget(0, int(columns.size()));
    view->setObjectName(name);
    view->setHorizontalHeaderLabels(columns);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setAlternatingRowColors(true);
    view->setWordWrap(false);
    view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->verticalHeader()->hide();
    view->verticalHeader()->setDefaultSectionSize(28);
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    view->horizontalHeader()->setMinimumSectionSize(40);
    view->horizontalHeader()->setHighlightSections(false);
    view->horizontalHeader()->setStretchLastSection(true);
    WorkflowUi::enableTableCopy(view);
    return view;
}
QDoubleSpinBox *number(const QString &name, double lo, double hi, double value, double step) {
    auto *spin = new QDoubleSpinBox;
    spin->setObjectName(name);
    spin->setDecimals(4);
    spin->setRange(lo, hi);
    spin->setSingleStep(step);
    spin->setValue(value);
    spin->setKeyboardTracking(false);
    spin->setMinimumWidth(85);
    spin->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    return spin;
}
QComboBox *choice(const QString &name, const QStringList &items) {
    auto *combo = new QComboBox;
    combo->setObjectName(name);
    combo->addItems(items);
    combo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    combo->setMinimumWidth(110);
    return combo;
}
} // namespace

QMergePage::QMergePage(QWidget *parent) : QWidget(parent) {
    setObjectName("QMergeWorkspace");
    setWindowTitle(tr("多角度 q 合并"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 7, 8, 5);
    layout->setSpacing(6);
    m_actions = new QWidget;
    auto *buttons = new QHBoxLayout(m_actions);
    buttons->setContentsMargins(0, 0, 0, 0);
    auto *add = WorkflowUi::button("plus", tr("添加谱文件…"), UiTheme::Tone::Ready);
    add->setObjectName("QMergeAddFiles");
    add->setToolTip(tr("多选逐晶体 HDF5 或文本，也可拖入多个结果目录。"));
    auto *folder = WorkflowUi::button("folder-open", tr("添加目录…"));
    folder->setObjectName("QMergeAddDirectory");
    m_project = WorkflowUi::button("layers", tr("项目结果"));
    m_project->setObjectName("QMergeProject");
    m_project->setMenu(new QMenu(m_project));
    m_project->setEnabled(false);
    m_project->setToolTip(tr("从当前样品已导出的谱学结果中选择。"));
    m_reload = WorkflowUi::button("rotate-ccw", tr("重新载入"));
    m_reload->setObjectName("QMergeReload");
    for (auto *button : {add, folder, m_project, m_reload})
        buttons->addWidget(button);
    buttons->addStretch();
    m_compare = WorkflowUi::button("chart-line", tr("加入数据比较"));
    m_compare->setObjectName("QMergeCompare");
    m_export = WorkflowUi::button("download", tr("导出结果"), UiTheme::Tone::Active);
    m_export->setObjectName("QMergeExport");
    buttons->addWidget(m_compare);
    buttons->addWidget(m_export);
    layout->addWidget(m_actions);
    m_controls = buildControls();
    auto *preview = buildPreview();
    auto *splitter = WorkflowUi::analysisSplit("QMergeSplit", m_controls, preview);
    splitter->setSizes({327, 880});
    layout->addWidget(splitter, 1);
    auto *footer = new QHBoxLayout;
    m_status = note({}, false);
    m_status->setObjectName("QMergeStatus");
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    footer->addWidget(m_status, 1);
    m_progress = new QProgressBar;
    m_progress->setRange(0, 0);
    m_progress->setMaximumWidth(150);
    m_cancel = WorkflowUi::button("square", tr("取消"), UiTheme::Tone::Stop);
    m_cancel->setObjectName("QMergeCancel");
    m_openFolder = WorkflowUi::button("folder-open", tr("上次导出目录"));
    m_openFolder->setObjectName("QMergeOpenFolder");
    footer->addWidget(m_progress);
    footer->addWidget(m_cancel);
    footer->addWidget(m_openFolder);
    layout->addLayout(footer);

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(160);
    connect(&m_debounce, &QTimer::timeout, this, &QMergePage::calculate);
    connect(&m_watcher, &QFutureWatcher<Job>::finished, this, &QMergePage::finish);
    connect(add, &QPushButton::clicked, this, &QMergePage::chooseFiles);
    connect(folder, &QPushButton::clicked, this, [this] {
        const auto path = SavePaths::openResultDirectory(this, SavePaths::Workflow::Spectroscopy,
                                                         tr("选择谱学结果目录"), m_directory);
        if (!path.isEmpty())
            addPaths({path});
    });
    connect(m_reload, &QPushButton::clicked, this, [this] {
        for (auto &src : m_sources)
            src.energy.clear();
        calculate();
    });
    connect(m_export, &QPushButton::clicked, this, &QMergePage::chooseExport);
    connect(m_compare, &QPushButton::clicked, this, &QMergePage::compare);
    connect(m_cancel, &QPushButton::clicked, this, [this] { m_stop = true; });
    connect(m_openFolder, &QPushButton::clicked, this, [this] {
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(m_exported)))
            showError(tr("无法打开目录 %1").arg(m_exported));
    });
    const auto shortcut = [&](const QKeySequence &key, QPushButton *button) {
        auto *action = new QShortcut(key, this);
        action->setContext(Qt::WidgetWithChildrenShortcut);
        connect(action, &QShortcut::activated, button, &QPushButton::click);
    };
    shortcut(QKeySequence("Ctrl+I"), add);
    shortcut(QKeySequence("Ctrl+Return"), m_reload);
    shortcut(QKeySequence("Ctrl+Enter"), m_reload);
    shortcut(QKeySequence("Esc"), m_cancel);
    setBusy(false);
    updateResult();
}

QWidget *QMergePage::buildControls() {
    auto *body = new QWidget;
    auto *col = new QVBoxLayout(body);
    col->setContentsMargins(0, 0, 3, 0);
    col->setSpacing(5);
    auto *sources = new QGroupBox(tr("谱仪状态"));
    auto *sourceLayout = new QVBoxLayout(sources);
    m_files = table("QMergeFiles", {tr("状态 / 文件"), tr("晶体"), tr("倍率")});
    sourceLayout->setContentsMargins(8, 6, 8, 8);
    sourceLayout->setSpacing(4);
    m_files->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    m_files->setMinimumHeight(101);
    m_files->setMaximumHeight(230);
    m_files->verticalHeader()->setDefaultSectionSize(33);
    m_files->horizontalHeader()->setStretchLastSection(false);
    m_files->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_files->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    m_files->setTextElideMode(Qt::ElideMiddle);
    m_files->setColumnWidth(2, 88);
    m_files->horizontalHeaderItem(2)->setToolTip(tr("合并前对该状态的每条谱乘以此倍率。"));
    sourceLayout->addWidget(m_files, 1);
    m_sourceInfo = note({});
    m_sourceInfo->setObjectName("QMergeSourceInfo");
    sourceLayout->addWidget(m_sourceInfo);
    auto *commands = new QHBoxLayout;
    m_geometry = WorkflowUi::button("crosshair", tr("关联 q 表…"));
    m_geometry->setObjectName("QMergeGeometry");
    m_geometry->setToolTip(tr("为所选谱关联同角度的 spectrum_rois.txt。"));
    m_autoGeometry = WorkflowUi::button("rotate-ccw", tr("自动"));
    m_autoGeometry->setObjectName("QMergeAutoGeometry");
    m_autoGeometry->setToolTip(tr("取消手动关联，恢复读取谱文件或同目录的 q 表。"));
    m_remove = WorkflowUi::button("square", tr("移除"));
    m_remove->setObjectName("QMergeRemove");
    commands->addWidget(m_geometry);
    commands->addWidget(m_autoGeometry);
    commands->addStretch();
    commands->addWidget(m_remove);
    sourceLayout->addLayout(commands);
    col->addWidget(sources, 1);
    auto *bins = new QGroupBox(tr("q 分箱 (Å⁻¹)"));
    auto *form = new QFormLayout(bins);
    form->setContentsMargins(8, 6, 8, 8);
    form->setVerticalSpacing(4);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_assignment = choice("QMergeAssignment", {tr("晶体平均 q"), tr("逐能量点 q(E)")});
    m_assignment->setToolTip(tr("逐点模式按各晶体的分析器能量和散射角计算，适合宽能区。"));
    form->addRow(tr("分配依据"), m_assignment);
    m_width = number("QMergeWidth", .0001, 100., .25, .05);
    form->addRow(tr("箱宽"), m_width);
    m_auto = new QCheckBox(tr("自动覆盖所选晶体"));
    m_auto->setObjectName("QMergeAutoRange");
    m_auto->setChecked(true);
    m_shiftEdges = new QCheckBox(tr("优化箱界"));
    m_shiftEdges->setObjectName("QMergeShiftEdges");
    m_shiftEdges->setToolTip(tr("自动范围、晶体平均 q 模式下，保持箱宽不变，平移箱界使它尽量远离测得的 q。"));
    auto *rangeMode = new QHBoxLayout;
    rangeMode->addWidget(m_auto);
    rangeMode->addStretch();
    rangeMode->addWidget(m_shiftEdges);
    form->addRow(rangeMode);
    m_lo = number("QMergeMin", 0., 1000., 0., .25);
    m_hi = number("QMergeMax", 0., 1000., 10., .25);
    m_lo->setAccessibleName(tr("q 下限"));
    m_hi->setAccessibleName(tr("q 上限"));
    auto *limits = new QHBoxLayout;
    limits->setSpacing(3);
    limits->addWidget(m_lo);
    limits->addWidget(new QLabel("–"));
    limits->addWidget(m_hi);
    form->addRow(tr("范围"), limits);
    m_fill = new QCheckBox(tr("线性估算短缺口"));
    m_fill->setObjectName("QMergeFill");
    m_fill->setToolTip(tr("只在两侧有实测值且中间没有晶体的能量点插值。估算谱单列保存。"));
    m_gap = new QSpinBox;
    m_gap->setObjectName("QMergeGap");
    m_gap->setRange(1, 4096);
    m_gap->setValue(1);
    m_gap->setKeyboardTracking(false);
    m_gap->setPrefix(tr("最多 "));
    m_gap->setSuffix(tr(" 箱"));
    auto *gapRow = new QHBoxLayout;
    gapRow->addWidget(m_fill);
    gapRow->addStretch();
    gapRow->addWidget(m_gap);
    form->addRow(gapRow);
    col->addWidget(bins);

    auto *intensity = new QGroupBox(tr("强度与能损"));
    auto *ops = new QFormLayout(intensity);
    ops->setContentsMargins(8, 6, 8, 8);
    ops->setVerticalSpacing(4);
    ops->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_signal = choice("QMergeSignal", {tr("自动 · 优先扣背景"), tr("输入强度"), tr("扣背景强度")});
    ops->addRow(tr("信号"), m_signal);
    m_average = choice("QMergeAverage", {tr("各状态等权"), tr("各晶体等权")});
    m_average->setToolTip(tr("各状态等权时，先对同一状态内的晶体取平均，再对状态取平均。"));
    ops->addRow(tr("重叠区"), m_average);
    m_perScan = new QCheckBox(tr("除以各状态的累加扫描数"));
    m_perScan->setObjectName("QMergePerScan");
    m_perScan->setToolTip(tr("仅适用于有明确扫描累加记录的结果，额外倍率仍然生效。"));
    ops->addRow(m_perScan);
    m_energyStep = number("QMergeEnergyStep", 0., 100000., 0., .1);
    m_energyStep->setSuffix(" eV");
    m_energyStep->setSpecialValueText(tr("自动 · 较粗的原网格"));
    m_energyStep->setToolTip(tr("只使用共同能损范围。设为 0 保留采样较粗的原网格。"));
    ops->addRow(tr("能损步长"), m_energyStep);
    col->addWidget(intensity);

    connect(m_files, &QTableWidget::currentCellChanged, this, [this](int row) {
        if (row >= 0)
            m_sourceIndex = row;
        updateSourceInfo();
    });
    connect(m_files, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        if (item->column() == 0) {
            m_sources[item->row()].input.enabled = item->checkState() == Qt::Checked;
            schedule();
        }
    });
    connect(m_geometry, &QPushButton::clicked, this, &QMergePage::chooseGeometry);
    connect(m_autoGeometry, &QPushButton::clicked, this, [this] {
        if (m_busy || !hasSources())
            return;
        auto &source = m_sources[m_sourceIndex];
        source.input.geometryPath.clear();
        source.energy.clear();
        emit edited();
        calculate();
    });
    connect(m_remove, &QPushButton::clicked, this, [this] {
        const int index = m_files->currentRow();
        if (index < 0 || index >= m_sources.size())
            return;
        m_sources.removeAt(index);
        m_sourceIndex = std::max(0, std::min(index, int(m_sources.size()) - 1));
        updateSources();
        schedule();
    });
    for (auto *box : {m_assignment, m_signal, m_average})
        connect(box, &QComboBox::currentIndexChanged, this, &QMergePage::schedule);
    for (auto *box : {m_fill, m_auto, m_shiftEdges, m_perScan})
        connect(box, &QCheckBox::toggled, this, &QMergePage::schedule);
    for (auto *box : {m_lo, m_hi, m_width, m_energyStep})
        connect(box, &QDoubleSpinBox::valueChanged, this, &QMergePage::schedule);
    connect(m_gap, &QSpinBox::valueChanged, this, &QMergePage::schedule);
    return body;
}

QWidget *QMergePage::buildPreview() {
    m_view = new QStackedWidget;
    auto *start = new QWidget;
    auto *intro = new QVBoxLayout(start);
    intro->setContentsMargins(28, 20, 28, 20);
    intro->setSpacing(15);
    intro->addStretch();
    auto *title = new QLabel(tr("多角度 q 合并"));
    title->setFont(UiTheme::font(17));
    title->setProperty("sectionTitle", true);
    intro->addWidget(title);
    m_empty = note(tr("把同一样品、同一吸收边的多个谱学结果拖到这里，或点「添加谱文件」。"), false);
    m_empty->setFont(UiTheme::font(11));
    intro->addWidget(m_empty);
    intro->addWidget(note(tr("第 5 步　选择各角度的结果目录、spectra.h5 或 spectrum_all_data.txt。")));
    intro->addWidget(
        note(tr("第 8 步　选择逐晶体 HDF5。使用文本时，请为每组关联对应的 spectrum_rois.txt。")));
    intro->addWidget(note(tr("可先用一组数据检查覆盖。不同状态下的同名晶体分别计入，缺测区默认留空。")));
    intro->addStretch();
    m_view->addWidget(start);
    auto *panel = new QWidget;
    auto *right = new QVBoxLayout(panel);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(5);
    m_summary = note({}, false);
    m_summary->setObjectName("QMergeSummary");
    m_summary->setProperty("sectionTitle", true);
    right->addWidget(m_summary);
    m_coverage = new QMergeView(QMergeView::Coverage);
    m_coverage->setObjectName("QMergeCoverage");
    m_coverage->setMaximumHeight(235);
    right->addWidget(m_coverage, 2);
    m_tabs = new QTabWidget;
    m_tabs->setObjectName("QMergeTabs");
    auto *split = new QSplitter;
    split->setObjectName("QMergeSpectrumSplit");
    split->setChildrenCollapsible(false);
    m_bins = table("QMergeBins", {tr("箱心 q"), tr("有效 q"), tr("晶体"), tr("状态"), tr("覆盖")});
    m_bins->setMinimumWidth(150);
    m_bins->horizontalHeader()->setStretchLastSection(false);
    m_bins->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_bins->horizontalHeaderItem(1)->setToolTip(tr("该箱各实测能量点的有效 q 均值 (Å⁻¹)。"));
    m_bins->horizontalHeaderItem(2)->setToolTip(tr("至少贡献过一个有效点的晶体谱条数。"));
    split->addWidget(m_bins);
    auto *spectra = new QWidget;
    auto *stack = new QVBoxLayout(spectra);
    stack->setContentsMargins(3, 4, 3, 3);
    stack->setSpacing(4);
    auto *options = new QHBoxLayout;
    m_detail = note({}, false);
    m_detail->setObjectName("QMergeDetail");
    m_showStates = new QCheckBox(tr("各状态均值"));
    m_showStates->setObjectName("QMergeShowStates");
    m_showStates->setChecked(true);
    options->addWidget(m_detail, 1);
    options->addWidget(m_showStates);
    stack->addLayout(options);
    m_plot = new SpectrumPlot(nullptr, SpectrumPlot::Style::Spectroscopy);
    m_plot->setObjectName("QMergePlot");
    m_noSpectrum = note({}, false);
    m_noSpectrum->setAlignment(Qt::AlignCenter);
    m_noSpectrum->setObjectName("QMergeNoSpectrum");
    stack->addWidget(m_plot, 1);
    stack->addWidget(m_noSpectrum, 1);
    split->addWidget(spectra);
    split->setSizes({303, 580});
    split->setStretchFactor(1, 1);
    m_tabs->addTab(split, tr("分箱谱"));
    auto *matrix = new QWidget;
    auto *mapLayout = new QVBoxLayout(matrix);
    WorkflowUi::compact(mapLayout);
    auto *mapTop = new QHBoxLayout;
    m_mapMode = choice("QMergeMapMode", {tr("实测强度"), tr("逐点覆盖")});
    m_mapMode->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    m_mapMode->setFixedWidth(std::max(145, m_mapMode->sizeHint().width()));
    mapTop->addWidget(m_mapMode);
    mapTop->addWidget(note(tr("悬停查看逐点读数，单击回到对应分箱。实测强度图不含估算值。")), 1);
    mapLayout->addLayout(mapTop);
    m_map = new QMergeView(QMergeView::Intensity);
    m_map->setObjectName("QMergeMap");
    mapLayout->addWidget(m_map, 1);
    m_tabs->addTab(matrix, tr("q–能损图"));
    auto *members = new QWidget;
    auto *memberLayout = new QVBoxLayout(members);
    WorkflowUi::compact(memberLayout);
    auto *select = new QHBoxLayout;
    select->addWidget(note(tr("勾选参与合并的晶体。Δq 为几何宽度，不用作误差权重。")), 1);
    for (const bool enabled : {true, false}) {
        auto *button =
            WorkflowUi::button(enabled ? "check" : "square", enabled ? tr("启用所选") : tr("排除所选"));
        button->setObjectName(enabled ? "QMergeInclude" : "QMergeExclude");
        connect(button, &QPushButton::clicked, this, [this, enabled] { toggleCrystals(enabled); });
        select->addWidget(button);
    }
    memberLayout->addLayout(select);
    m_crystals = table("QMergeCrystals", {tr("状态"), tr("晶体"), tr("平均 q (Å⁻¹)"), "Δq (Å⁻¹)", "2θ (°)",
                                          tr("分析器 (keV)"), tr("备注")});
    m_crystals->setSelectionMode(QAbstractItemView::ExtendedSelection);
    memberLayout->addWidget(m_crystals);
    m_tabs->addTab(members, tr("逐晶体"));
    auto *missing = new QWidget;
    auto *missingLayout = new QVBoxLayout(missing);
    WorkflowUi::compact(missingLayout);
    m_gapNote = note({});
    missingLayout->addWidget(m_gapNote);
    m_gaps = table("QMergeGaps", {tr("缺测类型"), tr("q 下限"), tr("q 上限"), tr("箱数"), tr("无实测点"),
                                  tr("无晶体"), tr("强度无效"), tr("已估算"), tr("仍留空")});
    m_gaps->horizontalHeaderItem(4)->setToolTip(tr("所列区间中缺少实测值的 q–能损网格点数，包含已估算点。"));
    m_gaps->horizontalHeader()->setStretchLastSection(false);
    m_gaps->horizontalHeader()->setMinimumSectionSize(69);
    for (int i = 1; i < m_gaps->columnCount(); ++i)
        m_gaps->horizontalHeader()->setSectionResizeMode(i, QHeaderView::Stretch);
    missingLayout->addWidget(m_gaps, 1);
    m_tabs->addTab(missing, tr("缺测区"));
    right->addWidget(m_tabs, 5);
    m_view->addWidget(panel);

    connect(m_mapMode, &QComboBox::currentIndexChanged, this,
            [this](int i) { m_map->setMode(i ? QMergeView::Status : QMergeView::Intensity); });
    connect(m_coverage, &QMergeView::picked, this, &QMergePage::selectBin);
    connect(m_gaps, &QTableWidget::cellActivated, this, [this](int row) {
        if (!m_result || row < 0 || row >= m_result->gaps.size())
            return;
        m_tabs->setCurrentIndex(0);
        selectBin(m_result->gaps[row].firstBin);
    });
    connect(m_map, &QMergeView::picked, this, [this](int k) {
        m_tabs->setCurrentIndex(0);
        selectBin(k);
    });
    connect(m_bins, &QTableWidget::currentCellChanged, this, [this] { updatePlot(); });
    connect(m_showStates, &QCheckBox::toggled, this, &QMergePage::updatePlot);
    connect(m_crystals, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        if (item->column() != 0)
            return;
        auto &input = m_sources[item->data(Qt::UserRole).toInt()].input;
        const auto name = m_crystals->item(item->row(), 1)->text();
        if (item->checkState() == Qt::Checked)
            input.excluded.remove(name);
        else
            input.excluded.insert(name);
        schedule();
    });
    return m_view;
}

void QMergePage::chooseFiles() {
    if (m_busy)
        return;
    const auto dir = m_directory.isEmpty()
                         ? SavePaths::directory(SavePaths::Workflow::Spectroscopy, SavePaths::Kind::Result)
                         : m_directory;
    const auto paths = QFileDialog::getOpenFileNames(this, tr("选择一个或多个谱仪状态的逐晶体谱"), dir,
                                                     tr("逐晶体谱 (*.h5 *.hdf5 *.nxs *.txt *.tsv)"));
    addPaths(paths);
}
void QMergePage::chooseGeometry() {
    if (m_busy || m_sources.isEmpty())
        return;
    auto &src = m_sources[m_sourceIndex];
    const auto path = QFileDialog::getOpenFileName(this, tr("关联所选状态的逐晶体 q 表"),
                                                   QFileInfo(src.input.path).absolutePath(),
                                                   tr("逐晶体 q 表 (*.txt *.tsv)"));
    if (!path.isEmpty()) {
        src.input.geometryPath = path;
        src.energy.clear();
        emit edited();
        calculate();
    }
}
void QMergePage::chooseExport() {
    if (!m_result || isBusy())
        return;
    try {
        const auto directory = SavePaths::saveResultDirectory(
            this, SavePaths::Workflow::Spectroscopy, "q_merge", tr("选择 q 合并结果的上级目录"), m_directory);
        if (!directory.isEmpty())
            exportResult(directory);
    } catch (const std::exception &error) {
        showError(QString::fromUtf8(error.what()));
    }
}
void QMergePage::setProjectResults(const QJsonObject &spectroscopy) {
    auto *menu = m_project->menu();
    menu->clear();
    for (const auto &value : spectroscopy["measurements"].toArray()) {
        const auto group = value.toObject(), last = group["last_saved_results"].toObject();
        const auto add = [&](const QString &key, const QString &kind) {
            const auto path = last[key].toString();
            if (path.isEmpty())
                return;
            auto *action = menu->addAction(group["name"].toString() + " · " + kind);
            action->setToolTip(QDir::toNativeSeparators(path));
            connect(action, &QAction::triggered, this, [this, path] { addPaths({path}); });
        };
        add("raw", tr("原始谱"));
        add("near_edge_hdf5", tr("近边 HDF5"));
        add("near_edge_text", tr("近边文本"));
    }
    menu->setToolTipsVisible(true);
    m_project->setEnabled(!menu->isEmpty());
}
